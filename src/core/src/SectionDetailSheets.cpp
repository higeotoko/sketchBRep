// The construction set's sections (SectionDetailSheets.h).
#include "sbr/doc/AtticVent.h"  // lane housefix2
#include "FitoutMarks.h"  // lane fitout1
#include "sbr/doc/SectionDetailSheets.h"

#include "GroundWork.h"
#include "ThicknessText.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <Bnd_Box.hxx>
#include <GeomAbs_CurveType.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <gp_Pln.hxx>

#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SlopedCeiling.h"
#include "sbr/doc/StairWork.h"
#include "sbr/doc/WorkHeights.h"

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

// What a plane cuts of one object, in the plane's own coordinates (the view's when the plane is the view's frame).
struct Outline {
  const Object* object = nullptr;
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> sides;
  double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
  bool empty() const { return sides.empty(); }

  // The solid's parts along the line u = at (upright) or v = at: from, to; lowest first.
  std::vector<std::pair<double, double>> along(bool upright, double at) const {
    std::vector<double> hits;
    for (const auto& [p, q] : sides) {
      const double a = upright ? p.X() : p.Y(), b = upright ? q.X() : q.Y();
      if ((a > at) == (b > at)) continue;
      const double c = upright ? p.Y() : p.X(), d = upright ? q.Y() : q.X();
      hits.push_back(c + (d - c) * (at - a) / (b - a));
    }
    std::sort(hits.begin(), hits.end());
    std::vector<std::pair<double, double>> out;
    for (std::size_t k = 0; k + 1 < hits.size(); k += 2) {
      if (hits[k + 1] - hits[k] < 0.5) continue;
      if (!out.empty() && hits[k] - out.back().second < 0.5) out.back().second = hits[k + 1];  // two solids that meet
      else out.push_back({hits[k], hits[k + 1]});
    }
    return out;
  }
};

Outline outlineOf(const Document& document, const Object& o, const gp_Ax3& frame) {
  Outline out;
  out.object = &o;
  const Bnd_Box box = document.worldBounds(o);
  if (box.IsVoid()) return out;
  double x0, y0, z0, x1, y1, z1;
  box.Get(x0, y0, z0, x1, y1, z1);
  double lo = 1e300, hi = -1e300;
  for (const double x : {x0, x1})
    for (const double y : {y0, y1})
      for (const double z : {z0, z1}) {
        const double d = gp_Vec(frame.Location(), gp_Pnt(x, y, z)).Dot(gp_Vec(frame.Direction()));
        lo = std::min(lo, d), hi = std::max(hi, d);
      }
  if (lo > 0 || hi < 0) return out;
  try {
    // The arguments stay as they are (CLAUDE.md: the model's shapes are shared).
    BRepAlgoAPI_Section cut;
    cut.Init1(document.worldShape(o));
    cut.Init2(gp_Pln(frame));
    cut.SetNonDestructive(true);
    cut.Approximation(false);
    cut.ComputePCurveOn1(false);
    cut.ComputePCurveOn2(false);
    cut.Build();
    if (!cut.IsDone()) return out;
    for (TopExp_Explorer e(cut.Shape(), TopAbs_EDGE); e.More(); e.Next()) {
      const BRepAdaptor_Curve curve(TopoDS::Edge(e.Current()));
      const int steps = curve.GetType() == GeomAbs_Line ? 1 : 12;
      std::optional<gp_Pnt2d> last;
      for (int k = 0; k <= steps; ++k) {
        const gp_Vec d(frame.Location(), curve.Value(curve.FirstParameter() + (curve.LastParameter() - curve.FirstParameter()) * k / steps));
        const gp_Pnt2d p(d.Dot(gp_Vec(frame.XDirection())), d.Dot(gp_Vec(frame.YDirection())));
        out.u0 = std::min(out.u0, p.X()), out.v0 = std::min(out.v0, p.Y());
        out.u1 = std::max(out.u1, p.X()), out.v1 = std::max(out.v1, p.Y());
        if (last) out.sides.push_back({*last, p});
        last = p;
      }
    }
  } catch (const Standard_Failure&) {
    out.sides.clear();
  }
  return out;
}

