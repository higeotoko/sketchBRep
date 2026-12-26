// Lane exterior1: the construction set's 部分詳細図. See PartialDetails.h.
#include "sbr/doc/FoundationDeep.h"  // lane refbuild6
#include "sbr/doc/DrawnOnce.h"  // lane housefix1
#include "sbr/doc/PartialDetails.h"
#include "sbr/doc/CeilingHeight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <tuple>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <Bnd_Box.hxx>
#include <GeomAbs_CurveType.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <gp_Pln.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionRoofParts.h"  // lane roofparts1
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/FoundationInsulation.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetailSheets.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SheetAgreement.h"

#include "GroundWork.h"
#include "ThicknessText.h"

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;
using nlohmann::json;

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
std::string mm(double v) {
  std::string d = std::to_string(std::llround(std::abs(v)));
  for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return (std::llround(v) < 0 ? "-" : "") + d;
}
std::string signedMm(double v) { return (std::llround(v) > 0 ? "+" : std::llround(v) == 0 ? "±" : "") + mm(v); }

struct Box {
  double x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
};
std::optional<Box> boxOf(const Document& document, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = document.worldBounds(o);
  if (b.IsVoid()) return std::nullopt;
  Box out;
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}
// The box's reach along a direction of the plan, from a point: least, most.
std::pair<double, double> reachOf(const Box& b, const gp_Pnt& from, const gp_Vec& dir) {
  double lo = 1e300, hi = -1e300;
  for (const double x : {b.x0, b.x1})
    for (const double y : {b.y0, b.y1}) {
      const double d = (x - from.X()) * dir.X() + (y - from.Y()) * dir.Y();
      lo = std::min(lo, d), hi = std::max(hi, d);
    }
  return {lo, hi};
}

// What a view's plane cuts of one object, in the view's own coordinates.
struct Outline {
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> sides;
  // The solid's parts along the line u = at (upright) or v = at, lowest first.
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
      if (!out.empty() && hits[k] - out.back().second < 0.5) out.back().second = hits[k + 1];
      else out.push_back({hits[k], hits[k + 1]});
    }
    return out;
  }
};
Outline outlineOf(const Document& document, const Object& o, const gp_Ax3& frame) {
  Outline out;
  try {
    BRepAlgoAPI_Section cut;  // the arguments stay as they are (CLAUDE.md: the model's shapes are shared)
    TopoDS_Shape shape = document.worldShape(o);
    if (attr(o, "kind") == "slab") {  // lane housefix1: as the sections draw it, not under a unit bath
      const DrawnOnce once = drawnOnce(document);
      if (const auto floor = once.floors.find(o.id); floor != once.floors.end()) shape = floor->second.open;
    }
    cut.Init1(shape);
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
        if (last) out.sides.push_back({*last, p});
        last = p;
      }
    }
  } catch (const Standard_Failure&) {
    out.sides.clear();
  }
  return out;
}

Item lineOf(Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  Item i;
  i.pen = pen;
  i.points = {a, b};
  return i;
}
Item wordsOf(const gp_Pnt2d& at, const std::string& text, double height, int hAlign) {
  Item i;
  i.kind = Item::Kind::Text;
  i.pen = Pen::Text;
  i.points = {at};
  i.text = text;
  i.height = height;
  i.hAlign = hAlign;
  i.vAlign = 1;
  return i;
}
Item dotOf(const gp_Pnt2d& at, double radius) {
  Item i;
  i.kind = Item::Kind::Fill;
  i.pen = Pen::Text;
  for (int k = 0; k < 12; ++k) i.points.push_back(at.Translated(gp_Vec2d(radius * std::cos(k * M_PI / 6), radius * std::sin(k * M_PI / 6))));
  return i;
}

// An outer wall, as a 矩計図 cuts it: `at` on its line, `in` the way in.
struct Wall {
  const Object* object = nullptr;
  gp_Pnt a, b, at;
  gp_Vec along, in;
  double length = 0, z0 = 0, z1 = 0;
  double outer = 0, inner = 0;  // its faces from its line, the way in: + (outer < inner)
};

struct Details {
  const Document& document;
  BuildUps codes;
  std::vector<RoomInfo> rooms;
  std::vector<Wall> walls;  // the outer ones, the 矩計図's first
  json parts = json::array();  // the frame's members (拾い出し)
  std::optional<double> foundationTop, gl;

  explicit Details(const Document& d) : document(d) {
    std::vector<KanabakariCut> cuts = kanabakariCuts(d);
    for (KanabakariCut& c : kanabakariCandidates(d))
      if (std::none_of(cuts.begin(), cuts.end(), [&](const KanabakariCut& k) { return k.wall == c.wall; })) cuts.push_back(std::move(c));
    for (const KanabakariCut& c : cuts) {
      const Object* o = d.find(c.wall);
      const auto line = o ? Modeler::wallReferenceLine(d, *o) : std::nullopt;
      const auto box = o ? boxOf(d, *o) : std::nullopt;
      if (!line || !box) continue;
      Wall w;
      w.object = o;
      w.a = gp_Pnt(line->first.X(), line->first.Y(), 0), w.b = gp_Pnt(line->second.X(), line->second.Y(), 0);
      w.at = gp_Pnt(c.point.X(), c.point.Y(), 0);
      w.length = w.a.Distance(w.b);
      if (w.length < 100.0) continue;
      w.along = gp_Vec(w.a, w.b) / w.length;
      w.in = -gp_Vec(c.outward);
      w.z0 = box->z0, w.z1 = box->z1;
      walls.push_back(std::move(w));
    }
    if (walls.empty()) return;
    codes = buildUps(d);
    rooms = Modeler::roomsIn(d);
    if (const auto taken = construction::takeOff(d)) {
      const auto report = json::parse(*taken, nullptr, false);
      if (report.is_object()) parts = report.value("parts", json::array());
    }
    for (const Object& root : d.objects()) {
      const json plan = json::parse(attr(root, "foundation_plan"), nullptr, false);
      if (plan.is_object() && plan.contains("top_z") && plan.at("top_z").is_number()) foundationTop = plan.at("top_z").get<double>();
    }
    for (const FloorLevel& l : d.settings().levels)
      if (isGroundLevelName(l.name)) gl = l.elevation;
  }

  draw::ViewSpec section(const gp_Pnt& at, const gp_Vec& in, double scale) const {
    draw::ViewSpec s = draw::sectionView(at, gp_Dir(in.Crossed(gp_Vec(0, 0, 1))));  // the outside on the left
    s.paperScale = s.hatchScale = scale;
    s.sectionDepth = 150.0;
    s.layerLineWidth = 0.18;
    s.annotations = s.grid = s.levels = false;
    s.insulation = true;
    s.withoutSite = true;
    return s;
  }
  // A place along the wall near `from` where the strip `reachIn` deep inside it (and the eave outside), between z0 and z1, is
  // as it mostly is: clear of its openings, the walls across, the posts in it and the members running across it.
  gp_Pnt clear(const Wall& w, double from, double reachIn, double z0, double z1, bool membersToo = true) const {
    std::vector<std::pair<double, double>> hard, soft;  // centre, half width, along the wall
    for (const Object& o : document.objects()) {
      if (&o == w.object || !document.isVisible(o.id)) continue;
      const std::string kind = attr(o, "kind");
      const bool frame = o.attributes.count("frame_key");
      if ((kind != "wall" && !frame) || (frame && !membersToo)) continue;
      const auto b = boxOf(document, o);
      if (!b || b->z1 < z0 || b->z0 > z1) continue;
      const auto [s0, s1] = reachOf(*b, w.a, w.along);
      const auto [d0, d1] = reachOf(*b, w.a, w.in);
      if (d1 < -900.0 || d0 > reachIn) continue;
      if (kind == "wall") {
        if (d1 - d0 > s1 - s0) hard.push_back({(s0 + s1) / 2, (s1 - s0) / 2 + 200.0});
      } else if (s1 - s0 < 250.0 && (d1 - d0 > 3 * (s1 - s0) || b->z1 - b->z0 > 3 * (s1 - s0))) {
        soft.push_back({(s0 + s1) / 2, (s1 - s0) / 2 + 20.0});
      }
    }
    if (const auto made = Modeler::openingsIn(document, w.object->id))
      for (const auto& op : *made)
        if (op.bottom < z1 && op.bottom + op.height > z0)
          hard.push_back({gp_Vec(w.a, gp_Pnt(op.center.X(), op.center.Y(), 0)).Dot(w.along), op.width / 2 + 150.0});
    const auto off = [](double s, const std::vector<std::pair<double, double>>& things) {
      return std::none_of(things.begin(), things.end(), [&](const auto& t) { return std::abs(s - t.first) < t.second; });
    };
    for (const bool both : {true, false})
      for (double step = 0; step < w.length; step += 35.0)
        for (const double sign : {1.0, -1.0}) {
          const double s = from + sign * step;
          if (s > 250.0 && s < w.length - 250.0 && off(s, hard) && (!both || off(s, soft))) return w.a.Translated(w.along * s);
        }
    return w.a.Translated(w.along * std::clamp(from, 0.0, w.length));
  }

