// Lane sashmodel1 (docs/lanes/sashmodel1.md). See SashSolids.h.
#include "sbr/doc/SashSolids.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <tuple>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepLib.hxx>
#include <TopoDS_Solid.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <GC_MakeArcOfCircle.hxx>
#include <Geom_TrimmedCurve.hxx>
#include <TopoDS_Wire.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepBuilderAPI_Sewing.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Ax2.hxx>
#include <gp_Pln.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

namespace sbr::doc {
namespace {
using Loop = std::vector<gp_Pnt2d>;
struct Box2 {
  double a0 = 1e9, a1 = -1e9, d0 = 1e9, d1 = -1e9;
};
Box2 boxOf(const Loop& l) {
  Box2 b;
  for (const gp_Pnt2d& p : l) b.a0 = std::min(b.a0, p.X()), b.a1 = std::max(b.a1, p.X()), b.d0 = std::min(b.d0, p.Y()), b.d1 = std::max(b.d1, p.Y());
  return b;
}
double areaOf(const Loop& l) {
  double a = 0;
  for (std::size_t i = 0; i < l.size(); ++i) a += l[i].X() * l[(i + 1) % l.size()].Y() - l[(i + 1) % l.size()].X() * l[i].Y();
  return a / 2;
}
// The convex outline round it, anticlockwise.
Loop hull(Loop l) {
  std::sort(l.begin(), l.end(), [](const gp_Pnt2d& a, const gp_Pnt2d& b) { return a.X() != b.X() ? a.X() < b.X() : a.Y() < b.Y(); });
  Loop out;
  const auto turn = [](const gp_Pnt2d& o, const gp_Pnt2d& a, const gp_Pnt2d& b) { return (a.X() - o.X()) * (b.Y() - o.Y()) - (a.Y() - o.Y()) * (b.X() - o.X()); };
  for (int pass = 0; pass < 2; ++pass) {
    const std::size_t from = out.size();
    for (const gp_Pnt2d& p : l) {
      while (out.size() >= from + 2 && turn(out[out.size() - 2], out.back(), p) <= 1e-9) out.pop_back();
      out.push_back(p);
    }
    out.pop_back();
    std::reverse(l.begin(), l.end());
  }
  return out;
}
// What of a convex outline lies at d <= `most`.
Loop under(const Loop& l, double most) {
  Loop out;
  for (std::size_t i = 0; i < l.size(); ++i) {
    const gp_Pnt2d &p = l[i], &q = l[(i + 1) % l.size()];
    if (p.Y() <= most) out.push_back(p);
    if ((p.Y() < most && q.Y() > most) || (p.Y() > most && q.Y() < most)) out.push_back(gp_Pnt2d(p.X() + (q.X() - p.X()) * (most - p.Y()) / (q.Y() - p.Y()), most));
  }
  return out;
}

// An outline of a section run from `from` to `to`: along x (an upright section's) or up z (a level one's).
TopoDS_Shape run(const Loop& outline, const std::vector<Loop>& holes, bool upright, double from, double to) {
  if (outline.size() < 3 || to - from < 0.5) return {};
  const auto wire = [&](const Loop& l) {
    BRepBuilderAPI_MakePolygon polygon;
    for (const gp_Pnt2d& p : l) polygon.Add(upright ? gp_Pnt(from, p.Y(), p.X()) : gp_Pnt(p.X(), p.Y(), from));
    polygon.Close();
    return polygon;
  };
  auto outer = wire(outline);
  if (!outer.IsDone()) return {};
  // (The plane is told: to look for it took most of the time of a sash.)
  BRepBuilderAPI_MakeFace face(upright ? gp_Pln(gp_Pnt(from, 0, 0), gp_Dir(1, 0, 0)) : gp_Pln(gp_Pnt(0, 0, from), gp_Dir(0, 0, 1)), outer.Wire(), true);
  if (!face.IsDone()) return {};
  for (const Loop& h : holes) {
    auto inner = wire(h);
    if (!inner.IsDone()) continue;
    // A hollow runs the other way round than the plane's normal has it (an upright section's (a, d) is turned over there).
    TopoDS_Wire w = inner.Wire();
    if (areaOf(h) * (upright ? -1.0 : 1.0) > 0) w.Reverse();
    face.Add(w);
  }
  BRepPrimAPI_MakePrism prism(face.Face(), upright ? gp_Vec(to - from, 0, 0) : gp_Vec(0, 0, to - from));
  return prism.IsDone() ? prism.Shape() : TopoDS_Shape();
}
TopoDS_Shape block(double x0, double x1, double y0, double y1, double z0, double z1) {
  return run({gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y0), gp_Pnt2d(x1, y1), gp_Pnt2d(x0, y1)}, {}, false, z0, z1);
}
// A straight board whose two ends are cut slantwise: its face's four corners (x, z), from y0 to y1.
TopoDS_Shape mitred(const std::vector<std::pair<double, double>>& corners, double y0, double y1) {
  BRepBuilderAPI_MakePolygon polygon;
  for (const auto& [x, z] : corners) polygon.Add(gp_Pnt(x, y0, z));
  polygon.Close();
  if (!polygon.IsDone()) return {};
  BRepBuilderAPI_MakeFace face(gp_Pln(gp_Pnt(0, y0, 0), gp_Dir(0, 1, 0)), polygon.Wire(), true);
  if (!face.IsDone()) return {};
  BRepPrimAPI_MakePrism prism(face.Face(), gp_Vec(0, y1 - y0, 0));
  return prism.IsDone() ? prism.Shape() : TopoDS_Shape();
}

// Lane sashshape3: a section's ring of corners at one end and the same ring at the other, each where its own run ends (a mitre): the
// body between, its holes through.
struct Ends {
  std::vector<gp_Pnt> from, to;
};
TopoDS_Shape between(const std::vector<Ends>& rings) {
  if (rings.empty() || rings.front().from.size() < 3) return {};
  const auto wire = [](const std::vector<gp_Pnt>& points) {
    BRepBuilderAPI_MakePolygon p;
    for (const gp_Pnt& q : points) p.Add(q);
    p.Close();
    return p.IsDone() ? p.Wire() : TopoDS_Wire();
  };
  BRepBuilderAPI_Sewing sew(1e-4);
  for (const bool first : {true, false}) {
    const TopoDS_Wire outer = wire(first ? rings.front().from : rings.front().to);
    if (outer.IsNull()) return {};
    BRepBuilderAPI_MakeFace face(outer, true);
    for (std::size_t k = 1; k < rings.size(); ++k)
      if (const TopoDS_Wire w = wire(first ? rings[k].from : rings[k].to); !w.IsNull()) face.Add(w);
    if (!face.IsDone()) return {};
    sew.Add(face.Face());
  }
  for (const Ends& r : rings)
    for (std::size_t i = 0; i < r.from.size(); ++i) {
      const std::size_t j = (i + 1) % r.from.size();
      BRepBuilderAPI_MakeFace side(wire({r.from[i], r.from[j], r.to[j], r.to[i]}), true);
      if (!side.IsDone()) return {};
      sew.Add(side.Face());
    }
  sew.Perform();
  for (TopExp_Explorer e(sew.SewedShape(), TopAbs_SHELL); e.More(); e.Next()) {
    BRepBuilderAPI_MakeSolid solid(TopoDS::Shell(e.Current()));
    if (!solid.IsDone()) continue;
    TopoDS_Solid made = solid.Solid();
    BRepLib::OrientClosedSolid(made);
    return made;
  }
  return {};
}

// A plate facing the room, its corners rounded by `r` (half its width: round ends); `rim`: only the rim, so wide.
TopoDS_Wire rounded(double x0, double x1, double z0, double z1, double r, double y) {
  const auto at = [&](double x, double z) { return gp_Pnt(x, y, z); };
  r = std::min({r, (x1 - x0) / 2, (z1 - z0) / 2});
  BRepBuilderAPI_MakeWire wire;
  const auto side = [&](const gp_Pnt& a, const gp_Pnt& b) {
    if (a.Distance(b) > 0.01) wire.Add(BRepBuilderAPI_MakeEdge(a, b).Edge());
  };
  const auto turn = [&](const gp_Pnt& a, const gp_Pnt& m, const gp_Pnt& b) {
    if (r > 0.01) wire.Add(BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(a, m, b).Value()).Edge());
  };
  const double k = r * (1 - std::sqrt(0.5));
  side(at(x0 + r, z0), at(x1 - r, z0)), turn(at(x1 - r, z0), at(x1 - k, z0 + k), at(x1, z0 + r));
  side(at(x1, z0 + r), at(x1, z1 - r)), turn(at(x1, z1 - r), at(x1 - k, z1 - k), at(x1 - r, z1));
  side(at(x1 - r, z1), at(x0 + r, z1)), turn(at(x0 + r, z1), at(x0 + k, z1 - k), at(x0, z1 - r));
  side(at(x0, z1 - r), at(x0, z0 + r)), turn(at(x0, z0 + r), at(x0 + k, z0 + k), at(x0 + r, z0));
  return wire.IsDone() ? wire.Wire() : TopoDS_Wire();
}
TopoDS_Shape plate(double x0, double x1, double y0, double y1, double z0, double z1, double r, double rim = 0) {
  if (x1 - x0 < 0.5 || y1 - y0 < 0.5 || z1 - z0 < 0.5) return {};
  const TopoDS_Wire outer = rounded(x0, x1, z0, z1, r, y0);
  if (outer.IsNull()) return {};
  BRepBuilderAPI_MakeFace face(gp_Pln(gp_Pnt(0, y0, 0), gp_Dir(0, -1, 0)), outer, true);  // (as `rounded` goes round: the hollow the other way)
  if (rim > 0)
    if (const TopoDS_Wire inner = rounded(x0 + rim, x1 - rim, z0 + rim, z1 - rim, r - rim, y0); !inner.IsNull())
      face.Add(TopoDS::Wire(inner.Reversed()));
  if (!face.IsDone()) return {};
  BRepPrimAPI_MakePrism prism(face.Face(), gp_Vec(0, y1 - y0, 0));
  return prism.IsDone() ? prism.Shape() : TopoDS_Shape();
}
// An upright pin.
TopoDS_Shape pinOf(double x, double y, double r, double z0, double z1) { return BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x, y, z0), gp_Dir(0, 0, 1)), r, z1 - z0).Shape(); }
// The half disc of a クレセント, towards the other leaf (-x; `turned`: +x).
TopoDS_Shape crescentRim(double c, double z, double y0, double y1, bool turned) {
  constexpr double r = 24;
  const gp_Pnt a(c, y0, turned ? z + r : z - r), m(turned ? c + r : c - r, y0, z), b(c, y0, turned ? z - r : z + r);
  BRepBuilderAPI_MakeWire wire(BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(a, m, b).Value()).Edge(), BRepBuilderAPI_MakeEdge(b, a).Edge());
  BRepBuilderAPI_MakeFace face(gp_Pln(gp_Pnt(0, y0, 0), gp_Dir(0, 1, 0)), wire.Wire(), true);
  if (!face.IsDone()) return {};
  BRepPrimAPI_MakePrism prism(face.Face(), gp_Vec(0, y1 - y0, 0));
  return prism.IsDone() ? prism.Shape() : TopoDS_Shape();
}

}  // namespace