// The height of a line drawn within `reach` of (u, v), nearest it: a leader points at something that is there. `cutOnly`: a
// line of what is cut, not of what is seen behind (the floor past a stairwell).
std::optional<double> drawnAt(const draw::View& view, double u, double v, double reach, bool cutOnly) {
  std::optional<double> best;
  const auto side = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
    if ((a.X() > u) == (b.X() > u)) return;
    const double y = a.Y() + (b.Y() - a.Y()) * (u - a.X()) / (b.X() - a.X());
    if (std::abs(y - v) <= reach && (!best || std::abs(y - v) < std::abs(*best - v))) best = y;
  };
  for (const Item& i : view.items) {
    if (i.pen != Pen::Cut && (cutOnly || i.pen != Pen::Visible)) continue;
    if (i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline) continue;
    for (std::size_t k = 0; k + 1 < i.points.size(); ++k) side(i.points[k], i.points[k + 1]);
    if (i.closed && i.points.size() > 2) side(i.points.back(), i.points.front());
  }
  return best;
}

// The words of a part that no symbol says, when the model has it under its own name.
std::string namedPart(const Object& o) {
  const std::string kind = attr(o, "kind");
  if (kind == "roof_flashing") return "雨押え";
  if (kind == "canopy") return "庇";
  if (kind == "balcony") return "バルコニー";
  if (kind == "foundation_damp_proof") return "防湿コンクリート（土間）";  // lane drawreview5: with its thickness where it is written
  if (isRoofPartKind(kind)) return roofPartWord(kind);  // docs/lanes/roofparts1.md
  static const char* const words[] = {"棟換気", "換気棟", "軒裏換気", "軒換気", "軒先換気", "鼻隠し", "破風", "軒樋", "雨樋", "笠木", "広小舞", "水切り", "軒天"};
  for (const char* w : words)
    if (o.name.find(w) != std::string::npos) return w;
  return {};
}

struct RoomCut {
  const RoomInfo* room = nullptr;
  double u0 = 0, u1 = 0, floor = 0;  // `floor`: on the view
  gp_Pnt a, b;                       // world, on the outline at u0 and u1
  std::optional<double> height;      // the ceiling's, from the floor
  std::optional<SlopedCeiling> slope;
};

std::vector<RoomCut> roomsCut(const Document& document, const std::vector<RoomInfo>& rooms, const gp_Ax3& frame) {
  std::vector<RoomCut> out;
  std::map<std::string, const RoomRow*> rows;
  const RoomSchedule schedule = roomSchedule(document);
  for (const RoomRow& r : schedule.rows) rows[r.id] = &r;
  const auto depth = [&](const gp_Pnt& p) { return gp_Vec(frame.Location(), p).Dot(gp_Vec(frame.Direction())); };
  const auto across = [&](const gp_Pnt& p) { return gp_Vec(frame.Location(), p).Dot(gp_Vec(frame.XDirection())); };
  for (const RoomInfo& room : rooms) {
    if (!room.closed || !room.problem.empty() || !document.isVisible(room.id)) continue;
    const auto row = rows.find(room.id);
    if (row == rows.end()) continue;
    double floor = room.at.Z();
    for (const FloorLevel& l : document.settings().levels)
      if (!row->second->level.empty() && l.name == row->second->level) floor = l.elevation;
    if (row->second->floorOffset) floor += *row->second->floorOffset;
    const std::vector<gp_Pnt>& outline = room.innerKnown && room.inner.size() >= 3 ? room.inner : room.centre;
    std::vector<std::pair<double, gp_Pnt>> crossings;
    for (std::size_t i = 0; i < outline.size(); ++i) {
      const gp_Pnt &a = outline[i], &b = outline[(i + 1) % outline.size()];
      const double da = depth(a), db = depth(b);
      if ((da > 0) == (db > 0)) continue;
      const double t = da / (da - db);
      const gp_Pnt at(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t, floor);
      crossings.push_back({across(at), at});
    }
    std::sort(crossings.begin(), crossings.end(), [](const auto& l, const auto& m) { return l.first < m.first; });
    for (std::size_t k = 0; k + 1 < crossings.size(); k += 2) {
      if (crossings[k + 1].first - crossings[k].first < 600.0) continue;
      RoomCut c;
      c.room = &room;
      c.u0 = crossings[k].first, c.u1 = crossings[k + 1].first;
      c.a = crossings[k].second, c.b = crossings[k + 1].second;
      c.floor = gp_Vec(frame.Location(), c.a).Dot(gp_Vec(frame.YDirection()));
      if (!row->second->noCeiling && row->second->ceilingHeight > 0) c.height = row->second->ceilingHeight;
      if (row->second->ceilingSloped) c.slope = slopedCeilingOfRoom(document, room.id);
      out.push_back(std::move(c));
    }
  }
  return out;
}