  const RoomInfo* roomAt(const gp_Pnt& p, double z) const {
    const RoomInfo* best = nullptr;
    for (const RoomInfo& r : rooms) {
      const auto& o = r.inner.size() >= 3 ? r.inner : r.centre;
      if (o.size() < 3 || r.at.Z() > z + 600.0 || r.at.Z() < z - 1500.0) continue;
      bool in = false;
      for (std::size_t i = 0, j = o.size() - 1; i < o.size(); j = i++)
        if ((o[i].Y() > p.Y()) != (o[j].Y() > p.Y()) &&
            p.X() < (o[j].X() - o[i].X()) * (p.Y() - o[i].Y()) / (o[j].Y() - o[i].Y()) + o[i].X())
          in = !in;
      if (in && (!best || std::abs(r.at.Z() - z) < std::abs(best->at.Z() - z))) best = &r;
    }
    return best;
  }
  RoomFinish finishOf(const RoomInfo& r) const {
    const Object* marker = document.find(r.id);
    return marker ? roomFinishOf(*marker) : RoomFinish{};
  }
  // The storey's floor level at or under the height: its name and height.
  std::optional<FloorLevel> levelAt(double z) const {
    std::optional<FloorLevel> best;
    for (const FloorLevel& l : document.settings().levels)
      if (isFloorLevelName(l.name) && l.elevation < z + 300.0 && (!best || l.elevation > best->elevation)) best = l;
    return best;
  }
  std::string codeOf(const Object& o) const {
    const auto it = codes.ofObject.find(o.id);
    return it == codes.ofObject.end() ? std::string() : it->second + " ";
  }
};

// The layers of a wall, a roof or a floor one by one: a line across them with a dot in each, led to a column of their names
// and thicknesses in the same order. `lo`..`hi`: where the body is cut along the line (`upright`: v at u = at; else u at
// v = at); `out`: which end the first layer is at (true: hi). The column stands at `column` (the line's bend), its words on
// its left (`left`) or right, going up from there.
struct LayerColumn {
  std::vector<Item> items;
  bool drawn = false;
};
LayerColumn layerColumn(const std::string& heading, const std::vector<Modeler::TypeLayer>& layers, bool upright, double at, double lo, double hi,
                        bool firstAtHigh, const gp_Pnt2d& column, bool left, double sp, double height,
                        const std::map<std::size_t, std::string>& beside = {}) {
  LayerColumn out;
  double sum = 0;
  for (const auto& l : layers) sum += l.thickness;
  const double k = sum > 0 ? (hi - lo) / sum : 0;
  // The body there is not the layers' sum (a thickened foot, a cut by an opening; a slope makes it a little longer): not told.
  if (layers.empty() || k < 0.98 || k > 1.6) return out;
  out.drawn = true;
  const auto point = [&](double t) { return upright ? gp_Pnt2d(at, t) : gp_Pnt2d(t, at); };
  double run = 0;
  std::vector<double> centres;
  for (const auto& l : layers) {
    const double c = (run + l.thickness / 2) * k;
    centres.push_back(firstAtHigh ? hi - c : lo + c);
    run += l.thickness;
  }
  for (const double c : centres) out.items.push_back(dotOf(point(c), std::min(0.4 * sp, 5.0)));
  // the line from the farthest dot through the others to the column
  const double from = upright ? (column.Y() > (lo + hi) / 2 ? centres.front() < centres.back() ? centres.front() : centres.back()
                                                            : std::max(centres.front(), centres.back()))
                              : (column.X() < (lo + hi) / 2 ? std::max(centres.front(), centres.back()) : std::min(centres.front(), centres.back()));
  const gp_Pnt2d bend = upright ? gp_Pnt2d(at, column.Y()) : gp_Pnt2d(column.X(), at);
  out.items.push_back(lineOf(Pen::Text, point(from), bend));
  const double pitch = height * 1.6 * sp;
  const double top = bend.Y() + pitch * (static_cast<double>(layers.size()) + 0.3);
  if (std::abs(bend.X() - column.X()) > 1.0) out.items.push_back(lineOf(Pen::Text, bend, gp_Pnt2d(column.X(), bend.Y())));
  out.items.push_back(lineOf(Pen::Text, gp_Pnt2d(column.X(), bend.Y()), gp_Pnt2d(column.X(), top)));
  const double side = left ? -1.0 : 1.0;
  for (std::size_t i = 0; i < layers.size(); ++i) {
    const double v = top - pitch * (static_cast<double>(i) + 0.8);
    out.items.push_back(lineOf(Pen::Text, gp_Pnt2d(column.X(), v), gp_Pnt2d(column.X() + side * 1.5 * sp, v)));
    out.items.push_back(wordsOf(gp_Pnt2d(column.X() + side * 2.2 * sp, v), layers[i].name + (layers[i].thickness > 0 ? " " + thicknessText(layers[i].thickness) : "") +
                                    (beside.count(i) ? beside.at(i) : std::string()),
                                height, left ? 2 : 0));
  }
  // Lane drawpolish3 (例題J・K 浴室まわり): the insulation of no layer on a line of its own under the name (one long line ran on
  // over the ユニットバス's outline).
  const std::string told = "　断熱：";
  const std::size_t cut = heading.find(told);
  gp_Pnt2d head(column.X() + side * 0.5 * sp, top + pitch * 0.5);
  // Lane drawpolish4 (例題K 土台まわり: 「断熱：押出法ポリスチレンフォーム…」 ran on over the wall across the room): a long line of a
  // column in a room stands over the column's middle.
  if (!left && cut != std::string::npos) {
    double letters = 0;
    for (const unsigned char c : heading.substr(cut)) letters += c < 0x80 ? 0.5 : (c & 0xC0) == 0x80 ? 0.0 : 1.0;
    if (letters * height > 45.0) head.SetX(head.X() - letters * height * sp / 2);
  }
  if (cut == std::string::npos) {
    out.items.push_back(wordsOf(head, heading, height, left ? 2 : 0));
  } else {
    out.items.push_back(wordsOf(head.Translated(gp_Vec2d(0, pitch)), heading.substr(0, cut), height, left ? 2 : 0));
    out.items.push_back(wordsOf(head, heading.substr(cut + std::string("　").size()), height, left ? 2 : 0));
  }
  return out;
}

struct Maker {
  const Details& d;
  double sp;            // model mm per paper mm
  draw::ViewSpec spec;
  draw::View view;
  double textHeight = 2.5;
  std::vector<std::string> missing;  // parts without a build-up