std::vector<TopoDS_Shape> leverHandle(double x, double z, double face, double out, double way) {
  const auto part = [&](double x0, double x1, double y0, double y1, double z0, double z1, double r) {
    return plate(std::min(x0, x1), std::max(x0, x1), face + std::min(out * y0, out * y1), face + std::max(out * y0, out * y1), z0, z1, r);
  };
  return {part(x - 26, x + 26, 0, 8, z - 26, z + 26, 26), part(x - 9, x + 9, 8, 42, z - 9, z + 9, 9), part(x - way * 10, x + way * 118, 42, 56, z - 10, z + 10, 10)};
}
std::vector<TopoDS_Shape> fingerPull(double x, double z, double face, double out, double half) {
  const auto part = [&](double wide, double deep, double tall, double r, double rim) {
    return plate(x - wide, x + wide, face + std::min(0.0, out * deep), face + std::max(0.0, out * deep), z - tall, z + tall, r, rim);
  };
  return {part(10, 4, half, 10, 4), part(6, 1, half - 4, 6, 0)};
}

namespace {
struct Maker {
  const SashSolidsAsk& ask;
  SashSection level;
  SashSection upright;
  std::vector<SashPiece> out;

  // Lane sashshape2: the upright section goes through one hung leaf, the level one through the leaves and not the light over
  // them: the other leaves' rails are the same, and the light's stiles are its own level section's.
  void otherLeaves() {
    std::set<int> has;
    for (const SashProfile& p : upright.profiles) has.insert(p.leaf);
    if (ask.sash.set == SashSet::Parting) {  // lane sashshape3: a leaf of the same track has the same rails
      const std::vector<SashSlide> slides = sashSlides(ask.sash);
      const std::vector<SashProfile> made = upright.profiles;
      for (const SashSlide& l : slides)
        for (const SashSlide& same : slides)
          if (!has.count(l.leaf) && has.count(same.leaf) && same.track == l.track)
            for (SashProfile p : made)
              if (p.leaf == same.leaf) p.leaf = l.leaf, upright.profiles.push_back(std::move(p));
    }
    if (ask.sash.set == SashSet::Pair || ask.sash.set == SashSet::Folding) {
      const std::vector<SashProfile> made = upright.profiles;
      for (const SashLeafPlace& l : sashLeaves(ask.sash))
        if (!has.count(l.leaf))
          for (SashProfile p : made)
            if (p.leaf == 0) p.leaf = l.leaf, upright.profiles.push_back(std::move(p));
    }
    if (ask.sash.transom > 0)
      for (SashProfile& p : sashLightSection(ask.sash).profiles)
        if (p.leaf == kSashLight) level.profiles.push_back(std::move(p));
  }

  // 上げ下げ: the level section goes through the lower leaf only. The upper one's stiles are the same, on its own track.
  void upperLeaf() {
    if (ask.sash.way != SashWay::Hung) return;
    double out0 = -1e9, out1 = -1e9;
    for (const SashProfile& p : upright.profiles)
      if (p.role == SashRole::Leaf && (p.leaf == 0 || p.leaf == 1)) (p.leaf == 0 ? out0 : out1) = std::max(p.leaf == 0 ? out0 : out1, boxOf(p.outline).d1);
    if (out0 < -1e8 || out1 < -1e8 || std::any_of(level.profiles.begin(), level.profiles.end(), [](const SashProfile& p) { return p.leaf == 0; })) return;
    const std::size_t n = level.profiles.size();
    for (std::size_t k = 0; k < n; ++k) {
      if (level.profiles[k].leaf != 1) continue;
      SashProfile p = level.profiles[k];
      p.leaf = 0;
      for (gp_Pnt2d& v : p.outline) v.SetY(v.Y() + out0 - out1);
      for (Loop& h : p.holes)
        for (gp_Pnt2d& v : h) v.SetY(v.Y() + out0 - out1);
      level.profiles.push_back(std::move(p));
    }
  }

  static bool resin(const SashProfile& p) { return p.material == SashMaterial::Resin; }
  // Which members meet: a leaf's with that leaf's, the frame's with the frame's; metal with metal, resin with resin.
  static bool mates(const SashProfile& p, const SashProfile& q) { return p.leaf == q.leaf && resin(p) == resin(q) && (p.leaf >= 0 || p.role == q.role); }

