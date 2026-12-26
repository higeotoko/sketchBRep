#include "sbr/doc/BalconyArea.h"
#include "KeptArguments.h"  // lane fuzz1

#include <algorithm>
#include <cmath>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <GProp_GProps.hxx>
#include <BRepGProp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <nlohmann/json.hpp>

namespace sbr::doc {
namespace {
using Poly = std::vector<gp_Pnt>;

std::string attributeText(const Object& o, const std::string& key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

std::optional<TopoDS_Face> faceOf(const Poly& p) {
  if (p.size() < 3) return std::nullopt;
  BRepBuilderAPI_MakePolygon polygon;
  for (const gp_Pnt& q : p) polygon.Add(gp_Pnt(q.X(), q.Y(), 0.0));
  polygon.Close();
  if (!polygon.IsDone()) return std::nullopt;
  BRepBuilderAPI_MakeFace face(polygon.Wire(), Standard_True);
  if (!face.IsDone()) return std::nullopt;
  return face.Face();
}

double twiceArea(const Poly& p) {
  double a = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) a += p[i].X() * p[(i + 1) % p.size()].Y() - p[(i + 1) % p.size()].X() * p[i].Y();
  return a;
}
}  // namespace

std::optional<BalconyCounted> balconyCounted(const Document& document, const Object& balcony, const PlanTest& inBuilding) {
  (void)document;  // kept where it was made (docs/168): a balcony moved by hand is read where its sizes say
  if (attributeText(balcony, "kind") != "balcony") return std::nullopt;
  const nlohmann::json b = nlohmann::json::parse(attributeText(balcony, "balcony"), nullptr, false);
  if (!b.is_object() || !b.contains("face") || !b.contains("out")) return std::nullopt;
  gp_Vec n(b.at("out")[0].get<double>(), b.at("out")[1].get<double>(), 0);
  if (n.Magnitude() < 1e-9) return std::nullopt;
  n.Normalize();
  const gp_Vec along = gp_Vec(0, 0, 1).Crossed(n);
  const gp_Pnt face(b.at("face")[0].get<double>(), b.at("face")[1].get<double>(), 0);
  const double depth = b.value("depth", 0.0), half = b.value("width", 0.0) / 2;
  const bool wraps = !b.value("wrap", std::string()).empty();
  // Its floor's outline (docs/168: straight a0 a1 a1' a0', the edge a0-a1 on the wall; round a corner a0 a0' outer b1' b1
  // corner, the last two edges on the walls). Files from before docs/168 have no outline: straight from its sizes.
  Poly floor;
  if (b.contains("outline") && b.at("outline").is_array() && b.at("outline").size() >= 4)
    for (const auto& q : b.at("outline")) floor.emplace_back(q.at(0).get<double>(), q.at(1).get<double>(), 0.0);
  else
    floor = {face.Translated(along * -half), face.Translated(along * half), face.Translated(along * half + n * depth),
             face.Translated(along * -half + n * depth)};
  if ((wraps && floor.size() != 6) || (!wraps && floor.size() != 4)) return std::nullopt;
  const std::size_t count = floor.size(), onWall = wraps ? 2 : 1;  // the last edges (straight: the first) on walls
  const auto isWallEdge = [&](std::size_t k) { return wraps ? k >= count - onWall : k == 0; };

  // Lane mockreview3: from the wall's centre line, not its face (令2条1項2号「当該中心線から水平距離1メートル以上突き出たもの」,
  // as the canopies): the strip between the two is in neither the storey's plan nor the floor's outline, and a balcony
  // 910 out from the face stands out over 1 m from the centre line.
  const auto towards = [&](const gp_Pnt& p, const gp_Pnt& q) {  // the edge p-q on a wall, moved in to its centre line
    gp_Vec e(p, q);
    if (e.Magnitude() < 1e-6) return gp_Vec(0, 0, 0);
    const double length = e.Magnitude();
    e.Normalize();
    const gp_Vec outward = gp_Vec(e.Y(), -e.X(), 0) * (twiceArea(floor) > 0 ? 1.0 : -1.0);
    const double u = length / 4;
    const gp_Pnt middle = p.Translated(e * (length / 2));
    return outward * centreLineBehind(middle, outward.Reversed(), e, {0.0, u, -u}, inBuilding).value_or(std::max(0.0, b.value("behind", 0.0)));
  };
  {
    std::vector<gp_Vec> moved(count, gp_Vec(0, 0, 0));
    std::vector<gp_Vec> of(count, gp_Vec(0, 0, 0));
    for (std::size_t k = 0; k < count; ++k)
      if (isWallEdge(k)) of[k] = towards(floor[k], floor[(k + 1) % count]);
    for (std::size_t k = 0; k < count; ++k) moved[k] = of[(k + count - 1) % count] + of[k];  // (the walls' corner: by both, square)
    for (std::size_t k = 0; k < count; ++k) floor[k].Translate(moved[k]);
  }

  BalconyCounted out;
  out.onPosts = b.value("posts", 0) > 0;
  const double back = out.onPosts ? b.value("post_size", 105.0) / 2 : 1000.0;
  const double turn = twiceArea(floor) > 0 ? 1.0 : -1.0;  // inward: left of each edge when anticlockwise
  const auto floorFace = faceOf(floor);
  if (!floorFace) return std::nullopt;
  TopoDS_Shape counted = *floorFace;
  for (std::size_t k = 0; k < count; ++k) {
    if (isWallEdge(k)) continue;
    const gp_Pnt p = floor[k], q = floor[(k + 1) % count];
    gp_Vec e(p, q);
    const double length = e.Magnitude();
    if (length < 1e-6) continue;
    e.Normalize();
    const gp_Vec in = gp_Vec(-e.Y(), e.X(), 0) * turn;
    // A side touching a wall at one end (an end of the balcony): against the building when the building goes on past it
    // there (probed 60 past the wall's centre line - the face is `behind` in front of it - at most 300 from the wall).
    const bool fromWall = isWallEdge((k + count - 1) % count), toWall = isWallEdge((k + 1) % count);
    if (inBuilding && (fromWall || toWall)) {
      const double s = std::min(length / 2, 300.0);
      const gp_Pnt at = fromWall ? p.Translated(e * s) : q.Translated(e * -s);
      const gp_Pnt probe = at.Translated(in * -(b.value("behind", 0.0) + 60.0));
      if (inBuilding(probe.X(), probe.Y())) {
        ++out.againstBuilding;
        continue;
      }
    }
    ++out.ends;
    const auto band = faceOf({p, q, q.Translated(in * back), p.Translated(in * back)});
    if (!band) continue;
    KeptArguments<BRepAlgoAPI_Cut> cut(counted, *band);
    if (!cut.IsDone() || cut.HasErrors()) return std::nullopt;
    counted = cut.Shape();
  }
  for (TopExp_Explorer f(counted, TopAbs_FACE); f.More(); f.Next()) {
    const TopoDS_Face piece = TopoDS::Face(f.Current());
    GProp_GProps props;
    BRepGProp::SurfaceProperties(piece, props);
    if (props.Mass() < 1.0) continue;  // slivers
    Poly part;
    for (BRepTools_WireExplorer w(BRepTools::OuterWire(piece)); w.More(); w.Next()) part.push_back(BRep_Tool::Pnt(w.CurrentVertex()));
    if (part.size() < 3) continue;
    out.mm2 += props.Mass();
    out.parts.push_back(std::move(part));
  }
  return out;
}

}  // namespace sbr::doc
