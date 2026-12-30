// Lane light1 (docs/lanes/light1.md §4): the 電灯・コンセント図 (Lighting.h): the symbols, the storey's devices on its plan
// made light, their letters and heights, and the house's table of them.
//
// The symbols follow the 図示記号 of 公共建築設備工事標準図（電気設備工事編）令和7年版 (国土交通省大臣官房官庁営繕部, pages 4 to 14,
// read 2026-12-22): lights on a ceiling and a wall, switches, wall outlets with 傍記, data and TV outlets. The CL and DL in
// the rings and the air conditioners' boxes are this application's own; none of these is called JIS's. Lane fitout1's kinds
// (a dimmer, a motion switch, an outlet in the floor, a telephone, a camera) follow the figures of JIS C 0303:2000, read in
// a copy of it on the web, not in the JSA's own print (docs/lanes/fitout1.md).
#include <iterator>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <set>

#include <gp_Vec.hxx>

#include "CeilingDistances.h"
#include "LightingWalls.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/ExteriorDevices.h"  // lane exterior3
#include "sbr/doc/ExteriorWorks.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Switchboard.h"
#include "sbr/draw/SheetCheck.h"

namespace sbr::draw {
namespace {
std::vector<std::string> parts(const std::string& variant) {
  std::vector<std::string> out;
  std::size_t from = 0;
  while (from <= variant.size()) {
    const std::size_t to = std::min(variant.find('.', from), variant.size());
    out.push_back(variant.substr(from, to - from));
    from = to + 1;
  }
  return out;
}
}  // namespace

std::vector<Item> lightSymbol(const std::string& variant, const gp_Pnt2d& at, const gp_Vec2d& facing, double unit) {
  std::vector<Item> out;
  const auto given = parts(variant);
  const std::string kind = given.front();
  std::string beside;  // the words after the first: 2, E, WP
  for (std::size_t k = 1; k < given.size(); ++k) beside += given[k];
  const gp_Vec2d f = facing.Magnitude() > 1e-9 ? facing.Normalized() : gp_Vec2d(0, 1);
  const gp_Vec2d s(f.Y(), -f.X());  // along the wall
  const auto P = [&](double across, double outOf) { return at.Translated(s * (across * unit) + f * (outOf * unit)); };
  const auto push = [&](Item::Kind k, std::vector<gp_Pnt2d> points, bool closed) {
    Item i;
    i.kind = k;
    i.pen = Pen::Visible;
    i.closed = closed;
    i.points = std::move(points);
    out.push_back(std::move(i));
  };
  const auto ring = [&](double outOf, double r) {
    Item i;
    i.kind = Item::Kind::Arc;
    i.pen = Pen::Visible;
    i.centre = P(0, outOf);
    i.radius = r * unit;
    i.sweep = 2 * M_PI;
    out.push_back(i);
  };
  const auto word = [&](const gp_Pnt2d& p, const std::string& w, double height, int hAlign, double angle = 0) {
    Item i;
    i.kind = Item::Kind::Text;
    i.pen = Pen::Text;
    i.points = {p};
    i.text = w;
    i.height = height;
    i.hAlign = hAlign;
    i.vAlign = 1;
    i.angle = angle;
    out.push_back(i);
  };
  const auto box = [&](double half, double from, double to) {
    push(Item::Kind::Polyline, {P(-half, from), P(half, from), P(half, to), P(-half, to)}, true);
  };
  // Beside the symbol, always read from below: to the right of one on a wall running across the sheet, else past it
  // into the room.
  const auto writeBeside = [&](double outOf, double reach) {
    if (beside.empty()) return;
    const bool wallAcross = std::abs(f.Y()) >= std::abs(f.X());
    const gp_Pnt2d c = P(0, outOf);
    if (wallAcross) word(c.Translated(gp_Vec2d(reach * unit, 0)), beside, 2.5, 0);  // lane drawpolish3: read on A3 (was 2.0)
    else word(c.Translated(gp_Vec2d((f.X() > 0 ? reach : -reach) * unit, 0)), beside, 2.5, f.X() > 0 ? 0 : 2);
  };
  const auto wallSide = [&](double outOf, double r) {  // the ring's part next to the wall, black
    std::vector<gp_Pnt2d> part;
    const double half = std::acos(0.5);
    for (int k = 0; k <= 12; ++k) {
      const double a = -half + 2 * half * k / 12;
      part.push_back(P(r * std::sin(a), outOf - r * std::cos(a)));
    }
    push(Item::Kind::Fill, part, false);
  };
  if (kind == "ceiling_light") {
    ring(0, 2.0);
    word(at, "CL", 2.0, 1);
  } else if (kind == "downlight") {
    ring(0, 1.7);
    word(at, "DL", 1.8, 1);
  } else if (kind == "wall_light") {
    ring(1.7, 1.7);
    wallSide(1.7, 1.7);
  } else if (kind.rfind("switch", 0) == 0) {
    std::vector<gp_Pnt2d> dot;
    for (int k = 0; k < 16; ++k) dot.push_back(P(0.75 * std::cos(k * M_PI / 8), 1.2 + 0.75 * std::sin(k * M_PI / 8)));
    push(Item::Kind::Fill, dot, false);
    push(Item::Kind::Polyline, dot, true);
    if (kind == "switch_3way") beside = "3" + beside;
    if (kind == "switch_motion") beside += "RAS";  // lane fitout1: JIS C 0303 (LightingDrawing's note)
    if (kind == "switch_dimmer") {
      const gp_Pnt2d c = P(0, 1.2), from = c.Translated(gp_Vec2d(-1.3, -1.3) * unit), tip = c.Translated(gp_Vec2d(1.7, 1.7) * unit);
      push(Item::Kind::Line, {from, tip}, false);
      push(Item::Kind::Fill, {tip, tip.Translated(gp_Vec2d(-1.0, -0.45) * unit), tip.Translated(gp_Vec2d(-0.45, -1.0) * unit)}, false);
    }
    writeBeside(1.2, kind == "switch_dimmer" ? 2.0 : 1.2);
  } else if (kind == "floor_outlet") {  // lane fitout1: a ring with two upright lines on a black triangle
    ring(0, 1.4);
    for (const double x : {-0.45, 0.45}) push(Item::Kind::Line, {P(x, -std::sqrt(1.4 * 1.4 - x * x)), P(x, std::sqrt(1.4 * 1.4 - x * x))}, false);
    push(Item::Kind::Fill, {P(0, -1.4), P(-0.8, -2.6), P(0.8, -2.6)}, false);
    writeBeside(0, 1.8);
  } else if (kind == "phone_outlet") {
    ring(1.4, 1.4);
    wallSide(1.4, 1.4);
    std::vector<gp_Pnt2d> dot;
    for (int k = 0; k < 12; ++k) dot.push_back(P(0.45 * std::cos(k * M_PI / 6), 1.6 + 0.45 * std::sin(k * M_PI / 6)));
    push(Item::Kind::Fill, dot, false);
    writeBeside(1.4, 1.8);
  } else if (kind == "security_camera") {
    push(Item::Kind::Polyline, {P(-0.9, 0), P(0.9, 0), P(0.9, 3.0), P(-0.9, 3.0)}, true);
    push(Item::Kind::Polyline, {P(-0.45, 3.0), P(0.45, 3.0), P(0.45, 3.8), P(-0.45, 3.8)}, true);
  } else if (kind == "gate_light" || kind == "garden_light") {  // lane exterior3: of this drawing, as CL and DL
    ring(0, 2.2);
    word(at, kind == "gate_light" ? "門" : "庭", 2.5, 1);
  } else if (kind == "outlet" || kind == "furniture_outlet" || kind == "site_outlet") {
    if (kind == "furniture_outlet") beside = "家" + beside;
    ring(1.4, 1.4);
    wallSide(1.4, 1.4);
    for (const double x : {-0.45, 0.45}) push(Item::Kind::Line, {P(x, 0.7), P(x, 1.4 + std::sqrt(1.4 * 1.4 - x * x))}, false);
    writeBeside(1.4, 1.8);
  } else if (kind == "data_outlet") {
    ring(1.4, 1.4);
    wallSide(1.4, 1.4);
    push(Item::Kind::Fill, {P(-1.0, 0.95), P(1.0, 0.95), P(1.0, 1.95), P(-1.0, 1.95)}, false);
    writeBeside(1.4, 1.8);
  } else if (kind == "tv_outlet") {
    push(Item::Kind::Line, {P(0, 0), P(0, 0.8)}, false);
    ring(2.2, 1.4);
    ring(2.2, 0.5);
    writeBeside(2.2, 1.8);
  } else if (kind == "ac_indoor") {
    box(4.0, 0, 3.2);
    word(P(0, 1.6), "AC", 2.5, 1, std::abs(f.X()) > std::abs(f.Y()) ? M_PI / 2 : 0.0);
  } else if (kind == "ac_outdoor") {
    box(4.6, -1.7, 1.7);
    word(at, "室外機", 2.5, 1, std::abs(f.X()) > std::abs(f.Y()) ? M_PI / 2 : 0.0);
  } else if (kind == "intercom_main" || kind == "intercom_door" || kind == "heater_remote") {  // lane refcompare5
    box(1.3, 0, 2.6);
    word(P(0, 1.3), kind == "intercom_main" ? "親" : kind == "intercom_door" ? "子" : "湯", 1.8, 1);
  }
  return out;
}

std::vector<Item> lightSample(const std::string& key, const gp_Pnt2d& at, double unit) {
  std::vector<Item> items = lightSymbol(key.substr(std::min(key.size(), key.find('.') + 1)), at, gp_Vec2d(0, 1), unit);
  double lo = 1e300, hi = -1e300;
  for (const Item& i : items) {
    if (i.kind == Item::Kind::Arc) lo = std::min(lo, i.centre.Y() - i.radius), hi = std::max(hi, i.centre.Y() + i.radius);
    else if (i.kind != Item::Kind::Text)
      for (const gp_Pnt2d& p : i.points) lo = std::min(lo, p.Y()), hi = std::max(hi, p.Y());
  }
  const gp_Vec2d by(0, lo < hi ? at.Y() - (lo + hi) / 2 : 0.0);
  for (Item& i : items) {
    i.centre.Translate(by);
    for (gp_Pnt2d& p : i.points) p.Translate(by);
  }
  return items;
}

}  // namespace sbr::draw