  gp_Pnt2d uv(const gp_Pnt& p) const {
    const gp_Vec v(spec.frame.Location(), p);
    return gp_Pnt2d(v.Dot(gp_Vec(spec.frame.XDirection())), v.Dot(gp_Vec(spec.frame.YDirection())));
  }
  double vOf(double z) const { return uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), z)).Y(); }
  bool make() {
    auto made = draw::makeView(d.document, spec);
    if (!made) return false;
    view = std::move(*made);
    view.notes.clear();
    view.calculationNotes.clear();
    textHeight = view.markTextHeight;
    // The 断熱ライン joins the marks over the whole building (cut to this piece it follows the piece's edges): the zigzag in
    // the layer tells the insulation here. Its words led to it, not over it.
    view.items.erase(std::remove_if(view.items.begin(), view.items.end(), [](const Item& i) {
      // Lane housefix2: nor the crosses of the floors' and the ceilings' ranges (a room's diagonals, over a window's jamb).
      return i.pen == Pen::Insulation || i.legend.find("断熱の範囲（×印）") != std::string::npos;
    }), view.items.end());
    for (const auto& k : view.bracingMarks)
      if (shown(k.at)) view.members.push_back({k.at, k.text});
    view.bracingMarks.clear();
    insulationOffMembers();
    return true;
  }
  // The insulation's zigzag runs through the whole layer: at these scales it is seen crossing the timbers in the layer (the
  // lintel, the beam, the posts at a jamb), where there is no insulation. Taken off there; a timber's own cross stays.
  void insulationOffMembers() {
    static const std::set<std::string> kTimbers{"lintel", "window_sill", "eave_beam", "rim_beam", "floor_beam", "roof_beam", "sill", "floor_girder", "joist", "column", "through_column", "stud", "purlin", "ridge"};
    const gp_Pnt o = spec.frame.Location();
    const gp_Vec n(spec.frame.Direction()), x(spec.frame.XDirection()), y(spec.frame.YDirection());
    const bool plan = spec.kind == draw::ViewKind::Plan;
    std::vector<std::array<double, 4>> timbers;
    for (const Object& object : d.document.objects()) {
      if (!kTimbers.count(attr(object, "kind")) || !d.document.isVisible(object.id)) continue;
      const auto b = boxOf(d.document, object);
      if (!b) continue;
      const auto [n0, n1] = plan ? std::pair{b->z0 - o.Z(), b->z1 - o.Z()} : reachOf(*b, o, n);
      if (n0 > 1 || n1 < -1) continue;
      const auto [u0, u1] = reachOf(*b, o, x);
      const auto [v0, v1] = plan ? reachOf(*b, o, y) : std::pair{b->z0 - o.Z(), b->z1 - o.Z()};
      // a stud or a post along the cut fills the layer there: the insulation beside it is what the section tells
      if (std::max(u1 - u0, v1 - v0) < 500.0) timbers.push_back({u0, v0, u1, v1});
    }
    for (const auto& r : timbers) {
      std::vector<Item> kept;
      for (Item& i : view.items) {
        const bool slanting = i.kind == Item::Kind::Line && i.pen == Pen::Visible && i.points.size() == 2 &&
                              std::abs(i.points[0].X() - i.points[1].X()) > 0.5 && std::abs(i.points[0].Y() - i.points[1].Y()) > 0.5;
        const auto onCross = [&](const gp_Pnt2d& p) {
          const double s = (p.X() - r[0]) / (r[2] - r[0]), t = (p.Y() - r[1]) / (r[3] - r[1]);
          return std::abs(s - t) < 0.02 || std::abs(s + t - 1) < 0.02;
        };
        if (!slanting || (onCross(i.points[0]) && onCross(i.points[1]))) {
          kept.push_back(std::move(i));
          continue;
        }
        const gp_Pnt2d a = i.points[0], b = i.points[1];
        double t0 = 0, t1 = 1;
        for (const auto& [from, step, lo, hi] : {std::tuple{a.X(), b.X() - a.X(), r[0], r[2]}, std::tuple{a.Y(), b.Y() - a.Y(), r[1], r[3]}}) {
          const double p = (lo - from) / step, q = (hi - from) / step;
          t0 = std::max(t0, std::min(p, q)), t1 = std::min(t1, std::max(p, q));
        }
        if (t0 >= t1) {
          kept.push_back(std::move(i));
          continue;
        }
        const gp_Vec2d along(a, b);
        for (const auto& [p, q] : {std::pair{0.0, t0}, std::pair{t1, 1.0}})
          if (q - p > 1e-6) {
            Item piece = i;
            piece.points = {a.Translated(along * p), a.Translated(along * q)};
            kept.push_back(std::move(piece));
          }
      }
      view.items = std::move(kept);
    }
  }
  bool shown(const gp_Pnt2d& p, double margin = 0) const {
    const auto& w = *spec.window;
    return p.X() > w[0] + margin && p.X() < w[2] - margin && p.Y() > w[1] + margin && p.Y() < w[3] - margin;
  }
  void add(LayerColumn&& c) {
    for (Item& i : c.items) view.items.push_back(std::move(i));
  }
  // A part's layers led to a column; else its build-up told as not given, by its place.
  void layers(const Object& o, const std::string& part, const std::string& order, bool upright, double at, bool firstAtHigh, const gp_Pnt2d& column,
              bool left, double nearTo) {
    const auto usage = Modeler::layerUsage(d.document, o);
    const auto runs = outlineOf(d.document, o, spec.frame).along(upright, at);
    if (runs.empty()) return;
    auto run = runs.front();
    for (const auto& r : runs)
      if (std::abs((r.first + r.second) / 2 - nearTo) < std::abs((run.first + run.second) / 2 - nearTo)) run = r;
    const gp_Pnt2d mid = upright ? gp_Pnt2d(at, (run.first + run.second) / 2) : gp_Pnt2d((run.first + run.second) / 2, at);
    if (!usage || usage->layers.empty()) {
      view.members.push_back({mid, part + "：構成 未入力（厚さ " + thicknessText(run.second - run.first) + "）"});
      // Lane drawpolish4 (例題E〜N 土台まわり): the insulation drawn under the boards has its name too.
      if (const std::string insulation = Modeler::insulationText(o); !insulation.empty() && !upright && part.rfind("床", 0) == 0)
        view.members.push_back({gp_Pnt2d(mid.X(), run.first - 20.0), "断熱：" + insulation});
      missing.push_back(part);
      return;
    }
    std::string heading = d.codeOf(o) + part + "（" + order + "）";
    // Lane drawpolish1: the insulation drawn in a layer is told with that layer (its name alone said only the timber), and
    // that it does not go in it; one with no layer of its own, with the heading.
    std::map<std::size_t, std::string> beside;
    if (const std::string insulation = Modeler::insulationText(o); !insulation.empty()) {
      const std::vector<std::size_t> in = insulatedLayers(d.document, o);
      if (in.empty()) heading += "　断熱：" + insulation;
      else {
        bool over = false;
        for (const auto& i : insulationDepthIssues(d.document, {o.id})) over = over || !i.layer.empty();
        beside[in.front()] = (usage->layers[in.front()].name.find("断熱") == std::string::npos ? "（間に " : "（") + insulation +
                             (over ? "。この厚さに入らない：要確認" : "") + "）";
      }
    }
    auto made = layerColumn(heading, usage->layers, upright, at, run.first, run.second, firstAtHigh, column, left, sp, textHeight, beside);
    if (made.drawn) add(std::move(made));
    else view.members.push_back({mid, d.codeOf(o) + part});
  }
  // The frame's members cut in the window, each role once (the one nearest `centre`), by name and section.
  void members(const gp_Pnt2d& centre, const std::set<std::string>& roles) {
    std::map<std::string, std::pair<double, std::pair<gp_Pnt2d, std::string>>> nearest;
    const gp_Pnt o = spec.frame.Location();
    const gp_Vec n(spec.frame.Direction()), x(spec.frame.XDirection());
    const bool plan = spec.kind == draw::ViewKind::Plan;
    for (const auto& part : d.parts) {
      const std::string role = part.value("role", std::string());
      if (!roles.count(role)) continue;
      const Object* object = d.document.find(part.value("id", std::string()));
      if (!object || !d.document.isVisible(object->id)) continue;
      const auto b = boxOf(d.document, *object);
      if (!b) continue;
      double u0, u1, v0, v1;
      if (plan) {
        if (b->z0 > o.Z() - 1 || b->z1 < o.Z() + 1) continue;
        std::tie(u0, u1) = reachOf(*b, o, x);
        std::tie(v0, v1) = reachOf(*b, o, gp_Vec(spec.frame.YDirection()));
      } else {
        const auto [n0, n1] = reachOf(*b, o, n);
        if (n0 > 1 || n1 < -1) continue;
        std::tie(u0, u1) = reachOf(*b, o, x);
        v0 = vOf(b->z0), v1 = vOf(b->z1);
      }
      const auto& w = *spec.window;
      // what is seen of it (a sloping one's box is wider than it is: pointed at only when it is cut there)
      const double a0 = std::max(u0, w[0]), a1 = std::min(u1, w[2]), c0 = std::max(v0, w[1]), c1 = std::min(v1, w[3]);
      if (a1 - a0 < 8.0 || c1 - c0 < 8.0) continue;
      const gp_Pnt2d at((a0 + a1) / 2, (c0 + c1) / 2);
      if ((u1 - u0 > 600.0 && v1 - v0 > 200.0) || (plan && (u1 - u0 > 400.0 || v1 - v0 > 400.0))) continue;
      const double away = at.Distance(centre);
      const auto it = nearest.find(role);
      if (it == nearest.end() || away < it->second.first)
        nearest[role] = {away, {at, part.value("role_name", role) + " " + part.value("section", std::string())}};
    }
    for (auto& [role, found] : nearest) view.members.push_back({found.second.first, found.second.second});
  }
  // Lane drawsmall3 (例題E 土台まわり: the floor's boards stood 36 mm over the 大引 with nothing between): the joist that runs with the
  // cut, just past it, as it is seen there: its underside and its end, thin, and its name.
  void joistBeyond(double under, double over) {
    const gp_Pnt o = spec.frame.Location();
    const gp_Vec n(spec.frame.Direction()), x(spec.frame.XDirection());
    const auto& w = *spec.window;
    double nearest = 700.0;
    std::optional<std::array<double, 4>> body;
    std::string name;
    for (const auto& part : d.parts) {
      if (part.value("role", std::string()) != "joist") continue;
      const Object* object = d.document.find(part.value("id", std::string()));
      if (!object || !d.document.isVisible(object->id)) continue;
      const auto b = boxOf(d.document, *object);
      if (!b) continue;
      const auto [n0, n1] = reachOf(*b, o, n);
      const auto [u0, u1] = reachOf(*b, o, x);
      const double v0 = vOf(b->z0), v1 = vOf(b->z1);
      if (n1 > 1 || -n1 >= nearest || n1 - n0 > 200.0 || u1 - u0 < 600.0 || v1 < under || v0 > over || std::min(u1, w[2]) - std::max(u0, w[0]) < 200.0) continue;
      nearest = -n1, body = std::array<double, 4>{u0, v0, u1, v1};
      name = part.value("role_name", std::string("根太")) + " " + part.value("section", std::string()) + "（切り口の向こう）";
    }
    if (!body) return;
    const double a = std::max((*body)[0], w[0]), b = std::min((*body)[2], w[2]), v0 = (*body)[1], v1 = std::min((*body)[3], over);
    if (v1 - v0 < 5.0) return;
    const auto thin = [&](const gp_Pnt2d& p, const gp_Pnt2d& q) {
      Item i = lineOf(Pen::Visible, p, q);
      i.width = 0.13;
      view.items.push_back(std::move(i));
    };
    thin(gp_Pnt2d(a, v0), gp_Pnt2d(b, v0));
    if (std::abs(v1 - (*body)[3]) < 0.5) thin(gp_Pnt2d(a, v1), gp_Pnt2d(b, v1));
    if ((*body)[0] > w[0]) thin(gp_Pnt2d(a, v0), gp_Pnt2d(a, v1));
    if ((*body)[2] < w[2]) thin(gp_Pnt2d(b, v0), gp_Pnt2d(b, v1));
    view.members.push_back({gp_Pnt2d(a + (b - a) * 0.7, (v0 + v1) / 2), name});
  }
  void dimension(const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Vec2d& offset, const std::string& text) { view.dimensions.push_back({a, b, offset, text}); }
  // A height's short line at the window's right edge and its name (▽ as sections mark them).
  // Lane drawpolish3: `from`: its line out from what it is the height of (a window's head at the wall's face), so the mark
  // does not read as the next drawing's.
  void height(double z, const std::string& words, std::optional<double> from = std::nullopt) {
    const double v = vOf(z), u = (*spec.window)[2];
    if (v < (*spec.window)[1] || v > (*spec.window)[3]) return;
    view.items.push_back(lineOf(Pen::Level, gp_Pnt2d(from ? std::min(*from, u - 4.0 * sp) : u - 4.0 * sp, v), gp_Pnt2d(u + 6.0 * sp, v)));
    Item mark;
    mark.kind = Item::Kind::Polyline;
    mark.pen = Pen::Level;
    mark.closed = true;
    mark.points = {gp_Pnt2d(u + 3.0 * sp, v), gp_Pnt2d(u + 2.0 * sp, v + 1.7 * sp), gp_Pnt2d(u + 4.0 * sp, v + 1.7 * sp)};
    view.items.push_back(std::move(mark));
    view.items.push_back(wordsOf(gp_Pnt2d(u + 7.0 * sp, v + 0.3 * sp), words, textHeight, 0));
  }
  // A break line (破断線) along an edge of the piece where the body goes on.
  void breakLine(const gp_Pnt2d& a, const gp_Pnt2d& b) {
    gp_Vec2d t(a, b);
    const double length = t.Magnitude();
    if (length < 1.0) return;
    t /= length;
    const gp_Vec2d n(-t.Y(), t.X());
    const double z = 1.2 * sp;
    Item i;
    i.kind = Item::Kind::Polyline;
    i.pen = Pen::Text;
    const gp_Pnt2d m = a.Translated(t * (length / 2));
    i.points = {a.Translated(t * (-2.0 * sp)), m.Translated(t * -z), m.Translated(t * (-z * 0.4) + n * z * 1.5), m.Translated(t * (z * 0.4) - n * z * 1.5),
                m.Translated(t * z), b.Translated(t * (2.0 * sp))};
    view.items.push_back(std::move(i));
  }
};