Item words(const gp_Pnt2d& at, const std::string& text, double height, int hAlign, int vAlign) {
  Item i;
  i.kind = Item::Kind::Text;
  i.pen = Pen::Text;
  i.points = {at};
  i.text = text;
  i.height = height;
  i.hAlign = hAlign;
  i.vAlign = vAlign;
  return i;
}
Item segment(Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  return i;
}
}  // namespace

std::string sectionDetailTitle(const std::string& section) {
  const std::string was = "断面図", now = "断面詳細図";
  const auto at = section.rfind(was);
  return at == std::string::npos ? section + " " + now : section.substr(0, at) + now + section.substr(at + was.size());
}

std::vector<draw::View::MemberMark> cutBraceMarks(const Document& document, const gp_Ax3& frame) {
  std::vector<draw::View::MemberMark> out;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if ((kind != "brace" && kind != "panel_blocking") || o.isContainer() || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const Outline cut = outlineOf(document, o, frame);
    if (cut.empty() || cut.u1 - cut.u0 > 300.0) continue;  // wider: it runs along the cut
    std::string words = kind == "brace" ? "筋かい" : "受け材";
    if (const auto* member = std::get_if<LinearMember>(&o.recipe.base)) {
      char size[48];
      std::snprintf(size, sizeof size, " %g×%g", std::round(member->section.width * 10) / 10, std::round(member->section.depth * 10) / 10);
      words += size;
    }
    out.push_back({gp_Pnt2d((cut.u0 + cut.u1) / 2, (cut.v0 + cut.v1) / 2), words});
  }
  return out;
}

