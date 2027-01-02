// Lane exterior1: the construction set's 部分詳細図. See PartialDetails.h.
#include "DrawTogether.h"  // lane drawspeed1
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
#include "sbr/OpeningSymbols.h"  // lane detailrest2
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"  // lane detailrest1
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/FoundationInsulation.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/FireEnvelope.h"  // lane partshape1
#include "sbr/doc/RoofParts.h"  // lane partshape1
#include "sbr/doc/RoofBoards.h"  // lane panelfix2
#include "sbr/doc/Porch.h"  // lane detailrest1
#include "sbr/doc/RoofLayers.h"  // lane drawreview7
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetailSheets.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/SheetNotes.h"  // lane drawreview7
#include "sbr/doc/SpecInputs.h"  // lane partshape1
#include "sbr/doc/StairWork.h"  // lane detailrest1

#include "DetailSheet.h"  // lane partdetail2
#include "BuildingParts.h"  // lane partshape1
#include "GroundWork.h"
#include "EaveFigure.h"  // lane partshape1
#include "SillFigure.h"  // lane partshape1
#include "SillPacking.h"  // lane drawfix3
#include "MaterialMark.h"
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
Outline outlineOf(const TopoDS_Shape& shape, const gp_Ax3& frame) {
  Outline out;
  try {
    BRepAlgoAPI_Section cut;  // the arguments stay as they are (CLAUDE.md: the model's shapes are shared)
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
Outline outlineOf(const Document& document, const Object& o, const gp_Ax3& frame) {
  TopoDS_Shape shape = document.worldShape(o);
  if (attr(o, "kind") == "slab") {  // lane housefix1: as the sections draw it, not under a unit bath
    const DrawnOnce once = drawnOnce(document);
    if (const auto floor = once.floors.find(o.id); floor != once.floors.end()) shape = floor->second.open;
  }
  return outlineOf(shape, frame);
}
// Lane detailrest2: the frame, the leaf and the glass of one opening as the model has them, and which of their sizes a person gave.
struct FittingHere {
  std::vector<draw::FittingSolid> solids;
  std::vector<std::pair<gp_Pnt, gp_Pnt>> symbol;  // the plan symbol's lines (its arcs in short pieces)
  std::string words;  // 「枠の見付 30、ガラスの厚さ 未入力」
  std::string face, depth, reveal;  // the frame's, as given ("" when not)
  draw::FittingEdges edges;  // lane detailrest3
  double undercut = 0, sillUp = 0, sillWide = 0, casingWide = 0, casingThick = 0;  // the gap under the leaf and the 敷居's height, where both are drawn (0: not given)
  bool casingDrawn = false, sillDrawn = false;
};
FittingHere fittingHere(const Document& document, const OpeningRow& row, double z) {
  FittingHere out;
  const Object* host = document.find(row.host);
  if (!host) return out;
  const std::set<std::string> only{row.host};
  for (draw::FittingSolid& s : draw::fittingSolids(document, &only, draw::FittingUse::Drawing))  // (the plain form: lane sashmodel1)
    if (s.openingId == row.openingId && s.part != "symbol" && s.part != "handle") out.solids.push_back(std::move(s));
  draw::SymbolOptions symbols;
  symbols.z = z;  // of every wall: a door beside this one has its symbol in the piece too (例題H, three lines under a post)
  for (const TopoDS_Edge& e : draw::openingSymbols(document, symbols)) {
    const BRepAdaptor_Curve curve(e);
    const int pieces = curve.GetType() == GeomAbs_Line ? 1 : 32;
    const auto at = [&](int k) { return curve.Value(curve.FirstParameter() + (curve.LastParameter() - curve.FirstParameter()) * k / pieces); };
    for (int k = 0; k < pieces; ++k) out.symbol.push_back({at(k), at(k + 1)});
  }
  const json all = json::parse(attr(*host, "opening_fittings"), nullptr, false);
  const json own = all.is_object() ? all.value(row.openingId, json::object()) : json::object();
  const auto has = [&](const char* part) { return std::any_of(out.solids.begin(), out.solids.end(), [&](const auto& s) { return s.part == part; }); };
  for (const auto& [part, key, name] : {std::tuple{"frame", "frame", "枠の見付"}, std::tuple{"sash", "sash", "框の見付"}, std::tuple{"leaf", "leaf", "戸の厚さ"}, std::tuple{"glass", "glass", "ガラスの厚さ"}})
    if (has(part)) out.words += (out.words.empty() ? "" : "、") + std::string(name) + " " + (own.contains(key) && own.at(key).is_number() ? mm(own.at(key).get<double>()) : "未入力");
  for (const auto& [key, to] : {std::pair{"frame", &out.face}, std::pair{"frame_depth", &out.depth}, std::pair{"reveal", &out.reveal}})
    if (own.contains(key) && own.at(key).is_number()) *to = mm(own.at(key).get<double>());
  {  // lane detailrest3
    const auto size = [&](const char* key) { return own.contains(key) && own.at(key).is_number() ? own.at(key).get<double>() : 0.0; };
    out.edges = draw::fittingEdges(own.dump());
    out.undercut = size("undercut");
    out.sillDrawn = size("threshold_height") > 0 && size("threshold_width") > 0 && row.sill < 1.0;
    out.sillWide = size("threshold_width"), out.casingWide = size("casing_width"), out.casingThick = size("casing_thickness");
    out.sillUp = row.sill < 1.0 ? size("threshold_height") : 0.0;
    out.casingDrawn = size("casing_width") > 0 && size("casing_thickness") > 0 && !row.shape().raked();
  }
  if (!out.depth.empty()) out.words += (out.words.empty() ? "" : "、") + std::string("枠の見込み ") + out.depth;
  if (!out.reveal.empty()) out.words += (out.words.empty() ? "" : "、") + std::string("ちり ") + out.reveal;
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
                        const std::map<std::size_t, std::string>& beside = {}, const std::vector<Modeler::TypeLayer>* written = nullptr) {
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
    const auto& told = written && written->size() == layers.size() ? (*written)[i] : layers[i];  // lane panelfix2
    out.items.push_back(wordsOf(gp_Pnt2d(column.X() + side * 2.2 * sp, v), told.name + (told.thickness > 0 ? " " + thicknessText(told.thickness) : "") +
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
    for (const auto& k : view.bracingMarks) {
      if (!shown(k.at)) continue;
      // base499 (例題F 土台まわり: 「地盤 +70」 written in the footing, its leader out of the empty ground): led to what it names, not to
      // where its words were first put; the ground told from the GL, the one height these sheets mark it by (+70 was from the
      // site's ±0, which is not on them, and stood under the GL's line).
      gp_Pnt2d at = k.target.value_or(k.at);
      std::string words = k.text;
      if (words.rfind("地盤 ", 0) == 0 && spec.kind == draw::ViewKind::Section)
        if (d.gl) {
          const long off = std::lround(at.Y() - vOf(*d.gl));
          words = "地盤 GL" + (off == 0 ? std::string("±0") : (off > 0 ? "+" : "-") + std::to_string(std::abs(off)));
          const double left = at.X() - (*spec.window)[0], right = (*spec.window)[2] - at.X();
          at.SetX(at.X() + (left < right ? -left : right) * 0.5);  // the part of the line out from the foundation
        }
      view.members.push_back({at, words});
    }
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
        const bool slanting = i.kind == Item::Kind::Line && i.pen == Pen::Hatch && i.points.size() == 2 &&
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
      const std::string boards = floorBoardsOf(d.document, o);  // base499: the structure's sheets name them
      view.members.push_back({mid, part + "：" + (boards.empty() ? "構成 未入力（厚さ " + thicknessText(run.second - run.first) + "）" : boards)});
      // Lane drawpolish4 (例題E〜N 土台まわり): the insulation drawn under the boards has its name too.
      if (const std::string insulation = Modeler::insulationText(o); !insulation.empty() && upright && part.rfind("床", 0) == 0) {
        // base499: `upright` is the way the layers are met (up a floor's thickness): the name was never written; and in the band drawn.
        double v = run.first - 20.0;
        const DrawnOnce once = drawnOnce(d.document);
        const auto given = nlohmann::json::parse(attr(o, "insulation"), nullptr, false);
        if (const auto floor = once.floors.find(o.id); floor != once.floors.end() && floor->second.onMembers && given.is_object()) {
          const double thick = given.contains("thickness_mm") && given.at("thickness_mm").is_number() && given.at("thickness_mm").get<double>() > 0 ? given.at("thickness_mm").get<double>() : 45.0;
          v = vOf(floor->second.insulationTop(thick)) - thick / 2;
        }
        view.members.push_back({gp_Pnt2d(mid.X(), v), "断熱：" + insulation});
      }
      if (boards.empty()) missing.push_back(part);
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
    const auto written = writtenLayers(d.document, o);
    auto made = layerColumn(heading, usage->layers, upright, at, run.first, run.second, firstAtHigh, column, left, sp, textHeight, beside,
                            written ? &written->layers : nullptr);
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
    if (!plan && roles.count("sill"))
      if (const auto packing = detail::drawSillPacking(d.document, spec.frame, view, *spec.window, sp, centre)) view.members.push_back({packing->at, packing->words});
  }
  // Lane drawsmall3 (例題E 土台まわり: the floor's boards stood 36 mm over the 大引 with nothing between): the joist that runs with the
  // cut, just past it, as it is seen there: its underside and its end, thin, and its name.
  // Lane workset4: `from`, `to`: in that part of the window (an inner wall has a floor on both its sides); what was drawn.
  std::optional<std::pair<double, double>> joistBeyond(double under, double over, double from = -1e300, double to = 1e300) {
    const gp_Pnt o = spec.frame.Location();
    const gp_Vec n(spec.frame.Direction()), x(spec.frame.XDirection());
    std::array<double, 4> w = *spec.window;
    w[0] = std::max(w[0], from), w[2] = std::min(w[2], to);
    const double least = from > -1e299 || to < 1e299 ? 100.0 : 200.0;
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
      if (n1 > 1 || -n1 >= nearest || n1 - n0 > 200.0 || u1 - u0 < 600.0 || v1 < under || v0 > over || std::min(u1, w[2]) - std::max(u0, w[0]) < least) continue;
      nearest = -n1, body = std::array<double, 4>{u0, v0, u1, v1};
      name = part.value("role_name", std::string("根太")) + " " + part.value("section", std::string()) + "（切り口の向こう）";
    }
    if (!body) return std::nullopt;
    const double a = std::max((*body)[0], w[0]), b = std::min((*body)[2], w[2]), v0 = (*body)[1], v1 = std::min((*body)[3], over);
    if (v1 - v0 < 5.0) return std::nullopt;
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
    return std::pair{a, b};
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
    Item i;
    i.kind = Item::Kind::Polyline;
    i.pen = Pen::Text;
    i.width = 0.13;
    i.points = draw::breakLineOf(a, b, sp);
    if (i.points.empty() || a.Distance(b) < 1.0) return;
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
  // Lane workset4 (例題N 室内の戸まわり: 「床の断熱」 pointed into the 土台 between its two sides): beside the timber cut there.
  for (auto& k : m.view.members) {
    if (k.text.find("断熱") == std::string::npos) continue;
    const auto& w = *m.spec.window;
    for (const auto& part : m.d.parts) {
      const Object* o = m.d.document.find(part.value("id", std::string()));
      if (!o || !m.d.document.isVisible(o->id) || part.value("role", std::string()) == "floor_sheathing") continue;
      const auto b = boxOf(m.d.document, *o);
      if (!b || m.vOf(b->z0) > k.at.Y() || m.vOf(b->z1) < k.at.Y()) continue;
      for (const auto& [lo, hi] : outlineOf(m.d.document, *o, m.spec.frame).along(false, k.at.Y())) {
        if (lo > k.at.X() || hi < k.at.X() || hi - lo > 300.0) continue;
        if (w[2] - hi > 60.0) k.at.SetX(hi + 40.0);
        else if (lo - w[0] > 60.0) k.at.SetX(lo - 40.0);
        break;
      }
    }
  }
}
std::string orNot(const std::string& s) { return s.empty() ? std::string("未入力") : s; }
const std::set<std::string> kMembers{"sill", "floor_girder", "joist", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "purlin",
                                     "lintel", "window_sill", "floor_sheathing", "fascia"};

// The wall's build-up either side of its columns, its faces (`outer`, `inner`) read already.
template <class Scene>
void readWallLayers(const Details& d, const Wall& w, Scene& s) {
  const auto usage = Modeler::layerUsage(d.document, *w.object);
  if (usage && !usage->layers.empty()) {
    std::size_t core = usage->layers.size();
    const json roles = json::parse(attr(*w.object, "wall_layers"), nullptr, false);
    for (std::size_t k = 0; k < usage->layers.size() && core == usage->layers.size(); ++k)
      if (roles.is_array() && roles.size() == usage->layers.size() ? roles[k].is_object() && roles[k].value("role", std::string()) == "core" : usage->layers[k].name.find("柱") != std::string::npos) core = k;
    if (core < usage->layers.size()) {
      s.layered = true;
      s.coreOut = s.outer;
      for (std::size_t k = 0; k < core; ++k) s.coreOut += usage->layers[k].thickness, s.outside.insert(s.outside.begin(), {usage->layers[k].name, usage->layers[k].thickness});
      s.coreIn = s.coreOut + usage->layers[core].thickness;
      for (std::size_t k = core + 1; k < usage->layers.size(); ++k) s.inside.push_back({usage->layers[k].name, usage->layers[k].thickness});
      const json given = json::parse(attr(*w.object, "insulation"), nullptr, false);
      if (given.is_object() && given.value("placement", std::string("fill")) == "fill") {
        const double thick = given.contains("thickness_mm") && given.at("thickness_mm").is_number() ? given.at("thickness_mm").get<double>() : 0;
        s.insulationName = Modeler::insulationText(*w.object);
        if (!s.insulationName.empty()) s.insulation = thick > 0 ? thick : s.coreIn - s.coreOut;
      }
    }
  }
}
template <class Scene>
void readWall(const Details& d, const Wall& w, const gp_Ax3& frame, double z, Scene& s) {
  if (const auto runs = outlineOf(d.document, *w.object, frame).along(false, z - frame.Location().Z()); !runs.empty()) s.outer = runs.front().first, s.inner = runs.front().second;
  readWallLayers(d, w, s);
}

// The roof's edge past the wall `w`, cut at `at`: 軒先, or (`verge`) けらば, on `run`, what goes out past the wall there, the roof falling `fall`.
PartialDetail roofEdge(const Details& d, const Wall& w, const gp_Pnt& at, const draw::ViewSpec& spec, const Object& roof, const Outline& cut, double u0, double slope,
                       const Object* beam, bool verge = false, const Object* run = nullptr, double fall = 0) {
    // Lane partshape1: drawn part by part (EaveFigure.h) from what the cut and the model say here.
    const gp_Ax3 frame = spec.frame;
    const gp_Vec n(frame.Direction()), x(frame.XDirection());
    const double base = frame.Location().Z(), cosine = 1 / std::sqrt(1 + (verge ? fall * fall : slope * slope));
    const auto low = cut.along(true, u0 + 60.0);
    const auto level = d.levelAt(w.z0);
    const RoomInfo* room = d.roomAt(at.Translated(w.in * 600.0), level ? level->elevation : w.z0);
    RoomFinish finish;
    if (room) finish = d.finishOf(*room);
    const SpecInputs inputs = specInputsOf(d.document);
    const auto given = [&](const char* key) { const auto it = inputs.items.find(key); return it == inputs.items.end() ? std::string() : it->second; };
    std::vector<std::string> check;
    detail::EaveScene s;
    s.slope = slope, s.edge = u0, s.under = low.front().first - slope * (u0 + 60.0) + base;
    s.verge = verge, s.fall = fall;
    const double zRef = verge ? s.under : w.z1;  // about its height
    readWall(d, w, frame, zRef - std::min(400.0, (zRef - w.z0) / 2), s);
    s.wallFinish = finish.wall;
    // The roof's layers; what carries the boards.
    if (const auto usage = Modeler::layerUsage(d.document, roof); usage && !usage->layers.empty())
      for (const auto& l : usage->layers) s.roof.push_back({l.name, l.thickness});
    s.timberInLayers = false;
    for (const detail::FootLayer& l : s.roof) {
      if (l.name.find("通気") != std::string::npos) s.ventLayer = true;
      else if (l.name.find("垂木") != std::string::npos) s.timberInLayers = true, s.timberDepth = l.thickness;
    }
    const double whole = (low.back().second - low.front().first) * cosine;
    if (s.roof.empty()) s.roof = {{"屋根材（構成 未入力）", 5.0}, {"野地板", std::max(5.0, whole - 5.0)}};
    double nearRafter = 1e300, nearTie = 700.0;
    std::optional<detail::FootMember> past;
    for (const auto& part : d.parts) {
      const std::string role = part.value("role", std::string());
      if (role != "eave_beam" && role != "roof_beam" && role != "fascia" && role != "rafter" && role != "purlin" && role != "sloped_beam" && role != "eave_arm" && role != "verge_arm") continue;
      const Object* object = d.document.find(part.value("id", std::string()));
      const auto b = object && d.document.isVisible(object->id) ? boxOf(d.document, *object) : std::nullopt;
      if (!b || b->z1 < zRef - 1200.0 || b->z0 > zRef + 1500.0) continue;
      const auto [n0, n1] = reachOf(*b, frame.Location(), n);
      const auto [p0, p1] = reachOf(*b, frame.Location(), x);
      const bool cutHere = n0 < 1 && n1 > -1;
      detail::FootMember member{role, part.value("role_name", role) + " " + part.value("section", std::string()), p0, b->z0, p1, b->z1, p1 - p0 > 250.0, false};
      if (verge) {
        if (run && object->id == run->id) s.run = member;
        if ((role == "rafter" || role == "sloped_beam") && cutHere && !member.along && p0 < 900.0 && p1 > u0 - 1.0) {
          s.rafters.push_back((p0 + p1) / 2), s.rafterWidth = p1 - p0, s.timberName = member.name;
          if (role == "sloped_beam" && !s.timberInLayers)
            if (const auto up = outlineOf(d.document, *object, frame).along(true, (p0 + p1) / 2); !up.empty()) s.timberDepth = (up.front().second - up.front().first) * cosine;
        }
        continue;
      }
      if (role == "rafter") {
        const double away = std::max({0.0, n0, -n1});
        if (member.along && p0 < u0 + 200.0 && p1 > -100.0 && away < nearRafter) nearRafter = away, s.timberName = member.name;
      } else if (role == "sloped_beam" || role == "eave_arm") {
        if (beam && object->id == beam->id && !s.timberInLayers) {
          s.timberName = member.name;
          for (const double u : {u0 + 200.0, -200.0, 200.0, 450.0})
            if (const auto run = outlineOf(d.document, *beam, frame).along(true, u); !run.empty()) {
              s.timberDepth = (run.front().second - run.front().first) * cosine;
              break;
            }
        }
      } else if (role == "fascia") {
        if (cutHere && !member.along && std::abs(p1 - u0) < 80.0) s.fascia = member;
      } else if (cutHere && !member.along && p0 < 60.0 && p1 > -60.0 && std::abs(b->z1 - w.z1) < 700.0) {
        if (!s.beam || role == "eave_beam") s.beam = member;
      } else if (role != "purlin" || cutHere) {
        if (p1 < 100.0 || p0 > 900.0) continue;
        if (cutHere) s.members.push_back(member);
        else if (member.along && n1 < 1 && -n1 < nearTie) nearTie = -n1, member.beyond = true, past = member;
      }
    }
    if (past) s.members.push_back(*past);
    if (s.timberName.empty()) s.timberName = s.timberInLayers ? "垂木（せい " + thicknessText(s.timberDepth) + "）" : "垂木・登り梁：未入力";
    // Its insulation: between the 垂木, or on the boards; else the ceiling's.
    const auto thicknessOf = [](const Object& o) {
      const json j = json::parse(attr(o, "insulation"), nullptr, false);
      return j.is_object() && j.contains("thickness_mm") && j.at("thickness_mm").is_number() ? j.at("thickness_mm").get<double>() : 0.0;
    };
    const std::string over = Modeler::insulationText(roof);
    if (!over.empty() && thicknessOf(roof) > 0) {
      const json j = json::parse(attr(roof, "insulation"), nullptr, false);
      if (j.value("placement", std::string("fill")) == "fill") {
        s.roofInsulation = thicknessOf(roof), s.roofInsulationName = over;
        const double room_ = s.timberDepth - (s.ventLayer ? 0 : 30);
        if (s.roofInsulation > room_ + 1)
          check.push_back("屋根の断熱材 " + thicknessText(s.roofInsulation) + " mm は " + s.timberName + " の間に入り切らないので、通気層 30 を取って下へ下げて描いています（断熱材の受け方を決める）");
      } else {
        std::size_t k = 1;
        while (k < s.roof.size() && (s.roof[k].name.find("下葺") != std::string::npos || s.roof[k].name.find("瓦桟") != std::string::npos)) ++k;
        s.roof.insert(s.roof.begin() + static_cast<std::ptrdiff_t>(k), {"断熱材 " + over, thicknessOf(roof)});
        check.push_back("屋根の外張りの断熱材は、モデルの屋根の厚さに入っていない分だけ屋根の上端を上げて描いています");
      }
    }
    const std::vector<ObjectId> insulated = over.empty() ? insulatedCeilingsUnder(d.document, roof) : std::vector<ObjectId>();
    const Object* insulatedCeiling = insulated.empty() ? nullptr : d.document.find(insulated.front());
    if (room && level && finish.ceilingHeight > 0 && !finish.slopedCeiling) {
      s.ceiling = ceilingUndersideZ(level->elevation, finish.floorOffset, finish.ceilingHeight);
      if (*s.ceiling > (s.beam ? s.beam->z1 : zRef) || *s.ceiling < zRef - 900.0) s.ceiling.reset();
      s.ceilingName = finish.ceiling;
      for (const Object& o : d.document.objects())
        if (attr(o, "kind") == "ceiling" && attr(o, "room") == room->id) {
          if (const auto b = boxOf(d.document, o); b && b->z1 - b->z0 < 60.0) s.ceilingThick = b->z1 - b->z0;
          insulatedCeiling = insulatedCeiling && !Modeler::insulationText(o).empty() ? &o : insulatedCeiling;
        }
    }
    if (insulatedCeiling)
      if (const auto layer = ceilingInsulationLayer(d.document, *insulatedCeiling))
        s.ceilingInsulation = layer->thickness, s.ceilingInsulationLow = layer->bottom, s.ceilingInsulationName = Modeler::insulationText(*insulatedCeiling);
    s.slopedCeiling = finish.slopedCeiling && s.roofInsulation > 0;
    // What is on the edge.
    for (const PlacedRoofPart& p : roofParts(d.document))
      if (p.roof == roof.id && p.spec.kind == "roof_gutter") s.gutterWidth = p.spec.width, s.gutterHeight = p.spec.height, s.gutterHalf = p.spec.shape != "box";
    s.soffit = soffitWords(d.document), s.gutterName = given("ext_gutter"), s.fasciaName = given("ext_fascia");
    if (s.fasciaName.empty()) s.fasciaName = construction::fasciaFinishWords(d.document);
    if (s.beam) {
      const std::string name = s.beam->name.substr(0, s.beam->name.find(' '));
      s.beamHeight = name + "の天端" + (level ? " " + levelLabel(d.document, level->name) + signedMm(s.beam->z1 - level->elevation) : std::string());
    }

    if (s.beam && s.layered && s.outside.size() > 1 && !draw::parts::isCavity(s.outside[0].name) && !draw::parts::isSiding(s.outside[0].name) && s.beam->u0 < s.coreOut - 0.6)
      check.push_back("桁が柱の外面より " + thicknessText(s.coreOut - s.beam->u0) + " mm 出ているので、" + s.outside[0].name + "は桁の下端で止まり、桁に釘を打てません（桁の位置か幅を確かめる）");
    detail::FootFigure figure = detail::eaveFigure(s);
    PartialDetail out;
    out.name = std::string(kPartialDetailTitle) + (verge ? "（けらば）" : "（軒先）");
    out.scale = figure.scale;
    draw::Table& t = out.table;
    t.title = verge ? "けらばまわりの仕様" : "軒先まわりの仕様";
    t.headers = {"部位", "内容"};
    char pitch[32];
    std::snprintf(pitch, sizeof pitch, "%g/10", std::round((verge ? fall : slope) * 100.0) / 10.0);
    t.rows.push_back({"屋根勾配", pitch});
    t.rows.push_back({verge ? "けらばの出" : "軒の出", mm(-u0) + "（外壁の通り芯から）"});
    for (const auto& line : construction::roofPartLines(d.document))  // lane roofparts1: the frame's own parts
      if ((line.role == "verge_arm") == verge) t.rows.push_back({line.name, line.words});
    // Lane drawreview7: a roof over an insulated ceiling has none of its own: that ceiling's, as the 外壁・屋根の構成 has it.
    if (insulatedCeiling)
      t.rows.push_back({ceilingInsulationPosition(*insulatedCeiling) == "beam_top" ? "桁上の断熱" : "天井の断熱", orNot(Modeler::insulationText(*insulatedCeiling))});
    else
      t.rows.push_back({"屋根の断熱", orNot(over)});
    t.rows.push_back({"外壁の断熱", orNot(Modeler::insulationText(*w.object))});
    if (room) t.rows.push_back({"天井（" + room->name + "）", orNot(finish.ceiling)});
    t.notes.push_back("防火の仕様は「外壁・屋根の構成」。");
    out.view = std::move(figure.view);
    std::string standard;
    for (const std::string& name : figure.standard) standard += (standard.empty() ? "" : "・") + name;
    std::vector<std::string>& notes = out.view.calculationNotes;
    notes = {"一点鎖線：外壁の通り芯。寸法は mm。屋根・壁の層と部材はモデルの値。",
             "標準の納まりで描いた所：" + standard + "。変える時は 屋根の種類・屋根の部品・外部仕上表の窓で入れる。形は標準的な例で、製品は施工図による。"};
    for (const std::string& c : check) notes.push_back("要確認：" + c + "。");
    out.view.keyPlan = sectionKeyPlan(d.document, spec, "a");
    return out;
}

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
    const double here = gp_Vec(w->a, first.at).Dot(w->along);
    gp_Pnt at = d.clear(*w, here, 900.0, w->z1 - 1000.0, w->z1 + 200.0);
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
      if (s1 - s0 > 250.0 || d0 > 0 || d1 < 300.0 || std::abs(c - here) >= beamAway) continue;
      const gp_Pnt there = d.clear(*w, c, 900.0, w->z1 - 1000.0, w->z1 + 200.0, false);
      if (std::abs(gp_Vec(w->a, there).Dot(w->along) - c) > 20.0) continue;
      beam = &o, beamAway = std::abs(c - here), at = there;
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
    return roofEdge(d, *w, at, m.spec, *roof, cut, u0, slope, beam);
  }
  return std::nullopt;
}

// ---- けらば ----
std::optional<PartialDetail> verge(const Details& d) {
  for (const Wall& w : d.walls) {
    // Where a 母屋 (or a けらばの腕木) goes out over the wall; none: anywhere along it.
    struct Place {
      double s, rank;
      const Object* run;
    };
    std::vector<Place> places;
    const double middle = gp_Vec(w.a, w.at).Dot(w.along);
    for (const auto& part : d.parts) {
      const std::string role = part.value("role", std::string());
      if (role != "purlin" && role != "verge_arm" && role != "eave_arm") continue;
      const Object* o = d.document.find(part.value("id", std::string()));
      const auto b = o && d.document.isVisible(o->id) ? boxOf(d.document, *o) : std::nullopt;
      if (!b) continue;
      const auto [s0, s1] = reachOf(*b, w.a, w.along);
      const auto [d0, d1] = reachOf(*b, w.a, w.in);
      if (s1 - s0 > 250.0 || d0 > -150.0 || d1 < 100.0 || s0 < 100.0 || s1 > w.length - 100.0 || b->z0 > w.z1 + 600.0 || b->z1 < w.z1 - 4000.0) continue;
      places.push_back({(s0 + s1) / 2, std::abs((s0 + s1) / 2 - middle), o});
    }
    std::stable_sort(places.begin(), places.end(), [](const Place& a, const Place& b) { return a.rank < b.rank; });
    for (const double f : {0.3, 0.7}) places.push_back({w.length * f, 1e9, nullptr});
    for (const Place& p : places) {
      const gp_Pnt at = w.a.Translated(w.along * p.s);
      for (const Object& o : d.document.objects()) {
        if (attr(o, "kind") != "roof" || !d.document.isVisible(o.id)) continue;
        const auto b = boxOf(d.document, o);
        if (!b) continue;
        const auto [s0, s1] = reachOf(*b, at, w.along);
        const auto [d0, d1] = reachOf(*b, at, w.in);
        if (s0 > -300.0 || s1 < 300.0 || d0 > -150.0 || d1 < 600.0 || b->z1 < w.z1 - 800.0 || b->z0 > w.z1 + 600.0) continue;
        if (p.run)
          if (const auto r = boxOf(d.document, *p.run); !r || r->z1 < b->z0 - 300.0 || r->z0 > b->z1) continue;
        const draw::ViewSpec spec = d.section(gp_Pnt(at.X(), at.Y(), w.z1), w.in, 10.0);
        const Outline cut = outlineOf(d.document, o, spec.frame), beside = outlineOf(d.document, o, d.section(gp_Pnt(at.X(), at.Y(), w.z1).Translated(w.along * 100.0), w.in, 10.0).frame);
        double u0 = 1e300;
        for (const auto& [a, c] : cut.sides) u0 = std::min({u0, a.X(), c.X()});
        if (u0 > -150.0 || u0 < -1500.0) continue;
        const auto edge = cut.along(true, u0 + 60.0), in = cut.along(true, 300.0), next = beside.along(true, u0 + 60.0);
        if (edge.empty() || in.empty() || next.empty()) continue;
        // (level along the cut: a gable's end; over this wall, not a roof lower down it)
        if (std::abs(edge.front().first - in.front().first) > 3.0) continue;
        const double fall = std::abs(next.front().first - edge.front().first) / 100.0;
        if (fall < 0.02) continue;
        const auto wall = outlineOf(d.document, *w.object, spec.frame).along(true, 0.37);
        if (wall.empty() || std::abs(wall.back().second - edge.front().first) > 500.0) continue;
        return roofEdge(d, w, at, spec, o, cut, u0, 0.0, nullptr, true, p.run, fall);
      }
    }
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

// Lane partshape1: what the foot of a wall is made of there, read off the model for the drawing by its parts (SillFigure.h).
std::optional<detail::FootScene> footScene(const Details& d, const Wall& w, std::vector<std::string>& check, std::optional<double> along = std::nullopt) {
  if (!d.foundationTop || *d.foundationTop > w.z0 + 300.0 || *d.foundationTop < w.z0 - 1500.0) return std::nullopt;
  const auto level = d.levelAt(w.z0);
  const double fl = level ? level->elevation : w.z0;
  const gp_Pnt at = d.clear(w, along.value_or(gp_Vec(w.a, w.at).Dot(w.along)), 600.0, *d.foundationTop - 200.0, fl + 480.0);
  auto figure = foundationFigure(d.document);
  if (!figure) return std::nullopt;
  detail::FootScene s;
  s.foundation = std::move(*figure);
  s.place = gp_Pnt(at.X(), at.Y(), fl);
  const gp_Ax3 frame = d.section(gp_Pnt(at.X(), at.Y(), 0), w.in, 10.0).frame;  // (heights are the world's)
  const gp_Pnt o = frame.Location();
  const gp_Vec n(frame.Direction()), x(frame.XDirection());
  // The stem under the wall.
  bool stem = false;
  for (const Object& p : d.document.objects()) {
    if (attr(p, "kind") != "foundation_stem" || !d.document.isVisible(p.id) || isDeepPart(p)) continue;
    const auto b = boxOf(d.document, p);
    if (!b) continue;
    const Outline cut = outlineOf(d.document, p, frame);
    for (const auto& run : cut.along(false, b->z0 + (b->z1 - b->z0) * 0.4)) {
      if (stem || run.first > 100.0 || run.second < -100.0 || run.second - run.first > 400.0) continue;
      stem = true;
      s.stemAt = (run.first + run.second) / 2, s.foundation.outer.stem = run.second - run.first;
      if (const auto up = cut.along(true, s.stemAt); !up.empty() && up.back().second > s.foundation.outer.base + 100.0) s.foundation.outer.top = up.back().second;
    }
  }
  if (!stem) return std::nullopt;
  // The wall: its faces, its layers either side of the columns.
  const auto runs = outlineOf(d.document, *w.object, frame).along(false, std::min(w.z1 - 20.0, fl + 400.0));
  if (runs.empty()) return std::nullopt;
  s.outer = runs.front().first, s.inner = runs.front().second;
  const json skirt = json::parse(attr(*w.object, "sill_skirt"), nullptr, false);
  s.foot = w.z0 + (skirt.is_object() ? skirt.value("drop", 0.0) : 0.0);
  readWallLayers(d, w, s);
  s.exposedInside = s.layered && s.inside.empty();
  // The frame's members there.
  double nearest = 700.0;
  std::optional<detail::FootMember> past;
  double boards = 0;       // the floor's boards of the frame: their thickness and top
  double boardsTop = 0;
  std::string boardsName;
  for (const auto& part : d.parts) {
    const std::string role = part.value("role", std::string());
    if (role != "sill" && role != "floor_girder" && role != "joist" && role != "floor_sheathing") continue;
    const Object* object = d.document.find(part.value("id", std::string()));
    const auto b = object && d.document.isVisible(object->id) ? boxOf(d.document, *object) : std::nullopt;
    if (!b || b->z1 < *d.foundationTop - 50.0 || b->z0 > fl + 50.0) continue;
    const auto [n0, n1] = reachOf(*b, o, n);
    const auto [u0, u1] = reachOf(*b, o, x);
    detail::FootMember m{role, part.value("role_name", role) + " " + part.value("section", std::string()), u0, b->z0, u1, b->z1, u1 - u0 > 250.0, false};
    if (role == "floor_sheathing") {
      if (u1 > 100.0 && u0 < 500.0 && n0 < 460.0 && n1 > -460.0) boards = b->z1 - b->z0, boardsTop = b->z1, boardsName = part.value("role_name", role);
      continue;
    }
    if (u1 < -150.0 || u0 > 1200.0) continue;
    const bool cut = n0 < 1 && n1 > -1;
    if (role == "sill") {
      if (cut && u0 < 100.0 && u1 > -100.0 && (!s.sill || (s.sill->along && !m.along))) s.sill = m;
      continue;
    }
    if (cut) s.members.push_back(m);
    else if (role == "joist" && m.along && n1 < 1 && -n1 < nearest && n1 - n0 < 200.0) nearest = -n1, m.beyond = true, past = m;
  }
  if (s.sill && s.sill->along) s.sill.reset();
  const bool joistsCut = std::any_of(s.members.begin(), s.members.end(), [](const auto& m) { return m.role == "joist"; });
  if (past && !joistsCut) s.members.push_back(*past);
  // The floor: its own layers, or the frame's boards and the finish over them up to the FL.
  const RoomInfo* room = d.roomAt(at.Translated(w.in * 600.0 + gp_Vec(0, 0, fl)), fl);
  RoomFinish finish;
  if (room) finish = d.finishOf(*room);
  s.wallFinish = finish.wall, s.floorFinish = finish.floor, s.skirtingName = finish.skirting;
  s.level = level ? levelLabel(d.document, level->name) : std::string(), s.levelZ = fl;
  s.floorTop = fl, s.floorUnder = fl;
  const DrawnOnce once = drawnOnce(d.document);
  for (const Object& p : d.document.objects()) {
    if (attr(p, "kind") != "slab" || !d.document.isVisible(p.id)) continue;
    const auto b = boxOf(d.document, p);
    if (!b || std::abs(b->z1 - fl) > 250.0) continue;
    const Outline cut = outlineOf(d.document, p, frame);
    std::vector<std::pair<double, double>> run;
    for (const double u : {270.0, 450.0, 600.0})
      if (run = cut.along(true, u); !run.empty()) break;
    if (run.empty()) continue;
    s.floor = true, s.floorTop = run.back().second, s.floorUnder = run.back().first;
    if (const auto layers = Modeler::layerUsage(d.document, p); layers && !layers->layers.empty())
      for (const auto& l : layers->layers) s.floorLayers.push_back({l.name, l.thickness});
    const json given = json::parse(attr(p, "insulation"), nullptr, false);
    if (given.is_object() && !Modeler::insulationText(p).empty()) {
      s.floorInsulationName = Modeler::insulationText(p);
      s.floorInsulation = given.contains("thickness_mm") && given.at("thickness_mm").is_number() && given.at("thickness_mm").get<double>() > 0 ? given.at("thickness_mm").get<double>() : 45.0;
      const auto floor = once.floors.find(p.id);
      s.floorInsulationTop = floor != once.floors.end() && floor->second.onMembers ? floor->second.insulationTop(s.floorInsulation) : s.floorUnder;
      for (const auto& l : s.floorLayers)
        if (l.name.find("断熱") != std::string::npos) s.floorInsulation = 0;
    }
    break;
  }
  if (boards > 0) {
    if (!s.floor) s.floor = true, s.floorUnder = boardsTop - boards;
    if (s.floorLayers.empty()) {
      s.floorTop = std::max(boardsTop, std::max(s.floorTop, fl));
      if (s.floorTop - boardsTop > 100.0) s.floorTop = boardsTop;
      if (s.floorTop - boardsTop > 0.6) s.floorLayers.push_back({"床の仕上げ", s.floorTop - boardsTop});
      s.floorLayers.push_back({boardsName, boards});
      s.floorUnder = boardsTop - boards;
    }
  } else if (s.floor && s.floorLayers.empty()) {
    s.floorLayers.push_back({"床板（構成 未入力）", s.floorTop - s.floorUnder});
  }
  if (s.floor) {
    double over = 0;
    for (detail::FootMember& m : s.members)
      if (m.z1 > s.floorUnder + 0.6 && m.z0 < s.floorUnder) over = std::max(over, m.z1 - s.floorUnder), m.z1 = s.floorUnder;
    if (over > 0.6) check.push_back("根太・大引の上端がモデルでは床の下端より " + mm(over) + " mm 上にあります（図は床の下端で止めています）");
  } else if (room) {
    for (const EarthFloorShape& e : earthFloorsIn(d.document))
      if (e.room == room->id) s.earthFloor = true, s.earthTop = e.top(), s.earthThick = e.thickness, s.earthFinish = e.finish.empty() ? finish.floor : e.finish;
  }
  if (!s.earthFloor && foundationInsulationForEarthOnly(d.document)) s.foundation.parts.insulation = 0;  // (not at this place)
  const SpecInputs inputs = specInputsOf(d.document);
  if (const auto it = inputs.items.find("ext_foundation"); it != inputs.items.end()) s.foundationFinish = it->second;
  s.packing = detail::packingKind(d.document);
  if (s.sill && s.layered && !s.outside.empty() && s.outside.size() > 1 && !draw::parts::isCavity(s.outside[0].name) && s.sill->u0 < s.coreOut - 0.6)
    check.push_back("土台が柱の外面より " + thicknessText(s.coreOut - s.sill->u0) + " mm 出ているので、" + s.outside[0].name + "は土台の上端で止まり、土台に釘を打てません（土台の位置か幅を確かめる）");
  return s;
}

// The notes of the foot's drawing by its parts: what was drawn by the usual detail, told once.
void footNotes(draw::View& view, const std::vector<std::string>& more, bool film, bool skirting, const std::vector<std::string>& check) {
  std::string standard = "土台水切り・透湿防水シート・防水テープ・留付け金具";
  if (film) standard += "・防湿フィルム";
  if (skirting) standard += "・巾木";
  for (const std::string& name : more) standard += "・" + name;
  std::vector<std::string>& notes = view.calculationNotes;
  notes.insert(notes.begin(), {"一点鎖線：外壁の通り芯。寸法は mm。壁・床の層と部材はモデルの値。",
                               "標準の納まりで描いた所：" + standard + "。変える時は 壁の種類・仕上げ表・特記仕様書の窓で入れる。形は標準的な例で、製品は施工図による。"});
  for (const std::string& c : check) notes.push_back("要確認：" + c + "。");
}

std::optional<PartialDetail> sill(const Details& d) {
  constexpr double scale = 10.0;
  // Lane partshape1: by its parts; a foundation of no plan as it was, cut from the model.
  for (const Wall& w : d.walls) {
    std::vector<std::string> check;
    auto scene = footScene(d, w, check);
    if (!scene) continue;
    const double fl = scene->levelZ;
    const gp_Pnt middle = w.at.Translated(w.in * 600.0 + gp_Vec(0, 0, fl));
    const std::string skirting = scene->skirtingName;
    const bool board = !scene->inside.empty() && (scene->floor || scene->earthFloor);
    const gp_Pnt place = scene->place;
    const bool film = scene->insulation > 0;
    detail::FootFigure figure = detail::sillFigure(d.document, std::move(*scene));
    PartialDetail out;
    out.name = std::string(kPartialDetailTitle) + "（土台まわり）";
    out.scale = figure.scale;
    draw::Table& t = out.table;
    t.title = "土台まわりの仕様";
    t.headers = {"部位", "内容"};
    footRows(d, w, t);
    if (const RoomInfo* room = d.roomAt(middle, fl)) {
      const RoomFinish r = d.finishOf(*room);
      t.rows.push_back({"床（" + room->name + "）", orNot(r.floor)});
      t.rows.push_back({"壁（" + room->name + "）", orNot(r.wall)});
    }
    out.view = std::move(figure.view);
    out.view.keyPlan = sectionKeyPlan(d.document, d.section(place, w.in, scale), "a");
    footNotes(out.view, figure.standard, film, board && skirting.empty(), check);
    return out;
  }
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
  double firstFloor = 1e300;
  for (const FloorLevel& l : d.document.settings().levels)
    if (floorLevelStorey(l.name) == 1) firstFloor = std::min(firstFloor, l.elevation);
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
      const FixtureFamily* family = nullptr;
      const FixtureProduct* p = b.unit && b.unit->product ? fixtureProduct(b.unit->productId, &family) : nullptr;
      const auto rows = [&](draw::Table& t) {
        t.title = "浴室まわりの仕様";
        t.headers = {"部位", "内容"};
        if (b.unit) {
          t.rows.push_back({"ユニットバス", p ? (family ? family->maker + " " + (p->label.rfind(family->series, 0) == 0 ? std::string() : family->series + " ") : std::string()) + p->label : std::string("未入力")});
          if (p && p->installW > 0) t.rows.push_back({"据付必要寸法", mm(p->installW) + "×" + mm(p->installD) + " 以上（製造者の値）"});
          if (family) t.notes.push_back("ユニットバスの寸法の出どころ：" + fixtureSourceText(*family));
        } else {
          const RoomFinish r = d.finishOf(*b.room);
          t.rows.push_back({"床", orNot(r.floor)});
          t.rows.push_back({"壁", orNot(r.wall)});
          t.rows.push_back({"天井", orNot(r.ceiling)});
          t.notes.push_back("床と壁の防水の層は、種類（部位の構成）に入れた物だけを描いています。");
        }
        footRows(d, w, t);
        if (std::abs(b.room->at.Z() - firstFloor) < 1000.0)  // lane wronganswer1
          if (std::string words = bathFloorWords(d.document, b.unit != nullptr); !words.empty()) t.notes.push_back(std::move(words) + "。");
      };
      // Lane partshape1: by its parts, as the 土台まわり; the unit bath on the foundation, what the model has of a floor under it left out.
      std::vector<std::string> check;
      if (auto scene = footScene(d, w, check, gp_Vec(w.a, middle).Dot(w.along))) {
        const gp_Pnt place = scene->place;
        PartialDetail out;
        out.name = std::string(kPartialDetailTitle) + "（浴室まわり）";
        rows(out.table);
        if (b.unit) {
          double u0 = 1e300;
          for (const gp_Pnt& q : b.unit->outline()) u0 = std::min(u0, gp_Vec(place, q).Dot(w.in));
          scene->unit = detail::FootScene::Unit{std::max(u0, scene->inner + 1), b.unit->position.Z(), "ユニットバス " + (p ? p->size : std::string("品番 未確認"))};
          if (scene->floor) out.table.notes.push_back("モデルの床は浴室の下も通っていますが、図はユニットバスを基礎の上に据える標準の納まりで、床（床板・根太・大引・床の断熱）を描いていません。");
          check.push_back("浴室の下の断熱の取り方（基礎で断熱するか、床の断熱が付いたユニットバスにするか）");
          scene->floor = false, scene->floorLayers.clear(), scene->floorInsulation = 0;
          scene->members.clear();
          scene->skirtingName.clear();
          scene->wallFinish.clear();  // (behind the unit bath: a board, no finish)
        }
        const bool film = scene->insulation > 0, skirting = scene->skirtingName.empty() && !scene->inside.empty() && (scene->floor || scene->earthFloor);
        detail::FootFigure figure = detail::sillFigure(d.document, std::move(*scene));
        if (b.unit) figure.standard.push_back("ユニットバスの支持脚");
        out.scale = figure.scale;
        out.view = std::move(figure.view);
        out.view.keyPlan = sectionKeyPlan(d.document, d.section(place, w.in, scale), "a");
        footNotes(out.view, figure.standard, film, skirting, check);
        return out;
      }
      auto f = foot(d, w, gp_Vec(w.a, middle).Dot(w.along), std::clamp(across + 250.0, 900.0, 1900.0), 700.0, scale);
      if (!f) continue;
      PartialDetail out;
      out.name = std::string(kPartialDetailTitle) + "（浴室まわり）";
      out.scale = scale;
      draw::View& view = f->m.view;
      draw::Table& t = out.table;
      rows(t);
      if (b.unit) {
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
        t.notes.push_back("モデルの床は浴室の下も通っています。");
        t.notes.push_back("ユニットバスは外形の寸法だけを描いています。床下の脚・排水・点検口の位置は製造者の施工図によります。");
        t.notes.push_back("ユニットバスの下は、床の板と床の断熱を描いていません。浴室の下の断熱の取り方は確かめていません。");  // lane housefix1
      }
      view.items.push_back(wordsOf(gp_Pnt2d(f->inside * 0.6, 600.0), b.room->name, 3.0, 1));
      view.calculationNotes.push_back("一点鎖線：外壁の通り芯。層の名前と厚さはモデルの種類から。");
      out.view = std::move(view);
      extent(out.view);
      return out;
    }
  }
  return std::nullopt;
}

// ---- An opening: its head and its foot in section, the two jambs in plan ----
// Lane detailrest1: `inner`: a door of an inner wall (its foot on the floor), else a window of an outer one.
std::optional<PartialDetail> openingDetail(const Details& d, const Wall& w, const OpeningRow& row) {
  const OpeningRow* const best = &row;
  const auto sOf = [&](const OpeningRow& r) { return gp_Vec(w.a, gp_Pnt(r.center.X(), r.center.Y(), 0)).Dot(w.along); };
  const double s = sOf(*best);
  // Lane slopewin1: the head where the detail is cut (a quarter of the width along the wall's line from the middle).
  const bool sameWay = w.along.Dot(gp::DZ().Crossed(best->normal)) > 0;
  const double head = best->bottom + best->shape().topAt(best->width * (sameWay ? 0.75 : 0.25));
  PartialDetail out;
  out.scale = 5.0;
  const double sp = out.scale;
  // Off the middle, and off the sill's anchor bolts: a bolt grazed by the cut was two heavy lines through the sill (例題E, 5.6 of its 12).
  gp_Pnt at = w.a.Translated(w.along * (s + best->width * 0.25));
  for (const double part : {0.25, 0.2, 0.3, 0.15, 0.35, 0.1}) {
    const gp_Pnt here = w.a.Translated(w.along * (s + best->width * part));
    if (std::any_of(d.document.objects().begin(), d.document.objects().end(), [&](const Object& o) {
          if (attr(o, "kind") != "anchor_bolt" || !d.document.isVisible(o.id)) return false;
          const auto b = boxOf(d.document, o);
          return b && std::abs(gp_Vec(here, gp_Pnt((b->x0 + b->x1) / 2, (b->y0 + b->y1) / 2, here.Z())).Dot(w.along)) < 40.0;
        }))
      continue;
    at = here;
    break;
  }
  constexpr double kOut = 130.0, kIn = 260.0, kInto = 130.0, kBeyond = 260.0;
  Maker top{d, sp, d.section(gp_Pnt(at.X(), at.Y(), head), w.in, sp), {}};
  top.spec.window = std::array<double, 4>{-kOut - 60.0, -kInto, kIn, kBeyond};
  Maker low{d, sp, d.section(gp_Pnt(at.X(), at.Y(), best->bottom), w.in, sp), {}};
  constexpr double lowEndV = -150.0;  // a door stands on the floor
  low.spec.window = std::array<double, 4>{-kOut - 60.0, lowEndV, kIn, kInto};
  if (!top.make() || !low.make()) return std::nullopt;
  const auto level = d.levelAt(best->bottom);
  // Lane sashshape1: the parts round it.
  const double lowSide = std::min(best->shape().leftHeight(), best->shape().rightHeight());
  const double cutZ = best->bottom + (lowSide > 100.0 ? lowSide : best->height) / 2;
  const FittingHere fitting = fittingHere(d.document, row, cutZ);
  const RoomInfo* const room = d.roomAt(at.Translated(w.in * 600.0), level ? level->elevation : best->bottom);
  const RoomInfo* const other = d.roomAt(at.Translated(w.in * -600.0), level ? level->elevation : best->bottom);
  const auto faces = outlineOf(d.document, *w.object, top.spec.frame).along(false, 190.0);
  const double f0 = faces.empty() ? -90.0 : faces.front().first, f1 = faces.empty() ? 90.0 : faces.back().second;
  const detail::DetailContext context{d.document, d.parts};
  detail::Usual usual;
  detail::InnerDoor door;
  door.solids = fitting.solids;
  door.here = detail::wallHere(context, *w.object, f0, f1);
  {
    const json all = json::parse(attr(*w.object, "opening_fittings"), nullptr, false);
    const json own = all.is_object() ? all.value(row.openingId, json::object()) : json::object();
    const std::string type = own.value("type", std::string());
    door.swings = type.rfind("swing", 0) == 0 || type == "folding";
    if (type == "swing_single" || type == "swing_unequal") door.side = (own.value("hinge", std::string("left")) == "right") == (own.value("swing", std::string("in")) == "out") ? 1 : -1;
    else if (own.contains("slide")) door.side = own.value("slide", std::string()) == "right" ? 1 : own.value("slide", std::string()) == "left" ? -1 : 0;
    door.depth = own.contains("frame_depth") && own.at("frame_depth").is_number() ? own.at("frame_depth").get<double>() : 0.0;
    door.undercutGiven = own.contains("undercut") && own.at("undercut").is_number();
  }
  door.noCasing = fitting.edges.casing == "なし";
  door.material = fitting.edges.material;
  door.casing = fitting.casingDrawn ? mm(fitting.casingWide) + "×" + mm(fitting.casingThick) : std::string();
  if (room && other) {
    const std::string one = d.finishOf(*other).floor, two = d.finishOf(*room).floor;
    door.floorsDiffer = !one.empty() && !two.empty() && one != two;
  }
  const auto dress = [&](Maker& m, detail::DoorPart part) {
    detail::Piece piece{m.spec, {}};
    piece.sheet.k = sp, piece.sheet.view = std::move(m.view);
    detail::drawInnerDoor(context, piece, door, part, usual);
    m.view = std::move(piece.sheet.view);
    for (const auto& n : piece.sheet.pending) {
      std::string words;
      for (const std::string& l : n.lines) words += (words.empty() ? "" : "　") + l;
      m.view.members.push_back({n.at, words});
    }
  };
  dress(top, detail::DoorPart::Head);
  dress(low, detail::DoorPart::Foot);
  const auto fromFloor = [&](double z) { return level ? level->name + signedMm(z - level->elevation) : std::string(); };
  const auto usage = Modeler::layerUsage(d.document, *w.object);
  // An inner wall's layers have no outside: told one by one when they are the same from both sides, else by its symbol.
  const bool alike = usage && std::equal(usage->layers.begin(), usage->layers.end(), usage->layers.rbegin(),
                                         [](const auto& l, const auto& m) { return l.name == m.name && std::abs(l.thickness - m.thickness) < 1e-6; });
  if (!usage || usage->layers.empty() || alike) top.layers(*w.object, "内壁", "両面同じ", false, 190.0, false, gp_Pnt2d(-kOut - 30.0, 190.0), true, 0.0);
  else top.view.members.push_back({gp_Pnt2d(0, 190.0), d.codeOf(*w.object) + "内壁"});
  top.members(gp_Pnt2d(0, 0), kMembers);
  low.members(gp_Pnt2d(0, 0), kMembers);
  if (level) {
    // Lane workset4 (例題F・G: the boards under a door lay on nothing): the joist that runs with the cut, seen past it, on both sides.
    double boards = -1e300;  // the underside of the floor's boards, from the door's foot
    for (const Object& o : d.document.objects()) {
      const std::string kind = attr(o, "kind");
      if ((kind != "slab" && kind != "floor_sheathing") || !d.document.isVisible(o.id)) continue;
      const auto b = boxOf(d.document, o);
      if (!b || std::abs(b->z1 - level->elevation) > 100.0) continue;
      for (const double u : {f1 + 60.0, f0 - 60.0})
        for (const auto& run : outlineOf(d.document, o, low.spec.frame).along(true, u))
          if (boards < -1e299 || run.first < boards) boards = run.first;
    }
    if (boards > lowEndV) {
      const auto one = low.joistBeyond(lowEndV, boards);
      if (one && one->first > f0 - 20.0) low.joistBeyond(lowEndV, boards, -1e300, one->first);
      else if (one && one->second < f1 + 20.0) low.joistBeyond(lowEndV, boards, one->second, 1e300);
    }
  }
  namedParts(top);
  namedParts(low);
  top.height(head, std::string("戸") + "の上端 " + fromFloor(head), f1 + 2.0 * sp);
  low.height(best->bottom, std::string("戸") + "の下端 " + fromFloor(best->bottom), f1 + 2.0 * sp);
  top.breakLine(gp_Pnt2d(f0, kBeyond), gp_Pnt2d(f1, kBeyond));
  top.breakLine(gp_Pnt2d(f0, -kInto), gp_Pnt2d(f1, -kInto));
  low.breakLine(gp_Pnt2d(f0, kInto), gp_Pnt2d(f1, kInto));
  for (Maker* m : {&top, &low}) {
    const auto& win = *m->spec.window;
    m->view.items.push_back(lineOf(Pen::Grid, gp_Pnt2d(0, win[1]), gp_Pnt2d(0, win[3])));
  }
  // Lane workset3 (例題H: 「戸 WD2」 pointed at the wall's line, beside the leaf): to the leaf where it is.
  double leafAt = (f0 + f1) / 2;
  for (const char* const part : {"leaf", "sash", "glass"}) {
    std::vector<std::pair<double, double>> cut;
    for (const draw::FittingSolid& s : fitting.solids)
      if (s.part == part)
        for (const auto& c : outlineOf(s.shape, top.spec.frame).along(false, -kInto * 0.5)) cut.push_back(c);
    if (cut.empty()) continue;
    leafAt = (cut.front().first + cut.front().second) / 2;
    break;
  }
  top.view.members.push_back({gp_Pnt2d(leafAt, -kInto * 0.5), std::string("戸 ") + best->mark + (best->fitting.empty() ? "" : " " + best->fitting)});
  // Lane detailrest3: the foot of a door by what is given: the 敷居・沓摺 named, the gap under the leaf measured.
  {
    const double foot = low.vOf(best->bottom);
    // Lane workset3: what is between the door's foot and the boards under it, which are drawn: the room's finish and what is left for it.
    double boards = -1e300;
    for (const Object& o : d.document.objects())
      if (attr(o, "kind") == "floor_sheathing" && d.document.isVisible(o.id))
        if (const auto b = boxOf(d.document, o); b && b->z1 < best->bottom + 1.0)
          for (const double off : {0.0, 120.0, -120.0}) {  // lane workset4: two panels that meet under the door, or stop at the 土台 (例題N)
            const gp_Pnt here = at.Translated(w.in * off);
            if (here.X() > b->x0 && here.X() < b->x1 && here.Y() > b->y0 && here.Y() < b->y1) boards = std::max(boards, b->z1);
          }
    if (const double gap = best->bottom - boards; gap > 1.0 && gap < 100.0) {
      const RoomInfo* const in = d.roomAt(at.Translated(w.in * 600.0), level ? level->elevation : best->bottom);
      // The floor's own mark there (例題K 「FF3 床の仕上げ」) goes on this line: one leader, not two to the same board.
      std::string code;
      auto& named = low.view.members;
      for (std::size_t k = named.size(); k-- > 0;)
        if (const auto cut = named[k].text.find(" 床の仕上げ"); cut != std::string::npos && cut + std::string(" 床の仕上げ").size() == named[k].text.size())
          code = named[k].text.substr(0, cut) + " ", named.erase(named.begin() + static_cast<std::ptrdiff_t>(k));
      named.push_back({gp_Pnt2d(kIn - 6.0, foot - gap / 2), code + "床の仕上げ " + (in ? d.finishOf(*in).floor : std::string()) + "（FL から下地まで " + mm(gap) + "）"});
    }
    if (fitting.sillDrawn)
      low.view.members.push_back({gp_Pnt2d((f0 + f1) / 2, foot + fitting.sillUp / 2), fitting.edges.threshold.substr(0, fitting.edges.threshold.find("（")) + " " + mm(fitting.sillUp) + "×" + mm(fitting.sillWide)});
    if (fitting.undercut > 0)
      low.dimension(gp_Pnt2d(f0, foot + fitting.sillUp), gp_Pnt2d(f0, foot + fitting.sillUp + fitting.undercut), gp_Vec2d(-12.0 * sp, 0), mm(fitting.undercut));
  }

  // The jambs, looking down with the outside at the bottom.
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
    // Lane drawpolish4 (例題K: a wall meeting the jamb, with a door beside it): of what stands on the room's side a stub only. Lane workset4: on the other side too.
    p.window = std::array<double, 4>{wallOnRight ? -kInto : -kBeyond, std::max(-kOut - 40.0, f0 - 45.0), wallOnRight ? kBeyond : kInto, std::min(kIn - 40.0, f1 + 45.0)};
    return std::pair{Maker{d, sp, p, {}}, wallOnRight};
  };
  auto a = jamb(-1.0), b = jamb(1.0);
  if (!a.first.make() || !b.first.make()) return std::nullopt;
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
    // Lane detailrest2: the frame, the leaf and the glass cut, as the two sections beside have them, not the storey plan's symbol.
    {
      // On one of the symbol's lines: the view has cut them at its breaks.
      const auto ofSymbol = [&](const gp_Pnt2d& p) {
        return std::any_of(fitting.symbol.begin(), fitting.symbol.end(), [&](const auto& s) {
          const gp_Pnt2d a = m.uv(s.first), b = m.uv(s.second);
          const gp_Vec2d ab(a, b);
          const double t = ab.SquareMagnitude() > 1e-9 ? std::clamp(gp_Vec2d(a, p).Dot(ab) / ab.SquareMagnitude(), 0.0, 1.0) : 0.0;
          return a.Translated(ab * t).Distance(p) < 1.5;
        });
      };
      m.view.items.erase(std::remove_if(m.view.items.begin(), m.view.items.end(), [&](const Item& i) {
        return i.pen == Pen::Visible && i.width <= 0 && i.kind != Item::Kind::Fill && i.points.size() >= 2 && ofSymbol(i.points.front()) && ofSymbol(i.points.back());
      }), m.view.items.end());
    }
    dress(m, j->second ? detail::DoorPart::JambRight : detail::DoorPart::JambLeft);
    // the leaf's swing goes far out of the piece
      m.view.items.erase(std::remove_if(m.view.items.begin(), m.view.items.end(), [&](const Item& i) {
        if (i.kind == Item::Kind::Arc && i.radius > 200.0) return true;
        return std::any_of(i.points.begin(), i.points.end(), [&](const gp_Pnt2d& p) {
          return p.X() < win[0] - 60.0 || p.X() > win[2] + 60.0 || p.Y() < win[1] - 60.0 || p.Y() > win[3] + 60.0;
        });
      }), m.view.items.end());
    const double wallEnd = j->second ? kBeyond : -kBeyond, openEnd = j->second ? -kInto : kInto;
    m.breakLine(gp_Pnt2d(wallEnd, f0), gp_Pnt2d(wallEnd, f1));
    m.breakLine(gp_Pnt2d(openEnd, f0), gp_Pnt2d(openEnd, f1));
    m.view.items.push_back(lineOf(Pen::Grid, gp_Pnt2d(win[0], 0), gp_Pnt2d(win[2], 0)));
  }
  Maker& leftJamb = a.second ? b.first : a.first;
  Maker& rightJamb = a.second ? a.first : b.first;

  out.name = std::string(kPartialDetailTitle) + "（室内の戸まわり）";
  draw::View view = std::move(top.view);
  const auto title = [&](double u, double v, const std::string& words) { view.items.push_back(wordsOf(gp_Pnt2d(u, v), words, 3.0, 1)); };
  title(0, -kInto - 9.0 * sp, "上枠まわり（断面）");
  const double dv = -kInto - 16.0 * sp - kInto;
  place(view, std::move(low.view), 0, dv);
  title(0, dv + lowEndV - 9.0 * sp, "戸の下（断面）");
  const double du = kIn + 56.0 * sp + kBeyond, jv = -40.0;  // clear of the heights' words
  place(view, std::move(leftJamb.view), du, jv);
  place(view, std::move(rightJamb.view), du + kInto + 14.0 * sp + kInto, jv);
  // Lane refcompare4: the window's height and width across the breaks, and the wall's faces from the line.
  const auto across = [&](const gp_Pnt2d& p, const gp_Pnt2d& q, const gp_Vec2d& offset, double value) { view.dimensions.push_back({p, q, offset, mm(value)}); };
  across(gp_Pnt2d(f0, dv), gp_Pnt2d(f0, 0), gp_Vec2d(-8.0 * sp, 0), best->height);
  across(gp_Pnt2d(du, jv + f0), gp_Pnt2d(du + 2 * kInto + 14.0 * sp, jv + f0), gp_Vec2d(0, -8.0 * sp), best->width);
  if (f0 < -1.0) across(gp_Pnt2d(f0, kBeyond), gp_Pnt2d(0, kBeyond), gp_Vec2d(0, 6.0 * sp), -f0);
  if (f1 > 1.0) across(gp_Pnt2d(0, kBeyond), gp_Pnt2d(f1, kBeyond), gp_Vec2d(0, 6.0 * sp), f1);
  title(du + kInto + 7.0 * sp, jv - kOut - 40.0 - 12.0 * sp, "縦枠まわり（平面）　戸の幅 " + mm(best->width));
  view.calculationNotes.push_back("一点鎖線：壁の通り芯。戸の中ほどは省略（破断線）。戸の幅と高さは、モデルの壁の開口の大きさ。");
  if (std::string words; !usual.parts.empty()) {
    for (const std::string& p : usual.parts) words += (words.empty() ? "" : "、") + p;
    view.calculationNotes.push_back("標準の納まりで描いた所：" + words + "（大きさは読み取りません）。変える時は、戸を選び右の「属性」で。製品を決めたら、その納まり図を優先します。");
  }
  view.keyPlan = sectionKeyPlan(d.document, top.spec, "a");
  draw::Table& t = out.table;
  t.title = "室内の戸まわりの仕様";
  t.headers = {"部位", "内容"};
  t.rows.push_back({"符号", best->mark + (room ? "（" + (level ? level->name + " " : std::string()) + room->name + "）" : std::string())});
  t.rows.push_back({"大きさ", "幅 " + mm(best->width) + "×高さ " + mm(best->height)});
  t.rows.push_back({"建具", orNot(best->fitting)});
  t.rows.push_back({"品番", orNot(best->product)});
  {
    t.rows.push_back({"壁の厚さ", mm(f1 - f0) + "（下地と仕上げのボードまで。枠の見込みを決める元）"});
    if (room && other) {
      const RoomFinish one = d.finishOf(*other), two = d.finishOf(*room);
      t.rows.push_back({"両側の床", other->name + " " + orNot(one.floor) + "／" + room->name + " " + orNot(two.floor)});
    }
    const bool over = std::any_of(d.parts.begin(), d.parts.end(), [&](const auto& part) {
      const Object* o = part.value("role", std::string()) == "lintel" ? d.document.find(part.value("id", std::string())) : nullptr;
      const auto b = o ? boxOf(d.document, *o) : std::nullopt;
      if (!b || std::abs(b->z0 - head) > 150.0) return false;
      const auto [u0, u1] = reachOf(*b, at, w.in);
      const auto [s0, s1] = reachOf(*b, at, w.along);
      return u0 < 100.0 && u1 > -100.0 && s0 < 0 && s1 > 0;
    });
    if (!over) t.rows.push_back({"戸の上の下地（まぐさ）", "モデルに無い（図は標準の形）"});
    const auto part = [](const char* name, const std::string& value) { return std::string(name) + " " + (value.empty() ? "標準" : value); };
    const auto usualOr = [](const std::string& value) { return value.empty() ? std::string("標準（図のとおり）") : value; };
    t.rows.push_back({"枠（材・見付・見込み・ちり）", fitting.face.empty() && fitting.depth.empty() && fitting.reveal.empty() && fitting.edges.material.empty()
                                                          ? usualOr({})
                                                          : part("材", fitting.edges.material) + "・" + part("見付", fitting.face) + "・" + part("見込み", fitting.depth) + "・" + part("ちり", fitting.reveal)});
    t.rows.push_back({"戸の下のすき間", usualOr(fitting.edges.undercut)});  // lane detailrest3
    t.rows.push_back({"敷居・沓摺", fitting.edges.threshold.empty() ? std::string("なし（標準）") : fitting.edges.threshold});
    t.rows.push_back({"ケーシング", usualOr(fitting.edges.casing)});
    t.rows.push_back({"丁番・引手・錠・戸当たり", usualOr({})});
    t.notes.push_back("枠・戸当たり・ケーシング・戸は、入れた寸法と標準の形で描いています。丁番や錠の形と位置は、建具店か製品の納まり図によります。");
    out.view = std::move(view);
    extent(out.view);
    return out;
  }
}
// ---- 窓まわり ----
// Lane sashshape1: one sheet for each way a window or an outer door opens, the 引違い first; the sash and what is round it as
// their real parts (WindowDetail.cpp).
std::vector<PartialDetail> windows(const Details& d) {
  const auto rows = openingSchedule(d.document).rows;
  struct Found {
    const Wall* wall;
    const OpeningRow* row;
    double s, away;
  };
  // The way it opens, a 引違い down to the floor (掃き出し) by itself, and (lane sashshape2) its leaves: how many and which way they
  // open, a light over them or not.
  struct Kind {
    int order = 0;
    SashSet set = SashSet::Usual;
    bool uneven = false, inward = false, light = false;
    bool both = false, raked = false, shutter = false;  // lane sashshape3: 3枚引違い; a sloped top edge; a 窓シャッター
    double depth = 0;                                   // the frame's, when given
    bool operator<(const Kind& o) const {
      return std::tie(order, set, uneven, inward, light, both, raked, shutter, depth) < std::tie(o.order, o.set, o.uneven, o.inward, o.light, o.both, o.raked, o.shutter, o.depth);
    }
  };
  const auto orderOf = [](const SashAsk& a) {
    switch (a.way) {
      case SashWay::Sliding: return a.toFloor ? 5 : 0;
      case SashWay::Fixed: return 1;
      case SashWay::Casement: return 2;
      case SashWay::Awning: return 3;
      case SashWay::Hung: return 4;
      case SashWay::GlassDoor: return 6;
      case SashWay::EntranceDoor: return 7;
    }
    return 8;
  };
  std::map<Kind, std::string> names;
  std::map<Kind, Found> best;
  std::map<Kind, std::vector<const OpeningRow*>> same;
  std::set<std::string> seen;
  for (const Wall& w : d.walls) {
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
    if (!seen.insert(w.object->id).second) continue;
    for (const OpeningRow& r : rows) {
      if (r.host != w.object->id || (r.kind != "window" && r.kind != "door") || bay(r)) continue;
      const auto floor = d.levelAt(r.bottom);
      const RoomInfo* room = r.kind == "door" ? d.roomAt(w.a.Translated(w.along * sOf(r) + w.in * 600.0), floor ? floor->elevation : r.bottom) : nullptr;
      const auto ask = detail::sashAskHere(d.document, *w.object, r, room ? room->name : std::string());
      if (!ask) continue;
      const bool shutter = r.cover.find("シャッター") != std::string::npos || r.cover == "shutter";
      const Kind kind{orderOf(*ask), ask->set, ask->set == SashSet::Pair && ask->meet > 0 && std::abs(ask->meet - ask->W / 2) >= 1.0, ask->inward, ask->transom > 0,
                      ask->set == SashSet::Triple && ask->active == SashSide::Middle, ask->raked(), shutter, ask->depth};
      names[kind] = detail::sashWayName(*ask, room ? room->name : std::string()) + (shutter ? "・窓シャッター付き" : "");
      same[kind].push_back(&r);
      const double s = sOf(r), away = std::abs(s - from);
      const auto at = best.find(kind);
      if (at == best.end() || (at->second.wall == &w && away < at->second.away)) best[kind] = {&w, &r, s, away};
    }
  }
  std::vector<PartialDetail> out;
  for (const auto& [kind, found] : best) {
    const Wall& w = *found.wall;
    const OpeningRow& row = *found.row;
    const double s = found.s;
    const auto level = d.levelAt(row.bottom);
    detail::WindowPlace place{w.object, &row, w.a, w.along, w.in, s, {}, {}, {}, {}, same[kind]};
    if (level) place.floor = level->elevation;
    const gp_Pnt middle = w.a.Translated(w.along * s);
    if (const RoomInfo* room = d.roomAt(middle.Translated(w.in * 600.0), level ? level->elevation : row.bottom)) place.room = (level ? level->name + " " : std::string()) + room->name, place.floorFinish = d.finishOf(*room).floor;
    if (level) {
      const double bottom = row.bottom - level->elevation;
      place.heights = "窓の下端 " + level->name + signedMm(bottom) + "、上端 " + level->name + signedMm(bottom + row.shape().topAt(row.width / 2));
    }
    auto made = detail::windowDetail(detail::DetailContext{d.document, d.parts}, place);
    if (!made) continue;
    if (!out.empty() || (row.kind == "door" && kind.order != 5)) made->name = std::string(kPartialDetailTitle) + "（窓まわり：" + names[kind] + "）";
    const gp_Pnt cut = w.a.Translated(w.along * (s + row.width * 0.25));
    draw::ViewSpec spec = d.section(gp_Pnt(cut.X(), cut.Y(), row.bottom + row.height / 2), w.in, made->scale);
    made->view.keyPlan = sectionKeyPlan(d.document, spec, "a", level ? std::optional<double>(level->elevation) : std::nullopt);
    out.push_back(std::move(*made));
  }
  return out;
}
// ---- Lane sashshape3: シャッターまわり: one sheet for the first shutter and one for the first overhead door ----
std::vector<PartialDetail> shutters(const Details& d) {
  std::vector<PartialDetail> out;
  std::set<std::string> seen;
  for (const OpeningRow& r : openingSchedule(d.document).rows) {
    if (r.fittingType != "shutter") continue;
    for (const Wall& w : d.walls) {
      if (w.object->id != r.host) continue;
      const json all = json::parse(attr(*w.object, "opening_fittings"), nullptr, false);
      if (!all.is_object() || !all.contains(r.openingId) || !all.at(r.openingId).is_object() || !Modeler::exteriorWallNormal(d.document, *w.object)) break;
      if (seen.count(all.at(r.openingId).value("form", std::string("roll")))) break;
      const double s = gp_Vec(w.a, gp_Pnt(r.center.X(), r.center.Y(), 0)).Dot(w.along);
      const auto level = d.levelAt(r.bottom);
      auto made = detail::shutterDetail(detail::DetailContext{d.document, d.parts}, r, *w.object, w.a.Translated(w.along * s), w.in, all.at(r.openingId).dump(), level ? std::optional<double>(level->elevation) : std::nullopt,
                                        level ? level->name : std::string());
      if (!made) break;
      seen.insert(all.at(r.openingId).value("form", std::string("roll")));
      made->view.keyPlan = sectionKeyPlan(d.document, made->view.spec, "a", level ? std::optional<double>(level->elevation) : std::nullopt);
      out.push_back(std::move(*made));
      break;
    }
  }
  return out;
}
// ---- Lane detailrest1 (docs/lanes/detailrest1.md): 玄関の土間と床の境, バルコニーの立上り, 階段, 室内の戸 ----
// Several pieces side by side: the next one's key plan has the same walls; its cut's line and letters are added to the first's.
bool within(const std::vector<gp_Pnt>& o, const gp_Pnt& p) {
  bool in = false;
  for (std::size_t i = 0, j = o.size() - 1; i < o.size(); j = i++)
    if ((o[i].Y() > p.Y()) != (o[j].Y() > p.Y()) && p.X() < (o[j].X() - o[i].X()) * (p.Y() - o[i].Y()) / (o[j].Y() - o[i].Y()) + o[i].X()) in = !in;
  return in;
}
// A wall by its drawn line, `in` the way in.
std::optional<Wall> wallOf(const Details& d, const Object& o, const gp_Vec& in) {
  const auto line = Modeler::wallReferenceLine(d.document, o);
  const auto box = boxOf(d.document, o);
  if (!line || !box) return std::nullopt;
  Wall w;
  w.object = &o;
  w.a = gp_Pnt(line->first.X(), line->first.Y(), 0), w.b = gp_Pnt(line->second.X(), line->second.Y(), 0);
  w.length = w.a.Distance(w.b);
  if (w.length < 100.0) return std::nullopt;
  w.along = gp_Vec(w.a, w.b) / w.length;
  if (std::abs(w.along.Dot(in)) > 0.02) return std::nullopt;  // not across the way in: not this wall as it was made
  w.in = in;
  w.at = w.a.Translated(w.along * (w.length / 2));
  w.z0 = box->z0, w.z1 = box->z1;
  return w;
}
// The lowest of the usual foundation; none without one.
std::optional<double> foundationBase(const Details& d) {
  double base = 1e300;
  for (const Object& o : d.document.objects()) {
    const std::string kind = attr(o, "kind");
    if ((kind == "foundation_stem" || kind == "foundation_footing" || kind == "foundation_slab" || kind == "foundation_edge_footing") &&
        d.document.isVisible(o.id) && !isDeepPart(o))
      if (const auto b = boxOf(d.document, o)) base = std::min(base, b->z0);
  }
  return base > 1e299 ? std::nullopt : std::optional<double>(base);
}
void title(draw::View& view, double u, double v, const std::string& words) { view.items.push_back(wordsOf(gp_Pnt2d(u, v), words, 3.0, 1)); }
// The heights at the window's edge, those of one height in one line of words, those close together with their words apart.
void heights(Maker& m, std::vector<std::pair<double, std::string>> all) {
  std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  std::vector<std::pair<double, std::string>> told;
  for (auto& h : all) {
    const double v = m.vOf(h.first);
    if (v < (*m.spec.window)[1] || v > (*m.spec.window)[3]) continue;
    if (!told.empty() && std::abs(told.back().first - h.first) < 0.5) told.back().second = h.second + "・" + told.back().second;
    else told.push_back(std::move(h));
  }
  double last = 1e300;
  for (const auto& [z, words] : told) {
    const std::size_t from = m.view.items.size();
    m.height(z, words);
    gp_Pnt2d& at = m.view.items.back().points.front();
    if (from < m.view.items.size() && at.Y() > last - 3.4 * m.sp) at.SetY(last - 3.4 * m.sp);
    last = at.Y();
  }
}
// A break line over what is cut off at the piece's top or bottom `v` between u0 and u1.
void brokenEdge(Maker& m, double v, double u0, double u1) {
  double lo = 1e300, hi = -1e300;
  for (const Item& i : m.view.items)
    if ((i.kind == Item::Kind::Line || i.kind == Item::Kind::Polyline) && (i.pen == Pen::Cut || i.pen == Pen::Visible))
      for (const gp_Pnt2d& p : i.points)
        if (std::abs(p.Y() - v) < 0.6 && p.X() > u0 && p.X() < u1) lo = std::min(lo, p.X()), hi = std::max(hi, p.X());
  if (hi - lo > 5.0) m.breakLine(gp_Pnt2d(lo, v), gp_Pnt2d(hi, v));
}
void groundLine(const Details& d, Maker& m, double u0, double u1) {
  if (!d.gl) return;
  const double v = m.vOf(*d.gl);
  if (v < (*m.spec.window)[1] || v > (*m.spec.window)[3]) return;
  // Lane basestd1 (例題E, its ground 26 mm over GL here): the site's own ground drawn just over GL: 「GL」 under its line.
  const bool over = std::any_of(m.view.items.begin(), m.view.items.end(), [&](const Item& i) {
    return i.pen == Pen::Ground && std::any_of(i.points.begin(), i.points.end(), [&](const gp_Pnt2d& p) { return p.Y() > v + 0.3 * m.sp && p.Y() < v + (m.textHeight + 3.0) * m.sp; });
  });
  m.view.items.push_back(lineOf(Pen::Ground, gp_Pnt2d(u0, v), gp_Pnt2d(u1, v)));
  if (m.view.hatchPatterns.insert(draw::patternOf(draw::MarkOf::Ground)).second)  // (else the section has drawn it)
    for (Item& i : draw::markItems(draw::groundMark({gp_Pnt2d(u0, v), gp_Pnt2d(u1, v)}, m.sp))) m.view.items.push_back(std::move(i));
  m.view.items.push_back(wordsOf(gp_Pnt2d(u0, v + (over ? -2.2 : 2.2) * m.sp), "GL", m.textHeight, 0));
}
// The floor's build-up up into the room at one of `us`.
void floorLayers(const Details& d, Maker& m, double floor, const std::vector<double>& us, double up) {
  for (const Object& o : d.document.objects()) {
    if (attr(o, "kind") != "slab" || !d.document.isVisible(o.id)) continue;
    const auto b = boxOf(d.document, o);
    if (!b || std::abs(b->z1 - floor) > 250.0) continue;
    const Outline cut = outlineOf(d.document, o, m.spec.frame);
    for (const double u : us)
      if (!cut.along(true, u).empty()) {
        m.layers(o, "床", "上から", true, u, true, gp_Pnt2d(u, m.vOf(floor) + up), false, m.vOf(floor));
        return;
      }
  }
}