  // How far an upright of `side` reaches in from its end, for the head or sill `p` that stops at it: its reach where `p`'s
  // own seen face is (the metal's outside face, the resin's room face).
  // (The stiles' beads stand between the rails, and stop none of them.)
  double reach(const SashProfile& p, SashSide side) const {
    const auto stands = [&](const SashProfile& q) {  // which of its leaf's two stiles a meeting one is
      Box2 all;
      for (const SashProfile& r : level.profiles)
        if (r.leaf == q.leaf && (r.role == SashRole::Leaf || r.role == SashRole::Bead)) {
          const Box2 b = boxOf(r.outline);
          all.a0 = std::min(all.a0, b.a0), all.a1 = std::max(all.a1, b.a1);
        }
      const Box2 b = boxOf(q.outline);
      return b.a0 + b.a1 < all.a0 + all.a1 ? SashSide::Low : SashSide::High;
    };
    const auto stops = [&](const SashProfile& q) { return q.role != SashRole::Bead && mates(p, q); };
    const bool beads = std::none_of(level.profiles.begin(), level.profiles.end(), stops);
    const Box2 mine = boxOf(p.outline);
    const double seen = resin(p) ? mine.d0 : mine.d1;
    double best = -1, any = -1;
    for (const SashProfile& q : level.profiles) {
      if (q.role == SashRole::Glass || q.role == SashRole::Gasket || q.role == SashRole::Spacer || q.role == SashRole::Trim || q.role == SashRole::Other || (q.role == SashRole::Bead && !beads)) continue;
      const bool frameRail = p.leaf < 0 && q.leaf < 0 && p.role == SashRole::Frame && q.role == SashRole::Frame;
      if (!mates(p, q) && !frameRail) continue;
      const bool here = q.side == side || (p.leaf >= 0 && q.side == SashSide::Middle);
      if (!here) continue;
      const Box2 b = boxOf(q.outline);
      if (q.side == SashSide::Middle && stands(q) != side) continue;
      const double in = side == SashSide::Low ? b.a1 : level.span - b.a0;
      any = std::max(any, in);
      for (const gp_Pnt2d& v : q.outline)
        if (std::abs(v.Y() - seen) < 6.0) best = std::max(best, side == SashSide::Low ? v.X() : level.span - v.X());
    }
    return best >= 0 ? best : any >= 0 ? any : 0.0;
  }
  // From where to where a stile of a leaf runs: the leaf's own outline in the upright section; the frame's: all of it.
  std::pair<double, double> height(const SashProfile& p) const {
    if (p.leaf < 0) {
      // The jambs' metal goes down as far as the sill's nose does.
      double low = 0.0;
      if (!resin(p) && p.role == SashRole::Frame)
        for (const SashProfile& q : upright.profiles)
          if (q.role == SashRole::Frame && q.leaf < 0 && q.side == SashSide::Low && !resin(q))
            for (const gp_Pnt2d& v : q.outline)
              if (v.Y() > upright.depth - 8.0) low = std::min(low, v.X());
      return {low, upright.span};
    }
    double lo = 1e9, hi = -1e9;
    for (const SashProfile& q : upright.profiles)
      if (q.leaf == p.leaf && (q.role == SashRole::Leaf || q.role == SashRole::Bead)) {
        const Box2 b = boxOf(q.outline);
        lo = std::min(lo, b.a0), hi = std::max(hi, b.a1);
      }
    if (p.role == SashRole::Bead) {  // the beads of the stiles stand between the rails' covers
      double low = lo, high = hi;
      for (const SashProfile& q : upright.profiles)
        if (q.leaf == p.leaf && q.role == SashRole::Bead) {
          const Box2 b = boxOf(q.outline);
          if ((b.a0 + b.a1) / 2 < (lo + hi) / 2) low = std::max(low, b.a0);
          else high = std::min(high, b.a1);
        }
      lo = low, hi = high;
    }
    return hi > lo ? std::pair{lo, hi} : std::pair{0.0, upright.span};
  }
  // Lane sashshape3, under a top edge that is not level: the height of a corner `in` from the jamb of `side` and from that edge alike
  // (the mitre where the jamb and the head meet; out of the frame's outline for the fin).
  double corner(SashSide side, double in) const {
    const double low = upright.span - ask.sash.rakeLow, high = upright.span - ask.sash.rakeHigh, m = (high - low) / level.span, s = std::hypot(1.0, m);
    return side == SashSide::Low ? low + in * (m - s) : high - in * (m + s);
  }
  TopoDS_Shape slanted(SashSide side, const Loop& outline, const std::vector<Loop>& holes, bool ofUpright, double from, double to) const {
    if (ofUpright && side != SashSide::High) return run(outline, holes, true, from, to);
    std::vector<Ends> rings;
    const auto add = [&](const Loop& l) {
      Ends e;
      for (const gp_Pnt2d& v : l)
        if (ofUpright) {  // the head, along the slope
          const double in = upright.span - v.X();
          e.from.push_back(gp_Pnt(in, v.Y(), corner(SashSide::Low, in))), e.to.push_back(gp_Pnt(level.span - in, v.Y(), corner(SashSide::High, in)));
        } else {
          e.from.push_back(gp_Pnt(v.X(), v.Y(), from)), e.to.push_back(gp_Pnt(v.X(), v.Y(), corner(side, side == SashSide::Low ? v.X() : level.span - v.X())));
        }
      rings.push_back(std::move(e));
    };
    add(outline);
    for (const Loop& h : holes) add(h);
    return between(rings);
  }
  // A pane or a board across: from a0 to a1, from z0 up to the slope less `in`.
  TopoDS_Shape slantedPane(double a0, double a1, double d0, double d1, double z0) const {
    const double l = corner(SashSide::Low, a0), h = corner(SashSide::High, level.span - a1);
    return mitred({{a0, z0}, {a1, z0}, {a1, h}, {a0, l}}, d0, d1);
  }
  void put(const SashProfile& p, bool ofUpright, double from, double to) {
    Loop outline = p.outline;
    std::vector<Loop> holes = p.holes;
    if (ask.form == SashForm::Plain && p.leaf < 0 && p.role == SashRole::Frame && !resin(p)) {
      // Of the frame's metal, what stands before its fin (which goes behind the cladding), squared: on an elevation's paper
      // its lips are one line. It covers the wall's strip beside it, where the hole is cut to the inner size.
      for (gp_Pnt2d& v : outline) v.SetY(-v.Y());
      outline = under(outline, -(level.fin + 4.0));
      if (outline.size() < 3) return;
      Box2 b = boxOf(outline);
      std::tie(b.d0, b.d1) = std::pair{-b.d1, -b.d0};
      if (b.d1 > ask.wallFace + 1.0) {
        constexpr double kOver = 0.5;
        const double low = ofUpright ? ask.holeFoot : ask.holeSide, high = ofUpright ? ask.holeHead : ask.holeSide, span = ofUpright ? upright.span : level.span;
        if (p.side == SashSide::Low && low > 1.0) b.a1 = std::max(b.a1, low + kOver);
        if (p.side == SashSide::High && high > 1.0) b.a0 = std::min(b.a0, span - high - kOver);
      }
      outline = {{b.a0, b.d0}, {b.a1, b.d0}, {b.a1, b.d1}, {b.a0, b.d1}};
      holes.clear();
    } else if (ask.form != SashForm::Whole) {
      holes.clear();
      const bool rail = p.leaf >= 0 || p.role == SashRole::Bead || ask.form == SashForm::Plain;
      if (rail) {
        outline = hull(outline);
        if (resin(p))  // the metal behind it begins where the two would stand in one place
          for (const SashProfile& q : (ofUpright ? upright : level).profiles)
            if (q.leaf == p.leaf && q.side == p.side && q.role != SashRole::Glass && !resin(q) && std::abs(areaOf(q.outline)) > 40.0) {
              const Box2 b = boxOf(q.outline), mine = boxOf(outline);
              if (b.d0 > mine.d0 + 1.0 && b.d0 < mine.d1 && b.a0 < mine.a1 && b.a1 > mine.a0) outline = under(outline, b.d0);
            }
      }
    }
    if (TopoDS_Shape shape = ask.sash.raked() ? slanted(p.side, outline, holes, ofUpright, from, to) : run(outline, holes, ofUpright, from, to); !shape.IsNull()) out.push_back({p.role, p.material, p.leaf, SashFitment::None, shape});
  }

