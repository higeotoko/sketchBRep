// docs/lanes/kanabakari.md (A6-6): the 矩計図 of the drawing set, from the model.
#include "GroundWork.h"
#include "SillPacking.h"  // lane drawfix3
#include "MaterialMark.h"
#include "ThicknessText.h"  // lane drawreview5
#include "WorkMarks.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FoundationDeep.h"  // lane refbuild6
#include "sbr/doc/AtticVent.h"  // lane housefix2
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SlopedCeiling.h"  // lane nobori4

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <gp_Lin.hxx>
#include <gp_Pln.hxx>
#include <nlohmann/json.hpp>

#include "KanabakariParts.h"  // lane plainelev1
#include "sbr/ConstructionQuantity.h"  // lane drawlabels (D-20)
#include "sbr/ConstructionRoofParts.h"  // lane roofparts1
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Roofing.h"  // docs/lanes/owner-small.md
#include "sbr/doc/BayWindow.h"  // lane sheeteyes2
#include "sbr/doc/OpenAir.h"  // lane drawreview7b
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/SectionDetailSheets.h"  // lane drawpolish1 (cutBraceMarks)
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/SiteFit.h"  // lane sitefix1
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawnOnce.h"  // lane workset3
#include "sbr/doc/DrawingStyle.h"  // lane drawcheck (模擬審査 S-3)
#include "sbr/doc/FoundationInsulation.h"  // lane energyfix
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/LoweredFloor.h"  // lane refbuild3
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofBoards.h"  // lane panelfix2
#include "sbr/doc/RoofLayers.h"  // lane houses2
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
// Lane nobori4: a room's sloped ceiling (勾配天井) over a plan point (world z of its underside), as worked out from the roofs;
// nullopt for a flat ceiling or where it is not over the point.
std::optional<double> slopedCeilingHere(const Document& document, const RoomInfo& room, const RoomFinish& finish, const gp_Pnt& at) {
  if (!finish.slopedCeiling) return std::nullopt;
  const auto c = slopedCeiling(document, room, finish);
  return c ? slopedCeilingZ(*c, at.X(), at.Y()) : std::nullopt;
}
// Lane drawcheck (模擬審査 S-3): the model height of the set's one ±0, as the elevations and sections write their levels
// (Drawing.cpp siteDatumZ): the site ground's datum (KBM) when its height in the model is given, or the building's GL when
// the person chose it, else the model's 0. The 矩計図 wrote its 地盤面・基礎天端・軒高 from the model's 0 (例題G 地盤面 -37
// for the sections' 平均地盤面 +63).
double levelDatumZ(const Document& document) {
  if (drawingChoices(document).levelDatum == "building_gl") {
    for (const FloorLevel& l : document.settings().levels)
      if (isGroundLevelName(l.name)) return l.elevation;
    return 0.0;
  }
  const auto& site = document.settings().siteBoundary;
  return site && site->ground && site->ground->datumZ ? *site->ground->datumZ : 0.0;
}
}  // namespace
namespace {

using nlohmann::json;

constexpr double kInside = 1800.0;      // how far inside the wall the 矩計図 goes
constexpr double kOutsideMost = 2500.0;  // how far outside at most (the eaves, a balcony)
constexpr double kDepth = 300.0;        // seen behind the cut
constexpr double kPi = 3.14159265358979323846;

std::string kindOf(const Object& o) {
  const auto k = o.attributes.find("kind");
  return k == o.attributes.end() ? std::string() : k->second;
}

std::string mm(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.0f", v);
  std::string d = text;
  const std::size_t first = !d.empty() && d[0] == '-' ? 1 : 0;
  for (int i = static_cast<int>(d.size()) - 3; i > static_cast<int>(first); i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}

// A number with at most one decimal, without a trailing ".0".
std::string oneDecimal(double v) {
  char text[32];
  std::snprintf(text, sizeof text, "%.1f", v);
  std::string s = text;
  if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.erase(s.size() - 2);
  return s;
}

struct Box {
  double x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
  std::array<gp_Pnt, 4> planCorners() const { return {gp_Pnt(x0, y0, 0), gp_Pnt(x1, y0, 0), gp_Pnt(x1, y1, 0), gp_Pnt(x0, y1, 0)}; }
};

std::optional<Box> boxOf(const Document& document, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = document.worldBounds(o);
  if (b.IsVoid()) return std::nullopt;
  Box out;
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}

// A wall made by the wall tool, as a line in plan with its thickness and heights.
struct WallLine {
  const Object* object = nullptr;
  gp_Pnt a, b;        // its drawn line (z = 0)
  gp_Vec along;       // unit, a to b
  gp_Vec outward;     // unit, across, away from the building
  double length = 0;
  double outer = 0, inner = 0;  // its faces from the drawn line, along `outward` (outer >= inner)
  // smallfix5: where the wall as it stands begins and ends along its line, from `a` (its corner pieces too: a mitred
  // wall reaches the outer corners, a butted one its own end)
  double from = 0, to = 0;
  double z0 = 0, z1 = 0;
  bool isOuter = false;
  bool undecided = false;  // lane drawreview7b: outer or not is not told (OpenAir.h)
  gp_Pnt mid() const { return gp_Pnt((a.XYZ() + b.XYZ()) / 2); }
};

bool inOutline(const std::vector<gp_Pnt>& outline, const gp_Pnt& p) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt& a = outline[i];
    const gp_Pnt& b = outline[j];
    if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}

struct Model {
  std::vector<WallLine> walls;
  std::vector<RoomInfo> rooms;
  Box building;  // of the walls
};

Model readModel(const Document& document) {
  Model m;
  bool first = true;
  for (const Object& o : document.objects()) {
    if (kindOf(o) != "wall" || !document.isVisible(o.id)) continue;
    const auto line = Modeler::wallReferenceLine(document, o);
    const auto box = boxOf(document, o);
    if (!line || !box) continue;
    WallLine w;
    w.object = &o;
    w.a = gp_Pnt(line->first.X(), line->first.Y(), 0);
    w.b = gp_Pnt(line->second.X(), line->second.Y(), 0);
    w.length = w.a.Distance(w.b);
    if (w.length < 1.0) continue;
    w.along = gp_Vec(w.a, w.b) / w.length;
    w.z0 = box->z0;
    w.z1 = box->z1;
    m.walls.push_back(w);
    if (first) m.building = *box;
    first = false;
    m.building.x0 = std::min(m.building.x0, box->x0);
    m.building.y0 = std::min(m.building.y0, box->y0);
    m.building.x1 = std::max(m.building.x1, box->x1);
    m.building.y1 = std::max(m.building.y1, box->y1);
    m.building.z0 = std::min(m.building.z0, box->z0);
    m.building.z1 = std::max(m.building.z1, box->z1);
  }
  if (m.walls.empty()) return m;
  m.rooms = Modeler::roomsIn(document);
  const gp_Pnt centre((m.building.x0 + m.building.x1) / 2, (m.building.y0 + m.building.y1) / 2, 0);
  OpenAir air(document);
  for (WallLine& w : m.walls) {
    gp_Vec across(-w.along.Y(), w.along.X(), 0);
    if (gp_Vec(centre, w.mid()).Dot(across) < 0) across.Reverse();
    w.outward = across;
    // Its faces: the shape's points across the line.
    double lo = 1e300, hi = -1e300, first = 1e300, last = -1e300;
    const gp_Trsf world = document.worldTransform(*w.object);
    for (TopExp_Explorer e(w.object->shape, TopAbs_VERTEX); e.More(); e.Next()) {
      const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(e.Current())).Transformed(world);
      const double d = gp_Vec(w.a, gp_Pnt(p.X(), p.Y(), 0)).Dot(across);
      lo = std::min(lo, d);
      hi = std::max(hi, d);
      const double s = gp_Vec(w.a, gp_Pnt(p.X(), p.Y(), 0)).Dot(w.along);
      first = std::min(first, s);
      last = std::max(last, s);
    }
    if (lo > hi) lo = hi = 0;
    w.from = first <= last ? first : 0.0;
    w.to = first <= last ? last : w.length;
    w.outer = hi;
    w.inner = lo;
    // An outer wall: a room on its inside and none on its outside; without rooms, a wall on the building's edge.
    gp_Pnt outside = w.mid().Translated(across * (hi + 300.0)), inside = w.mid().Translated(across * (lo - 300.0));
    bool roomOut = false, roomIn = false;
    for (const RoomInfo& r : m.rooms) {
      if (r.centre.size() < 3) continue;
      roomOut = roomOut || (inOutline(r.centre, outside) && !air.apartFrom(r, outside));
      roomIn = roomIn || (inOutline(r.centre, inside) && !air.apartFrom(r, inside));
    }
    // Lane codereview20: a wall on a コの字's court, or at an L's inner corner, has its outer side towards the building's middle:
    // the room is on the other side. (It was told an inner wall: no 矩計図 and no detail of its windows.)
    if (roomOut && !roomIn) {
      w.outward = -across;
      w.outer = -lo, w.inner = -hi;
      std::swap(outside, inside), std::swap(roomOut, roomIn);
    }
    const double edge = std::min({std::abs(outside.X() - m.building.x0), std::abs(outside.X() - m.building.x1),
                                  std::abs(outside.Y() - m.building.y0), std::abs(outside.Y() - m.building.y1)});
    const bool beyond = outside.X() < m.building.x0 || outside.X() > m.building.x1 || outside.Y() < m.building.y0 ||
                        outside.Y() > m.building.y1;
    w.isOuter = (roomIn && !roomOut) || (!roomOut && (beyond || edge < 400.0));
    // Lane drawreview7b: no room on its other side is not enough: a part of the house whose room is not made yet is indoors.
    if (w.isOuter) {
      const Beside side = air.beside(w.mid().Translated(w.outward * ((w.outer + w.inner) / 2)), gp_Dir(w.outward), w.z0);
      w.isOuter = side == Beside::Outside, w.undecided = side == Beside::Undecided;
    }
  }
  return m;
}

// The walls standing on the same line in plan as `w` (itself too) at the point `s` along it: the storeys one above another.
std::vector<const WallLine*> stackAt(const Model& m, const WallLine& w, double s) {
  std::vector<const WallLine*> out;
  const gp_Pnt at = w.a.Translated(w.along * s);
  for (const WallLine& o : m.walls) {
    if (std::abs(o.along.Dot(w.along)) < 0.99) continue;
    const gp_Vec to(o.a, at);
    const double across = std::abs(to.Dot(gp_Vec(-o.along.Y(), o.along.X(), 0)));
    const double t = to.Dot(o.along);
    if (across > 200.0 || t < -1.0 || t > o.length + 1.0) continue;
    out.push_back(&o);
  }
  std::sort(out.begin(), out.end(), [](const WallLine* a, const WallLine* b) { return a->z0 < b->z0; });
  return out;
}

struct OpeningAt {
  double s = 0;       // its centre along the wall's line
  double width = 0, height = 0, bottom = 0;
  bool window = false;
  std::string id;  // lane drawlabels (D-20): to find its row of the door and window schedule (its mark, fitting)
  OpeningShape shape = {};  // lane slopewin1
  bool same = true;         // its left end is towards the start of the wall's line
  double heightAt(double station) const { return shape.raked() ? shape.topAt(width / 2 + (same ? station - s : s - station)) : height; }
};

std::vector<OpeningAt> openingsOf(const Document& document, const WallLine& w) {
  std::vector<OpeningAt> out;
  const auto made = Modeler::openingsIn(document, w.object->id);
  if (!made) return out;
  for (const auto& o : *made) {
    OpeningAt at;
    at.s = gp_Vec(w.a, gp_Pnt(o.center.X(), o.center.Y(), 0)).Dot(w.along);
    at.width = o.width;
    at.height = o.height;
    at.bottom = o.bottom;
    at.window = o.sill > 300.0;
    at.id = o.id;
    at.shape = o.shape();
    at.same = w.along.Dot(gp::DZ().Crossed(o.normal)) > 0;
    out.push_back(at);
  }
  return out;
}