// ---- 玄関まわり: the foot of the entrance's door and the step (上がり框) up to the floor ----
std::optional<PartialDetail> entrance(const Details& d) {
  constexpr double scale = 10.0;
  for (const EarthFloorShape& e : earthFloorsIn(d.document)) {
    if (e.outline.size() < 3 || e.top() > e.floorZ - 1.0) continue;
    const Object* step = nullptr;
    Box s;
    double longest = 0;
    for (const Object& o : d.document.objects()) {
      if (attr(o, "kind") != "entrance_step" || attr(o, "earth_floor_room") != e.room || !d.document.isVisible(o.id)) continue;
      const auto b = boxOf(d.document, o);
      const double l = b ? std::max(b->x1 - b->x0, b->y1 - b->y0) : 0.0;
      if (l > longest) step = &o, s = *b, longest = l;
    }
    if (!step) continue;
    const auto base = foundationBase(d);
    const double drop = e.floorZ - e.top();
    const double bottom = std::max(base ? *base - 80.0 : -1e300, e.top() - std::max(500.0, e.thickness + 350.0)) - e.floorZ;
    constexpr double kAbove = 160.0;
    const Object* marker = d.document.find(e.room);
    const std::string finish = !e.whole ? e.finish : marker ? roomFinishOf(*marker).floor : std::string();

    // What is under the earth floor there: the concrete, the fill, by name; the concrete's edges broken off at the piece's end.
    const auto ground = [&](Maker& m, double u, double end) {
      for (const Object& o : d.document.objects()) {
        const std::string kind = attr(o, "kind");
        if ((kind != "foundation_earth_floor" && kind != "foundation_earth_fill") || !d.document.isVisible(o.id)) continue;
        const auto runs = outlineOf(d.document, o, m.spec.frame).along(true, u);
        if (runs.empty()) continue;
        const auto& r = runs.back();
        if (kind == "foundation_earth_fill") {
          m.view.members.push_back({gp_Pnt2d(u, (std::max(r.first, bottom) + r.second) / 2), "埋め戻し"});
          continue;
        }
        m.view.members.push_back({gp_Pnt2d(u, (r.first + r.second) / 2), "土間コンクリート 厚 " + mm(r.second - r.first)});
        m.breakLine(gp_Pnt2d(end, r.first), gp_Pnt2d(end, r.second));
      }
    };

    const auto level = d.levelAt(e.floorZ);
    const std::string fl = level ? level->name : std::string("FL");
    std::string size;
    if (const auto* member = std::get_if<LinearMember>(&step->recipe.base))
      size = "幅 " + thicknessText(member->section.width) + "×せい " + thicknessText(member->section.depth);
    const detail::DetailContext context{d.document, d.parts};

    PartialDetail out;
    out.name = std::string(kPartialDetailTitle) + "（玄関まわり）";
    out.scale = scale;
    draw::Table& t = out.table;
    t.title = "玄関まわりの仕様";
    t.headers = {"部位", "内容"};
    t.rows.push_back({"土間の高さ", fl + signedMm(-drop) + "（コンクリートの上端。仕上げの厚さは含まない）"});
    t.rows.push_back({"土間の仕上げ", orNot(finish)});
    t.rows.push_back({"土間コンクリート", "厚 " + mm(e.thickness)});
    t.rows.push_back({"土間の下", std::string(e.fill ? "埋め戻し" : "埋め戻し なし") + "（地業：" + groundWorkWords(d.document) + "）"});
    t.rows.push_back({"上がり框", (size.empty() ? std::string("大きさ 未入力") : size)});

    // The door from outside onto it.
    std::optional<Maker> foot;
    for (const OpeningRow& r : openingSchedule(d.document).rows) {
      // (One a little up its wall is a 窓 in the schedule; a way in all the same when it opens at the earth floor.)
      if (r.fittingType == "shutter" || r.fittingType == "hatch") continue;  // lane detailfix1: a garage's shutter is no 玄関の戸
      if (r.inner || foot || (r.kind != "door" && ((r.fitting.find("開き") == std::string::npos && r.fitting.find("引") == std::string::npos) || std::abs(r.bottom - e.top()) > 100.0))) continue;
      const Object* host = d.document.find(r.host);
      if (!host || std::abs(r.bottom - e.top()) > 400.0) continue;
      gp_Vec in(-gp_Vec(r.normal));
      if (!within(e.outline, r.center.Translated(in * (r.depth + 200.0)))) {
        in = -in;
        if (!within(e.outline, r.center.Translated(in * (r.depth + 200.0)))) continue;
      }
      const auto w = wallOf(d, *host, in);
      if (!w) continue;
      const double c = gp_Vec(w->a, gp_Pnt(r.center.X(), r.center.Y(), 0)).Dot(w->along);
      const gp_Pnt cut = w->a.Translated(w->along * (c + r.width * 0.25));
      Maker m{d, scale, d.section(gp_Pnt(cut.X(), cut.Y(), e.floorZ), in, scale), {}};
      m.spec.window = std::array<double, 4>{-620.0, bottom, 420.0, kAbove};
      if (!m.make()) continue;
      // Lane sashshape1: the sash and what it stands on by their parts; the names in columns beside it, and under it the step (1:5,
      // StepDetails.cpp).
      std::string porchFinish;
      for (const PorchInfo& p : porchesIn(d.document))
        if (!p.slope() && p.spec.host == r.host && p.spec.opening == r.openingId) porchFinish = p.spec.finish;
      detail::Piece piece{m.spec, {}};
      piece.sheet.k = scale, piece.sheet.view = std::move(m.view);
      const auto stands = detail::drawDoorFoot(context, piece, r, *host, m.vOf(r.bottom), marker ? detailValuesOf(*marker) : DetailValues{}, finish, porchFinish);
      m.view = std::move(piece.sheet.view);
      m.members(gp_Pnt2d(0, 0), kMembers);
      ground(m, 330.0, 420.0);
      if (r.bottom < e.top() + 15.0)
        m.view.calculationNotes.push_back("要確認：玄関の戸の下端が土間コンクリートの上端と同じ高さ。土間の仕上げと下地の厚さだけ戸が埋まるので、a には仕上げを描いていない（戸を仕上げの上まで上げるか、コンクリートを下げる）。");
      m.view.items.push_back(lineOf(Pen::Grid, gp_Pnt2d(0, bottom), gp_Pnt2d(0, kAbove + 60.0)));
      m.view.members.push_back({stands ? stands->leaf : gp_Pnt2d(0, m.vOf(r.bottom) + 150.0), "戸 " + r.mark + (r.fitting.empty() ? "" : " " + r.fitting)});
      groundLine(d, m, -620.0, -520.0);
      brokenEdge(m, kAbove, -200.0, 200.0);
      t.rows.push_back({"玄関の戸", r.mark + "　" + orNot(r.fitting) + "　幅 " + mm(r.width) + "×高さ " + mm(r.height) + "　品番 " + orNot(r.product)});
      // Lane detailrest3: its 沓摺 and what is under the leaf, as given.
      const FittingHere own = fittingHere(d.document, r, r.bottom + 100.0);
      t.rows.push_back({"沓摺・戸の下のすき間", own.edges.threshold.empty() && own.edges.undercut.empty()
                                                    ? std::string("未入力")
                                                    : "沓摺 " + orNot(own.edges.threshold) + "、すき間 " + orNot(own.edges.undercut)});
      if (own.sillDrawn) m.view.members.push_back({gp_Pnt2d(0, m.vOf(r.bottom) + own.sillUp / 2), own.edges.threshold.substr(0, own.edges.threshold.find("（"))});
      t.rows.push_back({"戸の下端", fl + signedMm(r.bottom - e.floorZ) + (std::abs(r.bottom - e.top()) < 0.5 ? "（土間と同じ高さ）" : "（土間から " + signedMm(r.bottom - e.top()) + "）")});
      bool porch = false;
      for (const PorchInfo& p : porchesIn(d.document)) {
        if (p.slope() || p.spec.host != r.host || p.spec.opening != r.openingId) continue;
        porch = true;
        const double v = m.vOf(p.topZ), face = -p.behind;
        m.breakLine(gp_Pnt2d(-620.0, std::max(bottom, m.vOf(p.groundZ))), gp_Pnt2d(-620.0, v));
        m.view.members.push_back({gp_Pnt2d(face - 200.0, v - 90.0), "ポーチのコンクリート"});
        if (std::abs(p.topZ - e.top()) > 0.5) m.dimension(gp_Pnt2d(face - 60.0, std::min(v, -drop)), gp_Pnt2d(face - 60.0, std::max(v, -drop)), gp_Vec2d(-6.0 * scale, 0), mm(std::abs(p.topZ - e.top())));
        t.rows.push_back({"ポーチの高さ", fl + signedMm(p.topZ - e.floorZ) + (std::abs(p.topZ - e.top()) < 0.5 ? "（土間と同じ高さ）" : "（土間から " + signedMm(p.topZ - e.top()) + "）") + "、水勾配 未入力"});
        // base502 (drawreview7): it stands against the wall's face, and the 立上り under the wall is further in: what fills that is no input.
        std::optional<double> stem, back;  // (its own solid's back: `behind` is to the wall's centre line, the siding not in it)
        if (const Object* solid = d.document.find(p.id))
          for (const auto& run : outlineOf(d.document, *solid, m.spec.frame).along(false, v - 10.0)) back = std::max(back.value_or(run.second), run.second);
        for (const Object& o : d.document.objects()) {
          if (attr(o, "kind") != "foundation_stem" || !d.document.isVisible(o.id)) continue;
          const Outline shape = outlineOf(d.document, o, m.spec.frame);
          for (const double level_ : {v - 10.0, m.vOf(p.groundZ) + 10.0})
            for (const auto& run : shape.along(false, level_))
              if (back && run.first > *back - 1.0 && run.first < *back + 300.0) stem = std::min(stem.value_or(run.first), run.first);
        }
        if (stem && *stem - *back > 3.0) {
          const std::string open = "ポーチと基礎の立上りの間のすき間 " + mm(*stem - *back) + " は目地材を入れる（標準）";
          t.rows.push_back({"ポーチと基礎の間", open});
          m.view.calculationNotes.push_back(open + "。");
        }
      }
      if (!porch) t.rows.push_back({"ポーチの高さ", "未入力（戸の外にポーチ・段がモデルに無い）"});
      detail::Sheet& names = piece.sheet;
      names.view = std::move(m.view);
      for (auto& n : names.view.members) names.name(n.at.X(), n.at.Y(), {n.text});
      names.view.members.clear();
      names.line(stands ? stands->inner + 40.0 : 120.0, 0, 420.0, 0, detail::kThin, 1);
      names.words(410.0, 2.2 * scale, fl, 2.5, 2);
      names.dim(420.0, -drop, 420.0, 0, 7.0 * scale, 0, mm(drop));
      std::vector<detail::Sheet::Name> right;
      for (auto it = names.pending.begin(); it != names.pending.end();)
        if (it->at.X() > -60.0) right.push_back(*it), it = names.pending.erase(it);
        else ++it;
      names.column(-620.0 - 9.0 * scale, false, kAbove);
      names.pending = std::move(right);
      names.column(420.0 + 17.0 * scale, true, kAbove);
      names.title(-100.0, bottom - 7.0 * scale, "a 玄関の戸の下（断面）");
      m.view = std::move(names.view);
      foot.emplace(std::move(m));
    }
    if (foot) {
      out.view = std::move(foot->view);
      out.view.keyPlan = sectionKeyPlan(d.document, foot->spec, "a");
      extent(out.view);
    } else {  // the step alone
      t.rows.push_back({"玄関の戸", "未入力（土間に面した外の戸がモデルに無い）"});
    }
    return out;
  }
  return std::nullopt;
}