  void members() {
    for (const bool ofUpright : {false, true})
      for (const SashProfile& p : (ofUpright ? upright : level).profiles) {
        if (p.role == SashRole::Glass || p.role == SashRole::Trim) continue;
        const double size = std::abs(areaOf(p.outline));
        if (ask.form != SashForm::Whole && (p.role == SashRole::Gasket || p.role == SashRole::Spacer || (p.role == SashRole::Other && p.material != SashMaterial::Aluminium) || p.material == SashMaterial::Foam || size < 40.0)) continue;
        if (p.role == SashRole::Leaf && ask.sash.way == SashWay::EntranceDoor && p.leaf != kSashLight) continue;  // the leaf of itself (slab)
        if (ofUpright) {
          put(p, true, reach(p, SashSide::Low), level.span - reach(p, SashSide::High));
        } else {
          const auto [z0, z1] = height(p);
          put(p, false, z0, z1);
        }
      }
  }
  // The panes: across as the level section has them, up as the upright one.
  void panes() {
    struct Pane {
      double a0, a1, d0, d1;
    };
    const auto of = [&](const SashSection& s) {
      std::map<int, std::vector<Pane>> all;
      for (const SashProfile& p : s.profiles)
        if (p.role == SashRole::Glass) {
          const Box2 b = boxOf(p.outline);
          all[p.leaf].push_back({b.a0, b.a1, b.d0, b.d1});
        }
      return all;
    };
    const auto across = of(level), up = of(upright);
    // The mouths of the leaf's pocket: the pane as it is seen.
    const auto mouth = [&](const SashSection& s, int leaf, double a, bool low) {
      double best = a;
      for (const SashProfile& p : s.profiles)
        if (p.leaf == leaf && p.role == SashRole::Bead) {
          const Box2 b = boxOf(p.outline);
          if (low && std::abs(b.a1 - a) < 20.0) best = std::max(best, b.a1);
          if (!low && std::abs(b.a0 - a) < 20.0) best = std::min(best, b.a0);
        }
      return best;
    };
    for (const auto& [leaf, list] : across) {
      const auto other = up.find(leaf);
      const auto& heights = other != up.end() ? other->second : up.empty() ? list : up.begin()->second;
      if (up.empty()) continue;
      if (ask.sash.raked()) {  // (a FIX: one pane for each of the glass, one for all of it in outline)
        std::vector<Pane> of = list;
        if (ask.form != SashForm::Whole) {
          for (const Pane& p : list) of.front().d0 = std::min(of.front().d0, p.d0), of.front().d1 = std::max(of.front().d1, p.d1);
          of.resize(1);
          of.front().a0 = mouth(level, leaf, of.front().a0, true), of.front().a1 = mouth(level, leaf, of.front().a1, false);
        }
        const double foot = ask.form != SashForm::Whole ? mouth(upright, leaf, heights.front().a0, true) : heights.front().a0;
        for (const Pane& p : of) out.push_back({SashRole::Glass, SashMaterial::Glass, leaf, SashFitment::None, slantedPane(p.a0, p.a1, p.d0, p.d1, foot)});
        continue;
      }
      if (ask.form != SashForm::Whole) {
        Pane all = list.front();
        for (const Pane& p : list) all.d0 = std::min(all.d0, p.d0), all.d1 = std::max(all.d1, p.d1);
        out.push_back({SashRole::Glass, SashMaterial::Glass, leaf, SashFitment::None,
                       block(mouth(level, leaf, all.a0, true), mouth(level, leaf, all.a1, false), all.d0, all.d1,
                             mouth(upright, leaf, heights.front().a0, true), mouth(upright, leaf, heights.front().a1, false))});
      } else {
        for (const Pane& p : list) out.push_back({SashRole::Glass, SashMaterial::Glass, leaf, SashFitment::None, block(p.a0, p.a1, p.d0, p.d1, heights.front().a0, heights.front().a1)});
      }
    }
  }
  void slab() {
    if (ask.sash.way != SashWay::EntranceDoor) return;
    // The skins, the frame round the edge and the core as one body.
    std::set<int> leaves;
    for (const SashProfile& p : level.profiles)
      if (p.role == SashRole::Leaf && p.leaf != kSashLight) leaves.insert(p.leaf);
    for (const int leaf : leaves) {
    const auto leafOf = [&](const SashSection& s) {
      Box2 b;
      for (const SashProfile& p : s.profiles)
        if (p.role == SashRole::Leaf && p.leaf == leaf) {
          const Box2 q = boxOf(p.outline);
          b.a0 = std::min(b.a0, q.a0), b.a1 = std::max(b.a1, q.a1), b.d0 = std::min(b.d0, q.d0), b.d1 = std::max(b.d1, q.d1);
        }
      return b;
    };
    const Box2 x = leafOf(level), z = leafOf(upright);
    if (x.a1 > x.a0 && z.a1 > z.a0) out.push_back({SashRole::Leaf, SashMaterial::Steel, leaf, SashFitment::None, block(x.a0, x.a1, x.d0, x.d1, z.a0, z.a1)});
    }
  }
  // The 額縁: four boards mitred at the corners; at a floor three, their feet on it.
  void trim() {
    if (!(ask.trimInto > 1.0)) return;
    const double t = ask.trimThick, x0 = level.insetLow, x1 = level.span - level.insetHigh, z1 = upright.span - upright.insetHigh;
    const bool floor = ask.sash.toFloor;
    const double z0 = floor ? 0.0 : upright.insetLow;
    const auto add = [&](const std::vector<std::pair<double, double>>& corners) {
      if (TopoDS_Shape s = mitred(corners, -ask.trimInto, 0.0); !s.IsNull()) out.push_back({SashRole::Trim, SashMaterial::Timber, -1, SashFitment::None, s});
    };
    const double foot = floor ? 0.0 : t;
    if (ask.sash.raked()) {  // (the packing beside it is not shown)
      const double in = level.insetLow, l0 = corner(SashSide::Low, in), l1 = corner(SashSide::Low, in - t), h0 = corner(SashSide::High, in), h1 = corner(SashSide::High, in - t);
      add({{x0 - t, z0 - t}, {x0, z0}, {x0, l0}, {x0 - t, l1}});
      add({{x1 + t, z0 - t}, {x1 + t, h1}, {x1, h0}, {x1, z0}});
      add({{x0 - t, l1}, {x0, l0}, {x1, h0}, {x1 + t, h1}});
      add({{x0 - t, z0 - t}, {x1 + t, z0 - t}, {x1, z0}, {x0, z0}});
      return;
    }
    add({{x0 - t, z0 - foot}, {x0, z0}, {x0, z1}, {x0 - t, z1 + t}});
    add({{x1 + t, z0 - foot}, {x1 + t, z1 + t}, {x1, z1}, {x1, z0}});
    add({{x0 - t, z1 + t}, {x0, z1}, {x1, z1}, {x1 + t, z1 + t}});
    if (!floor) add({{x0 - t, z0 - t}, {x1 + t, z0 - t}, {x1, z0}, {x0, z0}});
    // What stands between the 額縁 and the framing opening (the packing under the wall's board, which laps over it).
    const auto pack = [&](double a0, double a1, double b0, double b1) {
      if (a1 - a0 > 1.0 && b1 - b0 > 1.0)
        if (TopoDS_Shape s = block(a0, a1, -ask.trimInto + 0.5, 0.0, b0, b1); !s.IsNull()) out.push_back({SashRole::Trim, SashMaterial::Unknown, -1, SashFitment::None, s});
    };
    const double low = floor ? 0.0 : z0 - t, h0 = ask.holeSide, h1 = level.span - ask.holeSide, v0 = ask.holeFoot, v1 = upright.span - ask.holeHead;
    if (ask.form == SashForm::Exchange || ask.form == SashForm::Middle || ask.wallMeetsTrim) return;
    pack(h0, x0 - t, v0, v1), pack(x1 + t, h1, v0, v1);
    pack(x0 - t, x1 + t, z1 + t, v1), pack(x0 - t, x1 + t, v0, low);
  }