// The cut along `w`: through a window when it has one, else its middle; clear of the walls that meet it within the
// strip the drawing shows and of its doors.
double cutAlong(const Document& document, const Model& m, const WallLine& w, bool* throughWindow) {
  const auto openings = openingsOf(document, w);
  std::vector<std::pair<double, bool>> candidates;
  {
    std::vector<OpeningAt> windows;
    for (const auto& o : openings)
      if (o.window) windows.push_back(o);
    // smallfix5: windows as near the middle as each other (to the millimetre: a symmetric row of windows) are taken
    // by where they are in plan (west, then south), so the cut does not hang on how the wall's ends are joined
    // (butted or mitred) or which way its line runs.
    const auto plan = [&](const OpeningAt& o) {
      const gp_Pnt p = w.a.Translated(w.along * o.s);
      return std::make_pair(std::round(p.X()), std::round(p.Y()));
    };
    // The middle of the wall as it stands (its corners too), not of its rectangle: the windows were set out along it.
    const double middle = (w.from + w.to) / 2;
    std::stable_sort(windows.begin(), windows.end(), [&](const OpeningAt& a, const OpeningAt& b) {
      const double da = std::round(std::abs(a.s - middle)), db = std::round(std::abs(b.s - middle));
      return da != db ? da < db : plan(a) < plan(b);
    });
    for (const auto& o : windows) candidates.push_back({o.s, true});
  }
  for (const double f : {0.5, 0.375, 0.625, 0.25, 0.75}) candidates.push_back({w.length * f, false});
  const auto clear = [&](double s, bool window) {
    if (s < 150.0 || s > w.length - 150.0) return false;
    if (!window)
      for (const auto& o : openings)
        if (std::abs(o.s - s) < o.width / 2 + 100.0) return false;  // its middle in a door or beside a jamb
    const gp_Pnt at = w.a.Translated(w.along * s);
    for (const WallLine& o : m.walls) {
      if (&o == &w || std::abs(o.along.Dot(w.along)) > 0.5) continue;
      // A wall across: both its ends' distance from the cut's plane, and where it is across the strip.
      const double da = gp_Vec(at, o.a).Dot(w.along), db = gp_Vec(at, o.b).Dot(w.along);
      const double half = (o.outer - o.inner) / 2 + 150.0;
      if (std::min(da, db) > half || std::max(da, db) < -half) continue;
      const double na = gp_Vec(at, o.a).Dot(w.outward), nb = gp_Vec(at, o.b).Dot(w.outward);
      if (std::max(na, nb) < w.inner - kInside || std::min(na, nb) > w.outer + 300.0) continue;
      return false;
    }
    return true;
  };
  for (const auto& [s, window] : candidates)
    if (clear(s, window)) {
      if (throughWindow) *throughWindow = window;
      return s;
    }
  if (throughWindow) *throughWindow = false;
  return w.length / 2;
}

KanabakariCut cutOf(const Document& document, const Model& m, const WallLine& w, bool chosen) {
  KanabakariCut cut;
  cut.wall = w.object->id;
  cut.wallName = w.object->name;
  const double s = cutAlong(document, m, w, &cut.throughWindow);
  cut.point = w.a.Translated(w.along * s);
  cut.outward = gp_Dir(w.outward);
  cut.chosen = chosen;
  cut.base = w.z0;
  cut.length = w.length;
  return cut;
}

// How good a wall is for the 矩計図 the program picks by itself.
double score(const Document& document, const Model& m, const WallLine& w) {
  const auto stack = stackAt(m, w, w.length / 2);
  double value = 100.0 * static_cast<double>(stack.size());
  // Under a roof that goes on past its outside (the eaves); a gable wall (fitted up to the roof above where it bears)
  // is not where the eaves are.
  const gp_Pnt beyond = w.mid().Translated(w.outward * (w.outer + 100.0));
  for (const Object& o : document.objects()) {
    if (kindOf(o) != "roof" || !document.isVisible(o.id)) continue;
    const auto b = boxOf(document, o);
    if (b && beyond.X() > b->x0 && beyond.X() < b->x1 && beyond.Y() > b->y0 && beyond.Y() < b->y1) {
      value += 40.0;
      break;
    }
  }
  for (const WallLine* s : stack)
    if (const auto r = s->object->attributes.find("top_roof"); r != s->object->attributes.end())
      if (const auto bearing = Modeler::roofBearingZ(document, r->second); bearing && *bearing < s->z1 - 100.0) value -= 60.0;
  for (const auto& o : openingsOf(document, w))
    if (o.window) {
      value += 10.0;
      break;
    }
  if (w.outward.Y() < -0.9) value += 5.0;  // the south
  return value - w.z0 * 1e-3 + w.length * 1e-6;
}

const WallLine* wallOf(const Model& m, const ObjectId& id) {
  for (const WallLine& w : m.walls)
    if (w.object->id == id) return &w;
  return nullptr;
}

std::vector<KanabakariCut> cutsOf(const Document& document, const Model& m, const DetailDrawings& asked) {
  std::vector<KanabakariCut> out;
  if (!asked.kanabakari) return out;
  for (const ObjectId& id : asked.kanabakariWalls)
    if (const WallLine* w = wallOf(m, id)) out.push_back(cutOf(document, m, *w, true));
  if (!out.empty() || !asked.kanabakariWalls.empty()) return out;
  const WallLine* best = nullptr;
  double bestScore = -1e300;
  for (const WallLine& w : m.walls) {
    if (!w.isOuter) continue;
    const double v = score(document, m, w);
    if (v > bestScore) {
      best = &w;
      bestScore = v;
    }
  }
  if (best) out.push_back(cutOf(document, m, *best, false));
  return out;
}

// The roof's upper face over a point of the plan: its height there and how it rises along `inward` (the tangent).
struct RoofAt {
  const Object* roof = nullptr;
  double z = 0;
  double pitch = 0;   // the face's slope (rise over run), 0 for a flat one
  double rise = 0;    // its rise along `inward` (rise over run; negative: it falls)
};

std::optional<RoofAt> roofAt(const Document& document, const gp_Pnt& at, const gp_Vec& inward) {
  std::optional<RoofAt> best;
  for (const Object& o : document.objects()) {
    if (kindOf(o) != "roof" || !document.isVisible(o.id) || o.shape.IsNull()) continue;
    const auto b = boxOf(document, o);
    if (!b || at.X() < b->x0 || at.X() > b->x1 || at.Y() < b->y0 || at.Y() > b->y1) continue;
    // A copy in the world: the model's shapes are shared and not to be changed (CLAUDE.md).
    const TopoDS_Shape world = BRepBuilderAPI_Transform(BRepBuilderAPI_Copy(o.shape).Shape(), document.worldTransform(o), true).Shape();
    IntCurvesFace_ShapeIntersector hit;
    hit.Load(world, 1e-6);
    hit.Perform(gp_Lin(gp_Pnt(at.X(), at.Y(), b->z0 - 1000.0), gp::DZ()), 0.0, b->z1 - b->z0 + 2000.0);
    if (!hit.IsDone()) continue;
    for (int i = 1; i <= hit.NbPnt(); ++i) {
      const gp_Pnt p = hit.Pnt(i);
      if (best && p.Z() <= best->z) continue;
      const BRepAdaptor_Surface surface(hit.Face(i));
      gp_Pnt q;
      gp_Vec du, dv;
      surface.D1(hit.UParameter(i), hit.VParameter(i), q, du, dv);
      gp_Vec normal = du.Crossed(dv);
      if (normal.Magnitude() < 1e-12) continue;
      normal.Normalize();
      if (normal.Z() < 0) normal.Reverse();
      if (normal.Z() < 0.05) continue;  // a wall-like face
      RoofAt r;
      r.roof = &o;
      r.z = p.Z();
      r.pitch = std::hypot(normal.X(), normal.Y()) / normal.Z();
      r.rise = -(normal.X() * inward.X() + normal.Y() * inward.Y()) / normal.Z();
      best = r;
    }
  }
  return best;
}

// Lane drawreview5: how far out the roof reaches in the cut's own plane, over the wall at `at` (from `point` along `outward`).
// The farthest corner of its box is another part's where the roof is not a rectangle (例題K: the gable wing's けらば).
std::optional<double> roofEdgeInCut(const Document& document, const Object& roof, const gp_Pnt& point, const gp_Vec& along,
                                    const gp_Vec& outward, double at) {
  const TopoDS_Shape world = BRepBuilderAPI_Transform(BRepBuilderAPI_Copy(roof.shape).Shape(), document.worldTransform(roof), true).Shape();
  BRepAlgoAPI_Section cut(world, gp_Pln(point, gp_Dir(along)), false);
  cut.Build();
  if (!cut.IsDone()) return std::nullopt;
  std::vector<std::pair<double, double>> runs;
  for (TopExp_Explorer e(cut.Shape(), TopAbs_EDGE); e.More(); e.Next()) {
    TopoDS_Vertex a, b;
    TopExp::Vertices(TopoDS::Edge(e.Current()), a, b);
    if (a.IsNull() || b.IsNull()) continue;
    const double u = gp_Vec(point, BRep_Tool::Pnt(a)).Dot(outward), v = gp_Vec(point, BRep_Tool::Pnt(b)).Dot(outward);
    runs.push_back({std::min(u, v), std::max(u, v)});
  }
  std::sort(runs.begin(), runs.end());
  std::optional<std::pair<double, double>> run;  // the stretches that touch, joined
  for (const auto& [lo, hi] : runs) {
    if (run && lo <= run->second + 1.0) {
      run->second = std::max(run->second, hi);
      continue;
    }
    if (run && run->first <= at + 1.0 && run->second >= at - 1.0) return run->second;
    run = {lo, hi};
  }
  if (run && run->first <= at + 1.0 && run->second >= at - 1.0) return run->second;
  return std::nullopt;
}

// The storeys' floor levels, lowest first (levels at one height once: the "...FL" one).
std::vector<FloorLevel> floorLevels(const Document& document) {
  std::vector<FloorLevel> out;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name)) out.push_back(l);
  std::sort(out.begin(), out.end(), [](const FloorLevel& a, const FloorLevel& b) { return a.elevation < b.elevation; });
  out.erase(std::unique(out.begin(), out.end(), [](const FloorLevel& a, const FloorLevel& b) { return std::abs(a.elevation - b.elevation) < 1.0; }),
            out.end());
  return out;
}

std::optional<double> foundationTop(const Document& document) {
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end()) continue;
    const json manifest = json::parse(stored->second, nullptr, false);
    if (manifest.is_object() && manifest.contains("top_z") && manifest.at("top_z").is_number()) return manifest.at("top_z").get<double>();
  }
  return std::nullopt;
}

bool endsWith(const std::string& s, const std::string& end) { return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0; }

std::string foundationType(const Document& document) {
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end()) continue;
    const json manifest = json::parse(stored->second, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs") || !manifest.at("inputs").is_object()) continue;
    const std::string type = manifest.at("inputs").value("type", std::string("strip"));
    return type == "mat" ? "べた基礎" : type == "pads" ? "独立基礎" : "布基礎";
  }
  return {};
}

// Lane structdraw (C-5): the foundation named with its sizes as the plan gives them (立上り・底盤 / 耐圧盤), the bars in the
// foundation's detail.
// Lane drawsmall4: `here`: where it is dug down, the 立上り is that much taller (掘り下げた例題N: 「高さ 600」 at one 900 high).
std::string foundationWords(const Document& document, const DeepFoundation* here) {
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end()) continue;
    const json manifest = json::parse(stored->second, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("inputs") || !manifest.at("inputs").is_object()) continue;
    const json& in = manifest.at("inputs");
    const std::string type = in.value("type", std::string("strip"));
    if (type == "pads") return "独立基礎";
    const double sw = in.value("stem_width", 150.0), sh = in.value("stem_height", type == "mat" ? 400.0 : 600.0);
    std::string words = (type == "mat" ? "べた基礎" : "布基礎") + std::string("　立上り 幅 ") + mm(sw) + "・高さ " + mm(sh + (here ? here->depth : 0.0));
    if (type == "mat") words += "　耐圧盤 厚 " + mm(in.value("slab_thickness", 150.0));
    else words += "　底盤 幅 " + mm(in.value("footing_width", 450.0)) + "・厚 " + mm(in.value("footing_thickness", 150.0));
    if (here) words += std::string("（ここは") + (type == "mat" ? "耐圧盤" : "底盤") + "を " + mm(here->depth) + " 下げる）";
    return words;
  }
  return "基礎";
}

draw::Item textItem(const gp_Pnt2d& at, const std::string& words, double height, double angle = 0.0) {
  draw::Item i;
  i.kind = draw::Item::Kind::Text;
  i.pen = draw::Pen::Text;
  i.points = {at};
  i.text = words;
  i.height = height;
  i.angle = angle;
  i.hAlign = 1;
  i.vAlign = 1;
  return i;
}

// The parts' layers as rows of the table.
void layerRows(const Document& document, const Object& o, const std::string& part, draw::Table& t) {
  const auto usage = writtenLayers(document, o);
  const std::string insulation = Modeler::insulationText(o);
  if (!usage || usage->layers.empty()) {
    const auto b = boxOf(document, o);
    std::string size;
    if (const std::string boards = floorBoardsOf(document, o); b && !boards.empty()) {  // base499
      t.rows.push_back({part, boards, oneDecimal(b->z1 - b->z0), insulation});
      return;
    }
    if (b && kindOf(o) == "slab") size = "（厚さ " + mm(b->z1 - b->z0) + "）";
    // Lane drawlabels (D-20): what to do, not a bare 「層の入力なし」.
    // Lane structdraw (C-5): the drawing's words, not the app's guidance.
    t.rows.push_back({part, "構成 未入力" + size, "", insulation});
    return;
  }
  // Lane drawpolish1: the insulation beside the layer it is in (where the drawing has its pattern).
  const std::vector<std::size_t> in = insulatedLayers(document, o);
  // The type's name on a row of its own (a long name beside the first layer ran into the next column).
  bool first = true;
  if (!usage->setName.empty()) {
    t.rows.push_back({part, "種類：" + usage->setName, "", in.empty() ? insulation : ""});
    first = false;
  }
  for (std::size_t i = 0; i < usage->layers.size(); ++i) {
    const auto& layer = usage->layers[i];
    t.rows.push_back({first ? part : "", layer.name, oneDecimal(layer.thickness), (in.empty() ? first : i == in.front()) ? insulation : ""});
    first = false;
  }
}

