// Lane gable2: the outer walls not drawn up to the roof (see the header). The reading is check_beams' (lane beamgap2), moved here.
#include "sbr/doc/UndrawnWalls.h"

#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <algorithm>
#include <cmath>
#include <optional>
#include <set>

#include "sbr/ConstructionFrame.h"
#include "sbr/Counted.h"
#include "sbr/WallTypes.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
namespace {
std::string attr(const Object& o, const Document& d, const char* key) {
  if (const auto it = o.attributes.find(key); it != o.attributes.end()) return it->second;
  const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
  const auto* def = ref ? d.findDefinition(ref->definitionId) : nullptr;
  if (def && def->objects.size() == 1)
    if (const auto value = def->objects[0].attributes.find(key); value != def->objects[0].attributes.end()) return value->second;
  return {};
}
std::optional<PlainBox> boxOf(const Document& d, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = d.worldBounds(o);
  if (b.IsVoid()) return std::nullopt;
  PlainBox out;
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}
bool plateKind(const std::string& kind) {  // (BeamCheck.cpp beamRole)
  return kind == "rim_beam" || kind == "floor_beam" || kind == "eave_beam" || kind == "roof_beam" || kind == "beam" || kind == "girder";
}
}  // namespace

RoofsRead roofsRead(const Document& document) {
  RoofsRead out;
  out.fitted = construction::roofsToFit(document, gp_Trsf());
  std::set<std::string> known;
  for (const auto& roof : out.fitted) known.insert(roof.id);
  std::vector<std::pair<std::string, PlainBox>> beams;
  for (const auto& o : document.objects()) {
    if (attr(o, document, "kind") != "roof" || known.count(o.id)) continue;
    const auto box = boxOf(document, o);
    if (!box) continue;
    auto roof = construction::roofByShape(document, o);
    if (!roof) {
      out.unread.push_back({o.name, *box});
      continue;
    }
    if (beams.empty())
      for (const auto& m : document.objects())
        if (const std::string kind = attr(m, document, "kind"); kind == "eave_beam" || kind == "roof_beam" || kind == "purlin" || kind == "ridge")
          if (const auto b = boxOf(document, m)) beams.emplace_back(kind, *b);
    // The height it bears at and the plan it covers inside are its frame's: the plates (else the other level members) close under it.
    const auto under = [&](const PlainBox& b) {
      for (const double k : {0.05, 0.25, 0.5, 0.75, 0.95}) {
        const bool alongX = b.x1 - b.x0 >= b.y1 - b.y0;
        const double x = alongX ? b.x0 + k * (b.x1 - b.x0) : b.cx(), y = alongX ? b.cy() : b.y0 + k * (b.y1 - b.y0);
        if (const int plane = roof->planeAt(x, y); plane >= 0) {
          const double z = roof->planes[static_cast<std::size_t>(plane)].z(x, y);
          if (b.z1 <= z + 250 && b.z1 >= z - 1500) return true;
        }
      }
      return false;
    };
    double bearing = 1e300;
    for (const char* first : {"eave_beam", "roof_beam", ""}) {
      for (const auto& [kind, b] : beams)
        if ((!*first || kind == first) && under(b)) bearing = std::min(bearing, b.z1);
      if (bearing < 1e299) break;
    }
    if (bearing < 1e299) {
      PlainBox in{1e300, 1e300, 0, -1e300, -1e300, 0};
      for (const auto& [kind, b] : beams)
        if (under(b)) in.x0 = std::min(in.x0, b.x0), in.y0 = std::min(in.y0, b.y0), in.x1 = std::max(in.x1, b.x1), in.y1 = std::max(in.y1, b.y1);
      roof->outline = {{in.x0, in.y0}, {in.x1, in.y0}, {in.x1, in.y1}, {in.x0, in.y1}};
      roof->bearing = bearing;
    } else {
      roof->bearing = box->z0;
    }
    out.byShape.push_back(roof->name);
    out.fitted.push_back(std::move(*roof));
  }
  return out;
}

struct UndrawnWalls::Data {
  RoofsRead roofs;
  struct Wall {
    ObjectId id;
    double z0, x, y, ux, uy, half;
  };
  std::vector<Wall> walls;
  struct Plate {
    PlainBox box;
    bool alongX;
  };
  std::vector<Plate> plates;
};

UndrawnWalls::~UndrawnWalls() = default;
const RoofsRead& UndrawnWalls::roofs() const { return data_->roofs; }

UndrawnWalls::UndrawnWalls(const Document& document)
    : data_(document.kept<std::shared_ptr<const Data>>("UndrawnWalls", [&] { return read(document); })), document_(document) {}