namespace sbr::doc {

const char* const kLightTableTitle = "照明・コンセント・空調 器具表";

namespace {
const char* const kSheetName = "電灯・コンセント図";
constexpr int kLightLine = 0xA0A0A0, kLightFill = 0xE6E6E6, kRoomWord = 0x505050;

std::string mm(double v) { return std::to_string(std::llround(v)); }

// Its symbol's name: the kind and what is written beside it.
std::string variantOf(const LightDevice& d) {
  std::string v = d.kind;
  if (d.count > 1) v += "." + std::to_string(d.count);
  if (d.earth) v += ".E";
  if (d.weatherproof) v += ".WP";
  return v;
}
std::string variantWords(const LightDevice& d) {
  const LightDeviceKind* k = lightDeviceKind(d.kind);
  std::string w = k->label;
  if (d.count > 1) w += k->group == "switch" ? "　" + std::to_string(d.count) + " 連" : "　" + std::to_string(d.count) + " 口";
  if (d.earth) w += "　アース付き（E）";
  if (d.weatherproof) w += "　防雨形（WP）";
  return w;
}
int orderOf(const std::string& kind) {
  const auto& kinds = lightDeviceKinds();
  for (std::size_t i = 0; i < kinds.size(); ++i)
    if (kinds[i].key == kind) return static_cast<int>(i);
  return 99;
}

struct Box2 {
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  void add(double x, double y) { x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y); }
  bool hits(const Box2& o, double gap) const { return x0 - gap < o.x1 && o.x0 - gap < x1 && y0 - gap < o.y1 && o.y0 - gap < y1; }
};
Box2 boxOf(const std::vector<draw::Item>& items, double unit) {
  Box2 b;
  for (const draw::Item& i : items) {
    if (i.kind == draw::Item::Kind::Arc) {
      b.add(i.centre.X() - i.radius, i.centre.Y() - i.radius), b.add(i.centre.X() + i.radius, i.centre.Y() + i.radius);
    } else if (i.kind == draw::Item::Kind::Text) {
      double w = 0;
      for (unsigned char c : i.text) w += c >= 0xE0 ? 1.0 : (c & 0xC0) != 0x80 && c < 0x80 ? 0.6 : 0.0;
      w *= i.height * unit;
      const double h = i.height * unit;
      const bool up = std::abs(i.angle) > 0.1;
      const double x = i.points[0].X() - (i.hAlign == 1 ? w / 2 : i.hAlign == 2 ? w : 0.0);
      if (up) b.add(i.points[0].X() - h / 2, i.points[0].Y() - w / 2), b.add(i.points[0].X() + h / 2, i.points[0].Y() + w / 2);
      else b.add(x, i.points[0].Y() - h / 2), b.add(x + w, i.points[0].Y() + h / 2);
    } else {
      for (const gp_Pnt2d& p : i.points) b.add(p.X(), p.Y());
    }
  }
  return b;
}
bool within2d(const std::vector<gp_Pnt2d>& outline, const gp_Pnt2d& p) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++)
    if ((outline[i].Y() > p.Y()) != (outline[j].Y() > p.Y()) &&
        p.X() < (outline[j].X() - outline[i].X()) * (p.Y() - outline[i].Y()) / (outline[j].Y() - outline[i].Y()) + outline[i].X())
      in = !in;
  return in;
}