std::string layersKey(const Document& document, const Object& o) {
  const auto usage = writtenLayers(document, o);
  std::string key = Modeler::insulationText(o) + "|";
  if (!usage) return key;
  key += usage->setName;
  for (const auto& l : usage->layers) key += "|" + l.name + ":" + oneDecimal(l.thickness);
  return key;
}

KanabakariDrawing drawingOf(const Document& document, const Model& m, const KanabakariCut& cut, const std::string& name, double scale,
                            const BuildUps* symbols) {
  KanabakariDrawing out;
  out.name = name;
  out.cut = cut;
  out.scale = scale;
  const WallLine& wall = *wallOf(m, cut.wall);
  const gp_Vec outward(cut.outward.X(), cut.outward.Y(), 0), inward = -outward;
  const double s = gp_Vec(wall.a, cut.point).Dot(wall.along);
  const auto stack = stackAt(m, wall, s);

  // The strip: what goes past the wall's outside (eaves, a balcony, the foundation) within reach, to 1.8 m inside.
  double reach = wall.outer + 450.0;
  for (const Object& o : document.objects()) {
    if (o.shape.IsNull() || !document.isVisible(o.id) || kindOf(o) == "room") continue;
    const auto b = boxOf(document, o);
    if (!b) continue;
    double alongLo = 1e300, alongHi = -1e300, outLo = 1e300, outHi = -1e300;
    for (const gp_Pnt& c : b->planCorners()) {
      const gp_Vec to(cut.point, c);
      alongLo = std::min(alongLo, to.Dot(wall.along));
      alongHi = std::max(alongHi, to.Dot(wall.along));
      outLo = std::min(outLo, to.Dot(outward));
      outHi = std::max(outHi, to.Dot(outward));
    }
    if (alongLo > 0 || alongHi < 0) continue;                    // not cut by the plane
    if (outLo > wall.outer + kOutsideMost || outHi < wall.outer) continue;  // not at the wall's outside
    if (b->z1 < m.building.z0 - 2000.0) continue;
    const std::string kind = kindOf(o);
    if (kind != "roof" && kind != "balcony" && kind != "canopy" && kind != "slab" && kind != "roof_flashing" && !isRoofPartKind(kind) && o.layer != "基礎・土台")
      continue;
    reach = std::max(reach, std::min(outHi, wall.outer + kOutsideMost) + 300.0);
  }

  // The section, the outside on the left: the sheet's right is the way in.
  const gp_Dir viewer(inward.Crossed(gp_Vec(0, 0, 1)));
  draw::ViewSpec spec = draw::sectionView(cut.point, viewer);
  spec.title = name;
  spec.paperScale = scale;
  spec.hatchScale = scale;
  spec.sectionDepth = kDepth;
  spec.annotations = false;
  spec.forWork = symbols != nullptr;  // lane sitefix1: the construction set's
  spec.plainWay = true;  // lane plainelev1
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Vec d(spec.frame.Location(), p);
    return gp_Pnt2d(d.Dot(gp_Vec(spec.frame.XDirection())), d.Dot(gp_Vec(spec.frame.YDirection())));
  };
  const auto at = [&](double z) { return uv(gp_Pnt(cut.point.X(), cut.point.Y(), z)).Y(); };
  const auto across = [&](double outwardMm) { return uv(cut.point.Translated(outward * outwardMm)).X(); };
  const double u0 = across(reach), u1 = across(wall.inner - kInside);
  spec.window = std::array<double, 4>{std::min(u0, u1), -1e7, std::max(u0, u1), 1e7};
  auto made = draw::makeView(document, spec);
  if (!made) {
    out.view.spec = spec;
    out.view.notes.push_back(made.error());
    return out;
  }
  out.view = std::move(*made);
  draw::View& view = out.view;
  // Lane drawsmall4: the place dug down just inside the wall, when the cut goes through one.
  const std::vector<DeepFoundation> dugPlaces = deepFoundations(document);
  const DeepFoundation* here = nullptr;
  for (const DeepFoundation& d : dugPlaces)
    if (d.outline.size() >= 3 && inOutline(d.outline, cut.point.Translated(outward * (wall.inner - 600.0)))) here = &d;
  const double sp = scale;  // model mm per paper mm
  std::set<ObjectId> seenBehind;  // lane structdraw (B-1)
  {
    const Object* best = nullptr;
    double bestDepth = 1e300;
    for (const Object& o : document.objects()) {
      if ((kindOf(o) != "sloped_beam" && kindOf(o) != "eave_arm") || !document.isVisible(o.id) || o.shape.IsNull()) continue;
      const auto b = boxOf(document, o);
      if (!b) continue;
      double outLo = 1e300, outHi = -1e300, behindLo = 1e300, behindHi = -1e300;
      for (const gp_Pnt& c : b->planCorners()) {
        const gp_Vec to(cut.point, c);
        outLo = std::min(outLo, to.Dot(outward)), outHi = std::max(outHi, to.Dot(outward));
        const double d = -to.Dot(gp_Vec(viewer));  // behind the cut: away from the viewer
        behindLo = std::min(behindLo, d), behindHi = std::max(behindHi, d);
      }
      if (outLo > wall.outer || outHi < wall.inner) continue;  // not over this wall
      if (behindHi < 0 || behindLo > 1200.0) continue;          // not within a spacing behind the cut
      if (behindLo <= kDepth) {  // drawn already (within the depth seen)
        best = nullptr;
        bestDepth = -1;
        break;
      }
      if (behindLo < bestDepth) best = &o, bestDepth = behindLo;
    }
    if (best) {
      std::vector<gp_Pnt2d> pts;
      const TopoDS_Shape shape = document.worldShape(*best);
      for (TopExp_Explorer v(shape, TopAbs_VERTEX); v.More(); v.Next()) pts.push_back(uv(BRep_Tool::Pnt(TopoDS::Vertex(v.Current()))));
      // its outline as seen (the convex hull: a 登り梁 is a straight sloping prism)
      std::sort(pts.begin(), pts.end(), [](const gp_Pnt2d& a, const gp_Pnt2d& b) { return a.X() != b.X() ? a.X() < b.X() : a.Y() < b.Y(); });
      std::vector<gp_Pnt2d> hull;
      const auto cross = [](const gp_Pnt2d& o, const gp_Pnt2d& a, const gp_Pnt2d& b) {
        return (a.X() - o.X()) * (b.Y() - o.Y()) - (a.Y() - o.Y()) * (b.X() - o.X());
      };
      for (int pass = 0; pass < 2; ++pass) {
        const std::size_t start = hull.size();
        for (const gp_Pnt2d& p : pts) {
          while (hull.size() >= start + 2 && cross(hull[hull.size() - 2], hull.back(), p) <= 0) hull.pop_back();
          hull.push_back(p);
        }
        hull.pop_back();
        std::reverse(pts.begin(), pts.end());
      }
      // kept within the drawing's window across (Sutherland-Hodgman on u0 <= u <= u1)
      for (const int side : {0, 1}) {
        const double edge = spec.window->at(side == 0 ? 0 : 2);
        const auto in = [&](const gp_Pnt2d& p) { return side == 0 ? p.X() >= edge : p.X() <= edge; };
        std::vector<gp_Pnt2d> kept;
        for (std::size_t k = 0; k < hull.size(); ++k) {
          const gp_Pnt2d& a = hull[k];
          const gp_Pnt2d& b = hull[(k + 1) % hull.size()];
          if (in(a)) kept.push_back(a);
          if (in(a) != in(b) && std::abs(b.X() - a.X()) > 1e-9) {
            const double t = (edge - a.X()) / (b.X() - a.X());
            kept.emplace_back(edge, a.Y() + (b.Y() - a.Y()) * t);
          }
        }
        hull = std::move(kept);
      }
      if (hull.size() >= 3) {
        draw::Item outline;
        outline.kind = draw::Item::Kind::Polyline;
        outline.pen = draw::Pen::Visible;
        outline.closed = true;
        outline.points = hull;
        view.items.push_back(std::move(outline));
        seenBehind.insert(best->id);
        view.calculationNotes.push_back((kindOf(*best) == "eave_arm" ? "軒の腕木" : "登り梁") + std::string("は切断位置の奥に見える物を描いています（見えがかり）。"));
      }
    }
  }

  // The heights: the ground (the 平均地盤面 of the 地盤面算出表, else GL), the foundation's top, the floor levels, the
  // eaves here (the top of the highest wall on this line, where its roof bears) and the building's highest point.
  std::optional<double> ground;
  std::string groundName = "地盤面";  // lane drawcheck (S-3): named as the elevations and sections name it
  {
    const auto study = groundLevelStudy(document);
    if (study.state == "算出" && study.levelZ) ground = *study.levelZ, groundName = "平均地盤面";
    else
      for (const FloorLevel& l : document.settings().levels)
        if (isGroundLevelName(l.name)) ground = l.elevation;
  }
  double eave = -1e300;
  for (const WallLine* w : stack) {
    double top = w->z1;
    if (const auto r = w->object->attributes.find("top_roof"); r != w->object->attributes.end())
      if (const auto bearing = Modeler::roofBearingZ(document, r->second)) top = std::min(top, *bearing);
    eave = std::max(eave, top);
  }
  // Lane drawfix2 (docs/453 D-11): the 軒高 as the elevations, the sections and the rows measure the 軒の高さ (lane nobori6,
  // 令2条1項7号: the 敷桁・軒桁's top when the frame has one): the top of the eave beam over this wall, not where a roof
  // raised over it (a 登り梁 roof) bears. The 矩計図 of 例題N wrote 6,405, its elevations 6,200.
  bool eaveFromBeam = false;
  for (const Object& o : document.objects()) {
    if (kindOf(o) != "eave_beam" || !document.isVisible(o.id)) continue;
    const auto b = boxOf(document, o);
    if (!b) continue;
    const double x = cut.point.X(), y = cut.point.Y(), reachOver = 300.0;
    if (x < b->x0 - reachOver || x > b->x1 + reachOver || y < b->y0 - reachOver || y > b->y1 + reachOver) continue;
    if (!eaveFromBeam || b->z1 > eave) eave = b->z1;
    eaveFromBeam = true;
  }
  double highest = -1e300;
  for (const Object& o : document.objects()) {
    if (o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const std::string k = kindOf(o);
    if (k != "wall" && k != "roof" && k != "slab" && k != "balcony" && k != "canopy") continue;
    if (const auto b = boxOf(document, o)) highest = std::max(highest, b->z1);
  }
  const auto floors = floorLevels(document);
  const auto baseTop = foundationTop(document);
  const double datum = levelDatumZ(document);  // lane drawcheck (S-3): the set's one ±0
  const auto addLevel = [&](double z, const std::string& levelName) {
    for (const draw::LevelMark& l : view.levels)
      if (std::abs(l.elevation - (z - datum)) < 0.5 && l.name.find(levelName) != std::string::npos) return;
    draw::LevelMark mark;
    mark.v = at(z);
    mark.name = levelName;
    mark.elevation = z - datum;
    view.levels.push_back(mark);
  };
  const double left = spec.window->at(0);
  {
    std::vector<double> chain;
    if (ground) chain.push_back(*ground);
    // Lane structdraw (A-7): the GL (the levels' GL) where the 地盤面 is another height: both lines drawn and named, the
    // chain from the lower through the other (the 基礎's height from the GL, as its detail; the 地盤面's from it).
    std::optional<double> gl;
    for (const FloorLevel& l : document.settings().levels)
      if (isGroundLevelName(l.name)) gl = l.elevation;
    if (ground && gl && std::abs(*gl - *ground) > 1.0) {
      addLevel(*ground, groundName);
      if (*gl < *ground) chain.insert(chain.begin(), *gl);
      else if (!baseTop || *gl < *baseTop - 1.0) chain.push_back(*gl);
    }
    if (baseTop && (!ground || *baseTop > chain.back() + 1.0) && (floors.empty() || *baseTop < floors.front().elevation - 1.0)) {
      chain.push_back(*baseTop);
      addLevel(*baseTop, "基礎天端");
    }
    for (const FloorLevel& l : floors)
      if ((chain.empty() || l.elevation > chain.back() + 1.0) && l.elevation < eave - 1.0) chain.push_back(l.elevation);
    if (eave > -1e299 && (chain.empty() || eave > chain.back() + 1.0)) {
      chain.push_back(eave);
      addLevel(eave, "軒高");
    }
    for (std::size_t i = 0; i + 1 < chain.size(); ++i)
      view.dimensions.push_back({gp_Pnt2d(left, at(chain[i])), gp_Pnt2d(left, at(chain[i + 1])), gp_Vec2d(-8.0 * sp, 0),
                                 mm(chain[i + 1] - chain[i])});
    if (ground && eave > *ground + 1.0)
      view.dimensions.push_back({gp_Pnt2d(left, at(*ground)), gp_Pnt2d(left, at(eave)), gp_Vec2d(-16.0 * sp, 0), "軒高 " + mm(eave - *ground)});
    if (ground && highest > *ground + 1.0)
      view.dimensions.push_back({gp_Pnt2d(left, at(*ground)), gp_Pnt2d(left, at(highest)), gp_Vec2d(-24.0 * sp, 0),
                                 "最高の高さ " + mm(highest - *ground)});
    if (symbols) addFoundationDepth(document, view, left, -8.0 * sp, here);  // lane refcompare3: the construction set's
  }

  // Inside: per storey, the room the cut runs through (its name, its ceiling height) and the cut window's sill and head.
  struct Storey {
    std::string level;
    double floor = 0;
    const RoomInfo* room = nullptr;
    RoomFinish finish;
    std::optional<double> ceiling;  // world z of the ceiling's underside
    std::optional<double> atFace;      // lane mockreview3 (例題N): the same at the wall's inside face
    std::optional<double> slopedHere;  // lane nobori4: a sloped ceiling's underside over the cut (world z)
    std::optional<double> average;     // lane auditfix1: the sloped ceiling's average height (令第21条第2項), mm from the floor
    const Object* ceilingObject = nullptr;  // lane houses2: that body (its insulation)
    bool openAbove = false;             // lane houses2: a void over it: its ceiling is the void's
    ObjectId ceilingRoom;               // lane codereview2: then the void's room, and its ceiling's finish
    std::string ceilingFinish;
    bool ceilingBody = false;          // lane structdraw (C-5): a ceiling body drawn (else its line is drawn here)
  };
  std::vector<Storey> storeys;
  const gp_Pnt inside = cut.point.Translated(outward * (wall.inner - 600.0));
  for (std::size_t i = 0; i < floors.size(); ++i) {
    Storey st;
    st.level = floors[i].name;
    st.floor = floors[i].elevation;
    const double next = i + 1 < floors.size() ? floors[i + 1].elevation : 1e300;
    for (const RoomInfo& r : m.rooms) {
      if (r.at.Z() < st.floor - 1.0 || r.at.Z() >= next - 1.0) continue;
      const auto& outline = r.inner.size() >= 3 ? r.inner : r.centre;
      if (outline.size() < 3 || !inOutline(outline, inside)) continue;
      st.room = &r;
      break;
    }
    if (st.room) {
      if (const Object* marker = document.find(st.room->id)) st.finish = roomFinishOf(*marker);
      if (st.finish.floorOffset) st.floor += *st.finish.floorOffset;
      for (const Object& o : document.objects()) {
        if (kindOf(o) != "ceiling" || !document.isVisible(o.id)) continue;
        const auto room = o.attributes.find("room");
        if (room == o.attributes.end() || room->second != st.room->id) continue;
        if (const auto b = boxOf(document, o)) st.ceiling = b->z0, st.ceilingBody = true, st.ceilingObject = &o;
      }
      if (!st.ceiling && st.finish.ceilingHeight > 0) st.ceiling = st.floor + st.finish.ceilingHeight;
      st.slopedHere = slopedCeilingHere(document, *st.room, st.finish, inside);  // lane nobori4
      if (st.slopedHere) {
        st.ceiling = *st.slopedHere;
        // Lane mockreview3 (例題N): `inside` is 600 mm in from the wall, and its height was written as the inside face's (2,913 for
        // the 2,673 of the 換気 sheet's 低い所). The face itself is the outline's edge: run out to it from two points just inside.
        const auto inBy = [&](double by) { return slopedCeilingHere(document, *st.room, st.finish, cut.point.Translated(outward * (wall.inner - by))); };
        if (const auto one = inBy(1.0), two = inBy(2.0); one && two) st.atFace = 2.0 * *one - *two;
        if (const auto whole = slopedCeiling(document, *st.room, st.finish)) st.average = whole->average;
      }
    }
    storeys.push_back(st);
  }
  // Lane houses2 (例題K): under a void the lower room goes on up to the void's ceiling: no ceiling of its own there and no floor
  // of the void's (the sheet drew the 1st storey's ceiling, 「CH=2,400」 and a 2nd floor in the open).
  for (std::size_t i = 0; i + 1 < storeys.size(); ++i) {
    Storey &low = storeys[i], &up = storeys[i + 1];
    if (!low.room || !up.room || !isVoidRoom(up.room->name, up.finish.use)) continue;
    low.ceiling = up.ceiling;
    low.ceilingObject = up.ceilingObject;
    low.ceilingBody = up.ceilingBody;
    low.slopedHere = up.slopedHere;
    low.atFace = up.atFace;
    low.average = std::nullopt;
    low.openAbove = true;
    low.ceilingRoom = up.room->id;
    low.ceilingFinish = up.finish.ceiling;
    up.room = nullptr;
    up.ceiling = std::nullopt;
    up.slopedHere = std::nullopt;
    up.atFace = std::nullopt;
  }
  const double face = across(wall.inner);  // the wall's inner face on the drawing
  for (const Storey& st : storeys) {
    if (!st.room) continue;
    const double top = st.ceiling ? *st.ceiling : st.floor + 2400.0;
    view.items.push_back(textItem(gp_Pnt2d(face + 950.0, at((st.floor + top) / 2)), st.room->name + (st.openAbove ? "（上は吹抜け）" : ""), 3.0));
    // Lane auditfix1 (審査 A-11): a sloped ceiling: the height dimensioned where its line stands (its end on the ceiling's
    // line) and said to be that place's; the room's 天井高 is the average, as on the other sheets.
    if (st.slopedHere && st.average) {
      const double u = face + 1450.0 + 2.0 * sp;
      const double here = slopedCeilingHere(document, *st.room, st.finish, cut.point.Translated(outward * (wall.inner - (u - face)))).value_or(*st.ceiling);
      view.dimensions.push_back({gp_Pnt2d(u, at(st.floor)), gp_Pnt2d(u, at(here)), gp_Vec2d(0, 0), "この位置の高さ " + mm(here - st.floor)});
      view.items.push_back(textItem(gp_Pnt2d(face + 950.0, at((st.floor + top) / 2) - 5.0 * sp), "平均CH=" + mm(*st.average), 2.5));
      continue;
    }
    if (st.ceiling && *st.ceiling > st.floor + 1.0)
      view.dimensions.push_back({gp_Pnt2d(face + 1450.0, at(st.floor)), gp_Pnt2d(face + 1450.0, at(*st.ceiling)), gp_Vec2d(2.0 * sp, 0),
                                 (st.openAbove ? "吹抜けの天井まで " : "CH=") + mm(*st.ceiling - st.floor)});
  }
  const auto sashRows = openingSchedule(document).rows;  // lane drawlabels (D-20)
  for (const WallLine* w : stack) {
    const double ws = gp_Vec(w->a, cut.point).Dot(w->along);
    // The floor this wall's openings are measured from: the storey's (its room's floor), else the wall's foot.
    double floor = w->z0;
    for (const Storey& st : storeys)
      if (std::abs(st.floor - w->z0) < 600.0) floor = st.floor;
    for (auto o : openingsOf(document, *w)) {
      if (std::abs(o.s - ws) > o.width / 2 - 1.0) continue;
      o.height = o.heightAt(ws);  // lane slopewin1: where it is cut
      if (o.height < 1.0) continue;
      const double u = face + 380.0;
      // Lane drawlabels (D-20): 内法高 is from the floor to the opening's head (the 内法), not the window's own height:
      // a window: 腰高 (floor to sill) and 窓高 (its own height) in a row, the 内法高 (floor to head) outside them; a door
      // from the floor: its height is its 内法高.
      if (o.bottom > floor + 50.0) {
        view.dimensions.push_back({gp_Pnt2d(u, at(floor)), gp_Pnt2d(u, at(o.bottom)), gp_Vec2d(2.0 * sp, 0), "腰高 " + mm(o.bottom - floor)});
        view.dimensions.push_back({gp_Pnt2d(u, at(o.bottom)), gp_Pnt2d(u, at(o.bottom + o.height)), gp_Vec2d(2.0 * sp, 0),
                                   "窓高 " + mm(o.height)});
        // on the wall's side of the chain (the room's name and CH are on the other)
        view.dimensions.push_back({gp_Pnt2d(u, at(floor)), gp_Pnt2d(u, at(o.bottom + o.height)), gp_Vec2d(-3.0 * sp, 0),
                                   "内法高 " + mm(o.bottom + o.height - floor)});
      } else {
        view.dimensions.push_back({gp_Pnt2d(u, at(o.bottom)), gp_Pnt2d(u, at(o.bottom + o.height)), gp_Vec2d(2.0 * sp, 0),
                                   "内法高 " + mm(o.bottom + o.height - floor)});
      }
      // The sash (the schedule's mark and fitting) named at it.
      for (const OpeningRow& r : sashRows)
        if (r.host == w->object->id && r.openingId == o.id) {
          std::string words = "サッシ " + r.mark;
          if (!r.fitting.empty()) words += " " + r.fitting;
          if (!r.product.empty()) words += "（" + r.product + "）";
          double u = across((wall.outer + wall.inner) / 2);
          const double v = at(o.bottom + o.height * 0.75);
          {  // lane sitefix1 (B-3): on the sash as it is drawn there, not in the hole beside it (lane sheeteyes2: on every sheet)
            double front = wall.outer;  // a bay window's sash stands at its front
            for (const gp_Pnt& p : bayWindowOutlineAt(document, r.host, r.openingId)) front = std::max(front, gp_Vec(cut.point, p).Dot(outward));
            const double lo = std::min(across(front), across(wall.inner)), hi = std::max(across(front), across(wall.inner));
            if (front > wall.outer + 1.0) u = across(front - 45.0);
            std::optional<double> pane;
            for (const draw::Item& i : view.items) {
              if ((i.pen != draw::Pen::Cut && i.pen != draw::Pen::Visible) || i.points.size() < 2) continue;
              for (std::size_t k = 0; k + 1 < i.points.size(); ++k) {
                const gp_Pnt2d &p = i.points[k], &q = i.points[k + 1];
                if (std::abs(p.X() - q.X()) > 1.0 || std::min(p.Y(), q.Y()) > v || std::max(p.Y(), q.Y()) < v) continue;
                if (p.X() > lo + 2.0 && p.X() < hi - 2.0 && (!pane || std::abs(p.X() - u) < std::abs(*pane - u))) pane = p.X();
              }
            }
            if (pane) u = *pane;
          }
          view.members.push_back({gp_Pnt2d(u, v), words});
          break;
        }
    }
  }

  // The roof over the wall: its pitch and the eaves' overhang (from the wall's outer face to the roof's edge, here).
  const auto roof = roofAt(document, cut.point.Translated(outward * (wall.inner - 300.0)), inward);
  double overhang = 0.0, edge0 = -1e300;  // `edge0`: the roof's edge, out from the cut's point
  if (roof) {
    const auto b = boxOf(document, *roof->roof);
    double edge = wall.outer;
    const double wallCentre = (wall.outer + wall.inner) / 2;
    if (const auto here = roofEdgeInCut(document, *roof->roof, cut.point, wall.along, outward, wallCentre)) edge = std::max(edge, *here);
    else
      for (const gp_Pnt& c : b->planCorners()) edge = std::max(edge, gp_Vec(cut.point, c).Dot(outward));
    // Lane drawfix2 (docs/453 D-11): from the line the roof bears on (its outline: the walls' 通り芯), as the elevations
    // give the 軒の出 (docs/301); it was from the outer face here (例題N 505 for the elevations' 600). Without an outline:
    // the wall's centre.
    double centre = wallCentre;
    if (const auto stored = roof->roof->attributes.find("roof_spec"); stored != roof->roof->attributes.end()) {
      const auto j = nlohmann::json::parse(stored->second, nullptr, false);
      if (j.is_object() && j.contains("outline") && j.at("outline").is_array()) {
        const gp_Trsf w = document.worldTransform(*roof->roof);
        // Lane drawreview5: the outline's side the cut crosses, the nearest to this wall (not the outline's farthest corner).
        std::vector<std::pair<double, double>> corners;  // along the wall, outward
        for (const auto& corner : j.at("outline"))
          if (corner.is_array() && corner.size() >= 2 && corner[0].is_number() && corner[1].is_number()) {
            const gp_Pnt p = gp_Pnt(corner[0].get<double>(), corner[1].get<double>(), 0).Transformed(w);
            const gp_Vec to(cut.point, gp_Pnt(p.X(), p.Y(), cut.point.Z()));
            corners.push_back({to.Dot(wall.along), to.Dot(outward)});
          }
        std::optional<double> best;
        for (std::size_t i = 0; i < corners.size(); ++i) {
          const auto &p = corners[i], &q = corners[(i + 1) % corners.size()];
          if ((p.first > 0) == (q.first > 0)) continue;
          const double d = p.second + (q.second - p.second) * p.first / (p.first - q.first);
          if (d < wall.inner - 300.0 || d > edge + 1.0) continue;
          if (!best || std::abs(d - wallCentre) < std::abs(*best - wallCentre)) best = d;
        }
        if (best) centre = *best;
      }
    }
    overhang = edge - centre, edge0 = edge;
    // The overhang's figure alone under the eaves (its name is in the table: with it the words ran through the wall).
    if (overhang > 1.0 && edge <= reach) {
      const double v = at(b->z0);
      view.dimensions.push_back({gp_Pnt2d(across(edge), v), gp_Pnt2d(across(centre), v), gp_Vec2d(0, -5.0 * sp), mm(overhang)});
    }
    if (std::abs(roof->rise) > 0.005) {
      const double z = roof->z + roof->rise * 800.0;  // roof->z is the roof's top 300 inside the wall's inner face
      view.items.push_back(textItem(gp_Pnt2d(face + 1100.0, at(z) + 4.0 * sp), "屋根勾配 " + oneDecimal(std::abs(roof->rise) * 10.0) + "/10", 2.5,
                                    std::atan(roof->rise)));
    }
  }

  // Lane plainelev1: the eave's own parts (鼻隠し・軒樋・軒天): the rafters' ends stood bare.
  if (roof && roof->rise > 0.02 && edge0 <= reach && edge0 > wall.outer + 60.0) {
    detail::EaveEdge e;
    e.edge = across(edge0), e.slope = roof->rise, e.wallFace = across(wall.outer);
    double lo = 1e300, hi = -1e300;
    for (const draw::Item& i : view.items)
      if (i.pen == draw::Pen::Cut || i.pen == draw::Pen::Visible)
        for (const gp_Pnt2d& p : i.points)
          if (std::abs(p.X() - e.edge) < 25.0 && std::abs(p.Y() - at(roof->z - roof->rise * (edge0 - wall.inner + 300.0))) < 400.0) lo = std::min(lo, p.Y()), hi = std::max(hi, p.Y());
    e.low = lo, e.high = hi;
    for (const Object& o : document.objects()) {
      const std::string kind = kindOf(o);
      if ((kind != "fascia" && kind != "roof_gutter") || !document.isVisible(o.id)) continue;
      const auto b = boxOf(document, o);
      if (!b) continue;
      double alongLo = 1e300, alongHi = -1e300, outLo = 1e300, outHi = -1e300;
      for (const gp_Pnt& c : b->planCorners()) {
        const gp_Vec to(cut.point, c);
        alongLo = std::min(alongLo, to.Dot(wall.along)), alongHi = std::max(alongHi, to.Dot(wall.along));
        outLo = std::min(outLo, to.Dot(outward)), outHi = std::max(outHi, to.Dot(outward));
      }
      if (alongLo > 0 || alongHi < 0 || outHi < edge0 - 200.0 || outLo > edge0 + 250.0 || std::abs(at(b->z0) - lo) > 500.0) continue;
      if (kind == "roof_gutter") e.gutterDrawn = true;
      else e.fasciaLow = at(b->z0), e.fasciaIn = across(outLo), e.edge = std::min(e.edge, across(outHi));
    }
    if (hi > lo + 5.0) {
      std::string names;
      for (const std::string& n : detail::drawEaveEdge(document, e, view, sp)) names += (names.empty() ? "" : "・") + n;
      if (!names.empty()) view.calculationNotes.push_back("標準の納まり：" + names + "。製品は施工図による");
    }
  }
  std::vector<std::string> laid;
  std::optional<gp_Pnt2d> footing;  // in the concrete over them
  // And what is laid under the foundation here (given, or the usual one, named so): under the lowest concrete from side to side.
  {
    std::vector<std::array<double, 3>> cuts;  // u0, u1, its underside
    for (const Object& o : document.objects()) {
      const std::string kind = kindOf(o);
      if ((kind != "foundation_slab" && kind != "foundation_footing" && kind != "foundation_edge_footing") || !document.isVisible(o.id)) continue;
      const TopoDS_Shape shape = document.worldShape(o);
      BRepAlgoAPI_Section section(shape, gp_Pln(cut.point, gp_Dir(wall.along)), Standard_False);
      section.SetNonDestructive(Standard_True);
      section.Build();
      if (!section.IsDone()) continue;
      for (TopExp_Explorer i(section.Shape(), TopAbs_EDGE); i.More(); i.Next()) {
        TopoDS_Vertex v0, v1;
        TopExp::Vertices(TopoDS::Edge(i.Current()), v0, v1);
        if (v0.IsNull() || v1.IsNull()) continue;
        gp_Pnt2d a = uv(BRep_Tool::Pnt(v0)), b = uv(BRep_Tool::Pnt(v1));
        if (a.X() > b.X()) std::swap(a, b);
        if (std::abs(a.Y() - b.Y()) > 0.5 || b.X() - a.X() < 20.0) continue;
        a.SetX(std::max(a.X(), (*spec.window)[0])), b.SetX(std::min(b.X(), (*spec.window)[2]));
        if (b.X() > a.X() + 20.0) cuts.push_back({a.X(), b.X(), a.Y()});
      }
    }
    std::vector<double> us;
    for (const auto& c : cuts) us.push_back(c[0]), us.push_back(c[1]);
    std::sort(us.begin(), us.end());
    std::vector<gp_Pnt2d> bottom;
    for (std::size_t k = 0; k + 1 < us.size(); ++k) {
      if (us[k + 1] - us[k] < 1.0) continue;
      double low = 1e300;
      for (const auto& c : cuts)
        if (c[0] < us[k] + 0.5 && c[1] > us[k + 1] - 0.5) low = std::min(low, c[2]);
      if (low > 1e299) {
        if (!bottom.empty()) break;  // (the wall's own; another strip further in has the same)
        continue;
      }
      if (bottom.empty() || std::abs(bottom.back().Y() - low) > 0.5) bottom.emplace_back(us[k], low);
      bottom.emplace_back(us[k + 1], low);
    }
    laid = detail::drawLaidLayers(document, bottom, view, sp);
    if (bottom.size() > 1) footing = gp_Pnt2d(bottom.back().X() - 60.0, bottom.back().Y() + 50.0);
  }
  detail::LayerLists lists(view, across(wall.inner - kInside) + 16.0 * sp, sp);

  // The parts' names (the table's rows) by the parts.
  const auto callout = [&](double u, double z, const std::string& words) { view.members.push_back({gp_Pnt2d(u, at(z)), words}); };
  // Lane drawlabels (D-20): a part named with its insulation, 防湿 and 通気層 (its type's layers of those, outside first;
  // else its insulation as given; else 「未入力」), as the 矩計図 writes them by the part.
  const auto withLayers = [&](const Object& o, const std::string& part, bool envelope) {
    if (symbols)
      if (const auto code = symbols->ofObject.find(o.id); code != symbols->ofObject.end()) return code->second + " " + part;
    std::string keys;
    if (const auto usage = Modeler::layerUsage(document, o))
      for (const auto& l : usage->layers)
        for (const char* key : {"断熱", "防湿", "通気", "透湿", "グラスウール", "ロックウール", "フェノール", "ポリスチレン", "ウレタン"})
          if (l.name.find(key) != std::string::npos) {
            keys += (keys.empty() ? "" : "・") + l.name + (l.thickness > 0 ? " " + oneDecimal(l.thickness) : std::string());
            break;
          }
    // the insulation as given when the layers do not name it
    static const char* const kInsulation[] = {"断熱", "グラスウール", "ロックウール", "フェノール", "ポリスチレン", "ウレタン"};
    if (const std::string given = Modeler::insulationText(o);
        !given.empty() && keys.find(given) == std::string::npos &&
        std::none_of(std::begin(kInsulation), std::end(kInsulation), [&](const char* k) { return keys.find(k) != std::string::npos; }))
      keys += (keys.empty() ? "" : "・") + given;
    if (keys.empty() && envelope) keys = "断熱・防湿・通気層 未入力";
    return keys.empty() ? part : part + "：" + keys;
  };
  // Lane plainelev1: the part's name and all its layers, in a list beside the drawing (the words by the part named a few of them).
  const auto listed = [&](const Object& o, const std::string& part) {
    std::string title = part;
    if (symbols)
      if (const auto code = symbols->ofObject.find(o.id); code != symbols->ofObject.end()) title = code->second + " " + part;
    auto lines = detail::layerLines(document, o);
    if (lines.empty()) lines.push_back("構成 未入力");
    return std::make_pair(title, lines);
  };
  // The frame's members the cut runs through by the wall (土台・大引・根太・胴差・床梁・桁・小屋梁・垂木・母屋・登り梁):
  // each role once, the one nearest the wall, by its name and section.
  {
    std::map<std::string, std::pair<double, std::pair<gp_Pnt2d, std::string>>> nearest;
    static const std::set<std::string> kNamed = {"sill", "floor_girder", "joist", "rim_beam", "floor_beam", "eave_beam",
                                                 "roof_beam", "rafter", "purlin", "sloped_beam", "eave_arm", "verge_arm", "fascia"};
    if (const auto taken = construction::takeOff(document)) {
      const auto report = nlohmann::json::parse(*taken, nullptr, false);
      for (const auto& part : report.is_object() ? report.value("parts", nlohmann::json::array()) : nlohmann::json::array()) {
        const std::string role = part.value("role", std::string());
        if (!kNamed.count(role)) continue;
        const Object* o = document.find(part.value("id", std::string()));
        if (!o || !document.isVisible(o->id)) continue;
        const auto b = boxOf(document, *o);
        if (!b) continue;
        double alongLo = 1e300, alongHi = -1e300, outLo = 1e300, outHi = -1e300;
        for (const gp_Pnt& c : b->planCorners()) {
          const gp_Vec to(cut.point, c);
          alongLo = std::min(alongLo, to.Dot(wall.along));
          alongHi = std::max(alongHi, to.Dot(wall.along));
          outLo = std::min(outLo, to.Dot(outward));
          outHi = std::max(outHi, to.Dot(outward));
        }
        if ((!seenBehind.count(o->id) && (alongLo > 1.0 || alongHi < -1.0)) || outHi < wall.inner - kInside || outLo > wall.outer + 1200.0)
          continue;  // lane structdraw (B-1): or the 登り梁 seen behind the cut
        double mid = (std::max(outLo, wall.inner - kInside) + std::min(outHi, wall.outer)) / 2;
        if (role == "fascia") mid = (outLo + outHi) / 2;  // lane roofparts1: out at the eave
        const double distance = std::abs(mid - (wall.outer + wall.inner) / 2);
        // A member running out past the wall (a 垂木 under the eaves) named there, just outside the wall, at its height
        // there (a sloping one lower to the outside): inside, the roof's pitch is written along it.
        double z = (b->z0 + b->z1) / 2;
        if (outHi > wall.outer + 150.0 && outLo < wall.outer) {
          mid = wall.outer + 150.0;
          if (b->z1 - b->z0 > 400.0) z = b->z1 - (mid - outLo) / std::max(1.0, outHi - outLo) * (b->z1 - b->z0) - 60.0;
        }
        std::string words = part.value("role_name", role) + " " + part.value("section", std::string());
        // Lane sitefix2 (A-6): on the construction set's, the floor beams' tops from the FL.
        if (symbols && (role == "rim_beam" || role == "floor_beam"))
          if (const std::string top = heightFromFloor(document, b->z1); !top.empty()) words += " 天端 " + top;
        auto it = nearest.find(role);
        if (it == nearest.end() || distance < it->second.first)
          nearest[role] = {distance, {gp_Pnt2d(across(mid), at(z)), words}};
      }
    }
    for (const auto& [role, found] : nearest) view.members.push_back({found.second.first, found.second.second});
    if (const auto packing = detail::drawSillPacking(document, spec.frame, view, *spec.window, sp, gp_Pnt2d(across((wall.outer + wall.inner) / 2), at(m.building.z0))))
      view.members.push_back({packing->at, packing->words});
    if (symbols)  // lane drawpolish1: the braces cut in the outer wall
      for (auto& brace : cutBraceMarks(document, spec.frame))
        if (std::abs(brace.at.X() - across((wall.outer + wall.inner) / 2)) < 200.0) view.members.push_back(std::move(brace));
  }
  // Lane drawlabels (D-20): the dimensions' bases, one way on the sheet, said on it.
  if (const auto attic = atticVentOf(document)) view.calculationNotes.push_back("小屋裏換気：" + attic->words);  // lane housefix2
  view.calculationNotes.push_back(std::string("寸法の基準：各部の高さ（腰高・窓高・内法高・天井高）は各階の FL から、") +
                                  (ground ? "軒高・最高の高さは地盤面から、" : "") + "水平の寸法と軒の出は通り芯から。");
  for (const Storey& st : storeys)  // lane refbuild3
    if (const Object* marker = st.room ? document.find(st.room->id) : nullptr; marker && loweredFloorOf(document, *marker))
      view.calculationNotes.push_back("室「" + st.room->name + "」の高さの寸法は、下げた床の上から（階の FL ではない）。");
  // Lane roofparts1: the 野地板・鼻隠し・けらばの腕木 of the frame, in the 小屋伏図's words.
  if (roof)
    for (const auto& line : construction::roofPartLines(document)) view.calculationNotes.push_back(line.name + "（架構の部材）：" + line.words + "。");
  const double core = across((wall.outer + wall.inner) / 2);

  // The table: the build-ups (the model's types), insulation and the rooms' finishes.
  draw::Table& t = out.table;
  t.title = name + "　各部の構成・仕上げ";
  t.headers = {"部位", "層・仕上げ（外から・上から）", "厚さ (mm)", "断熱・備考"};
  if (roof) {
    layerRows(document, *roof->roof, "屋根", t);
    // Lane houses2 (例題J): over an insulated ceiling the envelope is the ceiling: 「屋根：断熱 … 未入力」 read as if none was given.
    const bool ceilingInsulated = Modeler::insulationText(*roof->roof).empty() && !insulatedCeilingsUnder(document, *roof->roof).empty();
    {
      auto [title, lines] = listed(*roof->roof, "屋根");
      const double u = across(wall.inner - kInside) - 250.0;
      lists.add(gp_Pnt2d(u, at(roof->z + roof->rise * (u - face - 300.0)) - 2.0), title + (ceilingInsulated ? "（断熱は天井）" : ""), std::move(lines));
    }
    // docs/lanes/owner-small.md: the structure's specifications or the roof's build-up (屋根の構成), which one, and 要確認
    // when they disagree.
    const RoofingText roofing = roofingText(document, {roof->roof});
    t.rows.push_back({"屋根ふき材の種別", roofing.text, "", roofing.state == "要確認" ? "要確認：" + roofing.note : ""});
    t.rows.push_back({"屋根勾配", oneDecimal(roof->pitch * 10.0) + "/10", "",
                      std::abs(roof->rise) > 0.005 ? "" : "この断面は流れに直交（妻側）"});
    // Lane drawreview5: cut across the fall (the 妻側), the reach is the けらば's.
    t.rows.push_back({std::abs(roof->rise) <= 0.005 && roof->pitch > 0.005 ? "けらばの出" : "軒の出", mm(overhang), "",
                      "外壁の通り芯（屋根が載る線）から"});
  } else {
    t.rows.push_back({"屋根", "この断面に屋根がありません", "", ""});
  }
  {
    // The walls of the storeys: one row group when they are built up alike.
    std::string before;
    for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
      const WallLine* w = *it;
      std::string level;
      for (const FloorLevel& l : floors)
        if (l.elevation <= w->z0 + 600.0) level = l.name;
      // Lane sitefix1: as the sheet shows it (「2FL」 of 「木造架構 1 2FL」): shortened after the layout, the words were left
      // apart from their leader.
      if (symbols) level = levelLabel(document, level);
      const std::string part = "外壁" + (stack.size() > 1 && !level.empty() ? "（" + level + "）" : std::string());
      double height = (w->z0 + std::min(w->z1, eave > -1e299 ? eave : w->z1)) / 2 + 500.0, depth = core;
      {
        // Lane sitefix1 (review8 B-3), lane sheeteyes2 (例題E・F・G: on the permit's sheet too): into the wall's own layers: the middle of the tallest part of it the cut runs through
        // (not in its opening), just inside its outer face (the frame's members are further in).
        const double s = gp_Vec(w->a, cut.point).Dot(w->along), top = std::min(w->z1, eave > -1e299 ? eave : w->z1);
        std::vector<std::pair<double, double>> holes;
        for (const auto& o : openingsOf(document, *w))
          if (std::abs(o.s - s) < o.width / 2) holes.push_back({o.bottom, o.bottom + o.heightAt(s)});
        std::sort(holes.begin(), holes.end());
        double from = w->z0, best = symbols || !holes.empty() ? 0.0 : 1e300;  // the permit's: as it was where no opening is cut
        holes.push_back({top, top});
        for (const auto& [lo, hi] : holes) {
          if (std::min(lo, top) - from > best) best = std::min(lo, top) - from, height = (from + std::min(lo, top)) / 2;
          from = std::max(from, hi);
        }
        if (symbols) depth = across(wall.outer - 15.0);
      }
      const std::string key = layersKey(document, *w->object);
      {
        // just under its storey's ceiling, where the layers go by over the windows
        double z = std::min(w->z1, eave > -1e299 ? eave : w->z1) - 500.0;
        for (const Storey& st : storeys)
          if (st.ceiling && std::abs(st.floor - w->z0) < 700.0 && *st.ceiling - 130.0 < w->z1) z = *st.ceiling - 130.0;
        (void)depth, (void)height;
        auto [title, lines] = listed(*w->object, part);
        for (const Storey& st : storeys)
          if (st.room && !st.finish.wall.empty() && std::abs(st.floor - w->z0) < 700.0) lines.push_back("内壁の仕上げ：" + st.finish.wall);
        if (it != stack.rbegin() && key == before) lines = {"2 階と同じ"};
        lists.add(gp_Pnt2d(across(wall.outer - 8.0), at(z)), title, std::move(lines));
      }
      if (it != stack.rbegin() && key == before) {
        t.rows.push_back({part, "上の階の外壁と同じ", "", ""});
        continue;
      }
      before = key;
      layerRows(document, *w->object, part, t);
    }
  }
  // The floors the cut runs through, top first.
  {
    std::vector<std::pair<double, const Object*>> slabs;
    for (const Object& o : document.objects()) {
      if (kindOf(o) != "slab" || !document.isVisible(o.id)) continue;
      const auto b = boxOf(document, o);
      if (!b) continue;
      double alongLo = 1e300, alongHi = -1e300, outLo = 1e300, outHi = -1e300;
      for (const gp_Pnt& c : b->planCorners()) {
        const gp_Vec to(cut.point, c);
        alongLo = std::min(alongLo, to.Dot(wall.along));
        alongHi = std::max(alongHi, to.Dot(wall.along));
        outLo = std::min(outLo, to.Dot(outward));
        outHi = std::max(outHi, to.Dot(outward));
      }
      if (alongLo > 0 || alongHi < 0 || outLo > wall.inner - 300.0 || outHi < wall.inner - kInside) continue;
      slabs.push_back({b->z1, &o});
    }
    std::sort(slabs.begin(), slabs.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    // Lane sheeteyes2 (例題E・F・G・K・N): a storey's floor made by the frame only (its boards and joists, no slab) had no row at all.
    std::string sheathing;
    for (const auto& given : Modeler::structuralMaterialsOf(document))
      if (given.role == "floor_sheathing") sheathing = given.material + (given.grade.empty() ? "" : " " + given.grade);
    std::map<ObjectId, std::array<std::string, 3>> boardsUnder;  // a slab without layers -> the boards the frame has under it
    for (auto level = floors.rbegin(); level != floors.rend(); ++level) {
      const Object* slabHere = nullptr;
      for (const auto& [z, slab] : slabs)
        if (std::abs(z - level->elevation) < 300.0) slabHere = slab;
      std::set<long> thick;
      for (const Object& o : document.objects()) {
        if (kindOf(o) != "floor_sheathing" || !document.isVisible(o.id)) continue;
        const auto b = boxOf(document, o);
        if (!b || std::abs(b->z1 - level->elevation) > 200.0) continue;
        thick.insert(std::lround(b->z1 - b->z0));
      }
      if (thick.empty()) continue;
      std::string sizes;
      for (const long v : thick) sizes += (sizes.empty() ? "" : "・") + std::to_string(v);
      const std::string words = "床下地合板（架構）" + (sheathing.empty() ? std::string() : "：" + sheathing);
      // Lane sheeteyes2 (例題G・N: 「構造用合板 特類 2級 t28」 with 12 in the next column): the name's own thickness is another.
      std::string check;
      for (std::size_t p = sheathing.find(" t"); p != std::string::npos; p = sheathing.find(" t", p + 1)) {
        const double named = std::strtod(sheathing.c_str() + p + 2, nullptr);
        if (named > 0 && std::none_of(thick.begin(), thick.end(), [&](long v) { return std::abs(v - named) < 0.6; }))
          check = "要確認：名前の厚さと違う";
      }
      if (slabHere) boardsUnder[slabHere->id] = {words, sizes, check};
      else if (std::any_of(storeys.begin(), storeys.end(), [&](const auto& s) { return std::abs(s.floor - level->elevation) < 300.0; })) {
        t.rows.push_back({"床（" + level->name + "）", words, sizes, check.empty() ? "仕上げは「仕上げ」の行" : check});
        std::vector<std::string> lines;
        for (const Storey& st : storeys)
          if (st.room && !st.finish.floor.empty() && std::abs(st.floor - level->elevation) < 300.0) lines.push_back("仕上げ：" + st.finish.floor);
        lines.push_back("床下地合板" + (sheathing.empty() ? std::string() : "：" + sheathing) + (endsWith(sheathing, " t" + sizes) ? "" : " " + sizes));
        lists.add(gp_Pnt2d(across(wall.inner - kInside) - 120.0, at(level->elevation - 12.0)), "床（" + level->name + "）", std::move(lines));
      }
    }
    for (const auto& [slabTop, slab] : slabs) {
      const double top = slabTop;
      // lane houses2: open there (a void): the slab's box runs over the place, the slab does not
      bool open = false;
      for (std::size_t i = 0; i + 1 < storeys.size(); ++i) open = open || (storeys[i].openAbove && std::abs(storeys[i + 1].floor - top) < 300.0);
      // Lane drawsmall4 (掘り下げた例題N: 「床（1FL）」 led to the FL's line, where no floor is): nor is the storey's floor over
      // the place where it is let down.
      if (!slab->attributes.count("lowered_floor_room"))
        for (const LoweredFloorShape& low : loweredFloorsIn(document))
          open = open || (std::abs(low.floorZ - top) < std::min(300.0, low.drop / 2) && inOutline(low.outline, cut.point.Translated(outward * (wall.inner - 1100.0))));
      if (open) continue;
      std::string level;
      for (const FloorLevel& l : floors)
        if (std::abs(l.elevation - top) < 300.0) level = l.name;
      std::string part = "床" + (level.empty() ? std::string() : "（" + level + "）");
      // Lane refbuild3: a lowered floor by its storey's FL and the drop (it was called the storey's own floor).
      if (const auto of = slab->attributes.find("lowered_floor_room"); of != slab->attributes.end())
        for (const LoweredFloorShape& low : loweredFloorsIn(document))
          if (low.room == of->second) {
            std::string fl = "FL";
            for (const FloorLevel& l : floors)
              if (std::abs(l.elevation - low.floorZ) < 300.0) fl = l.name;
            part = "下げた床（" + fl + "-" + mm(low.drop) + "）";
          }
      layerRows(document, *slab, part, t);
      if (const auto boards = boardsUnder.find(slab->id); boards != boardsUnder.end())
        if (const auto usage = Modeler::layerUsage(document, *slab); (!usage || usage->layers.empty()) && (floorBoardsOf(document, *slab).empty() || !boards->second[2].empty())) t.rows.push_back({"", boards->second[0], boards->second[1], boards->second[2].empty() ? "上の床の厚さの内" : boards->second[2]});
      {
        auto [title, lines] = listed(*slab, part);
        for (const Storey& st : storeys)
          if (st.room && !st.finish.floor.empty() && std::abs(st.floor - top) < 300.0 &&
              std::none_of(lines.begin(), lines.end(), [&](const std::string& l) { return l.find(st.finish.floor) != std::string::npos; }))
            lines.insert(lines.begin(), "仕上げ：" + st.finish.floor);
        if (const auto boards = boardsUnder.find(slab->id); boards != boardsUnder.end()) {
          std::string named = boards->second[0];
          if (const std::size_t at = named.find("（架構）"); at != std::string::npos) named.erase(at, std::string("（架構）").size());
          const auto usage = Modeler::layerUsage(document, *slab);
          if (!usage || usage->layers.empty()) {
            lines.erase(std::remove(lines.begin(), lines.end(), std::string("構成 未入力")), lines.end());
            lines.push_back(named + (endsWith(named, " t" + boards->second[1]) ? "" : " " + boards->second[1]));
          }
        }
        lists.add(gp_Pnt2d(across(wall.inner - kInside) - 120.0, at(top - 12.0)), title, std::move(lines));
      }
      // Lane workset3 (例題K: 65 mm of 充填 insulation in the floor's name and nowhere on the 矩計図): one that is in none of the
      // floor's layers is between the 大引・根太 under its boards, where the other drawings of the floor have it.
      const auto given = nlohmann::json::parse(slab->attributes.count("insulation") ? slab->attributes.at("insulation") : std::string(), nullptr, false);
      const double thick = given.is_object() && given.contains("thickness_mm") && given.at("thickness_mm").is_number() ? given.at("thickness_mm").get<double>() : 0.0;
      const std::string placement = given.is_object() ? given.value("placement", std::string()) : std::string();
      if (thick > 1.0 && (placement.empty() || placement == "fill") && insulatedLayers(document, *slab).empty()) {
        const DrawnOnce once = drawnOnce(document);
        const auto floor = once.floors.find(slab->id);
        const bool bath = floor != once.floors.end() && std::any_of(floor->second.bathAreas.begin(), floor->second.bathAreas.end(), [&](const std::vector<gp_Pnt>& a) { return inOutline(a, inside); });
        if (floor != once.floors.end() && floor->second.onMembers && !bath) {
          const double z1 = floor->second.insulationTop(thick), z0 = z1 - thick;
          gp_Trsf toLocal;
          toLocal.SetTransformation(spec.frame);
          const double end = across(wall.inner - kInside);
          const auto bay = [&](double a, double b) {
            if (b - a < 30.0) return;
            draw::Item under;  // its lower face (the boards and the timbers have the others)
            under.kind = draw::Item::Kind::Line;
            under.pen = draw::Pen::Visible;
            under.width = 0.13;
            under.points = {gp_Pnt2d(a, at(z0)), gp_Pnt2d(b, at(z0))};
            view.items.push_back(std::move(under));
            for (draw::Item& i : draw::insulationMark(gp_Pnt2d(a, at((z0 + z1) / 2)), gp_Pnt2d(b, at((z0 + z1) / 2)), thick, spec.paperScale, Modeler::insulationText(*slab)))
              view.items.push_back(std::move(i));
            if (const int pattern = draw::patternOf(draw::insulationMarkOf(Modeler::insulationText(*slab))); pattern != 0) view.hatchPatterns.insert(pattern);
          };
          double from = face;
          for (const auto& m : membersInBand(document, toLocal, z0, z1)) {
            if (m[1] <= from || m[0] >= end) continue;
            bay(from, m[0]);
            from = m[1];
          }
          bay(from, end);
        }
      }
    }
  }
  for (auto it = storeys.rbegin(); it != storeys.rend(); ++it) {
    if (!it->room) continue;
    const RoomFinish& f = it->finish;
    const auto word = [](const std::string& w) { return w.empty() ? std::string("未入力") : w; };
    // One row for each of the floor, the walls and the ceiling (on one row the words ran into the next columns).
    t.rows.push_back({"仕上げ（" + it->room->name + "・" + it->level + "）", "床：" + word(f.floor), "",
                      it->slopedHere && it->average ? "天井高 平均 " + mm(*it->average) + "（勾配天井" + (it->atFace ? "。外壁の内側の面で " + mm(*it->atFace - it->floor) : std::string()) + "）"  // lane sheeteyes2 (例題N)
                      : it->ceiling                 ? (it->openAbove ? "吹抜けの天井まで " : "天井高 ") + mm(*it->ceiling - it->floor)
                                                    : "天井高 未入力"});
    // Lane reviewfix1 (review10 §2 の 8): under a 吹抜け the height here is the void's: called 天井高 it was not the room's own
    // of the 仕上げ表 (例題K: 5,300 and 2,400); that one is said too.
    t.rows.push_back({"", "壁：" + word(f.wall), "",
                      it->openAbove && it->ceiling && f.ceilingHeight > 0 ? "仕上げ表の天井高 " + mm(f.ceilingHeight) : std::string()});
    {  // Lane sheeteyes2 (例題J・K: 155 mm on the drawing and nowhere in its table): the ceiling's insulation with it
      const auto layer = it->ceilingObject ? ceilingInsulationLayer(document, *it->ceilingObject) : std::nullopt;
      t.rows.push_back({"", "天井：" + word(it->openAbove ? it->ceilingFinish : f.ceiling), "",
                        layer && layer->thickness > 0 ? "断熱 " + Modeler::insulationText(*it->ceilingObject) + (layer->position == "beam_top" ? "（桁上）" : "") : std::string()});
    }
    if (it->ceiling) {
      // Lane structdraw (C-5): with no ceiling body (its height only from the finish), its line drawn (the 「天井」 leader
      // pointed at nothing).
      if (!it->ceilingBody) {
        draw::Item ceilingLine;
        ceilingLine.kind = draw::Item::Kind::Line;
        ceilingLine.pen = draw::Pen::Visible;
        ceilingLine.points = {gp_Pnt2d(face, at(*it->ceiling)), gp_Pnt2d(across(wall.inner - kInside), at(*it->ceiling))};
        view.items.push_back(std::move(ceilingLine));
      }
      // Lane houses2 (例題J: the 155 mm on its ceiling was nowhere on the 矩計図): the ceiling's insulation as a band with the walls'
      // zigzag, where the model has it (on the board, or on the 桁), and its words with the ceiling's.
      std::string withInsulation = "天井";
      if (const auto layer = it->ceilingObject ? ceilingInsulationLayer(document, *it->ceilingObject) : std::nullopt; layer && layer->thickness > 0) {
        withInsulation += "：" + Modeler::insulationText(*it->ceilingObject) + (layer->position == "beam_top" ? "（桁上）" : "");
        const double u0 = face, u1 = across(wall.inner - kInside), v0 = at(layer->bottom), v1 = at(layer->bottom + layer->thickness);
        draw::Item band;
        band.kind = draw::Item::Kind::Polyline;
        band.pen = draw::Pen::Visible;
        band.width = 0.13;
        band.closed = true;
        band.points = {gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)};
        view.items.push_back(std::move(band));
        for (draw::Item& i : draw::insulationMark(gp_Pnt2d(u0, (v0 + v1) / 2), gp_Pnt2d(u1, (v0 + v1) / 2), layer->thickness, spec.paperScale, Modeler::insulationText(*it->ceilingObject)))
          view.items.push_back(std::move(i));
        if (const int pattern = draw::patternOf(draw::insulationMarkOf(Modeler::insulationText(*it->ceilingObject))); pattern != 0) view.hatchPatterns.insert(pattern);
      }
      const auto code = symbols ? symbols->ceilingOf.find(it->openAbove ? it->ceilingRoom : it->room->id) : std::map<ObjectId, std::string>::const_iterator{};
      // Lane sitefix1 (B-3): further in on the construction set's: at 600 the 軒桁's words stand under the ceiling, and the
      // leader had no way down (例題G: up through the beam and the roof). A sloped one where its height was taken.
      {
        std::vector<std::string> lines;
        const std::string finish = it->openAbove ? it->ceilingFinish : f.ceiling;
        if (!finish.empty()) lines.push_back(finish);
        if (const std::size_t at = withInsulation.find("："); at != std::string::npos) lines.push_back("断熱：" + withInsulation.substr(at + std::string("：").size()));
        if (lines.empty()) lines.push_back("仕上げ 未入力");
        const double u = across(wall.inner - kInside) - 400.0;
        const double z = it->slopedHere ? slopedCeilingHere(document, *it->room, it->finish, cut.point.Translated(outward * (wall.inner - (u - face)))).value_or(*it->ceiling) : *it->ceiling;
        lists.add(gp_Pnt2d(u, at(z)), (symbols && code != symbols->ceilingOf.end() ? code->second + " 天井（" : std::string("天井（")) + it->room->name + "）", std::move(lines));
      }
    }
    if (symbols)
      if (const auto code = symbols->floorOf.find(it->room->id); code != symbols->floorOf.end())
        callout(face + 700.0, it->floor, code->second + " 床");
  }
  // Lane sheeteyes2 (例題G: a grey band 60 thick under the floor, its name on no sheet): the 防湿コンクリート cut here.
  const auto dampHere = [&](const Object& o) {
    const auto b = boxOf(document, o);
    return kindOf(o) == "foundation_damp_proof" && document.isVisible(o.id) && b && inside.X() >= b->x0 && inside.X() <= b->x1 && inside.Y() >= b->y0 && inside.Y() <= b->y1;
  };
  // Lane refbuild6: over a place dug down its own, not the usual one round it.
  const bool dug = std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& o) { return isDeepPart(o) && dampHere(o); });
  for (const Object& o : document.objects()) {
    if (!dampHere(o) || isDeepPart(o) != dug) continue;
    const auto b = boxOf(document, o);
    const bool onFill = std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& f) {  // lane houses6b (C-4)
      const auto under = kindOf(f) == "foundation_earth_fill" && document.isVisible(f.id) ? boxOf(document, f) : std::nullopt;
      return under && std::abs(under->z1 - b->z0) < 1.0 && inside.X() >= under->x0 && inside.X() <= under->x1 && inside.Y() >= under->y0 && inside.Y() <= under->y1;
    });
    t.rows.push_back({"床下", "防湿コンクリート（土間）", mm(b->z1 - b->z0), ground ? "上端：地盤面 " + std::string(b->z1 < *ground ? "-" : "+") + mm(std::abs(b->z1 - *ground)) : std::string()});
    callout(face + 1100.0, (b->z0 + b->z1) / 2, "防湿コンクリート（土間） " + mm(b->z1 - b->z0) + (onFill ? "（下は埋め戻し）" : ""));
    break;
  }
  if (const std::string type = foundationType(document); !type.empty()) {
    std::string note;
    if (baseTop && ground) note = "天端：地盤面 +" + mm(*baseTop - *ground);
    t.rows.push_back({"基礎", type, "", note});
    // Lane readfix: the sheets by the names they have in the set (an independent foundation has no section of its own).
    const std::string detail = foundationDetailTitle(document);
    t.rows.push_back({"", "寸法・配筋は基礎・土台伏図" + (detail.empty() ? std::string() : "と" + detail) + "による", "", ""});
    const std::string insulated = foundationInsulationWithScope(document);  // lane energyfix: 基礎断熱
    if (!insulated.empty()) t.rows.push_back({"", "基礎断熱（立上り）", "", insulated});
    if (baseTop && footing) {
      // Lane plainelev1: its name, its sizes and what is under it, from the top down, in the list beside the drawing.
      std::vector<std::string> lines{""};
      const std::string words = foundationWords(document, here), space = "　";
      for (std::size_t i = 0; i < words.size();)
        if (words.compare(i, space.size(), space) == 0) lines.emplace_back(), i += space.size();
        else lines.back() += words[i++];
      const std::string title = lines.front();
      lines.erase(lines.begin());
      lines.insert(lines.end(), laid.begin(), laid.end());
      lists.add(*footing, title, std::move(lines));
    } else if (baseTop) callout(core, *baseTop - 150.0, foundationWords(document, here));  // lane structdraw (C-5): with its sizes
    if (baseTop && !insulated.empty()) {  // docs/467 §5: to the insulation drawn, not to the concrete
      const gp_Pnt2d* band = nullptr;
      for (const gp_Pnt2d& p : view.stemInsulationAt)
        if (!band || std::abs(p.X() - core) < std::abs(band->X() - core)) band = &p;
      if (band) view.members.push_back({*band, "基礎断熱：" + insulated});
      else if (!foundationInsulationForEarthOnly(document)) callout(core, *baseTop - 300.0, "基礎断熱：" + insulated);
    }
  }
  lists.draw();
  // Lane sectab (例題H の 2 回目の比べ 見2): the wall named as a reader finds it (its side, by the true north when given), not
  // by the app's own name for it (「Wall 27」) or its id; a name the person gave is kept.
  std::string wallWords;
  {
    const bool ownName = !cut.wallName.empty() && !isAppDefaultName(cut.wallName);  // lane wording: 「壁 27」 or 「Wall 27」
    // Lane sheeteyes2 (例題H: 「南東側の外壁」, the 南立面図's wall on every other sheet): by the elevation it is drawn on, which
    // takes its name from the plan's sides.
    const bool upDown = std::abs(cut.outward.Y()) >= std::abs(cut.outward.X());
    const std::string side = document.settings().siteNorth ? std::string(upDown ? (cut.outward.Y() > 0 ? "北" : "南") : (cut.outward.X() > 0 ? "東" : "西")) + "立面図の側"
                                                           : std::string("図の") + (std::abs(cut.outward.Y()) >= std::abs(cut.outward.X())
                                                                                        ? (cut.outward.Y() > 0 ? "上側" : "下側")
                                                                                        : (cut.outward.X() > 0 ? "右側" : "左側"));
    wallWords = side + "の外壁" + (ownName ? "「" + cut.wallName + "」" : std::string());
  }
  t.notes = {"矩計図は、モデルを" + wallWords + "の所で切った断面" +
                 (cut.throughWindow ? "（窓を通る位置）" : "") + "。高さ・層・仕上げはモデルの値で、モデルに無い物は「未入力」か、描いていません。",
             ground ? std::string("高さは地盤面（地盤面算出表の平均地盤面、無ければ GL）から。") +
                          (eaveFromBeam ? "軒高はこの外壁の上の軒桁（敷桁）の上端（令2条1項7号、立面図・断面図と同じ取り方）、"
                                        : "軒高はこの断面の外壁の上端（屋根が載る高さ。架構の軒桁が無い時）、") +
                          "軒の出は外壁の通り芯（屋根が載る線）から、最高の高さは建物全体の値です。"
                    : std::string("地盤面（地盤面算出表、または GL のレベル）がモデルに無いので、地盤面からの高さ（軒高・最高の高さ）は書いていません。"
                                  "レベルの印の軒高は、この断面の外壁の上端（屋根が載る高さ）です。"),
             "記載事項は、国土交通省「建築工事設計図書作成基準（令和2年改定）」と同資料 (11) 矩計図 に倣っています。"};
  if (roof)
    if (std::string note = shieldedEavesNote(document); !note.empty()) t.notes.push_back(std::move(note));  // lane permitread2
  if (symbols) {  // lane sitefix1 (review8 B-3, B-4): what is not on the drawing, by name
    if (roof)
      if (std::string note = absentEavesNote(document); !note.empty()) t.notes.push_back(std::move(note));
    if (cut.throughWindow) t.notes.push_back("サッシは建具の大きさと位置だけを描いています。枠の断面・水切り・防水テープの納まりはモデルに無く、未入力です。");
  }
  return out;
}

}  // namespace

