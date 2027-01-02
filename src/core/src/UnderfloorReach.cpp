// Lane sitefix3 (docs/lanes/sitefix3.md): see UnderfloorReach.h.
#include "sbr/doc/Counted.h"  // lane lowerfix2
#include "sbr/doc/UnderfloorReach.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <utility>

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

#include "EarthFloorParts.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/FoundationDeep.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/FoundationStepPassage.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
namespace {
using nlohmann::json;
constexpr double kCell = 50.0;           // mm: finer than the thinnest stem
constexpr double kLeastPart = 0.25e6;    // mm2: a sliver is no underfloor (generate_foundation counts them the same)

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
using Segment = std::pair<gp_Pnt, gp_Pnt>;
// What a level plane cuts of a shape, in short straight pieces.
std::vector<Segment> levelCut(const TopoDS_Shape& shape, double z) {
  std::vector<Segment> out;
  try {
    BRepAlgoAPI_Section cut;  // the model's shapes are shared: left as they are (CLAUDE.md)
    cut.Init1(shape);
    cut.Init2(gp_Pln(gp_Pnt(0, 0, z), gp::DZ()));
    cut.SetNonDestructive(true);
    cut.Approximation(false);
    cut.ComputePCurveOn1(false);
    cut.ComputePCurveOn2(false);
    cut.Build();
    if (!cut.IsDone()) return out;
    for (TopExp_Explorer e(cut.Shape(), TopAbs_EDGE); e.More(); e.Next()) {
      const BRepAdaptor_Curve curve(TopoDS::Edge(e.Current()));
      const int steps = curve.GetType() == GeomAbs_Line ? 1 : 24;
      gp_Pnt last = curve.Value(curve.FirstParameter());
      for (int k = 1; k <= steps; ++k) {
        const gp_Pnt p = curve.Value(curve.FirstParameter() + (curve.LastParameter() - curve.FirstParameter()) * k / steps);
        out.push_back({last, p});
        last = p;
      }
    }
  } catch (const Standard_Failure&) {
    out.clear();
  }
  return out;
}
bool inside(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt &a = outline[i], &b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}
}  // namespace