// ---- バルコニーまわり: its floor against the wall and the window onto it, its railing ----
std::optional<PartialDetail> balcony(const Details& d) {
  constexpr double scale = 10.0;
  for (const Object& o : d.document.objects()) {
    if (attr(o, "kind") != "balcony" || !d.document.isVisible(o.id)) continue;
    const json b = json::parse(attr(o, "balcony"), nullptr, false);
    const auto box = boxOf(d.document, o);
    const Object* host = d.document.find(attr(o, "host"));
    if (!b.is_object() || !box || !host) continue;
    const auto face = b.value("face", std::vector<double>{}), way = b.value("out", std::vector<double>{});
    const double depth = b.value("depth", 0.0), width = b.value("width", 0.0), thickness = b.value("thickness", 0.0), top = b.value("top", 0.0);
    if (face.size() < 2 || way.size() < 2 || depth < 100.0 || width < 100.0 || thickness < 1.0) continue;
    if (std::abs(box->z0 - (top - thickness)) > 1.0) continue;  // moved or reshaped by hand: what was asked is not what it is
    const gp_Vec in(-way[0], -way[1], 0);
    const auto w = wallOf(d, *host, in);
    if (!w) continue;
    const double behind = gp_Vec(gp_Pnt(face[0], face[1], 0), w->a).Dot(in);  // from the wall's line out to its face
    const double centre = gp_Vec(w->a, gp_Pnt(face[0], face[1], 0)).Dot(w->along);
    // Through the opening onto it (its middle's nearest), off its meeting stiles; else where the wall is as it mostly is.
    std::optional<OpeningRow> onto;
    double nearest = width / 2;
    for (const OpeningRow& r : openingSchedule(d.document).rows) {
      if (r.host != host->id || r.bottom > top + 700.0 || r.bottom + r.height < top + 500.0) continue;
      const double s = gp_Vec(w->a, gp_Pnt(r.center.X(), r.center.Y(), 0)).Dot(w->along);
      if (std::abs(s - centre) < nearest) onto = r, nearest = std::abs(s - centre);
    }
    const auto level = d.levelAt(top);
    const double floor = level ? level->elevation : top;
    gp_Pnt at = d.clear(*w, centre, 400.0, top - 500.0, top + 500.0);
    if (onto) at = w->a.Translated(w->along * (gp_Vec(w->a, gp_Pnt(onto->center.X(), onto->center.Y(), 0)).Dot(w->along) + onto->width * 0.25));
    const std::string rail = b.value("rail", std::string());
    const double railHeight = b.value("rail_height", 0.0);
    Maker m{d, scale, d.section(gp_Pnt(at.X(), at.Y(), floor), in, scale), {}};
    const double lowest = top - thickness - 480.0 - floor, over = top - floor + std::max(railHeight, 600.0) + 120.0, outer = -(behind + depth);
    m.spec.window = std::array<double, 4>{outer - 130.0, lowest, 420.0, over};
    if (!m.make()) continue;
    const std::string fl = level ? level->name : std::string("FL");
    m.members(gp_Pnt2d(0, -200.0), kMembers);
    namedParts(m);
    m.view.members.erase(std::remove_if(m.view.members.begin(), m.view.members.end(), [](const auto& k) { return k.text == "バルコニー"; }), m.view.members.end());
    const double vt = top - floor;
    const std::string waterproof = balconyWaterproof(d.document, o);
    std::string ofFloor = waterproof;
    // base499 (例題E: 「防水：床 FRP防水、手すり壁 外壁と同じ仕上げ（…）」): the floor's name tells the floor's waterproofing only.
    if (const auto rest = ofFloor.find("、手すり"); rest != std::string::npos && rest > 0) ofFloor.erase(rest);
    if (ofFloor.rfind("床 ", 0) == 0) ofFloor.erase(0, std::string("床 ").size());
    const std::string drain = b.value("drain", std::string());
    m.view.members.push_back({gp_Pnt2d(outer + depth * 0.45, vt - thickness / 2), "バルコニーの床 厚 " + mm(thickness) + "（防水：" + orNot(ofFloor) + "）"});
    const std::string railWords = rail == "wall" ? "手すり壁" : rail == "none" || rail.empty() ? "" : "手すり";
    if (!railWords.empty()) {
      m.view.members.push_back({rail == "wall" ? gp_Pnt2d(outer + 40.0, vt + railHeight * 0.6) : gp_Pnt2d(outer + 25.0, vt + railHeight - 25.0), railWords});
      m.dimension(gp_Pnt2d(outer, vt), gp_Pnt2d(outer, vt + railHeight), gp_Vec2d(-8.0 * scale, 0), railWords + "の高さ " + mm(railHeight));
    }
    m.dimension(gp_Pnt2d(outer, vt - thickness), gp_Pnt2d(outer, vt), gp_Vec2d(-8.0 * scale, 0), mm(thickness));
    m.dimension(gp_Pnt2d(outer, lowest), gp_Pnt2d(-behind, lowest), gp_Vec2d(0, -6.0 * scale), "出 " + mm(depth));
    if (behind > 1.0) m.dimension(gp_Pnt2d(-behind, lowest), gp_Pnt2d(0, lowest), gp_Vec2d(0, -6.0 * scale), mm(behind));
    m.view.items.push_back(lineOf(Pen::Grid, gp_Pnt2d(0, lowest), gp_Pnt2d(0, over + 60.0)));
    if (std::abs(vt) > 0.5) heights(m, {{floor, fl}, {top, "バルコニーの床 " + fl + signedMm(vt)}});
    else heights(m, {{floor, fl}, {top, "バルコニーの床"}});
    // The wall under the floor (the storey below's, else its own foot) by its layers; what is cut off, broken off.
    for (const Object& under : d.document.objects()) {
      if (attr(under, "kind") != "wall" || !d.document.isVisible(under.id)) continue;
      const double v = lowest + 60.0;
      const auto runs = outlineOf(d.document, under, m.spec.frame).along(false, v);
      if (std::none_of(runs.begin(), runs.end(), [](const auto& q) { return q.first < 0 && q.second > 0 && q.second - q.first < 400.0; })) continue;
      m.layers(under, "外壁", "外から", false, v, false, gp_Pnt2d(-behind - 160.0, v), true, 0.0);
      break;
    }
    brokenEdge(m, lowest, -behind - 20.0, 250.0);
    if (onto) brokenEdge(m, over, -behind - 20.0, 250.0);
    if (!onto) m.layers(*host, "外壁", "外から", false, over - 90.0, false, gp_Pnt2d(-behind - 200.0, over - 90.0), true, 0.0);

    PartialDetail out;
    out.name = std::string(kPartialDetailTitle) + "（バルコニーまわり）";
    out.scale = scale;
    draw::Table& t = out.table;
    t.title = "バルコニーまわりの仕様";
    t.headers = {"部位", "内容"};
    t.rows.push_back({"バルコニーの床の高さ", fl + signedMm(vt) + (std::abs(vt) < 0.5 ? "（室内の床と同じ高さ）" : "")});
    t.rows.push_back({"出・幅・床の厚さ", "出 " + mm(depth) + "・幅 " + mm(width) + "・厚 " + mm(thickness)});
    if (onto) {
      const double rise = onto->bottom - top;
      t.rows.push_back({"出入りの建具", onto->mark + "　" + orNot(onto->fitting) + "　下端 " + fl + signedMm(onto->bottom - floor)});
      t.rows.push_back({"床から建具の下端まで", mm(rise) + (rise < 0.5 ? "（防水の立上りの取り方：未入力。要確認）" : "")});
      m.view.members.push_back({gp_Pnt2d(-behind * 0.3, onto->bottom - floor + 140.0), "建具 " + onto->mark + (onto->fitting.empty() ? "" : " " + onto->fitting)});
      if (rise > 0.5) m.dimension(gp_Pnt2d(-behind, vt), gp_Pnt2d(-behind, onto->bottom - floor), gp_Vec2d(-5.0 * scale, 0), mm(rise));
    } else {
      t.rows.push_back({"出入りの建具", "未入力（バルコニーに出る建具がモデルに無い）"});
    }
    t.rows.push_back({"床の防水", orNot(waterproof)});
    t.rows.push_back({"防水の立上り・水勾配", "未入力"});
    t.rows.push_back({"排水", orNot(drain)});
    t.rows.push_back({"手すり", railWords.empty() ? std::string("未入力") : railWords + "　床から " + mm(railHeight)});
    if (b.value("posts", 0) > 0) t.rows.push_back({"柱", std::to_string(b.value("posts", 0)) + " 本　" + mm(b.value("post_size", 0.0)) + " 角"});
    t.notes.push_back("バルコニーの床はモデルの一枚の板のとおりに描いています。床の下地・防水の層と立上り・笠木・水切り・手すりの取付けはモデルに無いので描いていません。");
    m.view.calculationNotes.push_back("一点鎖線：外壁の通り芯。" + std::string(onto ? "出入りの建具の所で切った断面。" : "") + "高さは手すりも床の板の上端から（防水・仕上げの厚さは含まない）。");
    m.view.keyPlan = sectionKeyPlan(d.document, m.spec, "a", floor);
    out.view = std::move(m.view);
    extent(out.view);
    return out;
  }
  return std::nullopt;
}