DetailDrawings detailDrawingsOf(const Document& document) {
  DetailDrawings out;
  const json all = json::parse(document.settings().drawingStyle, nullptr, false);
  if (!all.is_object() || !all.contains("detail_drawings") || !all.at("detail_drawings").is_object()) return out;
  const json& j = all.at("detail_drawings");
  if (j.contains("kanabakari") && j.at("kanabakari").is_boolean()) out.kanabakari = j.at("kanabakari").get<bool>();
  if (j.contains("kanabakari_walls") && j.at("kanabakari_walls").is_array())
    for (const auto& id : j.at("kanabakari_walls"))
      if (id.is_string()) out.kanabakariWalls.push_back(id.get<std::string>());
  if (j.contains("elevation_rooms") && j.at("elevation_rooms").is_array())
    for (const auto& id : j.at("elevation_rooms"))
      if (id.is_string()) out.elevationRooms.push_back(id.get<std::string>());
  return out;
}

std::string detailDrawingsJson(const DetailDrawings& drawings) {
  json j = json::object();
  if (!drawings.kanabakari) j["kanabakari"] = false;
  if (!drawings.kanabakariWalls.empty()) j["kanabakari_walls"] = drawings.kanabakariWalls;
  if (!drawings.elevationRooms.empty()) j["elevation_rooms"] = drawings.elevationRooms;
  return j.dump();
}

