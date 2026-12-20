// Lane draftfix2 (docs/lanes/draftfix2.md, 製図レビュー A-13, 製図の慣行 of the permit's elevations): on an elevation,
// - each window and door seen in an outside wall has its mark (AW2: the 建具表's and the plans'), under it;
// - each outside finish seen (the walls' outermost layer, the roofs' roofing) is named once on a leader to a place of it
//   that is seen (not on an opening): 「外壁 窯業系サイディング t16」「屋根 金属板（立平葺き）」;
// - the openings' heights: per storey, from its FL to the representative 窓高 (the sill most of its windows seen have) and
//   内法高 (the head most of its openings seen have), the others in the 建具表, on the building's side other than the
//   height dimensions' (their extension lines ran through the values beyond them).
#include "DrawingInternal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>

#include <BRepAdaptor_Surface.hxx>
#include <BRep_Tool.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"

namespace sbr::draw::detail {

namespace {
std::string grouped(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.0f", v);
  std::string d = b;
  for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}
}  // namespace

void addElevationOpeningMarks(const doc::Document& document, const ViewSpec& spec, View& view, double chainU, double outward) {
  // An elevation (not the 道路斜線の検討図 made of one: a study of the heights, its other side the road's slant).
  // Lane draw3 (製図レビュー その3 A-13): an elevation with the road's slant drawn on it (the drawing set gives every
  // elevation the slant of the height study; only one that runs off its paper with it has the slant put on a sheet of its
  // own, named so) is still the elevation: its openings are marked (例題H's four elevations had none). The study sheet
  // alone is not.
  if (spec.kind != ViewKind::Elevation || (spec.roadSlant && spec.title.rfind("道路斜線の検討図", 0) == 0)) return;
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  const gp_Trsf toWorld = toLocal.Inverted();
  const auto local = [&](const gp_Pnt& p) { return p.Transformed(toLocal); };
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Pnt l = local(p);
    return gp_Pnt2d(l.X(), l.Y());
  };
  const gp_Dir viewer = spec.frame.Direction();
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  const double markH = view.markTextHeight;

  // The openings seen: in an outside wall facing the viewer, nothing of the building before them.
  struct Seen {
    double u0, u1, z0, z1;
  };
  std::vector<Seen> seen;
  std::vector<double> sills, heads;
  for (const doc::OpeningRow& r : doc::openingSchedule(document).rows) {
    if (r.inner || r.width <= 0 || r.height <= 0 || r.mark.empty()) continue;
    if (std::abs(gp_Vec(r.normal).Dot(gp_Vec(viewer))) < 0.7) continue;
    const gp_Pnt middle(r.center.X(), r.center.Y(), r.bottom + r.height / 2);
    // From the wall's face towards the viewer (the face it was cut from may be the inner one: through its own wall).
    if (!seenFromViewer(document, middle, viewer, r.host, 1e7)) continue;
    const gp_Vec along = gp_Vec(r.normal).Crossed(gp_Vec(0, 0, 1));
    if (along.Magnitude() < 1e-9) continue;
    const gp_Vec half = along.Normalized() * (r.width / 2);
    const double ua = uv(middle.Translated(-half)).X(), ub = uv(middle.Translated(half)).X();
    seen.push_back({std::min(ua, ub), std::max(ua, ub), r.bottom, r.bottom + r.height});
    sills.push_back(r.bottom);
    heads.push_back(r.bottom + r.height);
    // Its mark under it, close by where clear (as a plan's opening marks).
    const gp_Pnt2d under = uv(gp_Pnt(r.center.X(), r.center.Y(), r.bottom));
    view.bracingMarks.push_back({gp_Pnt2d(under.X(), under.Y() - (markH / 2 + 1.2) * sp), r.mark, markH, true});
  }