std::vector<draw::View::MemberMark> sectionDetailMarks(const Document& document, const draw::View& view) {
  std::vector<draw::View::MemberMark> out;
  const gp_Ax3& frame = view.spec.frame;
  const BuildUps codes = buildUps(document);
  std::map<std::string, std::string> partOf;
  for (const BuildUp& b : codes.list) partOf[b.code] = b.part;
  const std::vector<RoomInfo> rooms = Modeler::roomsIn(document);
  const std::vector<RoomCut> cut = roomsCut(document, rooms, frame);
  const auto point = [&](double u, double v, const std::string& text) { out.push_back({gp_Pnt2d(u, v), text}); };

  std::vector<Outline> outlines;
  for (const Object& o : document.objects()) {
    if (o.isContainer() || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    if (!codes.ofObject.count(o.id) && namedPart(o).empty() && attr(o, "sill_skirt").empty()) continue;
    Outline one = outlineOf(document, o, frame);
    if (!one.empty()) outlines.push_back(std::move(one));
  }
  double middle = 0.0;
  {
    double lo = 1e300, hi = -1e300;
    for (const Outline& o : outlines) lo = std::min(lo, o.u0), hi = std::max(hi, o.u1);
    middle = (lo + hi) / 2;
  }
  // The roofs, the walls and the floors' structures: each outer wall and roof cut, an inner wall and a floor once for its
  // symbol and storey.
  std::set<std::pair<std::string, long long>> told;
  for (const Outline& o : outlines) {
    const auto code = codes.ofObject.find(o.object->id);
    if (code == codes.ofObject.end()) continue;
    const std::string kind = attr(*o.object, "kind");
    if (kind == "roof") {
      for (const double f : {0.28, 0.35, 0.72, 0.6, 0.15, 0.85}) {
        const double u = o.u0 + (o.u1 - o.u0) * f;
        const auto parts = o.along(true, u);
        if (parts.empty()) continue;
        point(u, (parts.back().first + parts.back().second) / 2, code->second);
        break;
      }
    } else if (kind == "wall") {
      const bool outer = partOf[code->second] == "外壁";
      const auto key = std::make_pair(code->second, std::llround(o.v0 / 1500.0));
      if (!outer && told.count(key)) continue;
      std::optional<gp_Pnt2d> best;
      double narrowest = 700.0;  // wider: the wall runs along the cut there
      for (const double f : {0.62, 0.7, 0.55, 0.8, 0.45, 0.3, 0.9, 0.15, 0.05}) {
        const double v = o.v0 + (o.v1 - o.v0) * f + 0.37;
        for (const auto& [from, to] : o.along(false, v))
          if (to - from < narrowest - 1.0) narrowest = to - from, best = gp_Pnt2d((from + to) / 2, v);
        if (best && narrowest < 350.0) break;  // the wall across the cut, by its middle (not its thinner foot)
      }
      if (!best) continue;
      point(best->X(), best->Y(), code->second);
      if (!outer) told.insert(key);
    } else {
      const auto key = std::make_pair(code->second, std::llround(o.v1 / 300.0));
      if (told.count(key)) continue;
      std::pair<double, double> longest{0, 0};
      for (const auto& run : o.along(false, (o.v0 + o.v1) / 2 + 0.37))
        if (run.second - run.first > longest.second - longest.first) longest = run;
      if (longest.second - longest.first < 300.0) continue;
      const double u = longest.first + (longest.second - longest.first) * 0.55 + 0.37;
      const auto parts = o.along(true, u);
      if (parts.empty()) continue;
      point(u, (parts.back().first + parts.back().second) / 2, code->second);
      told.insert(key);
    }
  }
  // The rooms' floor finishes and ceilings, where their lines are drawn.
  for (const RoomCut& r : cut) {
    if (const auto code = codes.floorOf.find(r.room->id); code != codes.floorOf.end())
      for (const double f : {0.32, 0.42, 0.22, 0.62, 0.8, 0.12}) {
        const double u = r.u0 + (r.u1 - r.u0) * f + 0.37;
        const auto v = drawnAt(view, u, r.floor, 40.0, true);
        if (!v) continue;
        point(u, *v, code->second);
        break;
      }
    if (const auto code = codes.ceilingOf.find(r.room->id); code != codes.ceilingOf.end() && r.height)
      for (const double f : {0.7, 0.6, 0.8, 0.4, 0.25, 0.9, 0.1}) {
        const double u = r.u0 + (r.u1 - r.u0) * f + 0.37;
        double v = r.floor + *r.height;
        if (r.slope) {
          const auto z = slopedCeilingZ(*r.slope, r.a.X() + (r.b.X() - r.a.X()) * f, r.a.Y() + (r.b.Y() - r.a.Y()) * f);
          if (!z) continue;
          v = gp_Vec(frame.Location(), gp_Pnt(r.a.X(), r.a.Y(), *z)).Dot(gp_Vec(frame.YDirection()));
        }
        const auto drawn = drawnAt(view, u, v, 40.0, false);
        if (!drawn) continue;
        point(u, *drawn, code->second);
        break;
      }
  }
  // What no symbol says, in words: only what the model has at the cut.
  std::vector<gp_Pnt2d> skirts;
  for (const Outline& o : outlines) {
    if (codes.ofObject.count(o.object->id) == 0)
      if (const std::string name = namedPart(*o.object); attr(*o.object, "kind") == "foundation_damp_proof") {
        // Lane drawreview5: the stems part it: in the middle of its widest run.
        const auto runs = o.along(false, (o.v0 + o.v1) / 2);
        const auto widest = std::max_element(runs.begin(), runs.end(), [](const auto& a, const auto& b) { return a.second - a.first < b.second - b.first; });
        if (widest != runs.end())
{
          // Lane houses6b (C-4): the fill under it is cut in the same grey as the concrete round it: told in words.
          const bool onFill = std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& f) {
            if (attr(f, "kind") != "foundation_earth_fill" || f.shape.IsNull() || !document.isVisible(f.id)) return false;
            const Bnd_Box fill = document.worldBounds(f), slab = document.worldBounds(*o.object);
            return !fill.IsVoid() && !slab.IsVoid() && std::abs(fill.CornerMax().Z() - slab.CornerMin().Z()) < 1.0 && !outlineOf(document, f, frame).empty();
          });
          point((widest->first + widest->second) / 2, (o.v0 + o.v1) / 2, name + " " + thicknessText(o.v1 - o.v0) + (onFill ? "（下は埋め戻し）" : ""));
        }
      } else if (!name.empty()) {
        const double u = (o.u0 + o.u1) / 2 + 0.37;
        const auto parts = o.along(true, u);
        if (!parts.empty()) point(u, (parts.back().first + parts.back().second) / 2, name);
      }
    if (attr(*o.object, "sill_skirt").empty()) continue;
    // The wall's 水切り: its foot stands out past the layers over it.
    const auto foot = o.along(false, o.v0 + 10.0), over = o.along(false, o.v0 + 50.0);
    if (foot.empty() || over.empty()) continue;
    const bool left = foot.front().first < middle;
    const double out_ = left ? foot.front().first : foot.back().second, face = left ? over.front().first : over.back().second;
    if ((left ? face - out_ : out_ - face) > 10.0) skirts.push_back(gp_Pnt2d(left ? out_ + 4.0 : out_ - 4.0, o.v0 + 15.0));
  }
  // The 水切り on both sides; with the foundation's insulation to name too, one on each side (their leaders would cross).
  if (!view.stemInsulationAt.empty()) {
    const gp_Pnt2d stem = view.stemInsulationAt.front();
    out.push_back({stem, "基礎断熱"});
    const auto farthest = std::max_element(skirts.begin(), skirts.end(), [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
      return std::abs(a.X() - stem.X()) < std::abs(b.X() - stem.X());
    });
    if (farthest != skirts.end()) skirts = {gp_Pnt2d(*farthest)};
  }
  for (const gp_Pnt2d& p : skirts) point(p.X(), p.Y(), "水切り");
  for (auto& brace : cutBraceMarks(document, frame)) out.push_back(std::move(brace));
  return out;
}