UnderfloorReach underfloorReach(const Document& document) {
  UnderfloorReach out;
  // The stems' plan just over their foot: whole under a 玄関 door too, where the stem is lowered.
  std::vector<std::vector<Segment>> stems;
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300, top = -1e300;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "foundation_stem" || o.shape.IsNull() || !counted(document, o)) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    auto cut = levelCut(document.worldShape(o), lo.Z() + std::min(50.0, (hi.Z() - lo.Z()) / 2));
    if (cut.empty()) continue;
    x0 = std::min(x0, lo.X()), y0 = std::min(y0, lo.Y()), x1 = std::max(x1, hi.X()), y1 = std::max(y1, hi.Y()), top = std::max(top, hi.Z());
    stems.push_back(std::move(cut));
  }
  if (stems.empty()) return out;
  x0 -= 2 * kCell, y0 -= 2 * kCell, x1 += 2 * kCell, y1 += 2 * kCell;  // a way round the outside
  const long long wide = static_cast<long long>(std::ceil((x1 - x0) / kCell)), high = static_cast<long long>(std::ceil((y1 - y0) / kCell));
  if (wide <= 0 || high <= 0 || wide * high > 4000000) return out;
  const auto W = static_cast<std::size_t>(wide), H = static_cast<std::size_t>(high);
  constexpr int kOpen = -2, kShut = -1;
  std::vector<int> part(W * H, kOpen);
  const auto cx = [&](std::size_t i) { return x0 + (static_cast<double>(i) + 0.5) * kCell; };
  const auto cy = [&](std::size_t j) { return y0 + (static_cast<double>(j) + 0.5) * kCell; };
  for (const auto& stem : stems)
    for (std::size_t j = 0; j < H; ++j) {
      const double y = cy(j) + 0.013;  // off the lines drawn on round numbers
      std::vector<double> hits;
      for (const auto& [a, b] : stem)
        if ((a.Y() > y) != (b.Y() > y)) hits.push_back(a.X() + (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()));
      std::sort(hits.begin(), hits.end());
      for (std::size_t k = 0; k + 1 < hits.size(); k += 2)
        for (std::size_t i = static_cast<std::size_t>(std::max(0.0, std::floor((hits[k] - x0) / kCell))); i < W && cx(i) <= hits[k + 1]; ++i)
          if (cx(i) >= hits[k]) part[j * W + i] = kShut;
    }
  // The 人通口 open. Not one that the boards of a floor let down there stand in the way of: less than the height it was given is left.
  const auto deep = deepFoundations(document);
  std::vector<double> boards(deep.size(), 1e300);
  for (std::size_t k = 0; k < deep.size(); ++k) boards[k] = loweredBoards(document, deep[k].room).value_or(1e300);
  std::vector<char> passage(deep.empty() ? 0 : W * H, 0);  // lane stepcrawl1: the cells of an open 人通口: gone through whatever the floors do
  const auto overLowered = [&](const json& plan, const ObjectId& root, const json& p, double px, double py) {
    const bool fromTop = p.contains("from") ? p.at("from") == "top" : plan.at("inputs").value("type", std::string("strip")) != "mat";
    for (std::size_t k = 0; k < deep.size(); ++k) {
      if (deep[k].plan != root || deep[k].outline.size() < 3 || floorparts::toOutline(deep[k].outline, px, py) > 100) continue;
      const bool top = fromTop && plan.contains("top_z") && plan.at("top_z").is_number();
      if (boards[k] < (top ? plan.at("top_z").get<double>() : deep[k].baseZ + deep[k].depth + p.value("height", 330.0)) - 1) return true;
    }
    return false;
  };
  double damp = 0;  // over a strip foundation's footings: the 防湿コンクリート
  for (const Object& root : document.objects()) {
    const std::string stored = attr(root, "foundation_plan");
    if (stored.empty() || !counted(document, root)) continue;
    const json plan = json::parse(stored, nullptr, false);
    if (!plan.is_object() || !plan.contains("inputs")) continue;
    const json& in = plan.at("inputs");
    if (plan.value("underfloor_apart", false) || (in.contains("passages_auto") && in.at("passages_auto") == false)) out.remakingJoins = false;
    if (in.value("type", std::string("strip")) != "mat" && in.contains("damp_proof_thickness") && in.at("damp_proof_thickness").is_number())
      damp = std::max(damp, in.at("damp_proof_thickness").get<double>());
    const json filled = plan.value("passages_shut", json::array());
    const double stem = plan.at("inputs").value("stem_width", 150.0);
    const auto steps = stepPassages(document, root.id);
    for (const json& p : foundationPassageRows(plan)) {
      if (!p.is_object() || !p.contains("at") || !p.at("at").is_array() || p.at("at").size() != 2 || !p.contains("along")) continue;
      const double px = p.at("at")[0], py = p.at("at")[1], ax = p.at("along")[0], ay = p.at("along")[1], w = p.value("width", 600.0);
      const bool step = p.value("from", std::string()) == "step";  // lane stepcrawl1
      const bool low = step ? std::none_of(steps.begin(), steps.end(), [&](const StepPassage& s) { return s.made && s.passable && std::hypot(s.x - px, s.y - py) < 1.0; })
                            : overLowered(plan, root.id, p, px, py);
      const bool fill = !low && std::any_of(filled.begin(), filled.end(), [&](const json& f) {
        return std::hypot(f.at("at")[0].get<double>() - px, f.at("at")[1].get<double>() - py) < 1.0;
      });
      const bool shut = low || fill;  // (a hole at the stem's foot is in the plan cut above: shut again)
      out.overLowered += low && !step, out.overFill += fill;
      if (fill) out.remakingJoins = false;
      for (std::size_t j = 0; j < H; ++j)
        for (std::size_t i = 0; i < W; ++i) {
          const double dx = cx(i) - px, dy = cy(j) - py;
          if (std::abs(dx * ax + dy * ay) < w / 2 && std::abs(dy * ax - dx * ay) < stem / 2 + (shut ? 0.0 : kCell)) {
            part[j * W + i] = shut ? kShut : kOpen;
            if (!passage.empty()) passage[j * W + i] = !shut;
          }
        }
      if (step)
        for (const StepPassage& s : steps) {
          if (!s.made || std::hypot(s.x - px, s.y - py) >= 1.0) continue;
          const int zone = std::max(s.left, s.right);
          out.ways.push_back({root.id, zone, std::min(s.left, s.right), "passage", s.no, s.clear, s.passable, "段差の人通口 " + std::to_string(s.no) + "（" + s.places + "の間）：" + stepPassageWords(s)});
        }
    }
  }
  for (const EarthFloorShape& e : earthFloorsIn(document)) {
    if (e.outline.size() < 3 || std::abs(e.floorZ - top) > 1500.0) continue;
    for (std::size_t j = 0; j < H; ++j)
      for (std::size_t i = 0; i < W; ++i)
        if (inside(e.outline, cx(i), cy(j))) part[j * W + i] = kShut;
  }
  // Lane stepcrawl1: over a step with no stem on it: from the higher floor up to the lower ceiling (the boards of a floor let down,
  // else the stems' top: what is over the usual underfloor is not read). A person goes there when that is high enough.
  std::vector<int> zoneOf(deep.empty() ? 0 : W * H, 0);  // the place dug down (its index + 1)
  for (std::size_t c = 0; c < zoneOf.size(); ++c)
    for (std::size_t k = 0; k < deep.size() && !zoneOf[c]; ++k)
      if (deep[k].outline.size() >= 3 && inside(deep[k].outline, cx(c % W), cy(c / W))) zoneOf[c] = static_cast<int>(k) + 1;
  const auto over = [&](int a, int b) {
    const DeepFoundation& any = deep[static_cast<std::size_t>(std::max(a, b)) - 1];
    double floor = -1e300, ceiling = top;
    for (const int z : {a, b}) {
      const DeepFoundation* d = z ? &deep[static_cast<std::size_t>(z) - 1] : nullptr;
      floor = std::max(floor, d ? d->baseZ : any.baseZ + any.depth);
      if (d) ceiling = std::min(ceiling, boards[static_cast<std::size_t>(z) - 1]);
    }
    return ceiling - floor - damp;
  };
  std::map<std::pair<int, int>, int> gaps;  // the open borders between two of them, in cells
  const auto crosses = [&](std::size_t a, std::size_t b) {
    if (zoneOf.empty() || zoneOf[a] == zoneOf[b] || passage[a] || passage[b]) return true;
    ++gaps[std::minmax(zoneOf[a], zoneOf[b])];
    return over(zoneOf[a], zoneOf[b]) >= kCrawlHeightMm - 1;
  };
  // The parts; the first is the outside.
  int count = 0;
  std::vector<std::vector<std::size_t>> cells;
  for (std::size_t from = 0; from < part.size(); ++from) {
    if (part[from] != kOpen) continue;
    std::vector<std::size_t> stack{from}, own;
    part[from] = count;
    while (!stack.empty()) {
      const std::size_t c = stack.back();
      stack.pop_back();
      own.push_back(c);
      const std::size_t i = c % W, j = c / W;
      const auto go = [&](bool may, std::size_t to) {
        if (may && part[to] == kOpen && crosses(c, to)) part[to] = count, stack.push_back(to);
      };
      go(i > 0, c - 1), go(i + 1 < W, c + 1), go(j > 0, c - W), go(j + 1 < H, c + W);
    }
    cells.push_back(std::move(own));
    ++count;
  }
  const auto nameOf = [&](int z) {
    if (z == 0) return std::string("ふだんの床下");
    const DeepFoundation& d = deep[static_cast<std::size_t>(z) - 1];
    return d.roomName.empty() ? "掘り下げ " + std::to_string(d.no) : "「" + d.roomName + "」の下";
  };
  for (const auto& [pair, n] : gaps) {
    if (n * kCell < 300) continue;  // the raster's crumbs at a corner
    const DeepFoundation& d = deep[static_cast<std::size_t>(pair.second) - 1];
    const double clear = std::max(0.0, over(pair.first, pair.second));
    const bool passable = clear >= kCrawlHeightMm - 1;
    out.ways.push_back({d.plan, d.no, pair.first ? deep[static_cast<std::size_t>(pair.first) - 1].no : 0, "open", 0, clear, passable,
                        nameOf(pair.second) + "と" + nameOf(pair.first) + "の間：立上りの無い所の段差の上に残る高さ " + std::to_string(std::lround(clear)) + " mm。" +
                            (passable ? "通れる高さがある" : "低くて通れないとした") + "（目安は長期使用構造等の基準の床下の有効高さ 330 mm。この家に掛かる義務とは限らない）"});
  }
  for (const DeepFoundation& d : deep)
    if (std::none_of(out.ways.begin(), out.ways.end(), [&](const UnderfloorWay& w) { return w.plan == d.plan && (w.zone == d.no || w.other == d.no) && w.passable; }))
      out.ways.push_back({d.plan, d.no, 0, "none", 0, 0, false, nameOf(static_cast<int>(&d - deep.data()) + 1) + "へ、隣の床下から通れる所が無い"});
  const std::vector<RoomInfo> rooms = Modeler::roomsIn(document);
  double lowest = 1e300;  // the floor over the foundation
  for (const RoomInfo& r : rooms)
    if (r.at.Z() > top - 600.0) lowest = std::min(lowest, r.at.Z());
  const auto devices = Modeler::devicesIn(document);
  for (std::size_t k = 1; k < cells.size(); ++k) {
    UnderfloorPart p;
    p.areaMm2 = static_cast<double>(cells[k].size()) * kCell * kCell;
    if (p.areaMm2 < kLeastPart) continue;
    {  // lane drawreview7: a court's ground is no underfloor
      std::vector<gp_Pnt2d> ground;
      for (const std::size_t c : cells[k]) ground.emplace_back(cx(c % W), cy(c / W));
      if (courtGround(document, top, ground)) continue;
    }
    double mx = 0, my = 0;
    for (const std::size_t c : cells[k]) mx += cx(c % W), my += cy(c / W);
    mx /= static_cast<double>(cells[k].size()), my /= static_cast<double>(cells[k].size());
    double least = 1e300;
    for (const std::size_t c : cells[k])  // (its middle may be outside a bent one)
      if (const double d = std::hypot(cx(c % W) - mx, cy(c / W) - my); d < least) least = d, p.at = gp_Pnt(cx(c % W), cy(c / W), top);
    p.dug = std::any_of(deep.begin(), deep.end(), [&](const DeepFoundation& z) { return z.outline.size() >= 3 && inside(z.outline, p.at.X(), p.at.Y()); });
    std::vector<std::pair<double, const RoomInfo*>> over;
    for (const RoomInfo& r : rooms) {
      if (!r.closed || r.centre.size() < 3 || r.at.Z() > lowest + 600.0 || r.at.Z() < lowest - 600.0) continue;
      double share = 0;
      for (const std::size_t c : cells[k]) share += inside(r.centre, cx(c % W), cy(c / W)) ? kCell * kCell : 0.0;
      if (share >= std::min(kLeastPart, p.areaMm2 / 2)) over.push_back({share, &r});
    }
    std::stable_sort(over.begin(), over.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [share, r] : over) p.rooms.push_back(r->name), p.roomIds.push_back(r->id);
    for (const auto& d : devices) {
      if (d.kind != "floor_hatch" || std::abs(d.position.Z() - top) > 1200.0) continue;
      bool in = false;  // over it, or over the stem by it
      for (const std::size_t c : cells[k]) in = in || (std::abs(cx(c % W) - d.position.X()) < 150.0 && std::abs(cy(c / W) - d.position.Y()) < 150.0);
      p.hatches += in;
    }
    out.hatches += p.hatches;
    out.parts.push_back(std::move(p));
  }
  std::stable_sort(out.parts.begin(), out.parts.end(), [](const UnderfloorPart& a, const UnderfloorPart& b) { return a.areaMm2 > b.areaMm2; });
  return out;
}
bool courtGround(const Document& document, double stemTop, const std::vector<gp_Pnt2d>& points) {
  static const std::set<std::string> kTimbers = {"floor_girder", "floor_post", "joist", "floor_sheathing"};
  bool floors = false;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || !kTimbers.count(kind->second) || o.shape.IsNull()) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
    if (lo.Z() > stemTop + 700.0 || hi.Z() < stemTop - 1500.0) continue;  // the 2nd storey's
    floors = true;
    for (const gp_Pnt2d& p : points)
      if (p.X() > lo.X() && p.X() < hi.X() && p.Y() > lo.Y() && p.Y() < hi.Y()) return false;
  }
  if (!floors) return false;
  for (const RoomInfo& r : Modeler::roomsIn(document)) {
    if (r.at.Z() > stemTop + 1500.0 || r.at.Z() < stemTop - 1500.0) continue;
    for (const gp_Pnt2d& p : points)
      if (std::hypot(p.X() - r.at.X(), p.Y() - r.at.Y()) < 100.0 || (r.closed && r.centre.size() >= 3 && inside(r.centre, p.X(), p.Y()))) return false;
  }
  return true;
}
std::vector<UnderfloorPart> underfloorUnreached(const UnderfloorReach& under) {
  std::vector<UnderfloorPart> out;
  std::size_t main = 0;
  while (main + 1 < under.parts.size() && under.parts[main].dug) ++main;
  if (!under.parts.empty() && under.parts[main].dug) main = 0;
  for (std::size_t k = 0; k < under.parts.size(); ++k)
    if (under.hatches > 0 ? under.parts[k].hatches == 0 : k != main) out.push_back(under.parts[k]);
  return out;
}
}  // namespace sbr::doc