// One view beside another: `from`'s things moved by (du, dv) into `to`.
void place(draw::View& to, draw::View&& from, double du, double dv) {
  const auto move = [&](gp_Pnt2d& p) { p.SetCoord(p.X() + du, p.Y() + dv); };
  for (Item& i : from.items) {
    for (gp_Pnt2d& p : i.points) move(p);
    for (auto& h : i.holes)
      for (gp_Pnt2d& p : h) move(p);
    move(i.centre), move(i.labelAnchor);
    to.items.push_back(std::move(i));
  }
  for (auto& m : from.members) {
    move(m.at);
    for (gp_Pnt2d& p : m.body) move(p);
    to.members.push_back(std::move(m));
  }
  for (auto& x : from.dimensions) move(x.a), move(x.b), to.dimensions.push_back(std::move(x));
  for (auto& [a, b] : from.blanks) move(a), move(b), to.blanks.push_back({a, b});
  to.hatchPatterns.insert(from.hatchPatterns.begin(), from.hatchPatterns.end());
  to.symbols.insert(from.symbols.begin(), from.symbols.end());
}
void extent(draw::View& view) {
  double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
  for (const Item& i : view.items)
    for (const gp_Pnt2d& p : i.points) u0 = std::min(u0, p.X()), v0 = std::min(v0, p.Y()), u1 = std::max(u1, p.X()), v1 = std::max(v1, p.Y());
  view.minU = u0, view.minV = v0, view.maxU = u1, view.maxV = v1;
}

// Lane refcompare4: the faces of what is cut, from the wall's line (通り芯) to each side, in one chain along u at `v`.
void facesFromLine(Maker& m, double v, double u0, double u1, double offset) {
  if (u0 < -1.0) m.dimension(gp_Pnt2d(u0, v), gp_Pnt2d(0, v), gp_Vec2d(0, offset), mm(-u0));
  if (u1 > 1.0) m.dimension(gp_Pnt2d(0, v), gp_Pnt2d(u1, v), gp_Vec2d(0, offset), mm(u1));
}

// The names the 断面詳細図 gives the parts (水切り, 鼻隠し, 基礎断熱, a floor's and a ceiling's symbols), those in this window:
// a wall's and a roof's symbols are in their layers' headings.
void namedParts(Maker& m) {
  for (auto& k : sectionDetailMarks(m.d.document, m.view)) {
    if (!m.shown(k.at, 2.0)) continue;
    const bool code = !k.text.empty() && static_cast<unsigned char>(k.text[0]) < 0x80;
    if (code && (k.text[0] == 'W' || k.text[0] == 'R' || k.text.rfind("FS", 0) == 0)) continue;
    if (code) k.text += k.text[0] == 'C' ? " 天井" : " 床の仕上げ";
    m.view.members.push_back(std::move(k));
  }
}
std::string orNot(const std::string& s) { return s.empty() ? std::string("未入力") : s; }
const std::set<std::string> kMembers{"sill", "floor_girder", "joist", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "purlin",
                                     "lintel", "window_sill", "floor_sheathing", "fascia"};