  // Where the wall is cut to the inner size (内法), it stands before the leaves up to its hole: the frame's outline is
  // wider. The cladding of the real wall stops at the frame; so its strip here is covered, just before the wall's face.
  void strips() {
    if (ask.wallMeetsTrim && ask.form == SashForm::Outer && ask.trimInto > 1.0 && ask.wallFace > 10.0) {
      // The shown wall's hole narrows from the frame's outline to the 額縁's: a backing hides it in the grooves of the frame.
      const double part = ask.wallFace / (ask.wallFace + ask.trimInto), w = level.span, h = upright.span;
      const auto thick = [&](double inset) { return std::max(0.0, inset - ask.trimThick) * part + 1.0; };
      const auto back = [&](double x0, double x1, double z0, double z1) {
        out.push_back({SashRole::Frame, SashMaterial::Aluminium, -1, SashFitment::None, block(x0, x1, 1.0, ask.wallFace - 1.0, z0, z1)});
      };
      const double left = thick(level.insetLow), right = thick(level.insetHigh);
      back(0.0, left, 0.0, h), back(w - right, w, 0.0, h), back(left, w - right, h - thick(upright.insetHigh), h);
      if (!ask.sash.toFloor) back(left, w - right, 0.0, thick(upright.insetLow));
    }
    // At a floor the sill lies under the opening's foot, before the wall there.
    const bool floor = ask.sash.toFloor;
    if ((ask.holeSide < 1.0 && !floor) || ask.wallFace <= level.fin || ask.wallFace + 1.0 > level.depth) return;
    // (From the inner leaf's outside face on: the hole's own sides are not seen in the frame either.)
    constexpr double kOver = 0.5;
    const double d0 = level.fin, d1 = ask.wallFace + 1.0, w = level.span, h = upright.span, side = ask.holeSide > 1.0 ? ask.holeSide + kOver : 0.0, head = ask.holeHead > 1.0 ? ask.holeHead + kOver : 0.0, foot = ask.holeFoot > 1.0 ? ask.holeFoot + kOver : 0.0;
    const auto add = [&](double x0, double x1, double z0, double z1) {
      if (x1 - x0 > 1.0 && z1 - z0 > 1.0) out.push_back({SashRole::Frame, SashMaterial::Aluminium, -1, SashFitment::None, block(x0, x1, d0, d1, z0, z1)});
    };
    if (ask.form != SashForm::Plain && ask.form != SashForm::Middle) add(0.0, side, 0.0, h), add(w - side, w, 0.0, h), add(side, w - side, 0.0, foot), add(side, w - side, h - head, h);
    if (floor) add(0.0, w, -40.0, kOver);
  }