// The rooms' names the plan found no place for clear of its lines: here the plan is light and its lines stop at the
// words, so a name goes in its room all the same, off the devices; only one with no such place stays for the sheet.
void nameInRooms(const ElectricalPlan& plan, double unit, draw::View& view) {
  std::vector<Box2> taken;
  for (const draw::Item& i : view.items)
    if (i.rgb == 0 || i.kind == draw::Item::Kind::Text) taken.push_back(boxOf({i}, unit));
  for (const draw::Item& i : plan.dimensionItems) taken.push_back(boxOf({i}, unit));  // lane ceiling2
  std::vector<gp_Pnt2d> walls;  // along the cut lines: a wall can stand inside a room's outline (by a stair)
  for (const draw::Item& i : view.items) {
    if (i.pen != draw::Pen::Cut || i.points.empty() || (i.kind != draw::Item::Kind::Line && i.kind != draw::Item::Kind::Polyline)) continue;
    for (std::size_t k = 0; k + (i.closed ? 0 : 1) < i.points.size(); ++k) {
      const gp_Pnt2d a = i.points[k], b = i.points[(k + 1) % i.points.size()];
      const int n = 1 + static_cast<int>(a.Distance(b) / (0.5 * unit));
      for (int q = 0; q <= n; ++q) walls.push_back(a.Translated(gp_Vec2d(a, b) * (static_cast<double>(q) / n)));
    }
  }
  std::vector<gp_Pnt2d> arcs;  // lane ceiling2: a door's swing does not stop at a word as the straight lines do: off it when there is a place
  if (view.spec.electricalInFull)
    for (const draw::Item& i : view.items)
      if (i.kind == draw::Item::Kind::Arc && i.rgb != 0 && i.radius > 0) {
        const int n = 2 + static_cast<int>(std::abs(i.sweep) * i.radius / (0.5 * unit));
        for (int q = 0; q <= n; ++q) {
          const double a = i.start + i.sweep * q / n;
          arcs.emplace_back(i.centre.X() + i.radius * std::cos(a), i.centre.Y() + i.radius * std::sin(a));
        }
      }
  std::vector<draw::View::BracingMark> left;
  for (draw::View::BracingMark& m : view.bracingMarks) {
    auto room = std::find_if(plan.rooms.begin(), plan.rooms.end(), [&](const auto& r) { return r.first == m.text && within2d(r.second, m.at); });
    const bool full = view.spec.electricalInFull;
    if (full && room == plan.rooms.end()) {
      // Lane ceiling2: stepped off a device out of its room (a small one): the one room of its name, not the one it is over.
      const auto named = [&](const auto& r) { return r.first == m.text; };
      if (std::count_if(plan.rooms.begin(), plan.rooms.end(), named) == 1) room = std::find_if(plan.rooms.begin(), plan.rooms.end(), named);
    }
    if (room != plan.rooms.end() && plan.proposedRooms.count(static_cast<std::size_t>(room - plan.rooms.begin()))) m.text += "（案）";  // lane refcompare4
    draw::Item text;
    text.kind = draw::Item::Kind::Text;
    text.pen = draw::Pen::Text;
    text.rgb = kRoomWord;
    text.text = m.text;
    text.height = m.height;
    text.hAlign = text.vAlign = 1;
    double best = 1e300;
    std::vector<std::string> parts{m.text};  // on one line, else on two (洗面／脱衣室)
    std::vector<draw::Item> lines;
    const auto linesAt = [&](double x, double y) {
      std::vector<draw::Item> out(parts.size(), text);
      for (std::size_t k = 0; k < parts.size(); ++k) {
        out[k].text = parts[k];
        out[k].points = {gp_Pnt2d(x, y + (0.5 * static_cast<double>(parts.size() - 1) - static_cast<double>(k)) * 1.2 * m.height * unit)};
      }
      return out;
    };
    // Lane ceiling2: the construction set's, then smaller, then turned upright, before it goes out on a leader.
    for (int tries = 0; tries < (full ? 4 : 2) && lines.empty() && room != plan.rooms.end(); ++tries) {
      if (tries >= 2) {
        parts = {m.text};
        text.height = std::min(m.height, 2.5);
        text.angle = tries == 3 ? std::acos(-1.0) / 2 : 0.0;
      }
      if (tries == 1) {
        std::vector<std::size_t> starts;
        for (std::size_t k = 0; k < m.text.size(); ++k)
          if ((static_cast<unsigned char>(m.text[k]) & 0xC0) != 0x80) starts.push_back(k);
        if (starts.size() < 4) continue;
        const std::size_t cut = starts[starts.size() / 2];
        parts = {m.text.substr(0, cut), m.text.substr(cut)};
      }
      Box2 all;
      for (const gp_Pnt2d& p : room->second) all.add(p.X(), p.Y());
      const gp_Pnt2d middle((all.x0 + all.x1) / 2, (all.y0 + all.y1) / 2);
      for (double x = all.x0; x <= all.x1; x += 0.5 * unit)
        for (double y = all.y0; y <= all.y1; y += 0.5 * unit) {
          double cost = gp_Pnt2d(x, y).Distance(middle);
          if (cost >= best) continue;
          std::vector<draw::Item> probe = linesAt(x, y);
          const Box2 b = boxOf(probe, unit);
          if (std::any_of(taken.begin(), taken.end(), [&](const Box2& t) { return b.hits(t, 0.5 * unit); })) continue;
          if (std::any_of(arcs.begin(), arcs.end(), [&](const gp_Pnt2d& a) { return a.X() > b.x0 && a.X() < b.x1 && a.Y() > b.y0 && a.Y() < b.y1; })) cost += 1e6;
          if (cost >= best) continue;
          bool in = std::none_of(walls.begin(), walls.end(), [&](const gp_Pnt2d& w) { return w.X() > b.x0 && w.X() < b.x1 && w.Y() > b.y0 && w.Y() < b.y1; });
          for (int k = 0; k <= 4 && in; ++k)  // along its box: a corner of an L-shaped room can stand between its ends
            for (const double edge : {b.y0 - 0.2 * unit, b.y1 + 0.2 * unit}) in = in && within2d(room->second, gp_Pnt2d(b.x0 + (b.x1 - b.x0) * k / 4, edge));
          if (in) best = cost, lines = std::move(probe);
        }
    }
    if (lines.empty()) {
      if (full && room != plan.rooms.end()) {  // its leader's point: in its room, off the symbols and the words
        Box2 all;
        for (const gp_Pnt2d& p : room->second) all.add(p.X(), p.Y());
        const gp_Pnt2d middle((all.x0 + all.x1) / 2, (all.y0 + all.y1) / 2);
        double nearest = 1e300;
        for (double x = all.x0 + unit; x < all.x1; x += 0.5 * unit)
          for (double y = all.y0 + unit; y < all.y1; y += 0.5 * unit) {
            const gp_Pnt2d c(x, y);
            const Box2 dot{x - 0.5 * unit, y - 0.5 * unit, x + 0.5 * unit, y + 0.5 * unit};
            if (c.Distance(middle) >= nearest || !within2d(room->second, c)) continue;
            if (std::any_of(taken.begin(), taken.end(), [&](const Box2& t) { return dot.hits(t, 0.0); })) continue;
            nearest = c.Distance(middle), m.at = c;
          }
      }
      left.push_back(std::move(m));
      continue;
    }
    for (draw::Item& line : lines) {
      const Box2 b = boxOf({line}, unit);
      taken.push_back(b);
      view.blanks.push_back({gp_Pnt2d(b.x0, b.y0), gp_Pnt2d(b.x1, b.y1)});
      view.items.push_back(std::move(line));
    }
  }
  view.bracingMarks = std::move(left);
}
// Lane ceiling2: which switch works which light, as the 配灯図 draw it: a bowed broken line from each switch to the nearest
// light of its letter, and on from light to light. Not a wiring route (the model has none). `boxes`: the symbols of the
// devices on the sheet as drawn.
std::vector<draw::Item> switchLinks(const std::vector<LightDevice>& here, const std::map<ObjectId, Box2>& boxes, const std::vector<Box2>& taken,
                                    double unit) {
  std::map<std::vector<ObjectId>, std::vector<ObjectId>> circuits;  // the switches -> the lights they work together
  for (const LightDevice& d : here) {
    if (d.switches.empty() || !boxes.count(d.id)) continue;
    std::vector<ObjectId> by = d.switches;
    std::sort(by.begin(), by.end());
    circuits[by].push_back(d.id);
  }
  const auto middle = [&](const ObjectId& id) {
    const Box2& b = boxes.at(id);
    return gp_Pnt2d((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2);
  };
  const auto within = [](const Box2& b, const gp_Pnt2d& p, double gap) {
    return p.X() > b.x0 - gap && p.X() < b.x1 + gap && p.Y() > b.y0 - gap && p.Y() < b.y1 + gap;
  };
  std::vector<std::vector<gp_Pnt2d>> drawn;
  const auto join = [&](const ObjectId& from, const ObjectId& to) {
    const gp_Pnt2d a = middle(from), b = middle(to);
    const gp_Vec2d ab(a, b);
    if (ab.Magnitude() < 0.5 * unit) return;
    const gp_Vec2d side(-ab.Y(), ab.X());
    std::vector<gp_Pnt2d> best;
    double least = 1e300;
    for (const double bow : {0.14, -0.14, 0.24, -0.24, 0.36, -0.36, 0.05, -0.05}) {
      const gp_Pnt2d c = a.Translated(ab * 0.5 + side * bow);
      std::vector<gp_Pnt2d> curve;
      double cost = std::abs(std::abs(bow) - 0.14);
      constexpr int kParts = 48;
      for (int k = 0; k <= kParts; ++k) {
        const double t = static_cast<double>(k) / kParts;
        const gp_Pnt2d p((1 - t) * (1 - t) * a.X() + 2 * t * (1 - t) * c.X() + t * t * b.X(),
                         (1 - t) * (1 - t) * a.Y() + 2 * t * (1 - t) * c.Y() + t * t * b.Y());
        if (within(boxes.at(from), p, 0.2 * unit) || within(boxes.at(to), p, 0.2 * unit)) continue;  // from edge to edge
        for (const Box2& o : taken) cost += within(o, p, 0.3 * unit) ? 0.4 : 0.0;
        for (const auto& other : drawn)
          for (const gp_Pnt2d& q : other)
            if (q.Distance(p) < 0.6 * unit) {
              cost += 0.2;
              break;
            }
        curve.push_back(p);
      }
      if (curve.size() >= 2 && cost < least) least = cost, best = std::move(curve);
    }
    if (!best.empty()) drawn.push_back(std::move(best));
  };
  for (const auto& [switches, lights] : circuits) {
    // The lights one after another, each to the nearest already joined.
    std::vector<ObjectId> joined{lights.front()}, left(lights.begin() + 1, lights.end());
    while (!left.empty()) {
      std::size_t next = 0, at = 0;
      double least = 1e300;
      for (std::size_t i = 0; i < left.size(); ++i)
        for (std::size_t j = 0; j < joined.size(); ++j)
          if (const double d = middle(left[i]).Distance(middle(joined[j])); d < least) least = d, next = i, at = j;
      join(joined[at], left[next]);
      joined.push_back(left[next]);
      left.erase(left.begin() + static_cast<std::ptrdiff_t>(next));
    }
    for (const ObjectId& s : switches) {
      if (!boxes.count(s)) continue;  // on another storey: told in the notes
      join(s, *std::min_element(lights.begin(), lights.end(), [&](const ObjectId& a, const ObjectId& b) {
        return middle(a).Distance(middle(s)) < middle(b).Distance(middle(s));
      }));
    }
  }
  std::vector<draw::Item> out;
  for (std::vector<gp_Pnt2d>& curve : drawn) {
    draw::Item i;
    i.kind = draw::Item::Kind::Polyline;
    i.pen = draw::Pen::Hidden;  // its short dashes: a line of a centimetre still reads as broken
    i.points = std::move(curve);
    i.rgb = 0x303030;
    i.width = 0.13;
    i.legend = "スイッチと照明のつながり（配線の経路ではない）";
    out.push_back(std::move(i));
  }
  return out;
}

// The lines broken where they would run through a word.
std::vector<draw::Item> offWords(const std::vector<draw::Item>& lines, const std::vector<const draw::Item*>& words, double unit) {
  std::vector<draw::Item> out;
  for (const draw::Item& line : lines) {
    draw::Item piece = line;
    piece.points.clear();
    const auto end = [&] {
      if (piece.points.size() >= 2) out.push_back(piece);
      piece.points.clear();
    };
    for (std::size_t k = 0; k + 1 < line.points.size(); ++k)
      for (const auto& [a, b] : draw::clearOfText(line.points[k], line.points[k + 1], words, unit, 1.0)) {
        if (piece.points.empty() || piece.points.back().Distance(a) > 1e-6) end(), piece.points.push_back(a);
        piece.points.push_back(b);
      }
    end();
  }
  return out;
}
}  // namespace

