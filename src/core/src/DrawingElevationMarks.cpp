// Lane draftfix2 (docs/lanes/draftfix2.md, 製図レビュー A-13, 製図の慣行 of the permit's elevations): on an elevation,
// - each window and door seen in an outside wall has its mark (AW2: the 建具表's and the plans'), under it;
// - each outside finish seen (the walls' outermost layer, the roofs' roofing) is named once on a leader to a place of it
//   that is seen (not on an opening): 「外壁 窯業系サイディング t16」「屋根 金属板（立平葺き）」;
// - the openings' heights: per storey, from its FL to the representative 窓高 (the sill most of its windows seen have) and
//   内法高 (the head most of its openings seen have), the others in the 建具表, on the building's side other than the
//   height dimensions' (their extension lines ran through the values beyond them).
#include "DrawingInternal.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>

#include <BRepAdaptor_Surface.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <BRep_Tool.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>

#include "sbr/doc/Document.h"
#include "sbr/doc/FireEnvelope.h"  // lane drawreview5
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SashCatalog.h"  // lane look3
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
struct Box2 {
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  void add(const gp_Pnt2d& p) {
    x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
  }
};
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
  struct Height {  // lane drawpolish3: an opening's own two heights together, with its mark and where it is
    double sill, head, u;
    std::string mark;
  };
  std::vector<Height> own;
  // Lane look3 (docs/lanes/look3.md): the sashes' products (maker and series) and where they are seen.
  std::map<std::string, std::vector<gp_Pnt2d>> sashes;
  std::map<std::string, std::map<std::string, std::string>> sashOf;  // host -> opening id -> 「LIXIL EW」
  for (const doc::OpeningRow& r : doc::openingSchedule(document).rows) {
    if (r.inner || r.width <= 0 || r.height <= 0 || r.mark.empty()) continue;
    if (std::abs(gp_Vec(r.normal).Dot(gp_Vec(viewer))) < 0.7) continue;
    // Lane look3: an opening of the wall on the building's other side is not on this elevation, though it is seen through a
    // window of this side that stands in line with it (例題E の北立面図: 「AD3」 of the south wall on the north's bare wall).
    if (const doc::Object* host = document.find(r.host))
      if (const auto outside = doc::Modeler::exteriorWallNormal(document, *host); outside && outside->Dot(viewer) < 0.5) continue;
    gp_Pnt middle(r.center.X(), r.center.Y(), r.bottom + r.height / 2);
    // From the wall's face towards the viewer (the face it was cut from may be the inner one: through its own wall).
    // Lane look3: or its upper or lower part (a window behind a balcony's wall: its middle is hidden, its head seen).
    bool shown = false;
    for (const double t : {0.5, 0.9, 0.1}) {
      middle.SetZ(r.bottom + r.shape().topAt(r.width / 2) * t);  // lane slopewin1: by its shape
      if ((shown = seenFromViewer(document, middle, viewer, r.host, 1e7))) break;
    }
    if (!shown) continue;
    const gp_Vec along = gp_Vec(r.normal).Crossed(gp_Vec(0, 0, 1));
    if (along.Magnitude() < 1e-9) continue;
    const gp_Vec half = along.Normalized() * (r.width / 2);
    const double ua = uv(middle.Translated(-half)).X(), ub = uv(middle.Translated(half)).X();
    seen.push_back({std::min(ua, ub), std::max(ua, ub), r.bottom, r.bottom + r.height});
    sills.push_back(r.bottom);
    heads.push_back(r.bottom + r.height);
    own.push_back({r.bottom, r.bottom + r.height, (ua + ub) / 2, r.mark});
    if (r.kind == "window") {
      if (!sashOf.count(r.host)) {
        auto& names = sashOf[r.host];
        if (const doc::Object* host = document.find(r.host); host && host->attributes.count("opening_sash"))
          for (const doc::OpeningSash& s : doc::openingSashes(document, r.host)) {
            const doc::SashFamily* family = nullptr;
            if (!s.stale && !s.interior && doc::sashProduct(s.choice.product, &family) && family)
              names[s.openingId] = family->maker + " " + family->series;
          }
      }
      const auto& names = sashOf.at(r.host);
      if (const auto it = names.find(r.openingId); it != names.end()) {
        const double in = std::min(150.0, (ub > ua ? ub - ua : ua - ub) / 4), z = std::abs(middle.Z() - r.bottom - r.shape().topAt(r.width / 2) / 2) < 1.0 ? r.bottom + r.height * 0.6 : middle.Z();
        const double v = uv(gp_Pnt(r.center.X(), r.center.Y(), z)).Y();
        for (const double u : {std::min(ua, ub) + in, std::max(ua, ub) - in}) sashes[it->second].emplace_back(u, v);
      }
    }
    // Its mark under it, close by where clear (as a plan's opening marks).
    // A door let down to its 土間 has the porch and its steps under it: over its head (docs/467 §6).
    const bool onPorch = r.kind == "door" && r.sill < -1.0;
    const gp_Pnt2d edge = uv(gp_Pnt(r.center.X(), r.center.Y(), onPorch ? r.bottom + r.height : r.bottom));
    draw::View::BracingMark named{gp_Pnt2d(edge.X(), edge.Y() + (onPorch ? 1 : -1) * (markH / 2 + 1.2) * sp), r.mark, markH, true};
    named.target = edge;  // lane drawpolish1: a leader, if any, to the opening itself
    view.bracingMarks.push_back(std::move(named));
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
    // Lane look3: the face it is on, to look for the other places it is seen at.
    TopoDS_Face face;
    Bnd_Box box;
    std::string object;
    gp_Pnt on;  // lane drawreview5: `at` in the model
  };
  std::map<std::string, Named> finishes;
  Box2 building;  // lane look3: the walls' and the roofs' extent on the view
  for (const doc::Object& o : document.objects()) {
    if (o.shape.IsNull() || !document.isVisible(o.id)) continue;
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && (k->second == "wall" || k->second == "roof"))
      if (const Bnd_Box b = document.worldBounds(o); !b.IsVoid()) {
        double x0, y0, z0, x1, y1, z1;
        b.Get(x0, y0, z0, x1, y1, z1);
        for (const double x : {x0, x1})
          for (const double y : {y0, y1})
            for (const double z : {z0, z1}) building.add(uv(gp_Pnt(x, y, z)));
      }
    const std::string finish = doc::outsideFinish(o);
    if (finish.empty()) continue;
    const bool roof = o.attributes.count("kind") && o.attributes.at("kind") == "roof";
    // Its faces towards the viewer (a wall's outside face, a roof's slope or its edge seen), the largest seen first.
    struct FaceSeen {
      double area;
      gp_Pnt centre;
      Bnd_Box box;
      TopoDS_Face face;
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
      faces.push_back({props.Mass() * std::abs(n.Dot(viewer)), props.CentreOfMass(), b, face});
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
        // Lane sheeteyes2 (例題E・F の妻側の立面): a wall cut to its roof's slope does not fill its box: a place of the box over the
        // slope is in the open, seen by all, and 「外壁 …」 pointed at the roof or over it.
        if (!roof && BRepClass_FaceClassifier(f.face, p, 1.0).State() != TopAbs_IN) continue;
        if (!seenFromViewer(document, p, viewer, o.id, 1e7)) continue;
        finishes[finish] = {q, f.area, roof, f.face, f.box, o.id, p};
        break;
      }
    }
  }
  // Lane look3 (docs/lanes/look3.md): the materials (roofs, walls, sashes) written off the building, each from whichever of
  // the places it is seen at gives a leader that crosses no other (BracingMark::material); the outer wall's fire
  // construction (fireElevationLabels, put on the view before) as they are.
  const auto asMaterial = [&](View::BracingMark& mark) {
    mark.material = true;
    mark.lo = gp_Pnt2d(building.x0, building.y0);
    mark.hi = gp_Pnt2d(building.x1, building.y1);
  };
  const bool known = building.x0 <= building.x1;
  for (const auto& [finish, named] : finishes) {
    if (named.area <= 0) continue;
    // Its words at the point; placed where clear on the sheet with a leader back to it (the margin's column at worst).
    View::BracingMark mark{named.at, (named.roof ? "屋根 " : "外壁 ") + finish, markH};
    if (known) {
      asMaterial(mark);
      const gp_Pln plane = BRepAdaptor_Surface(named.face).Plane();
      const double across = gp_Vec(viewer).Dot(gp_Vec(plane.Axis().Direction()));
      double x0, y0, z0, x1, y1, z1;
      named.box.Get(x0, y0, z0, x1, y1, z1);
      static const std::array<std::pair<double, double>, 4> kRound = {{{-1, 0}, {1, 0}, {0, -1}, {0, 1}}};
      std::vector<gp_Pnt2d> wellInside;
      for (const double tz : {0.2, 0.5, 0.8})
        for (const double tu : {0.06, 0.3, 0.7, 0.94}) {
          gp_Pnt p(x0 + (x1 - x0) * tu, y0 + (y1 - y0) * tu, z0 + (z1 - z0) * tz);
          if (std::abs(across) > 1e-6)  // onto the face's plane, along the way it is looked at
            p.Translate(gp_Vec(viewer) * (gp_Vec(p, plane.Location()).Dot(gp_Vec(plane.Axis().Direction())) / across));
          const gp_Pnt2d q = uv(p);
          if ((!named.roof && onOpening(q.X(), p.Z())) || q.Distance(named.at) < 1.0) continue;
          if (BRepClass_FaceClassifier(named.face, p, 1.0).State() != TopAbs_IN) continue;
          if (!seenFromViewer(document, p, viewer, named.object, 1e7)) continue;
          mark.seenAt.push_back(q);
          // Lane drawpolish3 (例題E 東立面図: 「外壁」 pointing at the verge's line): places with the finish all round them.
          const gp_Vec side = gp_Vec(viewer).Crossed(gp_Vec(0, 0, 1)), up = side.Crossed(gp_Vec(viewer));
          const double r = 2.5 * sp;
          if (side.Magnitude() > 1e-9 &&
              std::all_of(kRound.begin(), kRound.end(), [&](const std::pair<double, double>& d) {
                gp_Pnt t = p.Translated(side.Normalized() * (d.first * r) + up.Normalized() * (d.second * r));
                if (std::abs(across) > 1e-6)
                  t.Translate(gp_Vec(viewer) * (gp_Vec(t, plane.Location()).Dot(gp_Vec(plane.Axis().Direction())) / across));
                return BRepClass_FaceClassifier(named.face, t, 1.0).State() == TopAbs_IN && seenFromViewer(document, t, viewer, named.object, 1e7);
              }))
            wellInside.push_back(q);
        }
      if (spec.workInFull && !wellInside.empty()) mark.at = wellInside.front(), mark.seenAt.assign(wellInside.begin() + 1, wellInside.end());
      // A roof seen from its gable end shows its verge only, a band along the slopes: its middle is on the wall under it.
      // The points are looked for up the face at each place along it, and that middle left out.
      if (named.roof) {
        const auto onFace = [&](double tu) {
          for (double t = 0.01; t < 1.0; t += 0.02) {
            gp_Pnt p(x0 + (x1 - x0) * tu, y0 + (y1 - y0) * tu, z0 + (z1 - z0) * t);
            if (std::abs(across) > 1e-6)
              p.Translate(gp_Vec(viewer) * (gp_Vec(p, plane.Location()).Dot(gp_Vec(plane.Axis().Direction())) / across));
            if (BRepClass_FaceClassifier(named.face, p, 1.0).State() == TopAbs_IN && seenFromViewer(document, p, viewer, named.object, 1e7)) {
              mark.seenAt.push_back(uv(p));
              return;
            }
          }
        };
        if (mark.seenAt.empty())
          for (const double tu : {0.1, 0.25, 0.4, 0.6, 0.75, 0.9}) onFace(tu);
        // Lane drawreview5 (例題N 西立面図: 「屋根」 at the wall under the ridge): a verge thinner than those steps, looked for
        // finely and taken at the middle of its thickness; with none seen, no leader (the finishes' note names it).
        if (mark.seenAt.empty())
          for (const double tu : {0.1, 0.25, 0.4, 0.6, 0.75, 0.9}) {
            const auto at = [&](double t) {
              gp_Pnt p(x0 + (x1 - x0) * tu, y0 + (y1 - y0) * tu, z0 + (z1 - z0) * t);
              if (std::abs(across) > 1e-6)
                p.Translate(gp_Vec(viewer) * (gp_Vec(p, plane.Location()).Dot(gp_Vec(plane.Axis().Direction())) / across));
              return p;
            };
            const double step = std::clamp(3.0 / std::max(z1 - z0, 1.0), 0.0005, 0.5);
            std::optional<double> from;
            double to = 0;
            for (double t = 0; t <= 1.0; t += step) {
              if (BRepClass_FaceClassifier(named.face, at(t), 1.0).State() == TopAbs_IN) {
                if (!from) from = t;
                to = t;
              } else if (from) {
                break;
              }
            }
            if (!from) continue;
            if (const gp_Pnt p = at((*from + to) / 2); seenFromViewer(document, p, viewer, named.object, 1e7)) mark.seenAt.push_back(uv(p));
          }
        if (mark.seenAt.empty() && BRepClass_FaceClassifier(named.face, named.on, 1.0).State() != TopAbs_IN) continue;
        if (!mark.seenAt.empty()) mark.at = mark.seenAt.front(), mark.seenAt.erase(mark.seenAt.begin());
      }
    }
    view.bracingMarks.push_back(std::move(mark));
  }
  if (known) {
    for (const auto& [name, places] : sashes) {
      View::BracingMark mark{places.front(), "サッシ " + name, markH};
      asMaterial(mark);
      mark.seenAt.assign(places.begin() + 1, places.end());
      view.bracingMarks.push_back(std::move(mark));
    }
    for (std::size_t i = 0; i < view.bracingMarks.size();) {
      View::BracingMark& mark = view.bracingMarks[i];
      if (mark.text.rfind("延焼のおそれのある部分の外壁", 0) == 0) {
        asMaterial(mark);
        const double zero = uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), 0.0)).Y();
        // Lane drawreview5: its first place too, not on an opening; with none left, a note and no leader.
        mark.seenAt.insert(mark.seenAt.begin(), mark.at);
        mark.seenAt.erase(std::remove_if(mark.seenAt.begin(), mark.seenAt.end(), [&](const gp_Pnt2d& p) { return onOpening(p.X(), p.Y() - zero); }),
                          mark.seenAt.end());
        if (mark.seenAt.empty()) {
          view.calculationNotes.push_back(doc::fireElevationNote(mark.text));
          view.bracingMarks.erase(view.bracingMarks.begin() + static_cast<std::ptrdiff_t>(i));
          continue;
        }
        mark.at = mark.seenAt.front();
        mark.seenAt.erase(mark.seenAt.begin());
      }
      ++i;
    }
  }

  // The openings' heights: FL, sills and heads of the openings seen on each storey. Lane draw3 (A-13): not on an elevation
  // drawn with the road's slant: its side by the building holds the boundaries' and the slant's words (例題H: the chain's
  // lines ran through 「敷地境界線」「道路斜線…」, and the note's line more put 例題E's east and west elevations off their
  // paper); the heights are the 建具表's there, the marks under the openings say which.
  if (known && spec.outerParts) addElevationParts(document, spec, view, gp_Pnt2d(building.x0, building.y0), gp_Pnt2d(building.x1, building.y1), onOpening);  // lane elevparts1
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
  // Lane drawpolish3 (例題E 南立面図 1,100/900 beside a window of 1,300): the sill and the head are one opening's, the pair most
  // of the storey's windows have, and on a tie that of the one nearest the dimensions (read as its own there).
  std::map<double, std::pair<std::vector<double>, std::vector<double>>> storeys;  // FL -> (sills over FL, heads over FL)
  std::map<double, std::vector<Height>> windows;
  for (std::size_t i = 0; i < sills.size(); ++i) {
    // The storey the opening is on: the highest FL at or under its sill (a door's sill at the FL).
    double fl = std::nan("");
    for (double f : floors)
      if (f <= sills[i] + 1.0) fl = f;
    if (std::isnan(fl)) continue;
    auto& [s, h] = storeys[fl];
    if (sills[i] - fl > 50.0) s.push_back(sills[i] - fl);  // a window (a door stands on the FL)
    if (sills[i] - fl > 50.0) windows[fl].push_back({sills[i] - fl, heads[i] - fl, own[i].u, own[i].mark});
    h.push_back(heads[i] - fl);
  }
  const auto vAt = [&](double z) { return uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), z)).Y(); };
  (void)toWorld;
  bool any = false;
  std::string whose;  // lane drawpolish3: where the storey's windows differ, whose heights these are
  for (const auto& [fl, sh] : storeys) {
    std::vector<double> chain{fl};
    std::optional<double> sill;
    std::optional<double> head = mostCommon(sh.second);
    if (const auto w = windows.find(fl); w != windows.end() && !w->second.empty()) {
      const auto same = [](const Height& a, const Height& b) { return std::abs(a.sill - b.sill) < 5.0 && std::abs(a.head - b.head) < 5.0; };
      const Height* best = nullptr;
      long most = 0;
      for (const Height& h : w->second) {
        const long n = static_cast<long>(std::count_if(w->second.begin(), w->second.end(), [&](const Height& o) { return same(h, o); }));
        if (!best || n > most || (n == most && std::abs(h.u - chainU) < std::abs(best->u - chainU))) best = &h, most = n;
      }
      sill = std::llround(best->sill / 10.0) * 10.0;
      head = std::llround(best->head / 10.0) * 10.0;
      if (most < static_cast<long>(w->second.size()))
        for (const doc::FloorLevel& l : document.settings().levels)
          if (doc::isFloorLevelName(l.name) && std::abs(l.elevation - fl) < 0.5) {
            whose += (whose.empty() ? "" : "、") + l.name + " は " + best->mark;
            break;
          }
    }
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
                                    + (whose.empty() ? std::string() : "窓の高さが違う階は " + whose + " の高さ。") +
                                    "ほかの開口は建具表の腰高・高さ。開口の下の符号は建具表と同じ。");
}