  // A leaf's box: in x from the level section, in z from the upright one, its two faces.
  struct LeafBox {
    double x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9, room = 1e9, outside = -1e9;
    bool ok() const { return x1 > x0 && z1 > z0; }
  };
  LeafBox leafBox(int leaf) const {
    LeafBox l;
    for (const bool up : {false, true})
      for (const SashProfile& p : (up ? upright : level).profiles) {
        if (p.leaf != leaf || (p.role != SashRole::Leaf && p.role != SashRole::Bead)) continue;
        if (std::abs(areaOf(p.outline)) < 40.0) continue;
        const Box2 b = boxOf(p.outline);
        if (up) l.z0 = std::min(l.z0, b.a0), l.z1 = std::max(l.z1, b.a1);
        else l.x0 = std::min(l.x0, b.a0), l.x1 = std::max(l.x1, b.a1), l.room = std::min(l.room, b.d0), l.outside = std::max(l.outside, b.d1);
      }
    return l;
  }
  void fitment(SashFitment what, int leaf, const TopoDS_Shape& s) {
    if (!s.IsNull()) out.push_back({SashRole::Other, SashMaterial::Aluminium, leaf, what, s});
  }
  // The outline from the frame's room face to its outside, one piece for each leaf that is seen beside another.
  std::vector<SashPiece> small() const {
    std::vector<SashPiece> all;
    const double w = level.span, h = upright.span, d = level.depth;
    if (ask.sash.raked()) return {{SashRole::Glass, SashMaterial::Glass, 0, SashFitment::None, slantedPane(0, w, 0, d, 0)}};
    std::vector<double> at{0, w};
    if (ask.sash.way == SashWay::Sliding && ask.panels == 4) at = {0, w / 4, w / 2, w * 3 / 4, w};
    else if (const auto meets = sashMeets(ask.sash); !meets.empty()) at.insert(at.begin() + 1, meets.begin(), meets.end());
    const auto bar = sashBar(ask.sash);
    const double top = bar ? (bar->low + bar->high) / 2 : h;
    for (std::size_t k = 0; k + 1 < at.size(); ++k)
      all.push_back({ask.sash.way == SashWay::EntranceDoor ? SashRole::Leaf : SashRole::Glass, ask.sash.way == SashWay::EntranceDoor ? SashMaterial::Steel : SashMaterial::Glass, static_cast<int>(k),
                     SashFitment::None, block(at[k], at[k + 1], 0, d, 0, top)});
    if (bar) all.push_back({SashRole::Glass, SashMaterial::Glass, kSashLight, SashFitment::None, block(0, w, 0, d, top, h)});
    if (ask.sash.way == SashWay::Hung) {
      all.clear();
      for (const double z : {0.0, h / 2}) all.push_back({SashRole::Glass, SashMaterial::Glass, z > 0 ? 0 : 1, SashFitment::None, block(0, w, 0, d, z, z + h / 2)});
    }
    return all;
  }
  // The frame's four sides, each as far in as its metal and before the wall's face over the hole's edge; the leaves.
  void middle() {
    const double w = level.span, h = upright.span, d = level.depth;
    const auto inner = [&](const SashSection& s, SashSide side) {
      double in = 0;
      for (const SashProfile& p : s.profiles)
        if (p.leaf < 0 && p.role == SashRole::Frame && p.side == side && !resin(p) && std::abs(areaOf(p.outline)) > 40.0) {
          const Box2 b = boxOf(p.outline);
          in = std::max(in, side == SashSide::Low ? b.a1 : s.span - b.a0);
        }
      return in;
    };
    const auto side = [&](const SashSection& s, SashSide which, double hole, bool ofUpright, double from, double to) {
      const bool wall = hole > 1.0 && ask.wallFace > 1.0 && ask.wallFace < d - 1.0;
      const double in = std::max(inner(s, which), wall ? hole + 2.0 : 5.0);
      Loop l = wall ? Loop{{hole, 0}, {in, 0}, {in, d}, {0, d}, {0, ask.wallFace}, {hole, ask.wallFace}} : Loop{{0, 0}, {in, 0}, {in, d}, {0, d}};
      if (which == SashSide::High) {
        for (gp_Pnt2d& v : l) v.SetX(s.span - v.X());
        std::reverse(l.begin(), l.end());
      }
      if (TopoDS_Shape made = run(l, {}, ofUpright, from, to); !made.IsNull()) out.push_back({SashRole::Frame, SashMaterial::Aluminium, -1, SashFitment::None, made});
      return in;
    };
    const double x0 = side(level, SashSide::Low, ask.holeSide, false, 0, h), x1 = w - side(level, SashSide::High, ask.holeSide, false, 0, h);
    const double z0 = side(upright, SashSide::Low, ask.holeFoot, true, x0, x1), z1 = h - side(upright, SashSide::High, ask.holeHead, true, x0, x1);
    const auto bar = sashBar(ask.sash);
    if (bar) out.push_back({SashRole::Frame, SashMaterial::Aluminium, -1, SashFitment::None, block(x0, x1, 0, d, bar->low, bar->high)});
    const auto board = [&](int leaf, const LeafBox& l, double from, double to) {
      from = std::max(from, x0), to = std::min(to, x1);
      const bool light = leaf == kSashLight;
      const double low = std::max(l.z0, bar && light ? bar->high : z0), high = std::min(l.z1, bar && !light ? bar->low : z1);
      if (to - from > 1.0 && high - low > 1.0)
        out.push_back({SashRole::Leaf, ask.sash.way == SashWay::EntranceDoor && !light ? SashMaterial::Steel : SashMaterial::Aluminium, leaf, SashFitment::None, block(from, to, l.room, l.outside, low, high)});
    };
    bool any = false;
    std::set<int> leaves;
    for (const SashProfile& p : level.profiles)
      if (p.leaf >= 0) leaves.insert(p.leaf);
    for (const int leaf : leaves) {
      const LeafBox l = leafBox(leaf);
      if (!l.ok()) continue;
      any = true;
      if (ask.sash.way != SashWay::Sliding || ask.panels != 4) board(leaf, l, l.x0, l.x1);
      else if (leaf == 0) board(0, l, 0, w / 4 + 20), board(3, l, w * 3 / 4 - 20, w);
      else board(1, l, w / 4 - 20, w / 2), board(2, l, w / 2, w * 3 / 4 + 20);
    }
    if (!any) panes();
  }
  // The hardware's own plates: in a file for others as blocks.
  TopoDS_Shape plate(double x0, double x1, double y0, double y1, double z0, double z1, double r) const {
    return ask.form == SashForm::Exchange ? block(x0, x1, y0, y1, z0, z1) : doc::plate(x0, x1, y0, y1, z0, z1, r);
  }
  // クレセント: the base with its round ends, the drum on it, the crescent's rim turned to the other leaf, the lever up.
  void crescent(double c, double room, double z, bool turned = false, int leaf = 1) {
    fitment(SashFitment::Crescent, leaf, plate(c - 11, c + 11, room - 6, room, z - 40, z + 40, 11));
    fitment(SashFitment::Crescent, leaf, plate(c - 15, c + 15, room - 14, room - 6, z - 15, z + 15, 15));
    if (ask.form == SashForm::Exchange) return;
    fitment(SashFitment::Crescent, leaf, crescentRim(c, z, room - 12, room - 8, turned));
    fitment(SashFitment::Crescent, leaf, plate(c - 7, c + 7, room - 22, room - 14, z - 8, z + 58, 7));
  }
  // 引手: a rim with round ends about its hollow, and the hollow's bottom.
  void pull(double c, double room, double z, double half, int leaf) {
    if (ask.form == SashForm::Exchange) return;
    for (const TopoDS_Shape& s : fingerPull(c, z, room, -1.0, half)) fitment(SashFitment::Pull, leaf, s);
  }
  // A window's lever on the free stile.
  void lever(double c, const LeafBox& l, int leaf = 0) {
    const double z = l.z0 + std::min((l.z1 - l.z0) / 2, 500.0);
    fitment(SashFitment::Handle, leaf, plate(c - 11, c + 11, l.room - 8, l.room, z - 45, z + 45, 11));
    fitment(SashFitment::Handle, leaf, plate(c - 7, c + 7, l.room - 24, l.room - 8, z - 7, z + 7, 7));
    fitment(SashFitment::Handle, leaf, plate(c - 8, c + 8, l.room - 34, l.room - 24, z - 95, z + 8, 8));
  }
  // 丁番: three pins at the leaf's hung edge, off the face it opens to (of a 折れ戸 in turn off the one and the other).
  void hinges(const SashLeafPlace& at, const LeafBox& l) {
    const bool low = at.hinge == SashSide::Low, jamb = low ? at.leaf == 0 : at.hi > level.span - 60.0;
    const double edge = low ? at.lo : at.hi, off = jamb ? (at.pinsAtRoom ? 7.0 : -6.0) : -2.0;  // between two leaves on the joint
    const double x = edge + (low ? off : -off), y = at.pinsAtRoom ? l.room - 8.0 : l.outside + 8.0;
    for (const double z : {l.z0 + 200.0, (l.z0 + l.z1) / 2, l.z1 - 200.0}) {
      if (z < l.z0 + 60.0 || z > l.z1 - 60.0) continue;
      fitment(SashFitment::Handle, at.leaf, ask.form == SashForm::Exchange ? block(x - 6.5, x + 6.5, y - 6.5, y + 6.5, z - 50, z + 50) : pinOf(x, y, 6.5, z - 50, z + 50));
    }
  }
  // Lane sashshape3, of 両引き・3枚引き・引込み: a クレセント where a leaf of the innermost track meets the one behind it, and a 引手 on
  // each leaf that slides, at the end it is drawn by.
  void slides() {
    const std::vector<SashSlide> all = sashSlides(ask.sash);
    int nearest = 0;
    for (const SashSlide& l : all) nearest = std::max(nearest, l.track);
    for (std::size_t k = 0; k < all.size(); ++k) {
      const LeafBox l = leafBox(all[k].leaf);
      if (!l.ok()) continue;
      const double z = ask.sash.toFloor ? std::min((l.z0 + l.z1) / 2, l.z0 + 950.0) : (l.z0 + l.z1) / 2, half = std::min(60.0, (l.z1 - l.z0) / 6);
      // The leaf behind it, at its left or its right.
      const bool left = k > 0 && all[k - 1].track < all[k].track, right = k + 1 < all.size() && all[k + 1].track < all[k].track;
      if (all[k].track == nearest && (left || right) && l.z1 - l.z0 > 260.0) {
        const int behind = all[left ? k - 1 : k + 1].leaf;
        const LeafBox b = leafBox(behind);
        crescent(left ? l.x0 + 17.0 : l.x1 - 17.0, l.room, z, !left, all[k].leaf);
        const double at = left ? l.x0 - 8 : l.x1 + 8;
        fitment(SashFitment::Crescent, behind, plate(at - 5, at + 5, b.room - 4, b.room, z - 32, z + 32, 0));
        fitment(SashFitment::Crescent, behind, plate(at + (left ? -1 : -3), at + (left ? 3 : 1), l.room + 6, b.room - 4, z - 14, z + 14, 0));
      }
      if (!all[k].slides) continue;
      // By the end no nearer leaf covers; where none does, by the one away from the leaf behind it.
      const bool coveredLeft = k > 0 && all[k - 1].track > all[k].track, coveredRight = k + 1 < all.size() && all[k + 1].track > all[k].track;
      const bool atRight = ask.sash.set == SashSet::Pocket ? ask.sash.active == SashSide::High : coveredLeft || (!coveredRight && left);
      pull(atRight ? l.x1 - 19 : l.x0 + 19, l.room, z, half, all[k].leaf);
    }
  }
  // The hardware: what is there, in its usual form (their sizes are no product's).
  void hardware() {
    const SashWay way = ask.sash.way;
    if (way == SashWay::Sliding && (ask.sash.set == SashSet::Parting || ask.sash.set == SashSet::Triple || ask.sash.set == SashSet::Pocket)) return slides();
    if (way == SashWay::Sliding) {
      const LeafBox outer = leafBox(0), inner = leafBox(1);
      if (!outer.ok() || !inner.ok()) return;
      // クレセント: on the inner leaf's meeting stile, in the middle of its height (within reach on a tall one).
      const bool low = ask.sash.set == SashSet::Halves && ask.sash.active == SashSide::Low;  // the inner one at the left: turned over
      const double c = low ? inner.x1 - 17.0 : inner.x0 + 17.0, z = ask.sash.toFloor ? std::min((inner.z0 + inner.z1) / 2, inner.z0 + 950.0) : (inner.z0 + inner.z1) / 2;
      if (inner.z1 - inner.z0 > 260.0) {
        crescent(c, inner.room, z, low);
        // The catch (受け) on the outer leaf's stile, where the crescent's edge comes in from the room.
        const double at = low ? inner.x1 + 8 : inner.x0 - 8;
        fitment(SashFitment::Crescent, 0, plate(at - 5, at + 5, outer.room - 4, outer.room, z - 32, z + 32, 0));
        fitment(SashFitment::Crescent, 0, plate(at + (low ? -3 : -1), at + (low ? 1 : 3), inner.room + 6, outer.room - 4, z - 14, z + 14, 0));
      }
      // 引手: on both leaves' outer stiles, on the room's side of each; of a 片引き on the one that slides.
      const double half = std::min(60.0, (inner.z1 - inner.z0) / 6);
      pull(low ? inner.x0 + 19 : inner.x1 - 19, inner.room, z, half, 1);
      if (ask.sash.set != SashSet::Halves) pull(outer.x0 + 19, outer.room, z, half, 0);
    } else if (way == SashWay::Hung) {
      const LeafBox low = leafBox(1);
      if (!low.ok()) return;
      const double c = (low.x0 + low.x1) / 2;
      fitment(SashFitment::Crescent, 1, plate(c - 34, c + 34, low.room - 5, low.room, low.z1 - 28, low.z1 - 6, 11));
      fitment(SashFitment::Crescent, 1, plate(c - 11, c + 11, low.room - 13, low.room - 5, low.z1 - 28, low.z1 - 6, 11));
      fitment(SashFitment::Crescent, 1, plate(c - 6, c + 44, low.room - 20, low.room - 13, low.z1 - 22, low.z1 - 12, 5));
    } else if (way == SashWay::Casement && ask.sash.set != SashSet::Usual) {
      for (const SashLeafPlace& at : sashLeaves(ask.sash)) {
        const LeafBox l = leafBox(at.leaf);
        if (!l.ok()) continue;
        if (ask.sash.set == SashSet::Folding) hinges(at, l);
        if (at.grip >= 0) lever(at.grip, l, at.leaf);
      }
    } else if (way == SashWay::Casement || way == SashWay::Awning) {
      const LeafBox l = leafBox(0);
      if (!l.ok()) return;
      // On the frame's room side: a lever by the free stile, or at the foot of an awning.
      if (way == SashWay::Casement) {
        lever(ask.hingeLeft ? l.x1 - 18 : l.x0 + 18, l);
      } else {
        const double c = (l.x0 + l.x1) / 2, z = l.z0 + 18;
        fitment(SashFitment::Handle, 0, plate(c - 45, c + 45, l.room - 8, l.room, z - 11, z + 11, 11));
        fitment(SashFitment::Handle, 0, plate(c - 7, c + 7, l.room - 24, l.room - 8, z - 7, z + 7, 7));
        fitment(SashFitment::Handle, 0, plate(c - 8, c + 87, l.room - 34, l.room - 24, z - 8, z + 8, 8));
      }
    } else if (way == SashWay::GlassDoor || way == SashWay::EntranceDoor) {
      const auto span = [](double a, double b) { return std::pair{std::min(a, b), std::max(a, b)}; };
      for (const SashLeafPlace& place : sashLeaves(ask.sash, ask.hingeLeft)) {
      const LeafBox l = leafBox(place.leaf);
      if (!l.ok() || l.z1 < 1100.0) continue;
      hinges(place, l);
      if (place.grip < 0) continue;
      const double way2 = place.hinge == SashSide::Low ? -1.0 : 1.0, c = place.grip;
      const double z = std::clamp(ask.grip, 300.0, l.z1 - 400.0);
      if (ask.sash.set == SashSet::Folding) {  // its stiles are too narrow for a lever: a pull in the room
        pull(c, l.room, z, 60.0, place.leaf);
        continue;
      }
      for (const bool room : {true, false}) {
        const double at = room ? l.room : l.outside, s = room ? -1.0 : 1.0;
        if (way == SashWay::EntranceDoor) {  // a bar on both sides, the lock over it (outside its cylinder, in the room the turn)
          const auto [g0, g1] = span(at + s * 26, at + s * 46);
          const auto [n0, n1] = span(at, at + s * 26);
          fitment(SashFitment::Handle, place.leaf, plate(c - 13, c + 13, g0, g1, z - 170, z + 170, 13));
          for (const double e : {z - 140, z + 140}) fitment(SashFitment::Handle, place.leaf, plate(c - 6, c + 6, n0, n1, e - 6, e + 6, 6));
          const auto [k0, k1] = span(at, at + s * 6);
          fitment(SashFitment::Handle, place.leaf, plate(c - 22, c + 22, k0, k1, z + 248, z + 292, 22));
          if (room) {
            const auto [t0, t1] = span(at + s * 6, at + s * 24);
            fitment(SashFitment::Handle, place.leaf, plate(c - 5, c + 5, t0, t1, z + 254, z + 286, 5));
          }
          continue;
        }
        if (ask.form == SashForm::Exchange) {
          const auto [r0, r1] = span(at, at + s * 42);
          const auto [l0, l1] = span(at + s * 42, at + s * 56);
          const auto [h0, h1] = span(c - way2 * 10, c + way2 * 118);
          fitment(SashFitment::Handle, place.leaf, block(c - 18, c + 18, r0, r1, z - 18, z + 18)), fitment(SashFitment::Handle, place.leaf, block(h0, h1, l0, l1, z - 10, z + 10));
          continue;
        }
        for (const TopoDS_Shape& h : leverHandle(c, z, at, s, way2)) fitment(SashFitment::Handle, place.leaf, h);
      }
      }
    }
  }
};

// 4 枚建て: the frame of the whole; the leaves of a 引違い of half the width, the inner one's outer stile at the middle, and
// the same turned over.
SashSolidsAsk halfOf(const SashSolidsAsk& ask) {
  SashSolidsAsk half = ask;
  half.sash.W = ask.sash.W / 2 + 60.0;
  Maker m{half, sashSection(half.sash, false, false), sashSection(half.sash, true, false), {}};
  m.otherLeaves();
  const Maker::LeafBox inner = m.leafBox(1);
  half.sash.W = inner.ok() ? ask.sash.W / 2 + half.sash.W - inner.x1 - 1.0 : 0.0;
  return half;
}
void fourLeaves(const SashSolidsAsk& ask, std::vector<SashPiece>& out) {
  const SashSolidsAsk half = halfOf(ask);
  if (!(half.sash.W > 0)) return;
  Maker m{half, sashSection(half.sash, false, false), sashSection(half.sash, true, false), {}};
  m.otherLeaves(), m.members(), m.panes();
  if (half.form == SashForm::Outer || half.form == SashForm::Exchange) m.hardware();
  const std::vector<SashPiece>& made = m.out;
  out.erase(std::remove_if(out.begin(), out.end(), [](const SashPiece& p) { return p.leaf >= 0 && p.leaf != kSashLight; }), out.end());
  gp_Trsf over;
  over.SetMirror(gp_Ax2(gp_Pnt(ask.sash.W / 2, 0, 0), gp_Dir(1, 0, 0)));
  for (const SashPiece& p : made) {
    if (p.leaf < 0 || p.leaf == kSashLight || p.shape.IsNull()) continue;
    out.push_back(p);
    SashPiece other = p;
    other.leaf = 3 - p.leaf;
    other.shape = BRepBuilderAPI_Transform(p.shape, over, Standard_True).Shape();
    out.push_back(std::move(other));
  }
}

std::string keyOf(const SashSolidsAsk& a) {
  std::string k = std::to_string(static_cast<int>(a.sash.way)) + (a.sash.toFloor ? "f" : "w") + (a.hingeLeft ? "l" : "r") + (a.wallMeetsTrim ? "m" : "p") + std::to_string(static_cast<int>(a.form)) + sashSectionsFolder();
  const auto number = [&](double v) { k += "|" + std::to_string(std::llround(v * 1000)); };
  number(a.sash.W), number(a.sash.H), number(a.sash.sunk), number(a.trimInto), number(a.trimThick), number(a.holeSide), number(a.holeHead), number(a.holeFoot), number(a.wallFace);
  for (const double p : a.sash.panes) number(p);
  k += "/";
  for (const double g : a.sash.gaps) number(g);
  number(a.panels), number(a.grip);
  number(static_cast<int>(a.sash.set)), number(a.sash.inward), number(a.sash.meet), number(static_cast<int>(a.sash.active)), number(a.sash.folds), number(a.sash.transom);
  number(a.sash.depth), number(a.sash.rakeLow), number(a.sash.rakeHigh);
  return k + "/" + a.sash.family + "/" + a.sash.frame + "/" + a.sash.use;
}
}  // namespace