// ---- 階段: the first treads from the floor, and where it comes up to the floor above ----
std::optional<PartialDetail> stair(const Details& d) {
  constexpr double scale = 10.0;
  for (const Object& o : d.document.objects()) {
    if (attr(o, "kind") != "stair" || !d.document.isVisible(o.id)) continue;
    const auto spec = stairInWorld(d.document, o);
    if (!spec) continue;
    const auto made = geom::makeStair(*spec);
    const auto flights = stairFlights(*spec);
    if (!made || flights.empty()) continue;
    const auto level = d.levelAt(spec->base), above = d.levelAt(spec->base + spec->rise);
    if (!level || !above || std::abs(level->elevation - spec->base) > 1.0 || std::abs(above->elevation - spec->base - spec->rise) > 1.0) continue;  // not from floor to floor
    // The treads of the first straight part and of the last.
    const auto& treads = made->treads;
    std::size_t first = 0, last = treads.size();
    while (first < treads.size() && treads[first].kind != "tread") ++first;
    while (last > 0 && treads[last - 1].kind != "tread") --last;
    if (first >= last) continue;
    const double r = made->riser;
    const bool boards = spec->style == "boards";
    const auto piece = [&](const gp_Pnt2d& p, double z, const gp_Vec2d& along, const std::array<double, 4>& window) {
      Maker m{d, scale, d.section(gp_Pnt(p.X(), p.Y(), z), gp_Vec(along.X(), along.Y(), 0), scale), {}};
      m.spec.sectionDepth = spec->width / 2 - 5.0;  // its rail, not the wall beside it
      m.spec.window = window;
      return m;
    };
    const bool rail = spec->handrail != "none" && !spec->handrail.empty();
    const StairFlight& f = flights.front();
    const double g = f.going > 0 ? f.going : f.length / f.treads;
    const int shown = std::min(f.treads, 3);
    Maker low = piece(f.from, spec->base + r * static_cast<double>(first), f.along,
                      {-420.0, -300.0, g * shown - 1.0, r * shown + (rail ? spec->handrailHeight : 0.0) + 160.0});
    if (!low.make()) continue;
    low.members(gp_Pnt2d(0, 0), kMembers);
    const std::string fl = level->name, fl2 = above->name;
    const std::string riser = stairTenth(r), going = stairTenth(g);  // lane detailfix1: as the table under it
    for (int k = 0; k < shown; ++k)
      low.dimension(gp_Pnt2d(-0.0, r * k), gp_Pnt2d(0.0, r * (k + 1)), gp_Vec2d(-10.0 * scale, 0), std::string(k == 0 ? "蹴上 " : "") + riser);
    for (int k = 0; k < shown; ++k)
      low.dimension(gp_Pnt2d(g * k, 0), gp_Pnt2d(g * (k + 1), 0), gp_Vec2d(0, -20.0 * scale), std::string(k == 0 ? "踏面 " : "") + going);
    const int nose = shown > 1 ? 1 : 0;  // the nosing its handrail is told at
    if (rail) low.dimension(gp_Pnt2d(g * nose, r * (nose + 1)), gp_Pnt2d(g * nose, r * (nose + 1) + spec->handrailHeight), gp_Vec2d(0, 0), "手すり " + mm(spec->handrailHeight));
    if (boards) low.view.members.push_back({gp_Pnt2d(g * 0.5, r - spec->thickness / 2), "踏板 厚 " + thicknessText(spec->thickness)});
    if (boards && spec->riserBoards) low.view.members.push_back({gp_Pnt2d(spec->riserThickness / 2, r * 0.4), "蹴込板 厚 " + thicknessText(spec->riserThickness)});
    low.view.items.push_back(wordsOf(gp_Pnt2d(-400.0, 2.4 * scale), first == 0 ? fl : fl + signedMm(r * static_cast<double>(first)), 2.5, 0));

    PartialDetail out;
    out.name = std::string(kPartialDetailTitle) + "（階段）";
    out.scale = scale;
    draw::View view = std::move(low.view);
    view.keyPlan = sectionKeyPlan(d.document, low.spec, "a");
    title(view, 150.0, -300.0 - 9.0 * scale, "a 上がり始め（断面）");

    const bool toTheTop = last == treads.size();
    bool landed = true;  // a floor before the last riser, where one steps off
    if (toTheTop) {
      const StairFlight& e = flights.back();
      const double ge = e.going > 0 ? e.going : e.length / e.treads;
      const gp_Pnt2d end = e.from.Translated(e.along * e.length);
      Maker top = piece(end, above->elevation, e.along, {-ge * std::min(e.treads, 3) + 1.0, -3 * r - 160.0, 560.0, rail ? spec->handrailHeight + 120.0 : 300.0});
      if (top.make()) {
        top.members(gp_Pnt2d(0, 0), kMembers);
        floorLayers(d, top, above->elevation, {300.0, 420.0, 200.0}, 70.0);
        top.dimension(gp_Pnt2d(0, -r), gp_Pnt2d(0, 0), gp_Vec2d(-6.0 * scale, 0), riser);
        top.height(above->elevation, fl2);
        landed = std::any_of(d.document.objects().begin(), d.document.objects().end(), [&](const Object& q) {
          if (q.id == o.id || !d.document.isVisible(q.id)) return false;
          const auto b = boxOf(d.document, q);
          if (!b || b->z1 < above->elevation - 60.0 || b->z1 > above->elevation + 10.0 || b->z1 - b->z0 > 110.0) return false;
          const Outline cut = outlineOf(d.document, q, top.spec.frame);
          return !cut.along(true, 100.0).empty() || !cut.along(true, 300.0).empty();
        });
        const double du = g * shown + 40.0 + 34.0 * scale + ge * std::min(e.treads, 3) + 40.0;
        const auto plan = sectionKeyPlan(d.document, top.spec, "b");
        // Both pieces' feet level: the paper is wide, not high.
        const double dv = -300.0 + 3 * r + 160.0;
        place(view, std::move(top.view), du, dv);
        detail::joinKeyPlans(view, plan);
        title(view, du - 60.0, -300.0 - 9.0 * scale, "b 上がりきり（断面）");
      }
    }
    draw::Table& t = out.table;
    t.title = "階段の仕様";
    t.headers = {"部位", "内容"};
    t.rows.push_back({"階段", (o.name.empty() ? std::string("階段") : o.name) + "　" + fl + "〜" + fl2 + "　幅 " + mm(spec->width) + (made->clearWidth < spec->width - 0.05 ? "（有効な幅 " + stairTenth(made->clearWidth) + "）" : std::string())});  // lane codereview19: as the plan's note and the check
    const auto bare = [](const std::string& words, const std::string& name) { return words.rfind(name, 0) == 0 ? words.substr(name.size()) : words; };
    t.rows.push_back({"蹴上", bare(riserWords(*spec), "蹴上 ")});
    std::string runs;
    for (const StairFlight& x : flights) runs += (runs.empty() ? "" : "、") + bare(flightWords(x), "踏面 ");
    t.rows.push_back({"踏面（まっすぐな所）", runs});
    if (made->winders > 0) t.rows.push_back({"回り段", std::to_string(made->winders) + " 段" + (made->winderGoing > 0 ? "　狭い方から 300 の所の踏面 " + mm(made->winderGoing) : "")});
    if (made->landings > 0) t.rows.push_back({"踊り場", std::to_string(made->landings) + " か所"});
    t.rows.push_back({"段鼻の出", spec->nosing > 0 ? mm(spec->nosing) : std::string("0（モデルの値）")});
    t.rows.push_back({"踏板", boards ? "厚 " + thicknessText(spec->thickness) + "、材・仕上げ 未入力" : std::string("厚さ・材・仕上げ 未入力")});
    t.rows.push_back({"蹴込板", boards ? (spec->riserBoards ? "厚 " + thicknessText(spec->riserThickness) + "、材・仕上げ 未入力" : std::string("なし")) : std::string("厚さ・材・仕上げ 未入力")});
    t.rows.push_back({"側板・ささら桁", spec->stringer == "none" || spec->stringer.empty() ? std::string("未入力") : "厚 " + thicknessText(spec->stringerThickness)});
    t.rows.push_back({"手すり", rail ? "段鼻から " + mm(spec->handrailHeight) + "（" + (spec->handrail == "both" ? "両側" : spec->handrail == "left" ? "上がって左" : "上がって右") + "）、材・径・取付け 未入力" : std::string("未入力")});
    if (!landed) {
      const std::string words = "要確認：上がりきりの先（上る向き）に " + fl2 + " の床がモデルにありません。床の穴の大きさと階段の終わりを合わせます。";
      t.rows.push_back({"上がりきりの先の床", "要確認（モデルに無い）"});
      view.calculationNotes.push_back(words);
    }
    if (!toTheTop) t.notes.push_back("上がりきりの所は回り段なので、断面は上がり始めだけです。");
    if (!boards) t.notes.push_back("階段はモデルでは一体の段の形です。踏板・蹴込板・側板・受け材に分けては描いていません（割付と留め方は階段の施工図によります）。");
    else t.notes.push_back("踏板・側板の欠き込みと留め方はモデルに無いので描いていません。");
    view.calculationNotes.push_back("階段の幅の真ん中で、上る向きに切った断面。a と b は別々の所です（キープラン）。寸法はモデルの値で、仕上げの厚さは含みません。");
    out.view = std::move(view);
    extent(out.view);
    return out;
  }
  return std::nullopt;
}

