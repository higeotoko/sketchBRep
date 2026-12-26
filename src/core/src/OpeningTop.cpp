// Lane slopewin1 (docs/lanes/slopewin1.md): see OpeningTop.h.
#include "sbr/doc/OpeningTop.h"

#include <algorithm>
#include <cmath>

#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include "sbr/ConstructionRoofFit.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SlopedCeiling.h"

namespace sbr::doc {
std::vector<OpeningSlope> openingSlopes(const Document& document, const ObjectId& host, std::size_t index) {
  std::vector<OpeningSlope> out;
  const auto list = Modeler::openingsIn(document, host);
  if (!list) return out;
  const auto it = std::find_if(list->begin(), list->end(), [&](const Modeler::OpeningInfo& o) { return o.index == index; });
  if (it == list->end() || std::abs(it->normal.Z()) > 1e-6) return out;
  const gp_Vec along(gp::DZ().Crossed(it->normal)), into = gp_Vec(it->normal) * -1.0;
  // Over the left end, the middle and the right end, `d` into the wall from the face.
  const auto at = [&](double s, double d) { return it->center.Translated(along * (it->along * (s - 0.5)) + into * d); };
  constexpr double kIn = 0.001;  // the ends themselves may lie on a plane's border
  const auto add = [&](const char* under, const std::string& name, const std::optional<double>& l, const std::optional<double>& m,
                       const std::optional<double>& r) {
    if (!l || !m || !r || std::abs((*l + *r) / 2 - *m) > 0.5) return;
    if (std::min(*l, *r) <= it->bottom + 1.0) return;
    const double past = (*r - *l) * kIn / (1 - 2 * kIn);  // run on to the ends themselves
    out.push_back({under, name, *l - past, *r + past});
  };
  for (const construction::RoofFit& roof : construction::roofsToFit(document, gp_Trsf())) {
    const auto z = [&](double s) -> std::optional<double> {
      const gp_Pnt p = at(s, it->depth / 2);
      const int plane = roof.planeAt(p.X(), p.Y());
      return plane < 0 ? std::nullopt : std::optional<double>(roof.planes[static_cast<std::size_t>(plane)].z(p.X(), p.Y()));
    };
    add("roof", roof.name, z(kIn), z(0.5), z(1 - kIn));
  }
  for (const RoomInfo& room : Modeler::roomsIn(document)) {
    if (std::find(room.walls.begin(), room.walls.end(), host) == room.walls.end()) continue;
    const auto ceiling = slopedCeilingOfRoom(document, room.id);
    if (!ceiling) continue;
    for (const double d : {-60.0, it->depth + 60.0})  // the room on either side of the wall
      add("ceiling", room.name, slopedCeilingZ(*ceiling, at(kIn, d).X(), at(kIn, d).Y()), slopedCeilingZ(*ceiling, at(0.5, d).X(), at(0.5, d).Y()),
          slopedCeilingZ(*ceiling, at(1 - kIn, d).X(), at(1 - kIn, d).Y()));
  }
  std::sort(out.begin(), out.end(), [](const OpeningSlope& a, const OpeningSlope& b) { return a.left + a.right < b.left + b.right; });
  return out;
}

Result<std::pair<double, double>> openingTopUnder(const Document& document, const ObjectId& host, std::size_t index,
                                                  const std::string& under, std::optional<double> clearance) {
  using R = Result<std::pair<double, double>>;
  if (under != "roof" && under != "ceiling") return R::failure("under は roof（屋根なり）か ceiling（勾配天井なり）です");
  if (clearance && (!std::isfinite(*clearance) || *clearance < 0)) return R::failure("clearance（下の面からの離れ）は 0 以上の mm です");
  const auto list = Modeler::openingsIn(document, host);
  if (!list) return R::failure(list.status().message());
  const auto it = std::find_if(list->begin(), list->end(), [&](const Modeler::OpeningInfo& o) { return o.index == index; });
  if (it == list->end()) return R::failure("No opening " + std::to_string(index) + " in this object");
  for (const OpeningSlope& s : openingSlopes(document, host, index)) {
    if (s.under != under) continue;
    double l = s.left - it->bottom, r = s.right - it->bottom;
    const double down = clearance ? *clearance : std::max(l, r) - it->height;
    l = std::round((l - down) * 10) / 10, r = std::round((r - down) * 10) / 10;
    if (std::min(l, r) < 0)
      return R::failure("「" + s.name + "」なりにすると、低い側が開口の下端より下になります。幅を狭くするか、高さを上げてから行います");
    return std::make_pair(l, r);
  }
  return R::failure(under == "roof" ? "この開口の幅の全部を 1 つの面で覆う屋根がありません（屋根が無い、途中に棟がある、手で形を変えた屋根）。左右の高さで指定します"
                                    : "この開口の幅の全部を 1 つの面で覆う勾配天井がありません（室の仕上げの勾配天井）。左右の高さで指定します");
}

double smallerHalfBetween(const OpeningShape& shape, double from, double to) {
  const double high = shape.height, middle = shape.topAt(shape.width / 2);
  const OpeningShape left{shape.width / 2, high, high - shape.leftHeight(), high - middle}, right{shape.width / 2, high, high - middle, high - shape.rightHeight()};
  return std::min(left.areaBetween(from, to), right.areaBetween(from, to));
}
}  // namespace sbr::doc