std::string electricalPlanTitle(const std::string& storey) { return storey.empty() ? std::string(kSheetName) : storey + " " + kSheetName; }

bool isElectricalSheet(const std::string& name) {
  const std::string suffix = kSheetName;
  return (name.size() >= suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0) ||
         name.rfind(kLightTableTitle, 0) == 0 || name.rfind(kSwitchboardTitle, 0) == 0;
}

int guideDevicesOn(const Document& document, const LightModel& model, int storey) {
  const auto all = lightDevicesIn(document);
  return static_cast<int>(std::count_if(all.begin(), all.end(), [&](const LightDevice& d) { return d.guide && model.storeyOf(d) == storey; }));
}

std::string guideDevicesNote(int count) {
  return count <= 0 ? std::string() : "要確認：高さ・口数が目安のままの物 " + std::to_string(count) + " 個（住宅でよくある値。決まりではない）。";
}

ElectricalPlan electricalPlan(const Document& document, const draw::ViewSpec& spec) {
  ElectricalPlan out;
  const LightModel model = lightModel(document);
  const int storey = std::max(0, model.storeyAt(spec.frame.Location().Z()));
  std::vector<LightDevice> here;
  for (LightDevice& d : lightDevicesIn(document))
    if (model.storeyOf(d) == storey && !spec.electricalGroundOnly) here.push_back(std::move(d));
  // Lane exterior3: what stands far from the house (at the gate, in the garden) is on the 外構図, by its name and circuit here.
  std::map<std::string, int> outside;
  here.erase(std::remove_if(here.begin(), here.end(), [&](const LightDevice& d) {
    if (!spec.electricalInFull || !deviceOnExteriorPlanOnly(document, model, d)) return false;  // the 実施図 alone has a 外構図
    ++outside[lightDeviceKind(d.kind)->label + (d.circuit.empty() ? takesCircuit(d) ? "（回路 未入力）" : "" : "（回路 " + d.circuit + "）")];
    return true;
  }), here.end());
  // The symbols that cannot move first (the ceiling's, the outdoor units), then along the walls from the top left.
  const auto fixed = [](const LightDevice& d) { return lightDeviceKind(d.kind)->place != "wall"; };
  std::stable_sort(here.begin(), here.end(), [&](const LightDevice& a, const LightDevice& b) {
    if (fixed(a) != fixed(b)) return fixed(a);
    if (std::abs(a.position.Y() - b.position.Y()) > 1.0) return a.position.Y() > b.position.Y();
    return a.position.X() < b.position.X();
  });
  const auto letters = lightCircuitLetters(document);
  // The height most of a variant's devices are at goes into the legend; the others say theirs by the symbol.
  std::map<std::string, std::map<long long, int>> heights;
  for (const LightDevice& d : here)
    if (lightDeviceKind(d.kind)->place == "wall") ++heights[variantOf(d)][std::llround(model.heightOf(d))];
  std::map<std::string, long long> common;
  for (const auto& [variant, byHeight] : heights)
    common[variant] = std::max_element(byHeight.begin(), byHeight.end(), [](const auto& a, const auto& b) { return a.second < b.second; })->first;

  const gp_Pnt o = spec.frame.Location();
  const gp_Dir xd = spec.frame.XDirection(), yd = spec.frame.YDirection();
  const double unit = spec.paperScale > 0 ? spec.paperScale : 100.0;
  const double markHeight = textHeights(document).mark;
  std::vector<Box2> placed;
  int unlinked = 0, noProduct = 0, moved = 0, onCircuits = 0, noCircuit = 0;
  struct Word {
    std::string text;
    Box2 of;
    gp_Vec2d front;
    const LightRoom* room;
  };
  std::vector<Word> written;
  // Lane ceiling2 (electricalInFull): each symbol as drawn; the legend's rows with their numbers and products.
  std::map<ObjectId, Box2> boxes;
  struct LegendRow {
    std::string symbol, words, unit;
    int count = 0;
    bool product = false;               // a product to choose: a light, an air conditioner
    std::map<std::string, int> products;  // "" : not given
  };
  std::map<std::string, LegendRow> legendRows;
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Vec v(o, p);
    return gp_Pnt2d(v.Dot(gp_Vec(xd)), v.Dot(gp_Vec(yd)));
  };
  // The air conditioners first: they keep to their wall, the outlets and terminals beside them step aside.
  std::stable_partition(here.begin(), here.end(), [](const LightDevice& d) { return d.kind == "ac_indoor"; });
  const auto clear = [&](const Box2& b) { return std::none_of(placed.begin(), placed.end(), [&](const Box2& p) { return b.hits(p, 0.3 * unit); }); };
  for (const LightDevice& d : here) {
    const LightDeviceKind& kind = *lightDeviceKind(d.kind);
    const gp_Pnt2d at = uv(d.position);
    gp_Vec2d front(0, 1);
    if (d.front) front = gp_Vec2d(gp_Vec(*d.front).Dot(gp_Vec(xd)), gp_Vec(*d.front).Dot(gp_Vec(yd)));
    const std::string variant = variantOf(d);
    const LightRoom* room = model.roomOf(d);
    std::vector<draw::Item> items = draw::lightSymbol(variant, at, front, unit);
    Box2 box = boxOf(items, unit);
    if (kind.place == "wall" && d.front && !clear(box)) {
      // Over another on the wall (a switch above an outlet, an outlet by the air conditioner): along the wall as far as
      // it goes, or a row further into the room: whichever is nearer.
      double from = -1e18, to = 1e18;  // of the wall, along it from the device
      if (room)
        for (const lighting::Wall& w : lighting::wallsOf(room->outline))
          if (std::abs(w.off(d.position)) < 5.0 && w.inward.Dot(*d.front) > 0.99 && w.at(d.position) > -1.0 && w.at(d.position) < w.length + 1.0)
            from = -w.at(d.position), to = w.length - w.at(d.position);
      const gp_Vec2d inward = front.Normalized();
      const gp_Vec along3 = gp_Vec(0, 0, 1).Crossed(gp_Vec(*d.front));
      const gp_Vec2d along(along3.Dot(gp_Vec(xd)), along3.Dot(gp_Vec(yd)));
      if (room)  // wallsOf may run the other way
        for (const lighting::Wall& w : lighting::wallsOf(room->outline))
          if (std::abs(w.off(d.position)) < 5.0 && w.inward.Dot(*d.front) > 0.99 && w.at(d.position) > -1.0 && w.at(d.position) < w.length + 1.0 &&
              gp_Vec(w.along).Dot(along3) < 0) {
            std::swap(from, to);
            from = -from, to = -to;
          }
      double best = 1e18;
      const Box2 was = box;
      const auto half = [&](const Box2& b, const gp_Pnt2d& c, double way) {  // how far it reaches along the wall that way
        const double x = way * along.X() > 0 ? b.x1 - c.X() : b.x0 - c.X(), y = way * along.Y() > 0 ? b.y1 - c.Y() : b.y0 - c.Y();
        return std::abs(std::abs(along.X()) > std::abs(along.Y()) ? x : y);
      };
      for (int row = 0; row <= 2; ++row)
        for (int k = 0; k <= 40; ++k) {
          const double step = (k % 2 ? 1 : -1) * ((k + 1) / 2) * 0.5 * unit;
          const double cost = std::abs(step) / unit + row * 4.0;
          if (cost >= best) continue;
          const gp_Pnt2d c = at.Translated(along * step + inward * (row * 3.4 * unit));
          auto again = draw::lightSymbol(variant, c, front, unit);
          const Box2 b = boxOf(again, unit);
          if (!clear(b) || step + half(b, c, 1) > to + 1.0 || step - half(b, c, -1) < from - 1.0) continue;
          items = std::move(again), box = b, best = cost;
        }
      if (best < 1e17 && (std::abs(box.x0 - was.x0) > 1.0 || std::abs(box.y0 - was.y0) > 1.0)) ++moved;
    }
    placed.push_back(box);
    boxes[d.id] = box;
    for (draw::Item& i : items) {
      i.rgb = 0x000000;  // over the plan made light
      if (i.kind == draw::Item::Kind::Line || i.kind == draw::Item::Kind::Polyline || i.kind == draw::Item::Kind::Arc) i.width = 0.25;
      out.items.push_back(std::move(i));
    }
    out.points.push_back(gp_Pnt2d((box.x0 + box.x1) / 2, (box.y0 + box.y1) / 2));
    // Its words: the switch's letter or letters, its height when it is not the legend's.
    std::string words;
    if (const auto it = letters.find(d.id); it != letters.end()) words = it->second;
    if (spec.electricalInFull) {  // lane refcompare5: its circuit, what it is for
      if (!d.circuit.empty()) words += circuitMark(d.circuit), ++onCircuits;
      else if (takesCircuit(d)) ++noCircuit;
      if (!d.use.empty()) words += (words.empty() ? "" : " ") + d.use;
    }
    if (kind.place == "wall" && std::llround(model.heightOf(d)) != common.at(variant))
      words += (words.empty() ? "" : " ") + std::string("H=") + mm(model.heightOf(d));
    if (!words.empty()) written.push_back({words, box, front, room});
    // Lane drawreview5: one with a sensor of its own (「人感センサー付き」) needs no switch.
    if (kind.group == "light" && d.switches.empty() && d.note.find("センサー付") == std::string::npos) ++unlinked;
    if (d.product.empty() && (kind.group == "light" || kind.group == "air")) ++noProduct;
    std::string legend = variantWords(d);
    if (kind.place == "wall") legend += "　H=" + mm(static_cast<double>(common.at(variant)));
    if (kind.place == "ceiling") legend += "　天井付け";
    if (kind.place == "ground") legend += "　地面・床に置く";
    if (kind.place == "site") legend += "　外に置く";
    if (kind.place == "floor") legend += "　床に埋める";
    char order[8];
    std::snprintf(order, sizeof order, "%02d", orderOf(d.kind));
    LegendRow& row = legendRows["light:" + std::string(order) + "." + variant + "|"];
    row.words = legend;
    row.product = kind.group == "light" || kind.group == "air";
    row.unit = row.product ? " 台" : " 個";
    ++row.count;
    ++row.products[d.product];
  }
  for (const auto& [symbol, row] : legendRows) {
    std::string words = row.words;
    if (spec.electricalInFull) {
      words += "　" + std::to_string(row.count) + row.unit;
      const int bare = row.products.count("") ? row.products.at("") : 0;
      const int makes = static_cast<int>(row.products.size()) - (bare > 0 ? 1 : 0);
      if (makes > 2) {
        words += "　品番 " + std::to_string(makes) + " 種（器具表）";
      } else if (makes > 0) {
        std::string list;
        for (const auto& [product, count] : row.products)
          if (!product.empty()) list += (list.empty() ? "" : "・") + product + (row.products.size() > 1 ? "（" + std::to_string(count) + row.unit + "）" : std::string());
        words += "　品番 " + list;
      }
      if (row.product && bare > 0) words += (makes > 0 ? "・未入力（" + std::to_string(bare) + row.unit + "）" : std::string("　品番 未入力"));
    }
    out.symbols.insert(symbol + words);
  }
  if (spec.electricalInFull) {
    // Room by room: the lights on the ceiling from the walls and from one another; one on a wall along its wall alone.
    std::vector<ceiling::Rect> symbols, lines;
    for (const Box2& b : placed) symbols.push_back({b.x0, b.y0, b.x1, b.y1});
    std::map<const LightRoom*, std::vector<ceiling::Stop>> stops;
    for (const LightDevice& d : here) {
      const LightDeviceKind& kind = *lightDeviceKind(d.kind);
      const LightRoom* room = model.roomOf(d);
      if (kind.group != "light" || !room || room->outline.size() < 3) continue;
      ceiling::Stop stop{uv(d.position)};
      if (kind.place == "wall") {
        if (!d.front) continue;
        const double across = std::abs(gp_Vec(*d.front).Dot(gp_Vec(xd))), up = std::abs(gp_Vec(*d.front).Dot(gp_Vec(yd)));
        stop.across = across < 0.02, stop.up = up < 0.02;  // on a slanted wall: neither
        // Just off the wall's face, where the room's own edges are met on both sides.
        stop.at.Translate(gp_Vec2d(gp_Vec(*d.front).Dot(gp_Vec(xd)), gp_Vec(*d.front).Dot(gp_Vec(yd))) * 1.0);
      }
      stops[room].push_back(stop);
    }
    for (const LightRoom& r : model.rooms) {  // the model's order, not the pointers'
      const auto of = stops.find(&r);
      if (of == stops.end()) continue;
      std::vector<gp_Pnt2d> area;
      for (const gp_Pnt& p : r.outline) area.push_back(uv(p));
      ceiling::addDistances(area, of->second, symbols, unit, textHeights(document).dimension, out.dimensions, out.dimensionItems, lines);
    }
    for (const draw::Item& i : out.dimensionItems) placed.push_back(boxOf({i}, unit));  // the letters and the heights keep off them
  }
  for (const LightRoom& r : model.rooms) {
    if (r.floorZ > o.Z() + 1.0 || r.floorZ < o.Z() - 2500.0) continue;  // the rooms the plan cuts
    std::vector<gp_Pnt2d> outline;
    for (const gp_Pnt& p : r.outline) outline.push_back(uv(p));
    if (std::any_of(here.begin(), here.end(), [&](const LightDevice& d) { return d.proposed && model.roomOf(d) == &r; })) out.proposedRooms.insert(out.rooms.size());
    out.rooms.push_back({r.name, std::move(outline)});
  }
  // The words right beside their symbol, once every symbol has its place: inside the room, off the symbols and the other
  // words; no leader, so a letter is never read as its neighbour's.
  const auto lineOf = [&](const std::string& words) {
    draw::Item text;
    text.kind = draw::Item::Kind::Text;
    text.pen = draw::Pen::Text;
    text.rgb = 0x000000;
    text.text = words;
    text.height = markHeight;
    text.hAlign = text.vAlign = 1;
    text.points = {gp_Pnt2d(0, 0)};
    return text;
  };
  for (const Word& w : written) {
    // On one line; lane refcompare5: in a narrow room one under another, before it goes out over the next room.
    std::vector<std::vector<draw::Item>> ways{{lineOf(w.text)}};
    if (spec.electricalInFull) {
      std::vector<std::string> words;
      for (std::size_t from = 0; from <= w.text.size();) {
        const std::size_t to = std::min(w.text.find(' ', from), w.text.size());
        words.push_back(w.text.substr(from, to - from));
        from = to + 1;
      }
      if (words.size() == 3) ways.push_back({lineOf(words[0] + " " + words[1]), lineOf(words[2])});
      if (words.size() > 1) {
        ways.push_back({});
        for (const std::string& word : words) ways.back().push_back(lineOf(word));
      }
    }
    for (std::vector<draw::Item>& lines : ways)
      for (std::size_t k = 0; k < lines.size(); ++k)
        lines[k].points = {gp_Pnt2d(0, (0.5 * static_cast<double>(lines.size() - 1) - static_cast<double>(k)) * 1.25 * markHeight * unit)};
    const double cx = (w.of.x0 + w.of.x1) / 2, cy = (w.of.y0 + w.of.y1) / 2;
    std::vector<gp_Pnt2d> outline;
    if (w.room)
      for (const gp_Pnt& p : w.room->outline) outline.push_back(uv(p));
    const auto inRoom = [&](const Box2& b) {
      if (outline.empty()) return true;
      for (const double x : {b.x0, b.x1})
        for (const double y : {b.y0, b.y1}) {
          if (!within2d(outline, gp_Pnt2d(x, y))) return false;
        }
      return true;
    };
    std::optional<gp_Pnt2d> chosen;
    std::size_t way = 0;
    std::vector<std::pair<bool, std::size_t>> tries;
    for (std::size_t k = 0; k < ways.size(); ++k) tries.push_back({true, k});
    tries.push_back({false, 0});
    for (const auto& [within, k] : tries) {
      if (chosen) break;
      way = k;
      const Box2 size = boxOf(ways[k], unit);
      for (const double gap : {0.4, 1.2, 2.4, 3.6, 5.0}) {
        const double dx = (w.of.x1 - w.of.x0) / 2 + (gap + 0.6) * unit + size.x1, dy = (w.of.y1 - w.of.y0) / 2 + gap * unit + size.y1;
        const bool up = w.front.Y() >= 0;  // into the room first
        for (const auto& [sx, sy] : std::vector<std::pair<double, double>>{{0, up ? 1.0 : -1.0}, {1, 0}, {-1, 0}, {0, up ? -1.0 : 1.0},
                                                                           {1, up ? 1.0 : -1.0}, {-1, up ? 1.0 : -1.0}, {1, up ? -1.0 : 1.0}, {-1, up ? -1.0 : 1.0}}) {
          const gp_Pnt2d c(cx + sx * dx, cy + sy * dy);
          const Box2 b{c.X() + size.x0, c.Y() + size.y0, c.X() + size.x1, c.Y() + size.y1};
          if (chosen || !clear(b) || (within && !inRoom(b))) continue;
          chosen = c;
        }
      }
    }
    const gp_Pnt2d middle = chosen.value_or(gp_Pnt2d(cx, w.of.y0 - 0.4 * unit + boxOf(ways[way], unit).y0));
    for (draw::Item& text : ways[way]) {
      text.points.front().Translate(gp_Vec2d(middle.X(), middle.Y()));
      placed.push_back(boxOf({text}, unit));
      out.points.push_back(text.points.front());
      out.items.push_back(text);
    }
  }
  if (spec.electricalInFull) out.links = switchLinks(here, boxes, placed, unit);
  // The plan's lines stop at the words (docs/333's blanks).
  for (const draw::Item& i : out.items)
    if (i.kind == draw::Item::Kind::Text) {
      const Box2 b = boxOf({i}, unit);
      out.blanks.push_back({gp_Pnt2d(b.x0, b.y0 + 0.3 * unit), gp_Pnt2d(b.x1, b.y1 - 0.3 * unit)});  // not the wall beside
    }
  if (const std::string note = proposedDevicesNote(static_cast<int>(std::count_if(here.begin(), here.end(), [](const LightDevice& d) { return d.proposed; }))); !note.empty())
    out.notes.push_back(note + "室名の（案）がその室。");  // lane refcompare4
  if (!outside.empty()) {
    std::string list;
    for (const auto& [name, n] : outside) list += (list.empty() ? "" : "・") + name + (n > 1 ? " " + std::to_string(n) : "");
    out.notes.push_back("建物から離れた外の物は「" + std::string(kExteriorPlanTitle) + "」に描いた：" + list + "。");
  }
  if (here.empty()) out.notes.push_back("この階に照明・スイッチ・コンセント・エアコンは置かれていません。");
  out.notes.push_back("記号は凡例のとおり（公共建築設備工事標準図（電気設備工事編）令和7年版の図示記号による。丸の中の CL・DL とエアコンの四角はこの図の記号）。H は床から器具の中心までの高さ（mm）で、凡例と違う物だけ記号の脇に書いた。");
  if (std::any_of(here.begin(), here.end(), [](const LightDevice& d) { return lightDeviceKind(d.kind)->group == "signal" && d.kind != "security_camera"; }))
    out.notes.push_back("四角の中の 親・子・湯（インターホンの親機・玄関子機、給湯器リモコン）もこの図の記号。");
  {  // lane fitout1
    std::string jis;
    for (const auto& [kind, words] : {std::pair<const char*, const char*>{"switch_dimmer", "調光（黒丸に斜めの矢印）"}, {"switch_motion", "人感（RAS：熱線式自動スイッチ）"}, {"floor_outlet", "床のコンセント（下に黒い三角）"},
                                      {"phone_outlet", "電話（電話用アウトレット）"}, {"security_camera", "防犯カメラ（カメラ）"}})
      if (std::any_of(here.begin(), here.end(), [&, k = kind](const LightDevice& d) { return d.kind == k; })) jis += (jis.empty() ? "" : "・") + std::string(words);
    if (!jis.empty()) out.notes.push_back(jis + "の記号は JIS C 0303:2000（構内電気設備の配線用図記号）の図による。");
    if (std::any_of(here.begin(), here.end(), [](const LightDevice& d) { return d.kind == "furniture_outlet"; }))
      out.notes.push_back("「家」を添えたコンセントは家具の中の物（この図の書き方）。");
  }
  if (!out.dimensions.empty()) out.notes.push_back("寸法は室の壁の面から照明の芯まで、照明どうしは芯々（mm）。壁付けの照明は壁に沿った位置。");
  if (spec.electricalInFull) out.notes.push_back("凡例の台数・個数はこの階の数。");
  const std::string noRoute = onCircuits > 0 ? "配線の経路は描いていない。" : "配線の経路・回路は描いていない。";
  if (onCircuits > 0) out.notes.push_back(std::string("①②…：分電盤の回路の番号（") + kSwitchboardTitle + "）。");
  if (onCircuits > 0 && noCircuit > 0) out.notes.push_back("未入力：回路の決まっていない照明・コンセントなど " + std::to_string(noCircuit) + " 個。");
  if (!out.links.empty()) out.notes.push_back(onCircuits > 0 ? "イ・ロ・ハ…：同じ字のスイッチで点滅する照明。破線はそのつながりで、配線の経路ではない。" :"イ・ロ・ハ…：同じ字のスイッチで点滅する照明。破線はそのつながりで、配線の経路・回路は描いていない。");
  else if (!letters.empty()) out.notes.push_back("イ・ロ・ハ…：同じ字のスイッチで点滅する照明。" + noRoute);
  else out.notes.push_back(noRoute);
  if (spec.electricalInFull) {
    // A light and a switch of its on two storeys (a stair's): no line can join them on one plan.
    std::set<std::string> apart;
    for (const LightDevice& d : here)
      if (const auto it = letters.find(d.id); it != letters.end() && !d.switches.empty() &&
                                              std::any_of(d.switches.begin(), d.switches.end(), [&](const ObjectId& s) { return !boxes.count(s); }))
        apart.insert(it->second);
    std::string list;
    for (const std::string& a : apart) list += (list.empty() ? "" : "・") + a;
    if (!list.empty()) out.notes.push_back("ほかの階にもスイッチがある照明：" + list + "（同じ字。線はこの階の分だけ）。");
  }
  if (moved > 0) out.notes.push_back("同じ所に重なる器具は、記号をずらして描いた。");
  if (std::string note = guideDevicesNote(guideDevicesOn(document, model, storey)); !note.empty()) out.notes.push_back(std::move(note));
  if (unlinked > 0) out.notes.push_back("未入力：スイッチを決めていない照明 " + std::to_string(unlinked) + " 台。");
  if (noProduct > 0) out.notes.push_back("未入力：品番の無い照明・エアコン " + std::to_string(noProduct) + " 台（" + kLightTableTitle + "）。");
  return out;
}