std::string detailDrawingsProblem(const Document& document, const DetailDrawings& drawings) {
  std::set<ObjectId> seen;
  for (const ObjectId& id : drawings.kanabakariWalls) {
    const Object* o = document.find(id);
    if (!o || kindOf(*o) != "wall") return "矩計図：壁が見つかりません: " + id;
    if (!Modeler::wallReferenceLine(document, *o)) return "矩計図：壁ツールで作ったまっすぐな壁を選びます: " + (o->name.empty() ? id : o->name);
    if (!seen.insert(id).second) return "矩計図：同じ壁が 2 回あります: " + (o->name.empty() ? id : o->name);
  }
  // The rooms kept before are not asked again (a room deleted since is left out when the drawings are made).
  const std::vector<ObjectId> before = detailDrawingsOf(document).elevationRooms;
  if (drawings.elevationRooms != before) return interiorElevationProblem(document, drawings.elevationRooms);
  return {};
}

void markDetailDrawings(const Document& document, draw::View& view) {
  markInteriorElevations(document, view);
  if (view.spec.kind != draw::ViewKind::Plan) return;
  const std::string& title = view.spec.title;
  const std::string plan = "平面図";
  if (title != plan && (title.size() < plan.size() + 1 || title.compare(title.size() - plan.size() - 1, plan.size() + 1, " " + plan) != 0)) return;
  const DetailDrawings asked = detailDrawingsOf(document);
  if (!asked.kanabakari || asked.kanabakariWalls.empty()) return;
  const Model m = readModel(document);
  const auto cuts = cutsOf(document, m, asked);
  const double cutZ = view.spec.frame.Location().Z();
  const double low = view.spec.depth > 0 ? cutZ - view.spec.depth : -1e300;
  const double sp = view.spec.paperScale > 0 ? view.spec.paperScale : 100.0;
  bool any = false;
  for (std::size_t i = 0; i < cuts.size(); ++i) {
    const KanabakariCut& cut = cuts[i];
    const WallLine* wall = wallOf(m, cut.wall);
    if (!wall) continue;
    // On the plans that cut a wall of this line (the storeys the 矩計図 goes through).
    const double s = gp_Vec(wall->a, cut.point).Dot(wall->along);
    const WallLine* here = nullptr;
    for (const WallLine* w : stackAt(m, *wall, s))
      if (w->z0 <= cutZ && w->z1 >= cutZ && w->z0 >= low - 1.0) here = w;
    if (!here) continue;
    const gp_Vec2d out(cut.outward.X(), cut.outward.Y());
    const gp_Vec2d look(out.Y(), -out.X());  // the way the 矩計図 is seen: the outside on its left (Z x inward)
    const gp_Pnt2d at(cut.point.X(), cut.point.Y());
    const gp_Pnt2d ends[2] = {at.Translated(out * (here->outer + 600.0)), at.Translated(out * (here->inner - kInside))};
    for (int e = 0; e < 2; ++e) {
      const gp_Vec2d inwards = e == 0 ? -out : out;  // from this end towards the other
      draw::Item stub;
      stub.kind = draw::Item::Kind::Line;
      stub.pen = draw::Pen::Cut;
      stub.points = {ends[e], ends[e].Translated(inwards * (4.0 * sp))};
      view.items.push_back(stub);
      const gp_Pnt2d tip = ends[e].Translated(look * (5.0 * sp));
      draw::Item shaft = stub;
      shaft.points = {ends[e], tip};
      view.items.push_back(shaft);
      draw::Item arrow;
      arrow.kind = draw::Item::Kind::Fill;
      arrow.pen = draw::Pen::Text;
      arrow.closed = true;
      arrow.points = {tip.Translated(look * (2.5 * sp)), tip.Translated(out * (1.5 * sp)), tip.Translated(out * (-1.5 * sp))};
      view.items.push_back(arrow);
    }
    // Its name beyond the outer end.
    const std::string name = cuts.size() > 1 ? "矩計図 " + std::to_string(i + 1) : "矩計図";
    const double beyond = (std::abs(out.X()) * 9.0 + std::abs(out.Y()) * 3.5) * sp;
    view.items.push_back(textItem(ends[0].Translated(out * beyond), name, 2.5));
    any = true;
  }
  if (any) view.calculationNotes.push_back("太い短線と矢印：矩計図の切断位置（矢印は見る向き。短線から短線までを描く）");
}

