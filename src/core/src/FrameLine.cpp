#include "sbr/FrameLine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <BRepBuilderAPI_Transform.hxx>
#include <TopExp_Explorer.hxx>

#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"

namespace sbr::construction {
gp_Trsf toLine(const doc::Document& document, const doc::Object& object) {
  gp_Trsf back;
  const auto side = object.attributes.find("member_anchor_side");
  double across = 0, up = 0;
  if (side != object.attributes.end() && std::sscanf(side->second.c_str(), "%lf,%lf", &across, &up) == 2)
    back.SetTranslation(gp_Vec(-across, -up, 0).Transformed(document.worldTransform(object)));
  return back;
}
Bnd_Box lineBounds(const doc::Document& document, const doc::Object& object) {
  const Bnd_Box box = document.worldBounds(object);
  return box.IsVoid() || !object.attributes.count("member_anchor_side") ? box : box.Transformed(toLine(document, object));
}

bool anyOuterTimber(const doc::Document& document) {
  return std::any_of(document.objects().begin(), document.objects().end(), [](const doc::Object& o) { return o.attributes.count("member_anchor_side") > 0; });
}

std::vector<TimberIn> outerTimbersIn(const doc::Document& document, const TopoDS_Shape& body) {
  constexpr double kNothing = 100.0;  // mm3: faces that touch
  std::vector<TimberIn> out;
  const Bnd_Box all = body.IsNull() ? Bnd_Box() : geom::exactBounds(body);
  if (all.IsVoid()) return out;
  for (const doc::Object& o : document.objects()) {
    if (!o.attributes.count("member_anchor_side") || o.shape.IsNull()) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid() || box.IsOut(all)) continue;
    const TopoDS_Shape now = document.worldShape(o);
    const auto in = geom::booleanCombine(geom::BooleanOp::Intersect, {body, now});
    if (!in || in->IsNull() || std::abs(geom::volume(*in)) < kNothing) continue;
    const auto was = geom::booleanCombine(geom::BooleanOp::Intersect, {body, BRepBuilderAPI_Transform(now, toLine(document, o), Standard_True).Shape()});
    if (was && !was->IsNull() && std::abs(geom::volume(*was)) >= kNothing) continue;
    TimberIn t{o.id, o.attributes.count("kind") ? o.attributes.at("kind") : std::string(), now, 0, {}};
    for (TopExp_Explorer e(*in, TopAbs_SOLID); e.More(); e.Next()) {
      const Bnd_Box part = geom::exactBounds(e.Current());
      if (part.IsVoid()) continue;
      const gp_XYZ size = part.CornerMax().XYZ() - part.CornerMin().XYZ();
      const double deep = std::min(size.X(), size.Y());
      t.parts.push_back({gp_Pnt((part.CornerMin().XYZ() + part.CornerMax().XYZ()) * 0.5), std::round(deep * 10) / 10});
      t.deep = std::max(t.deep, deep);
    }
    t.deep = std::round(t.deep * 10) / 10;
    out.push_back(std::move(t));
  }
  return out;
}

TopoDS_Shape withoutTimbers(const TopoDS_Shape& body, const std::vector<TimberIn>& timbers) {
  std::vector<TopoDS_Shape> parts{body};
  for (const TimberIn& t : timbers) parts.push_back(t.shape);
  if (parts.size() == 1) return body;
  const auto cut = geom::booleanCombine(geom::BooleanOp::Subtract, parts);
  return cut && !cut->IsNull() && geom::volume(*cut) > 1 ? *cut : TopoDS_Shape();
}

std::string timbersText(const std::vector<TimberIn>& timbers) {
  std::vector<std::string> each;
  for (const TimberIn& t : timbers) {
    const Bnd_Box b = geom::exactBounds(t.shape);
    std::string one = t.kind;
    for (const gp_Pnt& p : {b.CornerMin(), b.CornerMax()})
      for (int k = 1; k <= 3; ++k) one += (k == 1 ? " " : ",") + std::to_string(std::llround(p.Coord(k) * 10));
    each.push_back(one);
  }
  std::sort(each.begin(), each.end());
  std::string out;
  for (const auto& t : each) out += (out.empty() ? "" : ";") + t;
  return out;
}
}  // namespace sbr::construction