// Lane housefix2: the machines on this storey that take their own supply (IH, a hood, fans, a water heater): the plan has no
// symbol for it and said nothing, so an all-electric house read as if it needed none.
static std::string powerNotGivenNote(const Document& document, double cutZ) {
  double floor = -1e300, next = 1e300, lowest = 1e300;
  for (const FloorLevel& l : document.settings().levels) {
    if (!isFloorLevelName(l.name)) continue;
    lowest = std::min(lowest, l.elevation);
    if (l.elevation <= cutZ) floor = std::max(floor, l.elevation);
    else next = std::min(next, l.elevation);
  }
  if (floor <= lowest) floor = -1e300;  // what stands on the ground beside the house: the lowest storey's
  std::map<std::string, std::string> labels(Modeler::deviceKinds().begin(), Modeler::deviceKinds().end());
  std::vector<std::pair<std::string, int>> machines;
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    if (d.position.Z() < floor || d.position.Z() >= next || !document.isVisible(d.id)) continue;
    std::string name;
    if (d.kind == "cooking_appliance" && d.fuel == "electric") name = "電気のこんろ（IH など）";
    else if (d.kind == "range_hood" || d.kind == "exhaust_fan" || d.kind == "water_heater") name = labels.count(d.kind) ? labels.at(d.kind) : d.kind;
    if (name.empty()) continue;
    const auto it = std::find_if(machines.begin(), machines.end(), [&](const auto& k) { return k.first == name; });
    if (it == machines.end()) machines.push_back({name, 1});
    else ++it->second;
  }
  // Lane housemerge1: an outlet of this storey given for the machine (its 使い道, lane refcompare5) is drawn: not told as missing.
  for (const LightDevice& o : lightDevicesIn(document)) {
    if (o.use.empty() || o.position.Z() < floor || o.position.Z() >= next || !document.isVisible(o.id)) continue;
    const auto has = [&](const char* word) { return o.use.find(word) != std::string::npos; };
    const std::string name = has("IH") || has("ＩＨ") || has("こんろ") || has("コンロ") ? "電気のこんろ（IH など）"
                             : has("レンジフード") ? labels["range_hood"] : has("換気") ? labels["exhaust_fan"] : has("給湯") ? labels["water_heater"] : "";
    for (auto& k : machines)
      if (!name.empty() && k.first == name && k.second > 0) --k.second;
  }
  machines.erase(std::remove_if(machines.begin(), machines.end(), [](const auto& k) { return k.second <= 0; }), machines.end());
  if (machines.empty()) return {};
  std::string list;
  for (const auto& [name, count] : machines) list += (list.empty() ? "" : "・") + name + (count > 1 ? " " + std::to_string(count) + " 台" : "");
  return "この図に描いていない電源：" + list + "。専用回路・電圧（200 V など）・結線の位置は未入力（機器の製品で決める）。";
}