void markDetailCuts(const Document& document, draw::View& view) {
  const DetailDrawings asked = detailDrawingsOf(document);
  if (!asked.kanabakari) return;
  const Model m = readModel(document);
  const auto cuts = cutsOf(document, m, asked);
  const double cutZ = view.spec.frame.Location().Z();
  const double low = view.spec.depth > 0 ? cutZ - view.spec.depth : -1e300;
  const double sp = view.spec.paperScale > 0 ? view.spec.paperScale : 50.0;
  for (std::size_t i = 0; i < cuts.size(); ++i) {
    const WallLine* wall = wallOf(m, cuts[i].wall);
    if (!wall) continue;
    const auto stack = stackAt(m, *wall, gp_Vec(wall->a, cuts[i].point).Dot(wall->along));
    if (std::none_of(stack.begin(), stack.end(), [&](const WallLine* w) { return w->z0 <= cutZ && w->z1 >= cutZ && w->z0 >= low - 1.0; })) continue;
    draw::View::CutLine mark;
    mark.point = gp_Pnt2d(cuts[i].point.X(), cuts[i].point.Y());
    mark.along = gp_Dir2d(cuts[i].outward.X(), cuts[i].outward.Y());
    mark.look = gp_Dir2d(mark.along.Y(), -mark.along.X());  // the outside on the 矩計図's left
    mark.label = cuts.size() > 1 ? "矩計図 " + std::to_string(i + 1) : "矩計図";
    mark.ends = 2;
    // Beside a section's mark: the section's cut and this one are told apart by 12 mm at least (this one stands further out).
    for (const draw::View::CutLine& c : view.cuts) {
      if (c.ends != 1 || std::abs(c.along.X() * mark.along.X() + c.along.Y() * mark.along.Y()) < 0.99) continue;
      const gp_Vec2d side(-mark.along.Y(), mark.along.X());
      const double off = gp_Vec2d(c.point, mark.point).Dot(side);
      if (std::abs(off) < 12.0 * sp) mark.ends = 3;
    }
    view.cuts.push_back(mark);
  }
}

