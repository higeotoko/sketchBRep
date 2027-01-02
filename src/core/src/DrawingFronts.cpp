// Lane plainelev1: the fronts on an elevation or a section (DrawingFronts.h).
#include "DrawingFronts.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>

#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <Precision.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Lin.hxx>
#include <gp_Pln.hxx>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Roofing.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/OpeningFront.h"
#include "sbr/geom/Stair.h"

namespace sbr::draw::detail {
struct InFront::Body {
  TopoDS_Shape shape;
  double x0, y0, x1, y1, z1;
  std::shared_ptr<IntCurvesFace_ShapeIntersector> rays;
};

InFront::InFront(const gp_Ax3& frame) {
  toLocal_.SetTransformation(frame);
  toWorld_ = toLocal_.Inverted();
}
InFront::~InFront() = default;

void InFront::add(const TopoDS_Shape& shape) {
  if (shape.IsNull()) return;
  Bnd_Box box;
  BRepBndLib::Add(shape.Moved(TopLoc_Location(toLocal_)), box);
  if (box.IsVoid()) return;
  double x0, y0, z0, x1, y1, z1;
  box.Get(x0, y0, z0, x1, y1, z1);
  bodies_.push_back({shape, x0, y0, x1, y1, z1, nullptr});
}

std::vector<std::pair<double, double>> InFront::seen(const gp_Pnt& a, const gp_Pnt& b, double off) {
  const double lx = std::min(a.X(), b.X()), hx = std::max(a.X(), b.X()), ly = std::min(a.Y(), b.Y()), hy = std::max(a.Y(), b.Y());
  const double near = std::min(a.Z(), b.Z()) + off;
  std::vector<Body*> before;
  for (Body& body : bodies_)
    if (body.z1 > near && body.x1 > lx && body.x0 < hx + 1e-6 && body.y1 > ly && body.y0 < hy + 1e-6) before.push_back(&body);
  if (before.empty()) return {{0.0, 1.0}};
  const gp_Dir way = gp_Dir(0, 0, 1).Transformed(toWorld_);
  const auto hidden = [&](double t) {
    const gp_Pnt p(a.XYZ() + (b.XYZ() - a.XYZ()) * t);
    for (Body* body : before) {
      if (p.X() < body->x0 || p.X() > body->x1 || p.Y() < body->y0 || p.Y() > body->y1 || body->z1 < p.Z() + off) continue;
      try {
        if (!body->rays) {
          body->rays = std::make_shared<IntCurvesFace_ShapeIntersector>();
          body->rays->Load(body->shape, Precision::Confusion());
        }
        body->rays->Perform(gp_Lin(p.Translated(gp_Vec(0, 0, off)).Transformed(toWorld_), way), 0.0, 1e7);
        if (body->rays->IsDone() && body->rays->NbPnt() > 0) return true;
      } catch (const Standard_Failure&) {
      }
    }
    return false;
  };
  const double length = a.Distance(b);
  const int n = std::clamp(static_cast<int>(length / 60.0), 2, 80);
  std::vector<std::pair<double, double>> out;
  // (in from the ends: an end on the frame's edge is beside the wall's own edge)
  const double in = std::min(0.02, 1.0 / std::max(length, 1.0));
  const auto at = [&](int k) { return std::clamp(static_cast<double>(k) / n, in, 1.0 - in); };
  bool was = hidden(at(0));
  double from = was ? -1.0 : 0.0;
  for (int k = 1; k <= n; ++k) {
    const bool is = hidden(at(k));
    if (is == was) continue;
    double lo = at(k - 1), hi = at(k);
    while ((hi - lo) * length > 1.0) {
      const double mid = (lo + hi) / 2;
      (hidden(mid) == was ? lo : hi) = mid;
    }
    if (is) out.emplace_back(from, lo);
    else from = hi;
    was = is;
  }
  if (!was) out.emplace_back(from, 1.0);
  return out;
}

std::vector<FacingOpening> facingOpenings(const doc::Document& document, const ViewSpec& spec, const std::set<std::string>& hosts,
                                          const std::vector<FittingSolid>& solids, std::set<std::size_t>& instead,
                                          const std::set<std::pair<std::string, std::string>>& pastDepth) {
  std::vector<FacingOpening> out;
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  const gp_Trsf toWorld = toLocal.Inverted();
  std::map<std::pair<std::string, std::string>, std::vector<std::size_t>> of;
  for (std::size_t i = 0; i < solids.size(); ++i)
    if (solids[i].part != "cover") of[{solids[i].host, solids[i].openingId}].push_back(i);
  if (of.empty()) return out;
  const gp_Dir viewer = spec.frame.Direction();
  for (const doc::OpeningRow& r : doc::openingSchedule(document).rows) {
    if (r.width <= 0 || r.height <= 0 || !hosts.count(r.host) || pastDepth.count({r.host, r.openingId})) continue;
    const double facing = gp_Vec(r.normal).Dot(gp_Vec(viewer));
    if (std::abs(facing) < 0.99) continue;
    const auto its = of.find({r.host, r.openingId});
    if (its == of.end()) continue;
    const bool fromCutSide = facing > 0;
    // Its wall's two faces towards the viewer, and its solids': a bay window's stand off the wall, drawn as they are; one the
    // section cuts through or has cut away is not seen from the front.
    const gp_Pnt cut = r.center.Transformed(toLocal);
    const double front = cut.Z() + (fromCutSide ? 0.0 : r.depth), back = front - r.depth;
    if (spec.kind == ViewKind::Section && front > -1e-3) continue;
    Bnd_Box all;
    for (const std::size_t i : its->second) BRepBndLib::Add(solids[i].shape.Moved(TopLoc_Location(toLocal)), all);
    if (all.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    all.Get(x0, y0, z0, x1, y1, z1);
    if (z1 > front + 250.0 || z0 < back - 250.0) continue;
    FacingOpening one;
    const double left = cut.X() - r.width / 2, foot = gp_Pnt(r.center.X(), r.center.Y(), r.bottom).Transformed(toLocal).Y();
    one.items = openingFront(document, r, spec.paperScale > 0 ? spec.paperScale : 100.0, fromCutSide);
    for (Item& i : one.items)
      for (gp_Pnt2d& p : i.points) p = gp_Pnt2d(p.X() + left, p.Y() + foot);
    one.depth = front;
    try {
      BRepBuilderAPI_MakePolygon edge;
      for (auto [s, z] : r.shape().outline()) edge.Add(gp_Pnt(left + (fromCutSide ? s : r.width - s), foot + z, (front + back) / 2).Transformed(toWorld));
      edge.Close();
      one.board = BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(edge.Wire(), Standard_True).Face(), gp_Vec(viewer) * 5.0).Shape();
    } catch (const Standard_Failure&) {
      continue;
    }
    instead.insert(its->second.begin(), its->second.end());
    out.push_back(std::move(one));
  }
  return out;
}

TopoDS_Shape stairOfBoards(const doc::Document& document, const doc::Object& stair) {
  auto spec = doc::stairInWorld(document, stair);
  if (!spec || spec->style == "boards" || spec->shape != "line") return {};
  spec->style = "boards";
  spec->thickness = 30.0;  // (the boards' usual sizes: a sign of how it is made, no size of it is written)
  spec->riserBoards = true;
  if (spec->stringer == "none") spec->stringer = "both", spec->stringerStyle = "side", spec->stringerInside = "both";
  const auto made = geom::makeStair(*spec);
  return made ? made->solid : TopoDS_Shape();
}

void addSeenOf(const FacingOpening& opening, InFront& bodies, std::vector<Item>& out) {
  constexpr double kOff = 2.0;
  const auto on = [&](const gp_Pnt2d& p) { return gp_Pnt(p.X(), p.Y(), opening.depth); };
  for (const Item& i : opening.items) {
    if (i.kind != Item::Kind::Line) {
      const gp_Pnt2d p = i.points.front();
      const auto seen = bodies.seen(on(gp_Pnt2d(p.X() - 50.0, p.Y())), on(gp_Pnt2d(p.X() + 50.0, p.Y())), kOff);
      if (seen.size() == 1 && seen.front().second - seen.front().first > 0.99) out.push_back(i);
      continue;
    }
    const gp_Pnt2d a = i.points[0], b = i.points[1];
    for (const auto& [t0, t1] : bodies.seen(on(a), on(b), kOff)) {
      if ((t1 - t0) * a.Distance(b) < 2.0) continue;
      Item piece = i;
      piece.points = {gp_Pnt2d(a.XY() + (b.XY() - a.XY()) * t0), gp_Pnt2d(a.XY() + (b.XY() - a.XY()) * t1)};
      out.push_back(std::move(piece));
    }
  }
}

void addRoofingLines(const doc::Document& document, const ViewSpec& spec, const std::set<std::string>& drawn, InFront& bodies, std::vector<Item>& out) {
  // The lines are a sign of the roofing: at the pitch it is usually laid at, or a whole number of them where they would stand
  // closer on the paper than this (mm).
  constexpr double kSeam = 455.0, kCourse = 182.0, kTile = 235.0, kTileWide = 265.0, kApart = 1.8, kWidth = 0.09;
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  const gp_Dir viewer = spec.frame.Direction();
  for (const doc::Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "roof" || o.shape.IsNull() || !drawn.count(o.id)) continue;
    const std::string finish = doc::outsideFinish(o), what = doc::roofingKind(finish), way = doc::roofingWay(finish);
    double down = 0, level = 0;  // between the lines that run down the slope, and between the level ones
    if (way == "立平") down = kSeam;
    else if (way == "横葺" || what == "化粧スレート") level = kCourse;
    else if (what == "瓦") down = kTileWide, level = kTile;
    else continue;
    for (TopExp_Explorer f(document.worldShape(o), TopAbs_FACE); f.More(); f.Next()) {
      const TopoDS_Face face = TopoDS::Face(f.Current());
      const BRepAdaptor_Surface surface(face);
      if (surface.GetType() != GeomAbs_Plane) continue;
      gp_Dir n = surface.Plane().Axis().Direction();
      if (face.Orientation() == TopAbs_REVERSED) n.Reverse();
      if (n.Z() < 0.3 || n.Z() > 0.9995 || n.Dot(viewer) < 0.08) continue;
      const gp_Vec h = gp_Vec(0, 0, 1).Crossed(gp_Vec(n)).Normalized(), s = h.Crossed(gp_Vec(n)).Normalized();  // level; along the slope
      const gp_Pnt at = surface.Plane().Location();
      std::vector<std::vector<gp_Pnt2d>> loops;  // (along h, along s)
      double lo[2] = {1e300, 1e300}, hi[2] = {-1e300, -1e300};
      for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next()) {
        loops.emplace_back();
        for (BRepTools_WireExplorer v(TopoDS::Wire(w.Current()), face); v.More(); v.Next()) {
          const gp_Vec d(at, BRep_Tool::Pnt(v.CurrentVertex()));
          loops.back().emplace_back(d.Dot(h), d.Dot(s));
          for (const int k : {0, 1}) lo[k] = std::min(lo[k], loops.back().back().Coord(k + 1)), hi[k] = std::max(hi[k], loops.back().back().Coord(k + 1));
        }
      }
      // `across`: 1 the lines down the slope (each at one place along h), 2 the level ones.
      const auto lines = [&](double pitch, int across) {
        if (pitch <= 0) return;
        const gp_Vec step = (across == 1 ? h : s), run = (across == 1 ? s : h);
        gp_Vec moved = step.Transformed(toLocal), along = run.Transformed(toLocal);
        moved.SetZ(0), along.SetZ(0);
        if (along.Magnitude() < 0.05) return;
        const double apart = moved.Crossed(along).Magnitude() / along.Magnitude() / sp;  // on paper, per mm
        if (apart < 1e-6 || apart * pitch < 0.08) return;
        const double by = pitch * std::ceil(kApart / (apart * pitch));
        const int k = across - 1;
        for (double c = lo[k] + by; c < hi[k] - by * 0.3; c += by) {
          std::vector<double> met;
          for (const auto& loop : loops)
            for (std::size_t i = 0; i < loop.size(); ++i) {
              const gp_Pnt2d &p = loop[i], &q = loop[(i + 1) % loop.size()];
              const double pc = p.Coord(across), qc = q.Coord(across);
              if ((pc > c) != (qc > c)) met.push_back(p.Coord(3 - across) + (q.Coord(3 - across) - p.Coord(3 - across)) * (c - pc) / (qc - pc));
            }
          std::sort(met.begin(), met.end());
          for (std::size_t i = 0; i + 1 < met.size(); i += 2) {
            const gp_Pnt a = at.Translated(step * c + run * met[i]).Transformed(toLocal), b = at.Translated(step * c + run * met[i + 1]).Transformed(toLocal);
            for (const auto& [t0, t1] : bodies.seen(a, b, 5.0)) {
              if ((t1 - t0) * a.Distance(b) < 30.0) continue;
              Item one;
              one.kind = Item::Kind::Line;
              one.pen = Pen::Hatch;
              one.width = kWidth;
              one.points = {gp_Pnt2d(a.X() + (b.X() - a.X()) * t0, a.Y() + (b.Y() - a.Y()) * t0), gp_Pnt2d(a.X() + (b.X() - a.X()) * t1, a.Y() + (b.Y() - a.Y()) * t1)};
              out.push_back(std::move(one));
            }
          }
        }
      };
      lines(down, 1), lines(level, 2);
    }
  }
}