// ---- 室内の戸まわり: the door there is most of ----
std::optional<PartialDetail> innerDoor(const Details& d) {
  const auto rows = openingSchedule(d.document).rows;
  std::map<std::string, int> count;
  for (const OpeningRow& r : rows)
    if (r.inner && r.kind == "door" && !r.mark.empty()) ++count[r.mark];
  std::vector<const OpeningRow*> doors;
  for (const OpeningRow& r : rows)
    if (r.inner && r.kind == "door" && !r.mark.empty()) doors.push_back(&r);
  std::stable_sort(doors.begin(), doors.end(), [&](const OpeningRow* a, const OpeningRow* b) { return count[a->mark] > count[b->mark]; });
  for (const OpeningRow* r : doors) {
    const Object* host = d.document.find(r->host);
    if (!host) continue;
    const auto w = wallOf(d, *host, -gp_Vec(r->normal));
    if (!w) continue;
    if (auto made = openingDetail(d, *w, *r)) {
      made->table.rows.insert(made->table.rows.begin() + 1, {"同じ符号の数", std::to_string(count[r->mark]) + " か所"});
      return made;
    }
  }
  return std::nullopt;
}
}  // namespace

std::optional<PartialDetail> eavePartialDetail(const Document& document) {
  const Details d(document);
  return d.walls.empty() ? std::nullopt : eave(d);
}