void finishElectricalPlan(const Document& document, const ElectricalPlan& plan, draw::View& view) {
  std::set<std::string> rooms;
  for (const RoomInfo& r : Modeler::roomsIn(document)) rooms.insert(r.name);
  std::vector<draw::Item> kept;
  kept.reserve(view.items.size());
  for (draw::Item& i : view.items) {
    if (i.rgb == 0) {  // a device's symbol
      kept.push_back(std::move(i));
      continue;
    }
    if (i.kind == draw::Item::Kind::Image) continue;
    using draw::Pen;
    if (i.pen == Pen::Hidden || i.pen == Pen::HeightLimit || i.pen == Pen::HeightReview || i.pen == Pen::FireLimit3 || i.pen == Pen::FireLimit5 ||
        i.pen == Pen::FireCompartment || i.pen == Pen::Insulation)
      continue;  // the permit drawings' matters
    if (i.kind == draw::Item::Kind::Text) {
      if (!rooms.count(i.text)) continue;  // floors' levels, fixtures' names: the plan's
      i.rgb = kRoomWord;
    } else if (i.kind == draw::Item::Kind::Fill) {
      i.rgb = kLightFill;
      if (view.spec.electricalInFull) i.legend = draw::kUnderlayLegend;  // so pale that a value is read over it
    } else {
      i.rgb = kLightLine;
      i.width = 0.1;
      i.legend.clear();
      if (i.pen == draw::Pen::Cut) i.width = 0.18;
      if (view.spec.electricalInFull && i.kind == draw::Item::Kind::Arc && i.radius > 0) {  // a door's swing, as short lines
        const int parts = std::max(8, static_cast<int>(std::abs(i.sweep) / 0.1));
        i.points.clear();
        for (int k = 0; k <= parts; ++k) {
          const double t = i.start + i.sweep * k / parts;
          i.points.push_back(gp_Pnt2d(i.centre.X() + i.radius * std::cos(t), i.centre.Y() + i.radius * std::sin(t)));
        }
        i.kind = draw::Item::Kind::Polyline;
      }
      if (view.spec.electricalInFull && (i.kind == draw::Item::Kind::Line || i.kind == draw::Item::Kind::Polyline)) {
        // Lane ceiling2: it stops at the words (a closed one drawn as open, so it can).
        i.legend = draw::kUnderlayLegend;
        if (i.closed && !i.points.empty()) i.points.push_back(gp_Pnt2d(i.points.front())), i.closed = false;
      }
    }
    kept.push_back(std::move(i));
  }
  view.items = std::move(kept);
  view.roomTags.clear();  // they name items by their place
  // The plan's own marks (openings, detectors, sections, fire lines …) are the plan's: not on this sheet.
  view.bracingMarks.erase(std::remove_if(view.bracingMarks.begin(), view.bracingMarks.end(), [](const auto& m) { return !m.room; }),
                          view.bracingMarks.end());
  view.blanks = plan.blanks;
  const double unit = view.spec.paperScale > 0 ? view.spec.paperScale : 100.0;
  if (view.spec.electricalInFull) {
    // Lane ceiling2: the names were placed before the distances were known: every one placed again, off them too.
    std::vector<draw::Item> others;
    for (draw::Item& i : view.items) {
      const auto room = i.kind == draw::Item::Kind::Text && i.rgb == kRoomWord && !i.points.empty()
                            ? std::find_if(plan.rooms.begin(), plan.rooms.end(), [&](const auto& r) { return r.first == i.text && within2d(r.second, i.points.front()); })
                            : plan.rooms.end();
      if (room == plan.rooms.end()) others.push_back(std::move(i));
      else view.bracingMarks.push_back({i.points.front(), i.text, i.height, false, true});
    }
    view.items = std::move(others);
  }
  nameInRooms(plan, unit, view);
  if (!plan.links.empty()) {
    std::vector<const draw::Item*> words;
    for (const std::vector<draw::Item>* list : {static_cast<const std::vector<draw::Item>*>(&view.items), &plan.dimensionItems})
      for (const draw::Item& i : *list)
        if (i.kind == draw::Item::Kind::Text) words.push_back(&i);
    std::vector<draw::Item> links = offWords(plan.links, words, unit);
    view.items.insert(view.items.end(), std::make_move_iterator(links.begin()), std::make_move_iterator(links.end()));
  }
  view.symbols = plan.symbols;
  view.hatchPatterns.clear();
  view.cuts.clear();
  view.airflows.clear();
  view.outerOpenings.clear();
  view.dimensions = plan.dimensions;
  view.notes.clear();
  view.calculationNotes = plan.notes;
  if (std::string power = powerNotGivenNote(document, view.spec.frame.Location().Z()); !power.empty()) view.calculationNotes.push_back(std::move(power));
}