void cutAtGround(std::vector<Item>& items, std::size_t from, std::size_t to, const std::vector<gp_Pnt2d>& ground) {
  if (ground.size() < 2) return;
  constexpr double kOn = 0.5;
  const auto over = [&](const gp_Pnt2d& p) {  // how far over the ground there
    if (p.X() <= ground.front().X()) return p.Y() - ground.front().Y();
    for (std::size_t i = 0; i + 1 < ground.size(); ++i) {
      const gp_Pnt2d &a = ground[i], &b = ground[i + 1];
      if (p.X() > b.X() || b.X() - a.X() < 1e-9) continue;
      return p.Y() - (a.Y() + (b.Y() - a.Y()) * (p.X() - a.X()) / (b.X() - a.X()));
    }
    return p.Y() - ground.back().Y();
  };
  double highest = -1e300;
  for (const gp_Pnt2d& g : ground) highest = std::max(highest, g.Y());
  std::vector<Item> kept;
  for (std::size_t i = from; i < to && i < items.size(); ++i) {
    Item& item = items[i];
    if ((item.kind != Item::Kind::Line && item.kind != Item::Kind::Polyline) || item.points.size() < 2) {
      kept.push_back(std::move(item));
      continue;
    }
    if (item.closed) item.points.push_back(item.points.front());
    // Broken where the ground's own line bends, and at the ground.
    std::vector<gp_Pnt2d> run;
    const auto flush = [&] {
      if (run.size() >= 2) {
        Item piece = item;
        piece.closed = false;
        piece.kind = run.size() == 2 ? Item::Kind::Line : Item::Kind::Polyline;
        piece.points = run;
        kept.push_back(std::move(piece));
      }
      run.clear();
    };
    if (std::all_of(item.points.begin(), item.points.end(), [&](const gp_Pnt2d& p) { return p.Y() > highest + kOn; })) {
      if (item.closed) item.points.pop_back();
      kept.push_back(std::move(item));
      continue;
    }
    for (std::size_t k = 0; k + 1 < item.points.size(); ++k) {
      const gp_Pnt2d a = item.points[k], b = item.points[k + 1];
      std::vector<double> ts{0.0, 1.0};
      for (const gp_Pnt2d& g : ground)
        if (std::abs(b.X() - a.X()) > 1e-9)
          if (const double t = (g.X() - a.X()) / (b.X() - a.X()); t > 0 && t < 1) ts.push_back(t);
      std::sort(ts.begin(), ts.end());
      const auto on = [&](double t) { return gp_Pnt2d(a.XY() + (b.XY() - a.XY()) * t); };
      for (std::size_t j = 0; j + 1 < ts.size(); ++j) {
        // (just inside the stretch: a step of the ground has two heights at one place)
        const double w = ts[j + 1] - ts[j];
        if (w < 1e-12) continue;
        const gp_Pnt2d p = on(ts[j]), q = on(ts[j + 1]);
        const double op = over(on(ts[j] + w * 1e-6)), oq = over(on(ts[j + 1] - w * 1e-6));
        if (op <= kOn && oq <= kOn) {
          flush();
          continue;
        }
        gp_Pnt2d s = p, e = q;
        if (op < 0) s = gp_Pnt2d(p.XY() + (q.XY() - p.XY()) * (op / (op - oq)));
        if (oq < 0) e = gp_Pnt2d(p.XY() + (q.XY() - p.XY()) * (op / (op - oq)));
        if (run.empty() || run.back().Distance(s) > 1e-6) flush(), run.push_back(s);
        run.push_back(e);
        if (oq < 0) flush();
      }
    }
    flush();
  }
  const auto begin = items.begin() + static_cast<std::ptrdiff_t>(from), end = items.begin() + static_cast<std::ptrdiff_t>(std::min(to, items.size()));
  const auto put = items.erase(begin, end);
  items.insert(put, std::make_move_iterator(kept.begin()), std::make_move_iterator(kept.end()));
}
}  // namespace sbr::draw::detail