std::vector<Item> sectionKeyPlan(const Document& document, const draw::ViewSpec& section, const std::string& label,
                                 std::optional<double> onFloor) {
  std::vector<Item> out;
  // The lowest storey the walls stand on; or the storey the caller tells (a balcony's: base499, 例題H showed the 1FL's plan).
  double foot = 1e300;
  std::vector<const Object*> walls;
  for (const Object& o : document.objects())
    if (attr(o, "kind") == "wall" && !o.shape.IsNull() && document.isVisible(o.id)) {
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      walls.push_back(&o);
      foot = std::min(foot, b.CornerMin().Z());
    }
  if (walls.empty()) return out;
  if (onFloor) foot = *onFloor;
  std::string storey;
  double floor = foot, nearest = 1e300;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name) && std::abs(l.elevation - foot) < std::min(nearest, 900.0))
      nearest = std::abs(l.elevation - foot), floor = l.elevation, storey = levelLabel(document, l.name);
  const gp_Ax3 level(gp_Pnt(0, 0, floor + 1100.0), gp::DZ(), gp::DX());
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> sides;
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const Object* o : walls) {
    const Outline cut = outlineOf(document, *o, level);
    if (cut.empty()) continue;
    sides.insert(sides.end(), cut.sides.begin(), cut.sides.end());
    x0 = std::min(x0, cut.u0), y0 = std::min(y0, cut.v0), x1 = std::max(x1, cut.u1), y1 = std::max(y1, cut.v1);
  }
  if (sides.empty() || x1 - x0 < 1.0 || y1 - y0 < 1.0) return out;
  const double k = 24.0 / std::max(x1 - x0, y1 - y0);  // paper mm per mm
  // The cut's line through the plan, past the walls on both sides.
  const gp_Pnt at = section.frame.Location();
  const gp_Dir xd = section.frame.XDirection(), n = section.frame.Direction();
  const gp_Vec2d along(xd.X(), xd.Y()), look(-n.X(), -n.Y());
  double from = 1e300, to = -1e300;
  for (const double x : {x0, x1})
    for (const double y : {y0, y1}) {
      const double t = gp_Vec2d(x - at.X(), y - at.Y()).Dot(along);
      from = std::min(from, t), to = std::max(to, t);
    }
  // A skewed cut leaves the box before its corners' reach: kept to where it is over the plan, 3 mm out.
  for (const bool inX : {true, false}) {
    const double d = inX ? along.X() : along.Y(), p = inX ? at.X() : at.Y(), lo = inX ? x0 : y0, hi = inX ? x1 : y1;
    if (std::abs(d) < 1e-9) continue;
    from = std::max(from, std::min((lo - p) / d, (hi - p) / d)), to = std::min(to, std::max((lo - p) / d, (hi - p) / d));
  }
  if (from >= to) return out;
  from -= 2.5 / k, to += 2.5 / k;
  std::vector<gp_Pnt2d> ends;
  for (const double t : {from, to}) ends.push_back(gp_Pnt2d(at.X(), at.Y()).Translated(along * t));
  // The drawing's right and top edges, with the letters round it, at the heading's.
  const double margin = 6.5;  // paper mm round the walls for the arrows and the letters
  const auto place = [&](const gp_Pnt2d& p) { return gp_Pnt2d((p.X() - x1) * k - margin, (p.Y() - y1) * k - 4.5 - margin); };
  for (const auto& [a, b] : sides) out.push_back(segment(Pen::Visible, place(a), place(b)));
  const gp_Pnt2d a = place(ends[0]), b = place(ends[1]);
  Item line = segment(Pen::Visible, a, b);
  line.dash = 1;  // the cut's line
  out.push_back(line);
  for (const bool first : {true, false}) {
    const gp_Pnt2d& p = first ? a : b;
    const gp_Vec2d in = along * (first ? 1.0 : -1.0);
    out.push_back(segment(Pen::Cut, p, p.Translated(in * 1.8)));
    const gp_Pnt2d tip = p.Translated(look * 3.0);
    out.push_back(segment(Pen::Visible, p, tip));
    Item head;
    head.kind = Item::Kind::Fill;
    head.pen = Pen::Text;
    head.points = {tip, tip.Translated(look * -1.6 + along * 0.6), tip.Translated(look * -1.6 + along * -0.6)};
    out.push_back(std::move(head));
    out.push_back(words(p.Translated(in * -1.9), label, 2.5, 1, 1));
  }
  out.push_back(words(gp_Pnt2d(0, -2.8), "キープラン" + (storey.empty() ? std::string() : "（" + storey + "）"), 2.5, 2, 0));
  return out;
}

