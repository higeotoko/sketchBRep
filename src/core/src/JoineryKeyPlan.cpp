// The 建具キープラン of the construction set (JoineryKeyPlan.h).
#include "sbr/doc/JoineryKeyPlan.h"

#include <algorithm>
#include <cmath>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/SheetCheck.h"

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;

constexpr double kMarkHeight = 3.2, kBoxHeight = 5.0;  // mm on paper

struct Rect {
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  bool hits(const Rect& o, double gap) const { return x0 < o.x1 + gap && x1 > o.x0 - gap && y0 < o.y1 + gap && y1 > o.y0 - gap; }
  bool holds(const gp_Pnt2d& p) const { return p.X() > x0 && p.X() < x1 && p.Y() > y0 && p.Y() < y1; }
};
double wordsWidth(const std::string& text, double height) {  // mm on paper
  double w = 0;
  for (const unsigned char c : text) w += c >= 0xE0 ? 1.0 : c < 0x80 ? 0.6 : 0.0;
  return w * height;
}
// The arcs (the doors' swings) in short straight pieces: the sheet stops lines at the words, never arcs.
void arcsInPieces(draw::View& view) {
  for (Item& i : view.items) {
    if (i.kind != Item::Kind::Arc || i.radius <= 0) continue;
    const int n = std::max(8, static_cast<int>(std::abs(i.sweep) / 0.13));
    i.points.clear();
    for (int k = 0; k <= n; ++k)
      i.points.push_back(gp_Pnt2d(i.centre.X() + i.radius * std::cos(i.start + i.sweep * k / n), i.centre.Y() + i.radius * std::sin(i.start + i.sweep * k / n)));
    i.kind = Item::Kind::Polyline;
    i.closed = false;
  }
}
// The box of a 防火設備's 「防」 on the plan (Drawing.cpp), 3.2 mm square: the light plan leaves its word out.
bool fireMarkBox(const Item& i, double unit) {
  if (i.kind != Item::Kind::Polyline || i.pen != Pen::Visible || !i.closed || i.points.size() != 4) return false;
  return std::abs(i.points[2].X() - i.points[0].X() - 3.2 * unit) < 0.01 * unit && std::abs(i.points[2].Y() - i.points[0].Y() - 3.2 * unit) < 0.01 * unit;
}
// The rooms' names left for the sheet to place (no clear place among the fixtures): written in their rooms now, the thin
// lines stopping at them, so the marks keep off them. A room too small for its name keeps it for the sheet.
void placeRoomNames(draw::View& view, double unit) {
  std::vector<Item> kept;  // what a name does not go over
  for (const Item& i : view.items)
    if (i.kind == Item::Kind::Text || i.pen == Pen::Cut) kept.push_back(i);
  auto& marks = view.bracingMarks;
  marks.erase(std::remove_if(marks.begin(), marks.end(), [&](const draw::View::BracingMark& mark) {
    if (!mark.room) return false;
    Item name;
    name.kind = Item::Kind::Text;
    name.pen = Pen::Text;
    name.text = mark.text;
    name.height = mark.height;
    name.hAlign = name.vAlign = 1;
    for (const auto& area : view.roomAreas) {
      Rect box;
      for (const gp_Pnt2d& p : area) box = {std::min(box.x0, p.X()), std::min(box.y0, p.Y()), std::max(box.x1, p.X()), std::max(box.y1, p.Y())};
      if (area.size() < 3 || !box.holds(mark.at)) continue;
      std::vector<gp_Pnt2d> places{mark.at};
      for (double x = box.x0 + unit / 2; x < box.x1; x += unit)
        for (double y = box.y0 + unit / 2; y < box.y1; y += unit) places.emplace_back(x, y);
      std::stable_sort(places.begin(), places.end(), [&](const gp_Pnt2d& a, const gp_Pnt2d& b) { return a.SquareDistance(mark.at) < b.SquareDistance(mark.at); });
      for (const gp_Pnt2d& p : places) {
        name.points = {p};
        if (!draw::textFitsInside(name, area, unit, 0.3) || !draw::textIsClear(name, kept, unit, 0.8)) continue;
        kept.push_back(name);
        view.items.push_back(name);
        return true;
      }
    }
    return false;
  }), marks.end());
}
double floorOf(const draw::ViewSpec& plan) { return plan.frame.Location().Z() - 1100.0; }