  // The finishes seen, each named once.
  const auto onOpening = [&](double u, double z) {
    return std::any_of(seen.begin(), seen.end(), [&](const Seen& s) {
      return u > s.u0 - 100 && u < s.u1 + 100 && z > s.z0 - 100 && z < s.z1 + 100;
    });
  };
  struct Named {
    gp_Pnt2d at;
    double area = 0.0;
    bool roof = false;
  };
  std::map<std::string, Named> finishes;
  for (const doc::Object& o : document.objects()) {
    if (o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const std::string finish = doc::outsideFinish(o);
    if (finish.empty()) continue;
    const bool roof = o.attributes.count("kind") && o.attributes.at("kind") == "roof";
    // Its faces towards the viewer (a wall's outside face, a roof's slope or its edge seen), the largest seen first.
    struct FaceSeen {
      double area;
      gp_Pnt centre;
      Bnd_Box box;
    };
    std::vector<FaceSeen> faces;
    const TopoDS_Shape shape = document.worldShape(o);
    for (TopExp_Explorer f(shape, TopAbs_FACE); f.More(); f.Next()) {
      const TopoDS_Face face = TopoDS::Face(f.Current());
      const BRepAdaptor_Surface surface(face);
      if (surface.GetType() != GeomAbs_Plane) continue;
      gp_Dir n = surface.Plane().Axis().Direction();
      if (face.Orientation() == TopAbs_REVERSED) n.Reverse();
      if (n.Dot(viewer) < (roof ? 0.2 : 0.7)) continue;
      GProp_GProps props;
      BRepGProp::SurfaceProperties(face, props);
      Bnd_Box b;
      for (TopExp_Explorer v(face, TopAbs_VERTEX); v.More(); v.Next()) b.Add(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())));
      faces.push_back({props.Mass() * std::abs(n.Dot(viewer)), props.CentreOfMass(), b});
    }
    std::sort(faces.begin(), faces.end(), [](const FaceSeen& a, const FaceSeen& b) { return a.area > b.area; });
    for (const FaceSeen& f : faces) {
      if (f.area <= finishes[finish].area) break;
      // A point of the face seen and not on an opening: its middle, else a grid of points over its box.
      std::vector<gp_Pnt> tries{f.centre};
      if (!roof && !f.box.IsVoid()) {
        double x0, y0, z0, x1, y1, z1;
        f.box.Get(x0, y0, z0, x1, y1, z1);
        for (double tz : {0.25, 0.5, 0.75, 0.1, 0.9})
          for (double tu : {0.25, 0.5, 0.75, 0.1, 0.9})
            tries.emplace_back(x0 + (x1 - x0) * tu, y0 + (y1 - y0) * tu, z0 + (z1 - z0) * tz);
      }
      for (const gp_Pnt& p : tries) {
        const gp_Pnt2d q = uv(p);
        if (!roof && onOpening(q.X(), p.Z())) continue;
        if (!seenFromViewer(document, p, viewer, o.id, 1e7)) continue;
        finishes[finish] = {q, f.area, roof};
        break;
      }
    }
  }
  for (const auto& [finish, named] : finishes) {
    if (named.area <= 0) continue;
    // Its words at the point; placed where clear on the sheet with a leader back to it (the margin's column at worst).
    view.bracingMarks.push_back({named.at, (named.roof ? "屋根 " : "外壁 ") + finish, markH});
  }

  // The openings' heights: FL, sills and heads of the openings seen on each storey. Lane draw3 (A-13): not on an elevation
  // drawn with the road's slant: its side by the building holds the boundaries' and the slant's words (例題H: the chain's
  // lines ran through 「敷地境界線」「道路斜線…」, and the note's line more put 例題E's east and west elevations off their
  // paper); the heights are the 建具表's there, the marks under the openings say which.
  if (seen.empty() || spec.roadSlant) return;
  std::vector<double> floors;
  for (const doc::FloorLevel& l : document.settings().levels)
    if (doc::isFloorLevelName(l.name)) floors.push_back(l.elevation);
  std::sort(floors.begin(), floors.end());
  // The coordinator's decision (2026-12-17, 製図の慣行 of the permit's elevations): not every opening's sill and head (a row
  // of 100s and 200s where the windows differ), but per storey its representative ones only: the 内法高 (FL to the head
  // most openings seen on it have) and the 窓高 (FL to the sill most of its windows have: openings whose sill is above the
  // FL). The most frequent (to 10 mm), the lower on a tie.
  const auto mostCommon = [](const std::vector<double>& values) {
    std::map<long long, int> count;
    for (double v : values) ++count[std::llround(v / 10.0)];
    long long best = 0;
    int n = 0;
    for (const auto& [v, c] : count)
      if (c > n) best = v, n = c;
    return n > 0 ? std::optional<double>(best * 10.0) : std::nullopt;
  };
  std::map<double, std::pair<std::vector<double>, std::vector<double>>> storeys;  // FL -> (sills over FL, heads over FL)
  for (std::size_t i = 0; i < sills.size(); ++i) {
    // The storey the opening is on: the highest FL at or under its sill (a door's sill at the FL).
    double fl = std::nan("");
    for (double f : floors)
      if (f <= sills[i] + 1.0) fl = f;
    if (std::isnan(fl)) continue;
    auto& [s, h] = storeys[fl];
    if (sills[i] - fl > 50.0) s.push_back(sills[i] - fl);  // a window (a door stands on the FL)
    h.push_back(heads[i] - fl);
  }
  const auto vAt = [&](double z) { return uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), z)).Y(); };
  (void)toWorld;
  bool any = false;
  for (const auto& [fl, sh] : storeys) {
    std::vector<double> chain{fl};
    const auto sill = mostCommon(sh.first);
    const auto head = mostCommon(sh.second);
    if (sill && (!head || *sill < *head - 5.0)) chain.push_back(fl + *sill);
    if (head) chain.push_back(fl + *head);
    for (std::size_t i = 0; i + 1 < chain.size(); ++i) {
      view.dimensions.push_back({gp_Pnt2d(chainU, vAt(chain[i])), gp_Pnt2d(chainU, vAt(chain[i + 1])),
                                 gp_Vec2d(outward * 10.0 * sp, 0), grouped(chain[i + 1] - chain[i])});
      any = true;
    }
  }
  if (any)
    view.calculationNotes.push_back("開口の高さ：外側の寸法は、各階の FL から代表の窓の下端（窓高）と開口の上端（内法高）まで。"
                                    "ほかの開口は建具表の腰高・高さ。開口の下の符号は建具表と同じ。");
}

}  // namespace sbr::draw::detail