// ---- 軒先 ----
std::optional<PartialDetail> eave(const Details& d) {
  constexpr double scale = 10.0;
  for (const Wall& first : d.walls) {
    // The highest wall on this line, and the roof that goes on past it there.
    const Wall* w = &first;
    for (const Wall& o : d.walls) {
      const gp_Vec to(first.a, o.a);
      if (std::abs(o.along.Dot(first.along)) < 0.99 || std::abs(to.Dot(first.in)) > 200.0 || o.z1 < w->z1 + 100.0) continue;
      const double s = gp_Vec(o.a, first.at).Dot(o.along);
      if (s > 0 && s < o.length) w = &o;
    }
    const double s = gp_Vec(w->a, first.at).Dot(w->along);
    gp_Pnt at = d.clear(*w, s, 900.0, w->z1 - 1000.0, w->z1 + 200.0);
    // A roof on 登り梁: cut through the nearest one that runs over the wall (between them only the thin boards would be told).
    const Object* beam = nullptr;
    double beamAway = 1e300;
    for (const Object& o : d.document.objects()) {
      if ((attr(o, "kind") != "sloped_beam" && attr(o, "kind") != "eave_arm") || !d.document.isVisible(o.id)) continue;  // refbuild5: the 腕木 runs over the wall
      const auto b = boxOf(d.document, o);
      if (!b || std::abs(b->z0 - w->z1) > 1200.0) continue;
      const auto [s0, s1] = reachOf(*b, w->a, w->along);
      const auto [d0, d1] = reachOf(*b, w->a, w->in);
      const double c = (s0 + s1) / 2;
      if (s1 - s0 > 250.0 || d0 > 0 || d1 < 300.0 || std::abs(c - s) >= beamAway) continue;
      const gp_Pnt there = d.clear(*w, c, 900.0, w->z1 - 1000.0, w->z1 + 200.0, false);
      if (std::abs(gp_Vec(w->a, there).Dot(w->along) - c) > 20.0) continue;
      beam = &o, beamAway = std::abs(c - s), at = there;
    }
    const Object* roof = nullptr;
    Box roofBox;
    double edge = 0;
    for (const Object& o : d.document.objects()) {
      if (attr(o, "kind") != "roof" || !d.document.isVisible(o.id)) continue;
      const auto b = boxOf(d.document, o);
      if (!b) continue;
      const auto [s0, s1] = reachOf(*b, at, w->along);
      const auto [d0, d1] = reachOf(*b, at, w->in);
      if (s0 > -1 || s1 < 1 || d0 > -150.0 || d1 < 300.0 || std::abs(b->z0 - w->z1) > 1200.0) continue;
      if (!roof || -d0 > edge) roof = &o, roofBox = *b, edge = -d0;
    }
    if (!roof) continue;
    Maker m{d, scale, d.section(gp_Pnt(at.X(), at.Y(), w->z1), w->in, scale), {}};
    const Outline cut = outlineOf(d.document, *roof, m.spec.frame);
    // The roof's own edge and its slope here; a gable's roof (level along the cut) is a verge, not an eave.
    double u0 = 1e300;
    for (const auto& [p, q] : cut.sides) u0 = std::min({u0, p.X(), q.X()});
    const auto low = cut.along(true, u0 + 60.0), high = cut.along(true, u0 + 360.0);
    if (low.empty() || high.empty()) continue;
    const double slope = (high.back().second - low.back().second) / 300.0;
    if (slope < 0.02) continue;
    const double outside = u0 - 150.0, inside = 900.0;
    double under = low.front().first;  // the eave's lowest: the roof's, or the beam's under it
    if (beam)
      if (const auto run = outlineOf(d.document, *beam, m.spec.frame).along(true, u0 + 60.0); !run.empty()) under = std::min(under, run.front().first);
    const double bottom = std::min(m.vOf(w->z1), under) - 550.0;
    m.spec.window = std::array<double, 4>{outside, bottom, inside, m.vOf(w->z1) + slope * inside + 450.0};
    if (!m.make()) continue;
    PartialDetail out;
    out.name = std::string(kPartialDetailTitle) + "（軒先）";
    out.scale = scale;
    // the roof's layers over the eave, their column up into the open over it
    const double ur = u0 * 0.45;
    if (const auto run = cut.along(true, ur); !run.empty())
      m.layers(*roof, "屋根", "上から", true, ur, true, gp_Pnt2d(ur, run.back().second + 60.0), true, run.back().first);
    const double vw = bottom + 120.0;
    m.layers(*w->object, "外壁", "外から", false, vw, false, gp_Pnt2d(-300.0, vw), true, 0.0);
    m.members(gp_Pnt2d(0, 0), kMembers);
    if (beam)
      if (const auto run = outlineOf(d.document, *beam, m.spec.frame).along(true, 450.0); !run.empty())
        for (const auto& part : d.parts)
          if (part.value("id", std::string()) == beam->id) {
            m.view.members.push_back({gp_Pnt2d(450.0, (run.front().first + run.front().second) / 2),
                                      part.value("role_name", std::string("登り梁")) + " " + part.value("section", std::string())});
            break;
          }
    namedParts(m);
    draw::View& view = m.view;
    view.items.push_back(lineOf(Pen::Grid, gp_Pnt2d(0, bottom), gp_Pnt2d(0, m.vOf(w->z1) + 350.0)));
    view.dimensions.clear();  // the frame's own 持ち出し: the same length
    m.dimension(gp_Pnt2d(u0, under), gp_Pnt2d(0, under), gp_Vec2d(0, -14.0 * scale), "軒の出 " + mm(-u0));
    const auto outer = outlineOf(d.document, *w->object, m.spec.frame).along(false, vw);
    if (!outer.empty()) m.breakLine(gp_Pnt2d(outer.front().first, bottom), gp_Pnt2d(outer.back().second, bottom));
    const auto level = d.levelAt(w->z0);
    double tip = under;  // the lowest of the eave's own edge
    for (const auto& [p, q] : cut.sides)
      for (const gp_Pnt2d& c : {p, q})
        if (c.X() < u0 + 5.0) tip = std::min(tip, c.Y());
    // Lane refcompare4: the wall's faces from the line; the 桁's top (from the floor) and how far the eave hangs under it; the
    // roof's slope as a triangle over it.
    if (!outer.empty()) facesFromLine(m, bottom, outer.front().first, outer.back().second, -5.0 * scale);
    for (const auto& part : d.parts) {
      const std::string role = part.value("role", std::string());
      if (role != "eave_beam" && role != "roof_beam") continue;
      const Object* o = d.document.find(part.value("id", std::string()));
      const auto run = o ? outlineOf(d.document, *o, m.spec.frame).along(true, 5.0) : std::vector<std::pair<double, double>>{};
      if (run.empty() || std::abs(run.back().second - m.vOf(w->z1)) > 700.0) continue;
      const double v = run.back().second, z = v + m.spec.frame.Location().Z();
      m.height(z, part.value("role_name", std::string("桁")) + "の天端" + (level ? " " + level->name + signedMm(z - level->elevation) : std::string()));
      if (std::abs(v - tip) > 1.0) m.dimension(gp_Pnt2d(u0, std::min(tip, v)), gp_Pnt2d(u0, std::max(tip, v)), gp_Vec2d(-6.0 * scale, 0), mm(std::abs(v - tip)));
      break;
    }
    if (const auto over = cut.along(true, 500.0); !over.empty()) {
      const double run = 12.0 * scale, u = 330.0, v = over.back().second + 90.0;
      const gp_Pnt2d a(u, v), b(u + run, v), c(u + run, v + run * slope);
      for (const auto& [p, q] : {std::pair{a, b}, std::pair{b, c}, std::pair{a, c}}) view.items.push_back(lineOf(Pen::Text, p, q));
      view.items.push_back(wordsOf(gp_Pnt2d(u + run / 2, v - 2.0 * scale), "10", 2.5, 1));
      char rise[32];
      std::snprintf(rise, sizeof rise, "%g", std::round(slope * 100.0) / 10.0);
      view.items.push_back(wordsOf(gp_Pnt2d(u + run + 1.2 * scale, v + run * slope / 2), rise, 2.5, 0));
    }
    const RoomInfo* room = d.roomAt(at.Translated(w->in * 600.0), level ? level->elevation : w->z0);
    draw::Table& t = out.table;
    t.title = "軒先まわりの仕様";
    t.headers = {"部位", "内容"};
    char pitch[32];
    std::snprintf(pitch, sizeof pitch, "%g/10", std::round(slope * 100.0) / 10.0);
    t.rows.push_back({"屋根勾配", pitch});
    t.rows.push_back({"軒の出", mm(-u0) + "（外壁の通り芯から）"});
    for (const auto& line : construction::roofPartLines(d.document))  // lane roofparts1: the frame's own parts
      if (line.role != "verge_arm") t.rows.push_back({line.name, line.words});
    t.rows.push_back({"屋根の断熱", orNot(Modeler::insulationText(*roof))});
    t.rows.push_back({"外壁の断熱", orNot(Modeler::insulationText(*w->object))});
    if (room) {
      const RoomFinish f = d.finishOf(*room);
      if (level && f.ceilingHeight > 0 && !f.slopedCeiling) {
        const double v = m.vOf(ceilingUndersideZ(level->elevation, f.floorOffset, f.ceilingHeight));
        if (!outer.empty() && v > bottom + 10.0 && v < m.vOf(w->z1)) {
          bool body = false;
          for (const Object& o : d.document.objects()) body = body || (attr(o, "kind") == "ceiling" && attr(o, "room") == room->id);
          if (!body) view.items.push_back(lineOf(Pen::Visible, gp_Pnt2d(outer.back().second, v), gp_Pnt2d(inside, v)));
          m.height(ceilingUndersideZ(level->elevation, f.floorOffset, f.ceilingHeight), "天井 CH=" + mm(f.ceilingHeight) + "（" + level->name + " から）");
        }
      }
      t.rows.push_back({"天井（" + room->name + "）", orNot(f.ceiling)});
    }
    t.notes.push_back("軒裏・鼻隠し・雨樋・換気の部材は、モデルにある物だけを描いています。防火の仕様は「外壁・屋根の構成」。");
    view.calculationNotes.push_back("一点鎖線：外壁の通り芯。層の名前と厚さはモデルの種類から。");
    // Lane roofux1fix: the roofing ends at the roof's edge, on the back of the 鼻隠し: its top edge is bare on the drawing.
    if (std::any_of(d.parts.begin(), d.parts.end(), [](const auto& part) { return part.value("role", std::string()) == "fascia"; }))
      view.calculationNotes.push_back(construction::kEaveFlashingNote);
    view.keyPlan = sectionKeyPlan(d.document, m.spec, "a");
    out.view = std::move(view);
    extent(out.view);
    return out;
  }
  return std::nullopt;
}