std::shared_ptr<const UndrawnWalls::Data> UndrawnWalls::read(const Document& document) {
  Counted::add("undrawn walls");
  const auto data_ = std::make_shared<Data>();
  data_->roofs = roofsRead(document);
  if (data_->roofs.fitted.empty() && data_->roofs.unread.empty()) return data_;
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, document, "kind");
    if (kind != "wall" && !plateKind(kind)) continue;
    const auto b = boxOf(document, o);
    if (!b) continue;
    if (kind == "wall") {
      // Its line, else (a thin one) its box's.
      double ux = b->x1 - b->x0 >= b->y1 - b->y0 ? 1.0 : 0.0, uy = 1.0 - ux;
      if (const auto line = construction::wallReferenceLine(o, document); line && std::abs(line->Direction().Z()) < 1e-6) ux = line->Direction().X(), uy = line->Direction().Y();
      else if (std::min(b->x1 - b->x0, b->y1 - b->y0) > 400) continue;
      double z0 = b->z0;
      if (o.attributes.count("sill_skirt"))
        if (const auto foot = Modeler::wallFootZ(document, o)) z0 = std::max(z0, *foot);
      const double half = std::abs(ux) >= std::abs(uy) ? (b->x1 - b->x0) / 2 / std::max(0.5, std::abs(ux)) : (b->y1 - b->y0) / 2 / std::max(0.5, std::abs(uy));
      data_->walls.push_back({o.id, z0, b->cx(), b->cy(), ux, uy, half});
      continue;
    }
    const double lx = b->x1 - b->x0, ly = b->y1 - b->y0, lz = b->z1 - b->z0;
    if (lz > 2.2 * std::min(lx, ly) && std::max(lx, ly) < 1.2 * lz) continue;  // upright
    GProp_GProps solid;
    BRepGProp::VolumeProperties(document.worldShape(o), solid);
    if (std::abs(solid.Mass()) >= 0.9 * lx * ly * lz) data_->plates.push_back({*b, lx >= ly});
  }
  return data_;
}

UndrawnWalls::Over UndrawnWalls::over(const Object& wall, const std::vector<Place>& places, double wallTop, bool alongAxis, bool alongX) const {
  Over out;
  out.gaps.assign(places.size(), {0.0, 0.0});
  const auto type = construction::wallType(attr(wall, document_, "wall_type"));
  if (!type || !type->exterior || !attr(wall, document_, "top_roof").empty()) return out;
  double most = 0;
  for (std::size_t k = 0; k < places.size(); ++k) {
    const Place& c = places[k];
    double up = 1e300;
    for (const auto& roof : data_->roofs.fitted) {
      const int plane = wallTop >= roof.bearing - 700 ? roof.planeAt(c.x, c.y) : -1;
      if (plane < 0) continue;
      if (const double z = roof.planes[static_cast<std::size_t>(plane)].z(c.x, c.y); z > c.head) up = std::min(up, z);
    }
    const auto walled = [&](double to) {
      return std::any_of(data_->walls.begin(), data_->walls.end(), [&](const Data::Wall& v) {
        if (v.id == wall.id || v.z0 < c.head - 300 || v.z0 > to) return false;
        const double dx = c.x - v.x, dy = c.y - v.y, along = dx * v.ux + dy * v.uy;
        return std::abs(along) <= v.half + 60 && std::abs(dx * v.uy - dy * v.ux) <= 200;
      });
    };
    if (up > 1e299) {
      for (const auto& u : data_->roofs.unread)
        if (out.unreadRoof.empty() && wallTop >= u.box.z0 - 700 && u.box.z1 > c.head + 300 && c.x >= u.box.x0 && c.x <= u.box.x1 && c.y >= u.box.y0 && c.y <= u.box.y1 && !walled(u.box.z1))
          out.unreadRoof = u.name;
      continue;
    }
    if (walled(up)) continue;
    auto& [from, to] = out.gaps[k];
    from = c.head, to = up;
    if (alongAxis)
      for (const Data::Plate& p : data_->plates) {  // the plate on the wall is not wall
        const PlainBox& b = p.box;
        const double along = alongX ? c.x : c.y, start = alongX ? b.x0 : b.y0, end = alongX ? b.x1 : b.y1;
        if (p.alongX == alongX && std::abs((alongX ? c.y - b.cy() : c.x - b.cx())) <= 100 && along >= start - 60 && along <= end + 60 && b.z1 > from && b.z0 <= c.head + 300) from = std::max(from, b.z1);
      }
    most = std::max(most, to - from);
  }
  out.any = most > 300;
  if (!out.any) out.gaps.assign(places.size(), {0.0, 0.0});
  return out;
}
}  // namespace sbr::doc