void openingHeightsClearOfNames(View& view, std::size_t from, std::size_t to, double outward, double paper) {
  if (from >= to || to > view.dimensions.size() || !(paper > 0)) return;
  std::vector<std::pair<double, double>> taken;  // across the sheet: a boundary's line with its name beside it
  for (const Item& i : view.items) {
    if (i.kind == Item::Kind::Text && std::abs(std::sin(i.angle)) > 0.9 && !i.points.empty()) {
      const double u = i.points.front().X(), size = i.height * paper;  // vAlign 2: hung from its top, the words right of it
      const double left = i.vAlign == 2 ? u : i.vAlign == 1 ? u - size / 2 : u - size;
      taken.push_back({left, left + size});
    } else if (i.kind == Item::Kind::Line && i.pen == Pen::Boundary && i.points.size() == 2 && std::abs(i.points[0].X() - i.points[1].X()) < 1.0) {
      taken.push_back({i.points[0].X(), i.points[0].X()});
    }
  }
  const double base = view.dimensions[from].a.X();
  const auto clear = [&](double off) {
    const double u = base + outward * off * paper;
    return std::none_of(taken.begin(), taken.end(), [&](const auto& t) { return t.first < u + 2.0 * paper && t.second > u - 4.2 * paper; });
  };
  for (const double off : {10.0, 9.0, 8.0, 11.0, 7.0, 12.0, 6.0, 13.0, 5.0, 14.0, 15.0, 16.0, 17.0, 18.0, 20.0, 22.0}) {
    if (!clear(off)) continue;
    for (std::size_t i = from; i < to; ++i) view.dimensions[i].offset = gp_Vec2d(outward * off * paper, 0);
    return;
  }
}

}  // namespace sbr::draw::detail