SectionDetailDrawing sectionDetailDrawing(const Document& document, const draw::ViewSpec& section, const std::string& label, const std::string& paper) {
  SectionDetailDrawing out;
  out.name = sectionDetailTitle(section.title);
  const auto keyPlan = sectionKeyPlan(document, section, label);
  const auto made = [&](double scale) {
    draw::ViewSpec spec = section;
    spec.title = out.name;
    spec.withoutSite = true;
    spec.forWork = true;  // lane sitefix1
    spec.paperScale = spec.hatchScale = scale;
    auto view = draw::makeView(document, spec);
    if (!view) {
      out.problem = view.error();
      return false;
    }
    out.scale = scale;
    out.view = std::move(*view);
    out.view.keyPlan = keyPlan;
    addFoundationDepth(document, out.view);  // lane refcompare3
    out.view.members = sectionDetailMarks(document, out.view);
    addSectionGuards(document, out.view);  // lane fitout1
    // The leaders' black dots.
    for (const auto& m : out.view.members) {
      Item dot;
      dot.kind = Item::Kind::Fill;
      dot.pen = Pen::Text;
      for (int k = 0; k < 16; ++k) {
        const double a = k * std::acos(-1.0) / 8;
        dot.points.push_back(gp_Pnt2d(m.at.X() + 0.5 * scale * std::cos(a), m.at.Y() + 0.5 * scale * std::sin(a)));
      }
      out.view.items.push_back(std::move(dot));
    }
    addSectionStairs(document, scale, out.view);  // lane sitefix3 (B-13)
    if (const auto attic = atticVentOf(document)) out.view.calculationNotes.push_back("小屋裏換気：" + attic->words);  // lane housefix2
    if (std::string note = groundUnderNote(document); !note.empty()) out.view.calculationNotes.push_back(std::move(note));  // lane detailrest1
    if (!out.view.members.empty())
      out.view.calculationNotes.push_back("R 屋根・W 壁・FS 床の構造・FF 床の仕上げ・C 天井の記号の中身は「部位の構成表」を見ます。");
    return true;
  };
  const auto fits = [&](const std::string& on) {
    draw::SheetSpec sheet;
    sheet.scale = out.scale;
    sheet.paper = on;
    sheet.title.drawing = out.name;
    const auto laid = draw::layoutSheetWithTables(out.view, {}, sheet);
    return laid && !laid->overflows;
  };
  if (!made(50.0) || paper == "auto" || fits(paper)) return out;
  if (!made(60.0)) return out;
  out.view.calculationNotes.push_back("1:50 では " + paper + " に入らないため、1:60 で描いています。");
  if (fits(paper)) return out;
  bool past = false;
  for (const char* larger : {"A4", "A3", "A2", "A1"}) {
    if (past)
      for (const double scale : {50.0, 60.0}) {
        if (!made(scale)) return out;
        if (!fits(larger)) continue;
        out.paper = larger;
        out.view.calculationNotes.push_back("1:60 でも " + paper + " に入らないため、" + larger + " の紙にしています。");
        return out;
      }
    past = past || paper == larger;
  }
  return out;
}
}  // namespace sbr::doc