void addMarks(const Document& document, const std::vector<OpeningRow>& rows, draw::View& view, double unit) {
  std::vector<Rect> taken;           // the rooms' names, then the marks
  std::vector<gp_Pnt2d> wallPoints;  // along the cut walls, 0.5 mm apart
  std::vector<gp_Pnt2d> seenPoints;  // along the other lines (the doors, the fixtures)
  for (const Item& i : view.items) {
    if (i.kind == Item::Kind::Text) {
      const double w = wordsWidth(i.text, i.height) * unit / 2, h = i.height * unit / 2;
      taken.push_back({i.points[0].X() - w, i.points[0].Y() - h, i.points[0].X() + w, i.points[0].Y() + h});
      view.blanks.push_back({gp_Pnt2d(taken.back().x0, taken.back().y0), gp_Pnt2d(taken.back().x1, taken.back().y1)});
    } else if ((i.pen == Pen::Cut || i.pen == Pen::Visible) && (i.kind == Item::Kind::Line || i.kind == Item::Kind::Polyline)) {
      for (std::size_t k = 0; k + (i.closed ? 0 : 1) < i.points.size(); ++k) {
        const gp_Pnt2d a = i.points[k], b = i.points[(k + 1) % i.points.size()];
        const int n = 1 + static_cast<int>(a.Distance(b) / (0.5 * unit));
        for (int q = 0; q <= n; ++q) (i.pen == Pen::Cut ? wallPoints : seenPoints).push_back(a.Translated(gp_Vec2d(a, b) * (static_cast<double>(q) / n)));
      }
    }
  }
  const gp_Ax3& frame = view.spec.frame;
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Vec d(frame.Location(), p);
    return gp_Pnt2d(d.Dot(gp_Vec(frame.XDirection())), d.Dot(gp_Vec(frame.YDirection())));
  };
  // The middle of the storey's openings: an outer opening's mark goes away from it.
  gp_XY middle(0, 0);
  for (const OpeningRow& r : rows) middle += uv(r.center).XY();
  if (!rows.empty()) middle /= static_cast<double>(rows.size());
  std::vector<const OpeningRow*> order;
  for (const OpeningRow& r : rows) order.push_back(&r);
  std::stable_sort(order.begin(), order.end(), [](const OpeningRow* a, const OpeningRow* b) { return a->inner && !b->inner; });  // the crowded first
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> leaders;
  for (const OpeningRow* r : order) {
    if (r->mark.empty()) continue;
    const gp_Pnt2d c = uv(r->center.Translated(gp_Vec(r->normal) * (-r->depth / 2)));  // in the middle of the wall
    gp_Vec2d n(gp_Vec(r->normal).Dot(gp_Vec(frame.XDirection())), gp_Vec(r->normal).Dot(gp_Vec(frame.YDirection())));
    if (n.Magnitude() < 1e-9) continue;
    n.Normalize();
    if (!r->inner) {  // out of the building
      const Object* host = document.find(r->host);
      if (const auto out = host ? Modeler::exteriorWallNormal(document, *host) : std::nullopt) {
        if (gp_Vec(*out).Dot(gp_Vec(r->normal)) < 0) n.Reverse();
      } else if (n.Dot(gp_Vec2d(c.XY() - middle)) < 0) {
        n.Reverse();
      }
    }
    const gp_Vec2d t(-n.Y(), n.X());
    const double w = (wordsWidth(r->mark, kMarkHeight) + 3.0) * unit, h = kBoxHeight * unit;
    const double reach = std::abs(n.X()) * w / 2 + std::abs(n.Y()) * h / 2;
    double best = 1e300;
    gp_Pnt2d at = c.Translated(n * (r->depth / 2 + 1.5 * unit + reach));
    for (const double side : {1.0, -1.0})
      for (const double gap : {1.5, 3.0, 5.0, 7.5, 10.0, 13.0, 17.0})
        for (const double shift : {0.0, 2.5, -2.5, 5.0, -5.0, 8.0, -8.0, 12.0, -12.0, 17.0, -17.0}) {
          double cost = gap + std::abs(shift) * 0.7 + (side < 0 ? (r->inner ? 0.3 : 8.0) : 0.0);
          if (cost >= best) continue;
          const gp_Pnt2d p = c.Translated(n * (side * (r->depth / 2 + gap * unit + reach)) + t * (shift * unit));
          const Rect box{p.X() - w / 2, p.Y() - h / 2, p.X() + w / 2, p.Y() + h / 2};
          if (std::any_of(taken.begin(), taken.end(), [&](const Rect& o) { return box.hits(o, 1.5 * unit); })) continue;
          bool through = false;  // its leader over another's words, another's leader under its own
          for (int q = 1; q < 24 && !through; ++q) {
            const gp_Pnt2d on = c.Translated(gp_Vec2d(c, p) * (q / 24.0));
            through = std::any_of(taken.begin(), taken.end(), [&](const Rect& o) { return o.holds(on); });
          }
          for (const auto& [a, b] : leaders)
            for (int q = 0; q <= 24 && !through; ++q) through = box.holds(a.Translated(gp_Vec2d(a, b) * (q / 24.0)));
          if (through) continue;
          for (const gp_Pnt2d& q : wallPoints) cost += box.holds(q) ? 0.6 : 0.0;
          for (const gp_Pnt2d& q : seenPoints) cost += box.holds(q) ? 0.15 : 0.0;
          if (cost < best) best = cost, at = p;
        }
    const Rect box{at.X() - w / 2, at.Y() - h / 2, at.X() + w / 2, at.Y() + h / 2};
    taken.push_back(box);
    const auto put = [&](Item i, double width) {
      i.rgb = 0x000000;
      if (width > 0) i.width = width;
      view.items.push_back(std::move(i));
    };
    Item opening;  // the opening itself, thick
    opening.kind = Item::Kind::Line;
    opening.pen = Pen::Cut;
    opening.points = {c.Translated(t * (r->width / 2)), c.Translated(t * (-r->width / 2))};
    opening.legend = "開口（符号は建具表と同じ）";
    put(opening, 0.6);
    // The leader, from the opening to the box's edge.
    double share = 1.0;
    const gp_Vec2d back(at, c);
    if (std::abs(back.X()) > 1e-9) share = std::min(share, w / 2 / std::abs(back.X()));
    if (std::abs(back.Y()) > 1e-9) share = std::min(share, h / 2 / std::abs(back.Y()));
    Item leader;
    leader.kind = Item::Kind::Line;
    leader.pen = Pen::Visible;
    leader.points = {c, at.Translated(back * share)};
    leaders.push_back({leader.points[0], leader.points[1]});
    put(leader, 0.15);
    Item ring;
    ring.kind = Item::Kind::Polyline;
    ring.pen = Pen::Visible;
    ring.closed = true;
    const double round = h / 2;
    for (int k = 0; k <= 16; ++k) {
      const double a = -std::acos(-1.0) / 2 + std::acos(-1.0) * (k % 17) / 16;
      ring.points.push_back(gp_Pnt2d(at.X() + w / 2 - round + round * std::cos(a), at.Y() + round * std::sin(a)));
    }
    for (int k = 0; k <= 16; ++k) {
      const double a = std::acos(-1.0) / 2 + std::acos(-1.0) * k / 16;
      ring.points.push_back(gp_Pnt2d(at.X() - w / 2 + round + round * std::cos(a), at.Y() + round * std::sin(a)));
    }
    put(ring, 0.25);
    Item word;
    word.kind = Item::Kind::Text;
    word.pen = Pen::Text;
    word.text = r->mark;
    word.height = kMarkHeight;
    word.hAlign = word.vAlign = 1;
    word.points = {at};
    put(word, 0);
    // The plan's lines stop at the mark (inside its ring).
    for (const auto& [dx, dy] : {std::make_pair(w / 2 - round, round * 0.98), std::make_pair(w / 2 - round * 0.35, round * 0.7)})
      view.blanks.push_back({gp_Pnt2d(at.X() - dx, at.Y() - dy), gp_Pnt2d(at.X() + dx, at.Y() + dy)});
  }
}
}  // namespace