// ---- 土台まわり and 浴室まわり: the foot of an outer wall with the foundation under it ----
struct Foot {
  Maker m;
  double bottom = 0, inside = 0, floor = 0;
};
std::optional<Foot> foot(const Details& d, const Wall& w, double from, double inside, double above, double scale) {
  if (!d.foundationTop || *d.foundationTop > w.z0 + 300.0 || *d.foundationTop < w.z0 - 1500.0) return std::nullopt;
  const auto level = d.levelAt(w.z0);
  const double floor = level ? level->elevation : w.z0;
  const gp_Pnt at = d.clear(w, from, inside, *d.foundationTop - 200.0, floor + above);
  // The foundation cut there: its lowest point.
  double base = 1e300;
  for (const Object& o : d.document.objects()) {
    const std::string kind = attr(o, "kind");
    if ((kind != "foundation_stem" && kind != "foundation_footing" && kind != "foundation_slab" && kind != "foundation_edge_footing") ||
        !d.document.isVisible(o.id) || isDeepPart(o))  // lane refbuild6: the usual foundation's
      continue;
    if (const auto b = boxOf(d.document, o)) base = std::min(base, b->z0);
  }
  if (base > 1e299) return std::nullopt;
  Foot f{Maker{d, scale, d.section(gp_Pnt(at.X(), at.Y(), floor), w.in, scale), {}}};
  f.bottom = std::max(base - 80.0, *d.foundationTop - 1000.0) - floor;
  f.inside = inside;
  f.floor = floor;
  f.m.spec.window = std::array<double, 4>{-420.0, f.bottom, inside, above};
  if (!f.m.make()) return std::nullopt;
  draw::View& view = f.m.view;
  const double vw = std::min(above - 60.0, 260.0);
  f.m.layers(*w.object, "外壁", "外から", false, vw, false, gp_Pnt2d(-260.0, vw), true, 0.0);
  f.m.members(gp_Pnt2d(0, 0), kMembers);
  {
    double boards = 0;  // the underside of the floor's boards there, from the FL
    for (const Object& o : d.document.objects()) {
      const std::string kind = attr(o, "kind");
      if ((kind != "slab" && kind != "floor_sheathing") || !d.document.isVisible(o.id)) continue;
      const auto b = boxOf(d.document, o);
      if (!b || std::abs(b->z1 - floor) > 250.0) continue;
      for (const auto& run : outlineOf(d.document, o, f.m.spec.frame).along(true, inside * 0.45)) boards = std::min(boards, run.first);
    }
    f.m.joistBeyond(-250.0, boards);
  }
  namedParts(f.m);
  view.items.push_back(lineOf(Pen::Grid, gp_Pnt2d(0, f.bottom), gp_Pnt2d(0, above + 60.0)));
  if (const auto run = outlineOf(d.document, *w.object, f.m.spec.frame).along(false, above - 5.0); !run.empty())
    f.m.breakLine(gp_Pnt2d(run.front().first, above), gp_Pnt2d(run.back().second, above));
  if (level) f.m.height(floor, level->name);
  // Lane refcompare4: the wall's faces from the line, over the piece; the foundation's widths under it and the thickness of its
  // slab or footing, as they are cut here.
  if (const auto run = outlineOf(d.document, *w.object, f.m.spec.frame).along(false, above - 5.0); !run.empty())
    facesFromLine(f.m, above, run.front().first, run.back().second, 6.0 * scale);
  {
    std::optional<std::pair<double, double>> stem, footing, thick;  // across; across; its height
    double thickAt = 0;
    for (const Object& o : d.document.objects()) {
      std::string kind = attr(o, "kind");
      if (kind == "foundation_edge_footing") kind = "foundation_footing";
      if ((kind != "foundation_stem" && kind != "foundation_footing" && kind != "foundation_slab") || !d.document.isVisible(o.id) || isDeepPart(o)) continue;
      const Outline cut = outlineOf(d.document, o, f.m.spec.frame);
      const auto z = boxOf(d.document, o);
      if (!z) continue;
      const double middle = (std::max(z->z0, floor + f.bottom) + z->z1) / 2 - floor;
      if (middle < f.bottom || kind == "foundation_stem") {
        if (kind == "foundation_stem" && !stem)
          for (const auto& run : cut.along(false, *d.foundationTop - floor - 40.0))
            if (run.first < 5.0 && run.second > -5.0 && run.second - run.first < 400.0) stem = run;
        continue;
      }
      if (kind == "foundation_footing" && !footing)
        for (const auto& run : cut.along(false, middle))
          if (run.first < 5.0 && run.second > -5.0 && run.second - run.first < 1200.0) footing = run;
      const double u = kind == "foundation_footing" ? (footing ? footing->second - 30.0 : 0.0) : inside - 120.0;
      if (thick || (kind == "foundation_footing" && !footing)) continue;
      for (const auto& run : cut.along(true, u))
        if (run.first > f.bottom + 1.0 && run.second - run.first < 500.0) thick = run, thickAt = u;
    }
    if (stem) facesFromLine(f.m, f.bottom, stem->first, stem->second, -5.0 * scale);
    if (footing && footing->first > -420.0) f.m.dimension(gp_Pnt2d(footing->first, f.bottom), gp_Pnt2d(footing->second, f.bottom), gp_Vec2d(0, -11.0 * scale), mm(footing->second - footing->first));
    if (thick) f.m.dimension(gp_Pnt2d(thickAt, thick->first), gp_Pnt2d(thickAt, thick->second), gp_Vec2d(thickAt < inside - 121.0 ? 9.0 * scale : 0.0, 0), mm(thick->second - thick->first));
  }
  f.m.height(*d.foundationTop, "基礎天端 " + level.value_or(FloorLevel{}).name + signedMm(*d.foundationTop - floor));
  if (d.gl) {
    f.m.height(*d.gl, "GL");
    view.items.push_back(lineOf(Pen::Visible, gp_Pnt2d(-420.0, *d.gl - floor), gp_Pnt2d(-100.0, *d.gl - floor)));
    const double u = -330.0;
    if (*d.foundationTop > *d.gl + 1) f.m.dimension(gp_Pnt2d(u, *d.gl - floor), gp_Pnt2d(u, *d.foundationTop - floor), gp_Vec2d(-6.0 * scale, 0), mm(*d.foundationTop - *d.gl));
    if (floor > *d.foundationTop + 1) f.m.dimension(gp_Pnt2d(u, *d.foundationTop - floor), gp_Pnt2d(u, 0), gp_Vec2d(-6.0 * scale, 0), mm(floor - *d.foundationTop));
    // Lane refcompare3: and under the ground, when the window goes as deep.
    if (*d.gl > base + 1 && base - floor > f.bottom) {
      f.m.height(base, "基礎の下端");
      f.m.dimension(gp_Pnt2d(u, base - floor), gp_Pnt2d(u, *d.gl - floor), gp_Vec2d(-6.0 * scale, 0), "根入れ深さ " + mm(*d.gl - base));
    }
  }
  // the floors' layers, up into the room
  const Object* slab = nullptr;
  double us = 0;
  for (const Object& o : d.document.objects()) {
    if (attr(o, "kind") != "slab" || !d.document.isVisible(o.id)) continue;
    const auto b = boxOf(d.document, o);
    if (!b || std::abs(b->z1 - floor) > 250.0) continue;
    const Outline cut = outlineOf(d.document, o, f.m.spec.frame);
    for (const double u : {inside * 0.45, inside * 0.6, inside * 0.3})
      if (!cut.along(true, u).empty()) {
        slab = &o, us = u;
        break;
      }
    if (slab) break;
  }
  if (slab) f.m.layers(*slab, "床", "上から", true, us, true, gp_Pnt2d(us, 70.0), false, 0.0);
  view.keyPlan = sectionKeyPlan(d.document, f.m.spec, "a");
  return f;
}
void footRows(const Details& d, const Wall& w, draw::Table& t) {
  std::string insulated = foundationInsulationWithScope(d.document);
  std::vector<std::string> kinds;  // lane codereview4: every foundation's, not the last one's beside the first one's depth
  for (const Object& root : d.document.objects()) {
    const json plan = json::parse(attr(root, "foundation_plan"), nullptr, false);
    if (!plan.is_object() || !plan.contains("inputs") || !plan.at("inputs").is_object()) continue;
    const json& in = plan.at("inputs");
    const std::string type = in.value("type", std::string("strip"));
    std::string kind = type == "mat" ? "べた基礎" : type == "pads" ? "独立基礎" : "布基礎";
    if (type != "pads") kind += "　立上り 幅 " + mm(in.value("stem_width", 150.0));
    // Lane refcompare3: and what is under the ground, which the drawing's window ends over.
    if (type == "mat") kind += "・耐圧盤 厚 " + mm(in.value("slab_thickness", 150.0));
    else if (type != "pads") kind += "・底盤 幅 " + mm(in.value("footing_width", 450.0)) + " 厚 " + mm(in.value("footing_thickness", 150.0));
    if (std::find(kinds.begin(), kinds.end(), kind) == kinds.end()) kinds.push_back(kind);
  }
  const std::string sheet = foundationDetailTitle(d.document);
  for (const std::string& kind : kinds) t.rows.push_back({"基礎", kind + (sheet.empty() ? "" : "（寸法・配筋は" + sheet + "）")});
  if (const auto depth = foundationDepth(d.document)) {
    if (foundationDepthsDiffer(d.document)) t.rows.push_back({"根入れ深さ", "基礎ごとに違う（基礎の詳細図・基礎伏図）"});
    else if (depth->ground && depth->bottom < *depth->ground) t.rows.push_back({"根入れ深さ", mm(*depth->ground - depth->bottom) + "（GL から基礎の下端まで）"});
    t.rows.push_back({"基礎の下（地業）", groundWorkWords(d.document)});
  }
  if (!insulated.empty()) t.rows.push_back({"基礎断熱", insulated});
  t.rows.push_back({"外壁の断熱", orNot(Modeler::insulationText(*w.object))});
}
std::optional<PartialDetail> sill(const Details& d) {
  constexpr double scale = 10.0;
  for (const Wall& w : d.walls) {
    auto f = foot(d, w, gp_Vec(w.a, w.at).Dot(w.along), 1000.0, 480.0, scale);
    if (!f) continue;
    PartialDetail out;
    out.name = std::string(kPartialDetailTitle) + "（土台まわり）";
    out.scale = scale;
    draw::Table& t = out.table;
    t.title = "土台まわりの仕様";
    t.headers = {"部位", "内容"};
    footRows(d, w, t);
    if (const RoomInfo* room = d.roomAt(f->m.spec.frame.Location().Translated(w.in * 600.0), f->floor)) {
      const RoomFinish r = d.finishOf(*room);
      t.rows.push_back({"床（" + room->name + "）", orNot(r.floor)});
      t.rows.push_back({"壁（" + room->name + "）", orNot(r.wall)});
    }
    t.notes.push_back("アンカーボルトの位置は基礎・土台伏図、配筋は基礎の構造詳細図によります。気密・防水のテープやシートの重ねはモデルに無いので描いていません。");
    f->m.view.calculationNotes.push_back("一点鎖線：外壁の通り芯。層の名前と厚さはモデルの種類から。");
    out.view = std::move(f->m.view);
    extent(out.view);
    return out;
  }
  return std::nullopt;
}
std::optional<PartialDetail> bath(const Details& d) {
  constexpr double scale = 10.0;
  const auto fixtures = fixturesIn(d.document);
  // The bath rooms: the ones with a unit bath in, else the ones named so.
  struct Bath {
    const RoomInfo* room;
    const FixtureInfo* unit;
  };
  std::vector<Bath> baths;
  for (const FixtureInfo& f : fixtures)
    if (f.kind == "unit_bath")
      if (const RoomInfo* r = d.roomAt(f.position, f.position.Z())) baths.push_back({r, &f});
  for (const RoomInfo& r : d.rooms)
    if ((r.name.find("浴室") != std::string::npos || r.name.find("ユニットバス") != std::string::npos) &&
        std::none_of(baths.begin(), baths.end(), [&](const Bath& b) { return b.room->id == r.id; }))
      baths.push_back({&r, nullptr});
  for (const Bath& b : baths) {
    const auto& outline = b.room->inner.size() >= 3 ? b.room->inner : b.room->centre;
    if (outline.size() < 3) continue;
    gp_XYZ sum(0, 0, 0);
    for (const gp_Pnt& p : outline) sum += p.XYZ();
    const gp_Pnt middle = b.unit ? b.unit->position : gp_Pnt(sum / static_cast<double>(outline.size()));
    // The outer wall the bath is nearest to first.
    std::vector<Wall> beside;
    for (const Wall& w : d.walls)
      if (std::any_of(b.room->walls.begin(), b.room->walls.end(), [&](const ObjectId& id) { return id == w.object->id; })) beside.push_back(w);
    const auto away = [&](const Wall& w) {
      const double s = gp_Vec(w.a, middle).Dot(w.along);
      return std::abs(gp_Vec(w.a, middle).Dot(w.in)) + std::max({0.0, -s, s - w.length});
    };
    std::stable_sort(beside.begin(), beside.end(), [&](const Wall& p, const Wall& q) { return away(p) + 1.0 < away(q); });
    for (const Wall& w : beside) {
      // through the room and out of its other side
      double across = 0;
      for (const gp_Pnt& p : outline) across = std::max(across, gp_Vec(w.a, p).Dot(w.in));
      auto f = foot(d, w, gp_Vec(w.a, middle).Dot(w.along), std::clamp(across + 250.0, 900.0, 1900.0), 700.0, scale);
      if (!f) continue;
      PartialDetail out;
      out.name = std::string(kPartialDetailTitle) + "（浴室まわり）";
      out.scale = scale;
      draw::View& view = f->m.view;
      draw::Table& t = out.table;
      t.title = "浴室まわりの仕様";
      t.headers = {"部位", "内容"};
      if (b.unit) {
        const FixtureFamily* family = nullptr;
        const FixtureProduct* p = b.unit->product ? fixtureProduct(b.unit->productId, &family) : nullptr;
        double u0 = 1e300, u1 = -1e300;
        for (const gp_Pnt& q : b.unit->outline()) {
          const double u = f->m.uv(q).X();
          u0 = std::min(u0, u), u1 = std::max(u1, u);
        }
        const double v = b.unit->position.Z() - f->floor, top = std::min(700.0, v + (p ? p->height : 2000.0));
        const bool past = u1 > f->inside;  // it goes on past the piece
        u1 = std::min(u1, f->inside);
        if (u1 - u0 > 100.0) {
          // its outer size only: from the floor it stands on up past the detail's top
          for (const auto& [a, c] : {std::pair{gp_Pnt2d(u0, top), gp_Pnt2d(u0, v)}, std::pair{gp_Pnt2d(u0, v), gp_Pnt2d(u1, v)}, std::pair{gp_Pnt2d(u1, v), gp_Pnt2d(u1, top)}}) {
            if (past && a.X() == u1) continue;
            Item i = lineOf(Pen::Visible, a, c);
            i.dash = 1;
            i.legend = "ユニットバスの外形（品番の寸法）";
            view.items.push_back(std::move(i));
          }
          // Lane drawpolish3: led to its own outline over the floor (at the floor's line the words read as the floor's), and the
          // floor's finish is not told under it.
          view.members.erase(std::remove_if(view.members.begin(), view.members.end(), [](const auto& k) { return k.text.find(" 床の仕上げ") != std::string::npos; }),
                             view.members.end());
          view.members.push_back({past ? gp_Pnt2d(u0, v + (top - v) * 0.3) : gp_Pnt2d(u1, v + (top - v) * 0.3), "ユニットバス " + (p ? p->size : std::string("品番 未確認"))});
          const double yd = 520.0;
          if (const auto faces = outlineOf(d.document, *w.object, f->m.spec.frame).along(false, yd); !faces.empty() && u0 > faces.back().second + 1)
            f->m.dimension(gp_Pnt2d(faces.back().second, yd), gp_Pnt2d(u0, yd), gp_Vec2d(0, 4.0 * scale), mm(u0 - faces.back().second));
        }
        t.rows.push_back({"ユニットバス", p ? (family ? family->maker + " " + (p->label.rfind(family->series, 0) == 0 ? std::string() : family->series + " ") : std::string()) + p->label : std::string("未入力")});
        if (p && p->installW > 0) t.rows.push_back({"据付必要寸法", mm(p->installW) + "×" + mm(p->installD) + " 以上（製造者の値）"});
        if (family) t.notes.push_back("ユニットバスの寸法の出どころ：" + fixtureSourceText(*family));
        t.notes.push_back("要確認：ユニットバスの下の床（床板・大引・根太）を張るか、基礎の上に脚で据えるか（モデルの床は浴室の下も通っています）。");
        t.notes.push_back("ユニットバスは外形の寸法だけを描いています。床下の脚・排水・点検口の位置は製造者の施工図によります。");
        t.notes.push_back("ユニットバスの下は、床の板と床の断熱を描いていません。浴室の下の断熱の取り方は確かめていません。");  // lane housefix1
      } else {
        const RoomFinish r = d.finishOf(*b.room);
        t.rows.push_back({"床", orNot(r.floor)});
        t.rows.push_back({"壁", orNot(r.wall)});
        t.rows.push_back({"天井", orNot(r.ceiling)});
        t.notes.push_back("床と壁の防水の層は、種類（部位の構成）に入れた物だけを描いています。");
      }
      footRows(d, w, t);
      view.items.push_back(wordsOf(gp_Pnt2d(f->inside * 0.6, 600.0), b.room->name, 3.0, 1));
      view.calculationNotes.push_back("一点鎖線：外壁の通り芯。層の名前と厚さはモデルの種類から。");
      out.view = std::move(view);
      extent(out.view);
      return out;
    }
  }
  return std::nullopt;
}

