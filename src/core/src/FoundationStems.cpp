// Lane drawfix3: see FoundationStems.h.
#include "FoundationStems.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <ShapeUpgrade_UnifySameDomain.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_ListOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Lin.hxx>
#include <gp_Pln.hxx>
#include <gp_Vec.hxx>

#include "sbr/doc/Document.h"

namespace sbr::doc {
namespace {
constexpr double kReach = 5000.0;  // mm, up and down from a point: a foundation is not higher

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
struct Part {
  double from = 0, to = 0;  // along the line
  std::optional<gp_Dir> face;  // the upright face it is entered by
};
}  // namespace

struct FoundationStems::Solids {
  struct One {
    IntCurvesFace_ShapeIntersector cut;
    std::vector<std::unique_ptr<BRepClass3d_SolidClassifier>> in;
  };
  std::vector<std::unique_ptr<One>> all;
  void add(const TopoDS_Shape& shape) {
    auto one = std::make_unique<One>();
    one->cut.Load(shape, 1e-4);
    for (TopExp_Explorer e(shape, TopAbs_SOLID); e.More(); e.Next()) one->in.push_back(std::make_unique<BRepClass3d_SolidClassifier>(e.Current()));
    all.push_back(std::move(one));
  }
  // The parts of a line in them, those that touch made one.
  std::vector<Part> along(const gp_Pnt& p, const gp_Dir& way, double from, double to) const {
    std::vector<Part> parts;
    for (const auto& one : all) {
      one->cut.Perform(gp_Lin(p, way), from, to);
      if (!one->cut.IsDone()) continue;
      std::vector<std::pair<double, std::optional<gp_Dir>>> at;
      for (int k = 1; k <= one->cut.NbPnt(); ++k) {
        std::optional<gp_Dir> face;
        BRepAdaptor_Surface surface(one->cut.Face(k));
        if (surface.GetType() == GeomAbs_Plane) face = surface.Plane().Axis().Direction();
        at.push_back({one->cut.WParameter(k), face});
      }
      std::sort(at.begin(), at.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
      for (std::size_t k = 1; k < at.size(); ++k) {
        if (at[k].first - at[k - 1].first < 0.5) continue;
        const gp_Pnt middle = p.Translated(gp_Vec(way) * ((at[k].first + at[k - 1].first) / 2));
        for (const auto& solid : one->in) {
          solid->Perform(middle, 1e-3);
          if (solid->State() != TopAbs_IN) continue;
          parts.push_back({at[k - 1].first, at[k].first, at[k - 1].second});
          break;
        }
      }
    }
    std::sort(parts.begin(), parts.end(), [](const Part& a, const Part& b) { return a.from < b.from; });
    std::vector<Part> out;
    for (const Part& q : parts) {
      if (!out.empty() && q.from <= out.back().to + 1.0) out.back().to = std::max(out.back().to, q.to);
      else out.push_back(q);
    }
    return out;
  }
};

FoundationStems::FoundationStems(const Document& document, const ObjectId& foundation) : stems_(std::make_shared<Solids>()), slabs_(std::make_shared<Solids>()) {
  std::vector<TopoDS_Face> under;
  double lowest = 1e300;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if ((kind != "foundation_stem" && kind != "foundation_slab") || o.shape.IsNull() || !document.isAncestor(foundation, o.id)) continue;
    const TopoDS_Shape shape = document.worldShape(o);
    (kind == "foundation_stem" ? stems_ : slabs_)->add(shape);
    if (kind != "foundation_stem") continue;
    for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
      const TopoDS_Face face = TopoDS::Face(e.Current());
      BRepAdaptor_Surface surface(face);
      if (surface.GetType() != GeomAbs_Plane) continue;
      gp_Dir n = surface.Plane().Axis().Direction();
      if (!surface.Plane().Direct()) n.Reverse();
      if (face.Orientation() == TopAbs_REVERSED) n.Reverse();
      if (n.Z() > -0.999) continue;
      under.push_back(face), lowest = std::min(lowest, surface.Plane().Location().Z());
    }
  }
  under.erase(std::remove_if(under.begin(), under.end(), [&](const TopoDS_Face& f) { return BRepAdaptor_Surface(f).Plane().Location().Z() > lowest + 1.0; }), under.end());
  if (under.empty()) return;
  // The outer and the interior stems are cast against one another: their undersides made one, its outer edge is the house's.
  TopoDS_Shape one = under.front();
  if (under.size() > 1) {
    TopTools_ListOfShape first, rest;
    first.Append(under.front());
    for (std::size_t k = 1; k < under.size(); ++k) rest.Append(under[k]);
    BRepAlgoAPI_Fuse fuse;
    fuse.SetArguments(first), fuse.SetTools(rest), fuse.SetFuzzyValue(1e-3);
    fuse.Build();
    if (!fuse.IsDone()) return;
    ShapeUpgrade_UnifySameDomain unify(fuse.Shape(), true, true, false);
    unify.Build();
    one = unify.Shape();
  }
  for (TopExp_Explorer e(one, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    int wires = 0;
    for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next()) ++wires;
    if (wires < 2) continue;  // it goes round nothing
    std::vector<gp_Pnt2d> loop;
    for (BRepTools_WireExplorer w(BRepTools::OuterWire(face), face); w.More(); w.Next()) {
      const gp_Pnt p = BRep_Tool::Pnt(w.CurrentVertex());
      loop.emplace_back(p.X(), p.Y());
    }
    if (loop.size() > 2) outlines_.push_back(std::move(loop)), closed_ = true;
  }
}

std::optional<bool> FoundationStems::within(double x, double y) const {
  for (const auto& loop : outlines_) {
    bool in = false;
    for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++) {
      const gp_Pnt2d &a = loop[i], &b = loop[j];
      if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
    }
    if (in) return true;
  }
  // (a mat is as large as the stems' outline; where a part is dug down its stems are other bodies, its slab is still there)
  if (!slabs_->all.empty()) return !slabs_->along(gp_Pnt(x, y, 0), gp::DZ(), -1e5, 1e5).empty();
  return closed_ ? std::optional<bool>(false) : std::nullopt;
}

std::optional<FoundationStems::Here> FoundationStems::at(const gp_Pnt& p, const gp_Dir& way) const {
  if (std::hypot(way.X(), way.Y()) < 1e-6) return std::nullopt;
  const std::vector<Part> up = stems_->along(p, gp::DZ(), -kReach, kReach);
  const auto part = std::find_if(up.begin(), up.end(), [](const Part& q) { return q.to > 0.0; });
  if (part == up.end()) return std::nullopt;
  Here here;
  here.low = p.Z() + part->from, here.top = p.Z() + part->to;
  const gp_Dir level(way.X(), way.Y(), 0);
  const gp_Pnt q(p.X(), p.Y(), p.Z() + (std::max(part->from, 0.0) + part->to) / 2);
  for (const Part& across : stems_->along(q, level, -kReach, kReach)) {
    if (across.from > 0 || across.to < 0) continue;
    const double square = across.face ? std::abs(across.face->Dot(level)) : 1.0;
    if (square < 0.2) return std::nullopt;  // along it, not through it
    here.width = (across.to - across.from) * square;
    const gp_Pnt a = q.Translated(gp_Vec(level) * (across.from - 20.0)), b = q.Translated(gp_Vec(level) * (across.to + 20.0));
    const auto one = within(a.X(), a.Y()), two = within(b.X(), b.Y());
    if (one && two) here.outer = !(*one && *two);
    return here;
  }
  return std::nullopt;
}
}  // namespace sbr::doc