std::vector<PartialDetail> partialDetails(const Document& document) {
  std::vector<PartialDetail> out;
  const Details d(document);
  if (d.walls.empty()) return out;
  // Lane drawspeed1: all on the way at once, in turns (DrawTogether.h); one not made there is made here.
  using Made = std::vector<PartialDetail>;
  std::vector<std::function<Made()>> makes;
  const auto add = [&](std::optional<PartialDetail> (*make)(const Details&)) {
    makes.push_back([make, &d] {
      Made one;
      if (auto detail = make(d)) one.push_back(std::move(*detail));
      return one;
    });
  };
  add(&eave), add(&verge);
  makes.push_back([&d] { return windows(d); });
  makes.push_back([&d] { return shutters(d); });
  for (auto* make : {&sill, &entrance, &bath, &balcony, &stair, &innerDoor}) add(make);
  auto made = draw::detail::madeTogether(makes);
  for (std::size_t k = 0; k < makes.size(); ++k)
    for (PartialDetail& detail : made[k] ? *made[k] : made[k].emplace(makes[k]())) out.push_back(std::move(detail));
  // Lane partdetail2: the stair, the step and the decks part by part (StairDetails, StepDetails, DeckDetails).
  const detail::DetailContext parts{document, d.parts};
  const auto named = [&](const char* what) -> PartialDetail* {
    for (PartialDetail& x : out)
      if (x.name == std::string(kPartialDetailTitle) + "（" + what + "）") return &x;
    return nullptr;
  };
  std::vector<PartialDetail> more;
  for (PartialDetail& x : detail::stepDetails(parts, named("玄関まわり"))) more.push_back(std::move(x));
  for (PartialDetail& x : detail::deckDetails(parts, named("バルコニーまわり"))) more.push_back(std::move(x));
  if (PartialDetail* drawn = named("階段")) detail::refineStair(parts, *drawn, more);
  out.erase(std::remove_if(out.begin(), out.end(), [](const PartialDetail& x) { return x.view.items.empty(); }), out.end());
  for (PartialDetail& x : more) out.push_back(std::move(x));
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