std::vector<KanabakariCut> kanabakariCuts(const Document& document) {
  const Model m = readModel(document);
  return cutsOf(document, m, detailDrawingsOf(document));
}

std::vector<KanabakariCut> kanabakariCandidates(const Document& document) {
  const Model m = readModel(document);
  std::vector<const WallLine*> outer;
  for (const WallLine& w : m.walls)
    if (w.isOuter) outer.push_back(&w);
  std::stable_sort(outer.begin(), outer.end(), [&](const WallLine* a, const WallLine* b) { return score(document, m, *a) > score(document, m, *b); });
  std::vector<KanabakariCut> out;
  for (const WallLine* w : outer) out.push_back(cutOf(document, m, *w, false));
  return out;
}

std::vector<std::pair<ObjectId, std::string>> kanabakariUndecided(const Document& document) {
  std::vector<std::pair<ObjectId, std::string>> out;
  for (const WallLine& w : readModel(document).walls)
    if (w.undecided) out.emplace_back(w.object->id, w.object->name);
  return out;
}

std::vector<KanabakariDrawing> kanabakariDrawings(const Document& document, const std::string& paper, bool symbols) {
  const BuildUps codes = symbols ? buildUps(document) : BuildUps{};
  std::vector<KanabakariDrawing> out;
  const Model m = readModel(document);
  const auto cuts = cutsOf(document, m, detailDrawingsOf(document));
  for (std::size_t i = 0; i < cuts.size(); ++i) {
    const std::string name = cuts.size() > 1 ? "矩計図 " + std::to_string(i + 1) : "矩計図";
    // Lane ownerans1 (the owner's answer 2026-12-16: 「慣習に則って」): a 矩計図 is drawn at 1:30 (the usual 1:20〜1:30;
    // 1:50 is a 断面図's scale, and before this one that did not fit with its table fell to it). When the drawing and its
    // table do not fit the paper together, the table goes on a sheet of its own after it (the drawing stays 1:30).
    // The drawing that does not fit by itself either goes on the next larger paper that holds it (never made smaller,
    // as the framing plans), told in its notes.
    KanabakariDrawing drawing = drawingOf(document, m, cuts[i], name, 30.0, symbols ? &codes : nullptr);
    if (symbols) {
      drawing.table.rows.clear();
      for (std::string& n : drawing.table.notes) drawing.view.calculationNotes.push_back(std::move(n));
      drawing.table.notes.clear();
      if (!codes.list.empty())
        drawing.view.calculationNotes.push_back("R・W・FS・FF・C と数字は部位の構成の記号です。中身は「部位の構成表」を見ます。");
    }
    if (paper != "auto") {
      draw::SheetSpec sheet;
      sheet.scale = 30.0;
      sheet.paper = paper;
      const auto laid = draw::layoutSheetWithTables(drawing.view, drawing.table.rows.empty() ? std::vector<draw::Table>{} : std::vector<draw::Table>{drawing.table}, sheet);
      drawing.tableApart = !laid || laid->overflows;
      if (drawing.tableApart) {
        // (none with symbols) the notes say how the drawing was cut and measured: they stay with the drawing
        for (std::string& n : drawing.table.notes) drawing.view.calculationNotes.push_back(std::move(n));
        drawing.table.notes.clear();
        const auto alone = draw::layoutSheetWithTables(drawing.view, {}, sheet);
        if (!alone || alone->overflows) {
          static const char* const papers[] = {"A4", "A3", "A2", "A1"};
          bool past = false;
          for (const char* larger : papers) {
            if (past) {
              sheet.paper = larger;
              const auto there = draw::layoutSheetWithTables(drawing.view, {}, sheet);
              if (there && !there->overflows) {
                drawing.paper = larger;
                drawing.view.calculationNotes.push_back("矩計図は慣習の縮尺（1:20〜1:30）の 1:30 のまま描くため、" + std::string(larger) +
                                                        " の紙にしています（" + paper + " には入りません）");
                break;
              }
            }
            past = past || paper == larger;
          }
        }
      }
    }
    out.push_back(std::move(drawing));
  }
  return out;
}

}  // namespace sbr::doc