SashFront sashFront(const SashSolidsAsk& ask, bool fromRoom) {
  SashFront front;
  if (!(ask.sash.W > 200.0 && ask.sash.H > 200.0) || !sashFits(ask.sash)) return front;
  const bool four = ask.sash.way == SashWay::Sliding && ask.panels == 4;
  const SashSolidsAsk half = four ? halfOf(ask) : ask;
  if (!(half.sash.W > 0)) return front;
  Maker m{half, sashSection(half.sash, false, false), sashSection(half.sash, true, false), {}};
  m.otherLeaves(), m.upperLeaf();
  front.bar = sashBar(ask.sash);
  // The pane as it is seen: between the mouths of its pocket.
  const auto seen = [&](const SashSection& s, int leaf) {
    double a0 = 1e9, a1 = -1e9;
    for (const SashProfile& p : s.profiles)
      if (p.leaf == leaf && p.role == SashRole::Glass) {
        const Box2 b = boxOf(p.outline);
        a0 = std::min(a0, b.a0), a1 = std::max(a1, b.a1);
      }
    const double g0 = a0, g1 = a1;
    for (const SashProfile& p : s.profiles)
      if (p.leaf == leaf && p.role == SashRole::Bead) {
        const Box2 b = boxOf(p.outline);
        if (std::abs(b.a1 - g0) < 20.0) a0 = std::max(a0, b.a1);
        if (std::abs(b.a0 - g1) < 20.0) a1 = std::min(a1, b.a0);
      }
    return std::pair{a0, a1};
  };
  std::set<int> leaves;
  for (const SashProfile& p : m.level.profiles)
    if (p.leaf >= 0 || p.role == SashRole::Glass) leaves.insert(p.leaf);
  for (const int leaf : leaves) {
    SashFront::Part p;
    p.leaf = leaf;
    std::tie(p.gx0, p.gx1) = seen(m.level, leaf), std::tie(p.gz0, p.gz1) = seen(m.upright, leaf);
    const Maker::LeafBox l = m.leafBox(leaf);
    if (leaf >= 0 && !l.ok()) continue;
    if (leaf < 0) p.x0 = p.gx0, p.x1 = p.gx1, p.z0 = p.gz0, p.z1 = p.gz1;
    else p.x0 = l.x0, p.x1 = l.x1, p.z0 = l.z0, p.z1 = l.z1;
    front.parts.push_back(p);
  }
  // Of two leaves in two tracks the one behind ends where the nearer begins.
  if (ask.sash.way == SashWay::Sliding && (ask.sash.set == SashSet::Parting || ask.sash.set == SashSet::Triple)) {
    const std::vector<SashSlide> slides = sashSlides(ask.sash);
    const std::vector<SashFront::Part> whole = front.parts;
    const auto of = [](auto& parts, int leaf) { return std::find_if(parts.begin(), parts.end(), [&](const SashFront::Part& p) { return p.leaf == leaf; }); };
    for (std::size_t k = 0; k + 1 < slides.size(); ++k) {
      const bool leftBehind = (slides[k].track < slides[k + 1].track) == fromRoom;
      const auto l = of(front.parts, slides[k].leaf), r = of(front.parts, slides[k + 1].leaf);
      if (slides[k].track == slides[k + 1].track || l == front.parts.end() || r == front.parts.end()) continue;
      if (leftBehind) l->x1 = of(whole, r->leaf)->x0;
      else r->x0 = of(whole, l->leaf)->x1;
    }
  } else if (ask.sash.way == SashWay::Sliding || ask.sash.way == SashWay::Hung) {
    SashFront::Part *outer = nullptr, *inner = nullptr;
    for (SashFront::Part& p : front.parts) {
      if (p.leaf == 0) outer = &p;
      if (p.leaf == 1) inner = &p;
    }
    if (outer && inner) {
      SashFront::Part &back = fromRoom ? *outer : *inner, &near = fromRoom ? *inner : *outer;
      if (ask.sash.way == SashWay::Hung) (back.z0 < near.z0 ? back.z1 : back.z0) = back.z0 < near.z0 ? near.z0 : near.z1;
      else (back.x0 < near.x0 ? back.x1 : back.x0) = back.x0 < near.x0 ? near.x0 : near.x1;
    }
  }
  if (four) {
    const std::vector<SashFront::Part> left = front.parts;
    for (SashFront::Part p : left) {
      std::tie(p.x0, p.x1, p.gx0, p.gx1) = std::tuple{ask.sash.W - p.x1, ask.sash.W - p.x0, ask.sash.W - p.gx1, ask.sash.W - p.gx0};
      p.leaf = 3 - p.leaf, front.parts.push_back(p);
    }
    front.parts.erase(std::remove_if(front.parts.begin(), front.parts.end(), [](const SashFront::Part& p) { return p.leaf < 0 || p.leaf >= 4; }), front.parts.end());
    if (front.bar)
      for (const SashFront::Part& p : left)
        if (p.leaf == kSashLight) {  // the light is of the whole width
          front.parts.push_back(p);
          front.parts.back().x1 = ask.sash.W - p.x0, front.parts.back().gx1 = ask.sash.W - p.gx0;
        }
  }
  if (!fromRoom)
    for (SashFront::Part& p : front.parts) std::tie(p.x0, p.x1, p.gx0, p.gx1) = std::tuple{ask.sash.W - p.x1, ask.sash.W - p.x0, ask.sash.W - p.gx1, ask.sash.W - p.gx0};
  std::stable_sort(front.parts.begin(), front.parts.end(), [](const auto& a, const auto& b) { return (a.leaf == kSashLight) != (b.leaf == kSashLight) ? b.leaf == kSashLight : a.x0 < b.x0; });
  return front;
}