std::pair<std::string, std::string> lightLegend(const LightDevice& device) {
  char order[8];
  std::snprintf(order, sizeof order, "%02d", orderOf(device.kind));
  return {"light:" + std::string(order) + "." + variantOf(device), variantWords(device)};
}

draw::Table lightDeviceTable(const Document& document, bool inFull) {
  draw::Table t;
  t.title = kLightTableTitle;
  t.headers = {"種類", "高さ（床から mm）", "数", "品番・製品名", "階・室", "注記"};
  if (inFull) t.headers.insert(t.headers.begin() + 1, "用途");  // lane refcompare5
  const LightModel model = lightModel(document);
  struct Row {
    int count = 0;
    std::vector<std::string> rooms;
    bool guide = false;
    int proposed = 0;
  };
  struct Key {
    int order;
    std::string words, height, product, note, use;
    bool operator<(const Key& o) const { return std::tie(order, words, use, height, product, note) < std::tie(o.order, o.words, o.use, o.height, o.product, o.note); }
  };
  std::map<Key, Row> rows;
  auto devices = lightDevicesIn(document);
  std::stable_sort(devices.begin(), devices.end(), [&](const LightDevice& a, const LightDevice& b) { return model.storeyOf(a) < model.storeyOf(b); });
  for (const LightDevice& d : devices) {
    const LightDeviceKind& kind = *lightDeviceKind(d.kind);
    const std::string height = kind.place == "wall" ? mm(model.heightOf(d)) + (d.guide ? "（目安）" : "") : kind.place == "site" && model.heightOf(d) >= 1.0 ? "地面から " + mm(model.heightOf(d)) + (d.guide ? "（目安）" : "") : kind.place == "ceiling" ? "天井付け" : kind.place == "floor" ? "床" : "地面・床";
    Row& r = rows[{orderOf(d.kind), variantWords(d), height, d.product, d.note, inFull ? d.use : std::string()}];
    ++r.count;
    r.proposed += d.proposed;
    const LightRoom* room = model.roomOf(d);
    const int s = model.storeyOf(d);
    const std::string storey = s < 0 ? std::string() : model.storeys[static_cast<std::size_t>(s)].first;
    const std::string where = storey + (storey.empty() ? "" : " ") + (room ? room->name : std::string("屋外"));
    if (std::find(r.rooms.begin(), r.rooms.end(), where) == r.rooms.end()) r.rooms.push_back(where);
  }
  if (const std::string note = proposedDevicesNote(static_cast<int>(std::count_if(devices.begin(), devices.end(), [](const LightDevice& d) { return d.proposed; }))); !note.empty())
    t.notes.push_back(note);  // lane refcompare4
  bool guide = false;
  for (const auto& [key, r] : rows) {
    std::string where;
    for (const std::string& w : r.rooms) where += (where.empty() ? "" : "、") + w;
    const std::string& group = lightDeviceKinds()[static_cast<std::size_t>(key.order)].group;
    const bool wants = group != "switch" && group != "outlet";  // a light, an air conditioner, an intercom: a product to choose
    t.rows.push_back({key.words, key.height,
                      std::to_string(r.count) + (r.proposed == 0 ? "" : r.proposed == r.count ? "（案）" : "（うち案 " + std::to_string(r.proposed) + "）"), !key.product.empty() ? key.product : wants ? "未入力" : "―", where,
                      key.note.empty() ? "―" : key.note});
    if (inFull) t.rows.back().insert(t.rows.back().begin() + 1, !key.use.empty() ? key.use : group == "outlet" ? "一般" : "―");
    guide = guide || key.height.find("目安") != std::string::npos;
  }
  if (guide) t.notes.push_back("（目安）：住宅でよくある高さのままの物。法令・規格の値ではないので、使う人・家具・製品に合わせて決める。");
  t.notes.push_back("品番は人が入れた値のまま。明るさ・容量・回路の適否は見ていない。");
  return t;
}

