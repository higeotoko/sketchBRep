// Lane structdraw (docs/lanes/structdraw.md, the drafting review of the structure's drawings A-1・A-2・A-4): the posts and
// marks a framing plan (伏図) draws besides its own members, as precut and permit framing plans draw them (製図の慣行):
// - the 基礎・土台伏図 (A-1): the columns standing on the sills (管柱 a crossed square, 通し柱 in its ring), so the anchor
//   bolts at the bearing walls' ends can be read against them; and the hold-down anchor bolts (◎ beside the column) at the
//   first-storey columns whose foot the N value calculation gives an 引き寄せ金物 ((へ)〜(ぬ), 告示1460号 表三).
// - the 2階床伏図 (A-2): the columns of the storey below (管柱 crossed, 通し柱 ringed) under the beams, with the 上階柱 the
//   lane posts drew, so where the beams are carried reads on the plan.
// - every framing plan's joints (A-4, jointTick): a short line across the member at the joint with a small solid ▼ just
//   outside it pointing at it, on the member (the big ▽ beside the member floated in the bays).
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <Bnd_Box.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include <nlohmann/json.hpp>

#include "DrawingInternal.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::draw::detail {
namespace {

std::string attribute(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

bool inScope(const doc::Document& document, const ViewSpec& spec, const doc::Object& o) {
  if (!spec.includeHidden && !document.isVisible(o.id)) return false;
  return spec.within.empty() || o.id == spec.within || document.isAncestor(spec.within, o.id);
}

struct Box3 {
  double x0, y0, z0, x1, y1, z1;
};
std::optional<Box3> boxOf(const doc::Document& document, const doc::Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = document.worldBounds(o);
  if (b.IsVoid()) return std::nullopt;
  Box3 r{};
  b.Get(r.x0, r.y0, r.z0, r.x1, r.y1, r.z1);
  return r;
}

Item segment(const gp_Pnt2d& a, const gp_Pnt2d& b, Pen pen = Pen::Visible) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  return i;
}

Item ringAt(const gp_Pnt2d& c, double r, bool fill = false) {
  Item i;
  i.kind = fill ? Item::Kind::Fill : Item::Kind::Polyline;
  i.pen = Pen::Visible;
  i.closed = true;
  for (int k = 0; k < 24; ++k) i.points.push_back(c.Translated(gp_Vec2d(r * std::cos(k * M_PI / 12), r * std::sin(k * M_PI / 12))));
  return i;
}

// A column's plan symbol at height z (the plans' symbols, docs/340・docs/327): a crossed square, a through column's ringed.
void columnSymbol(View& view, const gp_Trsf& toLocal, const Box3& b, double z, bool through, const char* symbol = "column_cut") {
  const auto uv = [&](double x, double y) {
    const gp_Pnt l = gp_Pnt(x, y, z).Transformed(toLocal);
    return gp_Pnt2d(l.X(), l.Y());
  };
  const gp_Pnt2d c00 = uv(b.x0, b.y0), c10 = uv(b.x1, b.y0), c11 = uv(b.x1, b.y1), c01 = uv(b.x0, b.y1);
  for (const auto& [p, q] : {std::pair{c00, c10}, std::pair{c10, c11}, std::pair{c11, c01}, std::pair{c01, c00}, std::pair{c00, c11},
                             std::pair{c01, c10}})
    view.items.push_back(segment(p, q));
  if (!through) {
    view.symbols.insert(symbol);
    return;
  }
  Item ring;
  ring.kind = Item::Kind::Arc;
  ring.pen = Pen::Visible;
  ring.centre = uv((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2);
  ring.radius = 0.5 * std::hypot(b.x1 - b.x0, b.y1 - b.y0) * 1.08;
  ring.start = 0;
  ring.sweep = 2 * M_PI;
  view.items.push_back(std::move(ring));
  view.symbols.insert("through_column");
}

bool holdDownMark(const std::string& mark) {
  for (const char* m : {"(へ)", "(と)", "(ち)", "(り)", "(ぬ)"})
    if (mark == m) return true;
  return false;
}

}  // namespace

std::vector<HoldDown> holdDownColumns(const doc::Document& document, bool* evaluated) {
  std::vector<HoldDown> out;
  if (evaluated) *evaluated = false;
  const auto made = construction::columnNValues(document);
  if (!made) return out;
  const nlohmann::json n = nlohmann::json::parse(*made, nullptr, false);
  if (!n.is_object()) return out;
  if (evaluated) *evaluated = n.value("evaluated", 0) > 0;
  // the first storey: the lowest of the floors the rows name (the storey's number, 1 2 ...; else by the levels' heights)
  std::map<std::string, double> height;
  for (const doc::FloorLevel& l : document.settings().levels) height[l.id] = l.elevation;
  for (const auto& c : n.value("columns", nlohmann::json::array())) {
    const std::string floor = c.value("floor_id", std::string());
    if (!height.count(floor) && !floor.empty() && std::all_of(floor.begin(), floor.end(), [](char ch) { return ch >= '0' && ch <= '9'; }))
      height[floor] = std::stod(floor);
  }
  std::string lowest;
  for (const auto& c : n.value("columns", nlohmann::json::array())) {
    const std::string floor = c.value("floor_id", std::string());
    const double h = height.count(floor) ? height.at(floor) : 1e300;
    if (lowest.empty() || h < (height.count(lowest) ? height.at(lowest) : 1e300)) lowest = floor;
  }
  for (const auto& c : n.value("columns", nlohmann::json::array())) {
    if (!c.contains("at") || c.value("status", std::string()) != "evaluated") continue;
    const std::string floor = c.value("floor_id", std::string());
    HoldDown h;
    h.x = c.at("at").at(0).get<double>();
    h.y = c.at("at").at(1).get<double>();
    h.floorId = floor;
    h.firstStorey = floor == lowest;
    h.foot = holdDownMark(c.value("foot", std::string()));
    h.head = holdDownMark(c.value("head", std::string()));
    h.mark = c.value("joint", std::string());
    if (h.foot || h.head) out.push_back(h);
  }
  return out;
}

void jointTick(View& view, const gp_Pnt2d& c, const gp_Vec2d& along, double halfWidth, double paper) {
  gp_Vec2d a = along;
  if (a.Magnitude() < 1e-9) return;
  a.Normalize();
  const gp_Vec2d across(-a.Y(), a.X());
  const double reach = halfWidth + 0.6 * paper;
  view.items.push_back(segment(c.Translated(-across * reach), c.Translated(across * reach)));
  // the small solid ▼ just outside the member on one side, its tip at the line's end
  const gp_Pnt2d tip = c.Translated(across * reach);
  const double s = 0.5 * paper;
  Item flag;
  flag.kind = Item::Kind::Fill;
  flag.pen = Pen::Visible;
  flag.closed = true;
  flag.points = {tip, tip.Translated(across * (2 * s) + a * s), tip.Translated(across * (2 * s) - a * s)};
  view.items.push_back(std::move(flag));
}

void addStructureColumnMarks(const doc::Document& document, const ViewSpec& spec, View& view) {
  if (spec.kind != ViewKind::Plan || spec.pilePlan) return;
  const std::string& preset = spec.framingPreset;
  if (preset == "first_floor" || preset == "second_floor") {
    // A-3 (the owner's answer 2026-12-17, 製図の慣行): a permit's 床伏図 does not draw the sheathing's layout (割付); it says
    // its specification once: the kind (構造・材料の入力), the thickness (the frame's sheets), the nails and their spacing
    // (構造の仕様) - what the 床倍率 is read from. What is not given is said 未入力, never guessed.
    std::set<long> thick;
    for (const doc::Object& o : document.objects()) {
      if (attribute(o, "kind") != "floor_sheathing" || !inScope(document, spec, o)) continue;
      if (!spec.tags.empty() && std::find(spec.tags.begin(), spec.tags.end(), o.layer) == spec.tags.end()) continue;
      if (const auto b = boxOf(document, o)) thick.insert(std::lround(b->z1 - b->z0));
    }
    if (!thick.empty()) {
      std::string kind;
      for (const auto& m : doc::Modeler::structuralMaterialsOf(document))
        if (m.role == "floor_sheathing") kind = m.material + (m.grade.empty() ? "" : " " + m.grade);
      std::string t;
      for (const long v : thick) t += (t.empty() ? "" : "・") + std::to_string(v);
      const std::string nails = doc::structuralSpecsOf(document).floorNailing;
      view.calculationNotes.push_back("床下地合板：" + (kind.empty() ? std::string("種類 未入力（構造・材料の入力）") : kind) + "　厚 " + t +
                                      " mm　くぎ・間隔 " + (nails.empty() ? std::string("未入力（構造の仕様）") : nails) +
                                      "　床の全面に張る（割付は描いていない。符号は部材符号表）。");
    }
    if (preset == "first_floor") return;
  }
  if (preset != "foundation" && preset != "second_floor") return;
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
  if (preset == "foundation") {
    // A-1: the columns standing on the sills (their feet within a storey's reach over the sill tops).
    double sillTop = -1e300;
    std::vector<Box3> sills;
    for (const doc::Object& o : document.objects()) {
      if (attribute(o, "kind") != "sill" || attribute(o, "display_only") == "true" || !inScope(document, spec, o)) continue;
      if (const auto b = boxOf(document, o)) {
        sills.push_back(*b);
        sillTop = std::max(sillTop, b->z1);
      }
    }
    if (sills.empty()) return;
    struct Standing {
      Box3 box;
      bool through;
    };
    std::vector<Standing> standing;
    for (const doc::Object& o : document.objects()) {
      const std::string kind = attribute(o, "kind");
      if ((kind != "column" && kind != "through_column") || !inScope(document, spec, o)) continue;
      const auto b = boxOf(document, o);
      if (!b || b->z0 < sillTop - 300.0 || b->z0 > sillTop + 300.0) continue;
      columnSymbol(view, toLocal, *b, b->z0, kind == "through_column");
      standing.push_back({*b, kind == "through_column"});
    }
    // The hold-down anchor bolts: at the first storey's columns whose foot takes an 引き寄せ金物, beside the column on the
    // sill running from it (the inner side first), as ◎ (a ring round the bolt's ●).
    bool evaluated = false;
    const std::vector<HoldDown> holds = holdDownColumns(document, &evaluated);
    int drawn = 0;
    for (const HoldDown& h : holds) {
      if (!h.firstStorey || !h.foot) continue;
      const Standing* at = nullptr;
      for (const Standing& s : standing)
        if (h.x >= s.box.x0 - 1 && h.x <= s.box.x1 + 1 && h.y >= s.box.y0 - 1 && h.y <= s.box.y1 + 1) at = &s;
      if (!at) continue;
      const double cx = (at->box.x0 + at->box.x1) / 2, cy = (at->box.y0 + at->box.y1) / 2;
      const double half = 0.5 * std::max(at->box.x1 - at->box.x0, at->box.y1 - at->box.y0);
      const double off = half + 1.6 * paper;
      // the sills' middle (inward first)
      double mx = 0, my = 0;
      for (const Box3& s : sills) mx += (s.x0 + s.x1) / 2, my += (s.y0 + s.y1) / 2;
      mx /= static_cast<double>(sills.size()), my /= static_cast<double>(sills.size());
      std::vector<gp_Vec2d> ways = {gp_Vec2d(1, 0), gp_Vec2d(-1, 0), gp_Vec2d(0, 1), gp_Vec2d(0, -1)};
      std::stable_sort(ways.begin(), ways.end(), [&](const gp_Vec2d& a, const gp_Vec2d& b) {
        return a.X() * (mx - cx) + a.Y() * (my - cy) > b.X() * (mx - cx) + b.Y() * (my - cy);
      });
      std::optional<gp_Pnt> spot;
      for (const gp_Vec2d& w : ways) {
        const double x = cx + w.X() * off, y = cy + w.Y() * off;
        for (const Box3& s : sills)
          if (x >= s.x0 - 1 && x <= s.x1 + 1 && y >= s.y0 - 1 && y <= s.y1 + 1) {
            spot = gp_Pnt(x, y, sillTop);
            break;
          }
        if (spot) break;
      }
      if (!spot) spot = gp_Pnt(cx + ways.front().X() * off, cy + ways.front().Y() * off, sillTop);
      const gp_Pnt l = spot->Transformed(toLocal);
      const gp_Pnt2d c(l.X(), l.Y());
      view.items.push_back(ringAt(c, 1.2 * paper));
      view.items.push_back(ringAt(c, 0.6 * paper, true));
      ++drawn;
    }
    if (drawn > 0) view.symbols.insert("hold_down_anchor");
    else if (!standing.empty())
      view.calculationNotes.push_back(!evaluated
                                          ? "ホールダウン用アンカーボルト：N値計算の結果が無いので描いていません（柱頭柱脚金物算定表）。"
                                          : "ホールダウン用アンカーボルト：1階の柱脚に引き寄せ金物（（へ）〜（ぬ））の要る柱はありません（柱頭柱脚金物算定表）。");
    return;
  }
  // A-2: the 2階床伏図: the columns of the storey below, under the floor (their tops within the floor's beams), and the
  // through columns passing the floor.
  std::vector<double> levels;
  for (const doc::FloorLevel& l : document.settings().levels)
    if (!doc::isGroundLevelName(l.name)) levels.push_back(l.elevation);
  std::sort(levels.begin(), levels.end());
  if (levels.size() < 2) return;
  // the second floor: the first level a storey's height over the lowest (the levels may name the 基礎天端・土台天端 too)
  double floor2 = -1e300;
  for (const double l : levels)
    if (l > levels.front() + 1500.0) {
      floor2 = l;
      break;
    }
  if (floor2 < -1e299) return;
  for (const doc::Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if ((kind != "column" && kind != "through_column") || !inScope(document, spec, o)) continue;
    if (!attribute(o, "upper_column_on_beam").empty()) continue;  // the 上階柱 (lane posts)
    const auto b = boxOf(document, o);
    if (!b || b->z0 > floor2 - 500.0) continue;  // not of the storey below
    const bool through = kind == "through_column" && b->z1 > floor2 + 500.0;
    if (!through && (b->z1 < floor2 - 700.0 || b->z1 > floor2 + 50.0)) continue;  // its top not at this floor
    columnSymbol(view, toLocal, *b, std::min(b->z1, floor2), through, "lower_column");
  }
}

}  // namespace sbr::draw::detail