std::string joineryKeyPlanTitle(const std::string& storey) { return storey.empty() ? "建具キープラン" : storey + " 建具キープラン"; }

std::vector<std::vector<OpeningRow>> openingsByStorey(const Document& document, const std::vector<draw::ViewSpec>& floorPlans) {
  std::vector<std::vector<OpeningRow>> out(floorPlans.size());
  if (floorPlans.empty()) return out;
  for (const OpeningRow& r : openingSchedule(document).rows) {
    std::size_t storey = 0, lowest = 0;
    bool found = false;
    for (std::size_t k = 0; k < floorPlans.size(); ++k) {
      const double z = floorOf(floorPlans[k]);
      if (z < floorOf(floorPlans[lowest])) lowest = k;
      // 600: a sill or a step up to it under the floor (an entrance door stands below its FL).
      if (z <= r.storeyZ() + 600.0 && (!found || z > floorOf(floorPlans[storey]))) storey = k, found = true;
    }
    out[found ? storey : lowest].push_back(r);
  }
  return out;
}

std::vector<JoineryKeyPlan> joineryKeyPlans(const Document& document, const std::vector<draw::ViewSpec>& floorPlans, const std::string& paper) {
  std::vector<JoineryKeyPlan> out;
  const auto openings = openingsByStorey(document, floorPlans);
  for (const double scale : {50.0, 60.0, 100.0, 150.0, 200.0, 300.0}) {
    out.clear();
    bool fits = true;
    for (std::size_t k = 0; k < floorPlans.size(); ++k) {
      if (openings[k].empty()) continue;
      draw::ViewSpec spec = floorPlans[k];
      const std::string suffix = "平面図";
      std::string storey = spec.title;
      if (const auto at = storey.rfind(suffix); at != std::string::npos) storey.erase(at);
      while (!storey.empty() && storey.back() == ' ') storey.pop_back();
      JoineryKeyPlan plan;
      plan.name = spec.title = joineryKeyPlanTitle(storey);
      plan.scale = spec.paperScale = spec.hatchScale = scale;
      spec.electrical = true;  // the plan made light with the rooms' names (LightingDrawing.cpp); its devices taken off below
      auto view = draw::makeView(document, spec);
      if (!view) continue;
      plan.view = std::move(*view);
      plan.view.items.erase(std::remove_if(plan.view.items.begin(), plan.view.items.end(), [&](const Item& i) { return i.rgb == 0 || fireMarkBox(i, scale); }), plan.view.items.end());
      plan.view.blanks.clear();
      plan.view.symbols.clear();
      plan.view.symbolSizes.clear();
      plan.view.floorPlan = false;  // no tiers of dimensions: the 平面図 has them
      plan.view.calculationNotes = {"符号は「建具表」のものです。大きさ・種類・品番は建具表を見ます。"};
      arcsInPieces(plan.view);
      placeRoomNames(plan.view, scale);
      addMarks(document, openings[k], plan.view, scale);
      if (paper != "auto") {
        draw::SheetSpec sheet;
        sheet.scale = scale;
        sheet.paper = paper;
        sheet.title.drawing = plan.name;
        const auto laid = draw::layoutSheetWithTables(plan.view, {}, sheet);
        fits = laid && !laid->overflows;
      }
      out.push_back(std::move(plan));
      if (!fits) break;
    }
    if (fits) break;
  }
  return out;
}
}  // namespace sbr::doc