void paleServicesUnderlay(const Document& document, draw::View& view) {
  using draw::Item;
  using draw::Pen;
  std::set<std::string> rooms;
  for (const RoomInfo& r : Modeler::roomsIn(document)) rooms.insert(r.name);
  std::vector<Item> kept;
  kept.reserve(view.items.size());
  for (std::size_t n = 0; n < view.items.size(); ++n) {
    Item& i = view.items[n];
    for (draw::View::RoomTag& tag : view.roomTags)  // they name items by their place
      if (tag.item == n) tag.item = kept.size();
    if (i.rgb == 0) {
      i.rgb = -1;
    } else if (i.kind == Item::Kind::Text) {
      if (rooms.count(i.text)) i.rgb = kRoomWord;
    } else if (i.pen == Pen::Hidden || i.pen == Pen::HeightLimit || i.pen == Pen::HeightReview || i.pen == Pen::FireLimit3 ||
               i.pen == Pen::FireLimit5 || i.pen == Pen::FireCompartment || i.pen == Pen::Insulation) {
      continue;  // as on the 電灯・コンセント図: the plan's own matters
    } else if (i.kind == Item::Kind::Fill) {
      i.rgb = kLightFill;
      i.legend = draw::kUnderlayLegend;
    } else if (i.kind != Item::Kind::Image && i.pen != Pen::Grid && i.pen != Pen::Dimension && i.pen != Pen::Level && i.pen != Pen::Text) {
      i.rgb = kLightLine;
      i.width = i.pen == Pen::Cut ? 0.18 : 0.1;
      if (i.kind == Item::Kind::Arc && i.radius > 0) {  // a door's swing, as short lines: it stops at the words
        const int parts = std::max(8, static_cast<int>(std::abs(i.sweep) / 0.1));
        i.points.clear();
        for (int k = 0; k <= parts; ++k) {
          const double t = i.start + i.sweep * k / parts;
          i.points.push_back(gp_Pnt2d(i.centre.X() + i.radius * std::cos(t), i.centre.Y() + i.radius * std::sin(t)));
        }
        i.kind = Item::Kind::Polyline;
      } else if (i.closed && !i.points.empty()) {
        i.points.push_back(gp_Pnt2d(i.points.front()));
        i.closed = false;
      }
      i.legend = draw::kUnderlayLegend;
    }
    kept.push_back(std::move(i));
  }
  view.items = std::move(kept);
}

}  // namespace sbr::doc