// ---- 窓まわり: the head and the sill in section, the two jambs in plan ----
std::optional<PartialDetail> window(const Details& d) {
  const auto rows = openingSchedule(d.document).rows;
  for (const Wall& w : d.walls) {
    const OpeningRow* best = nullptr;
    const double from = gp_Vec(w.a, w.at).Dot(w.along);
    const auto sOf = [&](const OpeningRow& r) { return gp_Vec(w.a, gp_Pnt(r.center.X(), r.center.Y(), 0)).Dot(w.along); };
    // A bay window's own body is on the wall's face there: not the window as it is mostly set.
    const auto bay = [&](const OpeningRow& r) {
      for (const Object& o : d.document.objects()) {
        if (attr(o, "kind") != "baywindow") continue;
        const auto b = boxOf(d.document, o);
        if (!b || r.bottom > b->z1 || r.bottom + r.height < b->z0) continue;
        const auto [s0, s1] = reachOf(*b, w.a, w.along);
        const auto [d0, d1] = reachOf(*b, w.a, w.in);
        if (sOf(r) > s0 && sOf(r) < s1 && d0 < 300.0 && d1 > -300.0) return true;
      }
      return false;
    };
    for (const OpeningRow& r : rows)
      if (!bay(r) && r.host == w.object->id && r.kind == "window" && r.sill > 300.0 && (!best || std::abs(sOf(r) - from) < std::abs(sOf(*best) - from))) best = &r;
    if (!best) continue;
    const double s = sOf(*best);
    // Lane slopewin1: the head where the detail is cut (a quarter of the width along the wall's line from the middle).
    const bool sameWay = w.along.Dot(gp::DZ().Crossed(best->normal)) > 0;
    const double head = best->bottom + best->shape().topAt(best->width * (sameWay ? 0.75 : 0.25));
    PartialDetail out;
    out.scale = 5.0;
    const double sp = out.scale;
    // Off the window's middle (its meeting stiles).
    const gp_Pnt at = w.a.Translated(w.along * (s + best->width * 0.25));
    constexpr double kOut = 130.0, kIn = 260.0, kInto = 130.0, kBeyond = 260.0;
    Maker top{d, sp, d.section(gp_Pnt(at.X(), at.Y(), head), w.in, sp), {}};
    top.spec.window = std::array<double, 4>{-kOut - 60.0, -kInto, kIn, kBeyond};
    Maker low{d, sp, d.section(gp_Pnt(at.X(), at.Y(), best->bottom), w.in, sp), {}};
    low.spec.window = std::array<double, 4>{-kOut - 60.0, -kBeyond, kIn, kInto};
    if (!top.make() || !low.make()) continue;
    const auto level = d.levelAt(best->bottom);
    const auto fromFloor = [&](double z) { return level ? level->name + signedMm(z - level->elevation) : std::string(); };
    top.layers(*w.object, "外壁", "外から", false, 190.0, false, gp_Pnt2d(-kOut - 30.0, 190.0), true, 0.0);
    top.members(gp_Pnt2d(0, 0), kMembers);
    low.members(gp_Pnt2d(0, 0), kMembers);
    namedParts(top);
    namedParts(low);
    const auto faces = outlineOf(d.document, *w.object, top.spec.frame).along(false, 190.0);
    const double f0 = faces.empty() ? -90.0 : faces.front().first, f1 = faces.empty() ? 90.0 : faces.back().second;
    top.height(head, "窓の上端 " + fromFloor(head), f1 + 2.0 * sp);
    low.height(best->bottom, "窓の下端 " + fromFloor(best->bottom), f1 + 2.0 * sp);
    top.breakLine(gp_Pnt2d(f0, kBeyond), gp_Pnt2d(f1, kBeyond));
    top.breakLine(gp_Pnt2d(f0, -kInto), gp_Pnt2d(f1, -kInto));
    low.breakLine(gp_Pnt2d(f0, kInto), gp_Pnt2d(f1, kInto));
    low.breakLine(gp_Pnt2d(f0, -kBeyond), gp_Pnt2d(f1, -kBeyond));
    for (Maker* m : {&top, &low}) {
      const auto& win = *m->spec.window;
      m->view.items.push_back(lineOf(Pen::Grid, gp_Pnt2d(0, win[1]), gp_Pnt2d(0, win[3])));
    }
    top.view.members.push_back({gp_Pnt2d((f0 + f1) / 2, -kInto * 0.5), "サッシ " + best->mark + (best->fitting.empty() ? "" : " " + best->fitting)});

    // The jambs, looking down with the outside at the bottom.
    // (Lane slopewin1: under both ends of a top edge that is not level.)
    const double lowEnd = std::min(best->shape().leftHeight(), best->shape().rightHeight());
    const double cutZ = best->bottom + (lowEnd > 100.0 ? lowEnd : best->height) / 2;
    const gp_Dir right(w.in.Crossed(gp_Vec(0, 0, 1)));
    const auto jamb = [&](double sign) {
      const gp_Pnt corner = w.a.Translated(w.along * (s + sign * best->width / 2));
      draw::ViewSpec p = draw::planView(cutZ);
      p.frame = gp_Ax3(gp_Pnt(corner.X(), corner.Y(), cutZ), gp::DZ(), right);
      p.depth = 150.0;
      p.paperScale = p.hatchScale = sp;
      p.layerLineWidth = 0.18;
      p.annotations = p.grid = p.levels = false;
      p.insulation = true;
      p.withoutSite = true;
      const bool wallOnRight = sign * w.along.Dot(gp_Vec(right)) > 0;
      // Lane drawpolish4 (例題K: a wall meeting the jamb, with a door beside it): of what stands on the room's side a stub only.
      p.window = std::array<double, 4>{wallOnRight ? -kInto : -kBeyond, -kOut - 40.0, wallOnRight ? kBeyond : kInto, std::min(kIn - 40.0, f1 + 45.0)};
      return std::pair{Maker{d, sp, p, {}}, wallOnRight};
    };
    auto a = jamb(-1.0), b = jamb(1.0);
    if (!a.first.make() || !b.first.make()) continue;
    for (auto* j : {&a, &b}) {
      Maker& m = j->first;
      // The storey plans' large ring round a through column covers the jamb at this scale: its name says it.
      m.view.items.erase(std::remove_if(m.view.items.begin(), m.view.items.end(), [&](const Item& i) {
        if (i.kind != Item::Kind::Arc) return false;
        for (const Object& o : d.document.objects()) {
          if (attr(o, "kind") != "through_column") continue;
          if (const auto c = boxOf(d.document, o); c && m.uv(gp_Pnt((c->x0 + c->x1) / 2, (c->y0 + c->y1) / 2, cutZ)).Distance(i.centre) < 5.0) return true;
        }
        return false;
      }), m.view.items.end());
      m.view.symbols.clear();
      m.members(gp_Pnt2d(0, 0), {"column", "through_column", "stud"});
      const auto& win = *m.spec.window;
      const double wallEnd = j->second ? kBeyond : -kBeyond, openEnd = j->second ? -kInto : kInto;
      m.breakLine(gp_Pnt2d(wallEnd, f0), gp_Pnt2d(wallEnd, f1));
      m.breakLine(gp_Pnt2d(openEnd, f0), gp_Pnt2d(openEnd, f1));
      m.view.items.push_back(lineOf(Pen::Grid, gp_Pnt2d(win[0], 0), gp_Pnt2d(win[2], 0)));
    }
    Maker& leftJamb = a.second ? b.first : a.first;
    Maker& rightJamb = a.second ? a.first : b.first;

    out.name = std::string(kPartialDetailTitle) + "（窓まわり）";
    draw::View view = std::move(top.view);
    const auto title = [&](double u, double v, const std::string& words) { view.items.push_back(wordsOf(gp_Pnt2d(u, v), words, 3.0, 1)); };
    title(0, -kInto - 9.0 * sp, "上枠まわり（断面）");
    const double dv = -kInto - 16.0 * sp - kInto;
    place(view, std::move(low.view), 0, dv);
    title(0, dv - kBeyond - 9.0 * sp, "下枠まわり（断面）");
    const double du = kIn + 56.0 * sp + kBeyond, jv = -40.0;  // clear of the heights' words
    place(view, std::move(leftJamb.view), du, jv);
    place(view, std::move(rightJamb.view), du + kInto + 14.0 * sp + kInto, jv);
    // Lane refcompare4: the window's height and width across the breaks, and the wall's faces from the line.
    const auto across = [&](const gp_Pnt2d& p, const gp_Pnt2d& q, const gp_Vec2d& offset, double value) { view.dimensions.push_back({p, q, offset, mm(value)}); };
    across(gp_Pnt2d(f0, dv), gp_Pnt2d(f0, 0), gp_Vec2d(-8.0 * sp, 0), best->height);
    across(gp_Pnt2d(du, jv + f0), gp_Pnt2d(du + 2 * kInto + 14.0 * sp, jv + f0), gp_Vec2d(0, -8.0 * sp), best->width);
    if (f0 < -1.0) across(gp_Pnt2d(f0, kBeyond), gp_Pnt2d(0, kBeyond), gp_Vec2d(0, 6.0 * sp), -f0);
    if (f1 > 1.0) across(gp_Pnt2d(0, kBeyond), gp_Pnt2d(f1, kBeyond), gp_Vec2d(0, 6.0 * sp), f1);
    title(du + kInto + 7.0 * sp, jv - kOut - 40.0 - 12.0 * sp, "縦枠まわり（平面。下が外）　窓の幅 " + mm(best->width));
    view.calculationNotes.push_back("一点鎖線：外壁の通り芯。窓の中ほどは省略（破断線）。層の名前と厚さはモデルの種類から。");
    view.keyPlan = sectionKeyPlan(d.document, top.spec, "a");
    draw::Table& t = out.table;
    t.title = "窓まわりの仕様";
    t.headers = {"部位", "内容"};
    const RoomInfo* room = d.roomAt(at.Translated(w.in * 600.0), level ? level->elevation : best->bottom);
    t.rows.push_back({"符号", best->mark + (room ? "（" + (level ? level->name + " " : std::string()) + room->name + "）" : std::string())});
    t.rows.push_back({"大きさ", "幅 " + mm(best->width) + "×高さ " + mm(best->height)});
    t.rows.push_back({"建具", orNot(best->fitting)});
    t.rows.push_back({"品番", orNot(best->product)});
    t.rows.push_back({"ガラス", orNot(best->glass)});
    if (!best->fireSpec.empty()) t.rows.push_back({"防火設備", best->fireSpec});
    t.rows.push_back({"外壁の断熱", orNot(Modeler::insulationText(*w.object))});
    t.notes.push_back("サッシの枠の断面の形、防水紙・防水テープ・シーリング、額縁の納まりはモデルに無いので描いていません（サッシの製造者の納まり図によります）。");
    out.view = std::move(view);
    extent(out.view);
    return out;
  }
  return std::nullopt;
}
}  // namespace

std::vector<PartialDetail> partialDetails(const Document& document) {
  std::vector<PartialDetail> out;
  const Details d(document);
  if (d.walls.empty()) return out;
  for (auto* make : {&eave, &window, &sill, &bath})
    if (auto made = (*make)(d)) out.push_back(std::move(*made));
  return out;
}

draw::Table partialDetailTable(const std::vector<PartialDetail>& details) {
  draw::Table out;
  out.title = std::string(kPartialDetailTitle) + "の仕様";
  out.headers = {"図", "部位", "内容"};
  std::set<std::pair<std::string, std::string>> told;  // the same foundation and wall under two of them: once
  for (const PartialDetail& d : details) {
    std::string part = d.table.title;  // 「軒先まわりの仕様」 -> 「軒先まわり」
    if (const auto at = part.rfind("の仕様"); at != std::string::npos) part.erase(at);
    for (const auto& row : d.table.rows)
      if (told.insert({row[0], row[1]}).second) out.rows.push_back({part, row[0], row[1]});
    for (const std::string& n : d.table.notes) out.notes.push_back(part + "：" + n);
  }
  return out;
}
}  // namespace sbr::doc