std::shared_ptr<const std::vector<SashPiece>> sashSolids(const SashSolidsAsk& ask) {
  static std::mutex lock;
  static std::map<std::string, std::shared_ptr<const std::vector<SashPiece>>> made;
  const std::string key = keyOf(ask);
  const std::lock_guard<std::mutex> hold(lock);
  if (const auto it = made.find(key); it != made.end()) return it->second;
  auto pieces = std::make_shared<std::vector<SashPiece>>();
  if (ask.sash.W > 200.0 && ask.sash.H > 200.0 && sashFits(ask.sash)) {
    Maker m{ask, sashSection(ask.sash, false, false), sashSection(ask.sash, true, false), {}};
    m.otherLeaves();
    if (ask.form == SashForm::Small) {
      *pieces = m.small();
      return made.emplace(key, std::move(pieces)).first->second;
    }
    if (ask.form == SashForm::Middle && !ask.sash.raked()) {
      m.upperLeaf(), m.middle(), m.trim(), m.strips();
      *pieces = std::move(m.out);
      return made.emplace(key, std::move(pieces)).first->second;
    }
    m.upperLeaf(), m.members(), m.panes(), m.slab(), m.trim(), m.strips();
    if (ask.form == SashForm::Outer || ask.form == SashForm::Exchange) m.hardware();
    if (ask.sash.way == SashWay::Sliding && ask.panels == 4) fourLeaves(ask, m.out);
    m.out.erase(std::remove_if(m.out.begin(), m.out.end(), [](const SashPiece& p) { return p.shape.IsNull(); }), m.out.end());
    *pieces = std::move(m.out);
  }
  if (made.size() > 500) made.clear();
  return made.emplace(key, std::move(pieces)).first->second;
}
}  // namespace sbr::doc
