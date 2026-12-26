// The 換気・空調図 of the construction set (AirPlan.h).
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/AirPlan.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <tuple>

#include <gp_Vec.hxx>
#include <gp_Vec2d.hxx>

#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/JoineryKeyPlan.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/VentOutlets.h"

namespace sbr::doc {
const char* const kAirTableTitle = "換気・空調 機器表";

namespace {
using draw::Item;
using draw::Pen;

const char* const kGuardRow = "換気の外の口";  // VentOutlets.cpp: ventOutletRows

std::string number(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%g", std::round(v * 10) / 10);
  return buf;
}
std::string joined(const std::vector<std::string>& of, const char* by = "・") {
  std::string out;
  for (const std::string& s : of) out += (out.empty() ? "" : by) + s;
  return out;
}
// 「100φ」 or 「φ100」 as written in a device's note, where it was put before it had a place of its own.
std::string diameterIn(const std::string& note) {
  const std::string phi = "φ";
  const auto at = note.find(phi);
  if (at == std::string::npos) return {};
  const auto digit = [&](std::size_t i) { return std::isdigit(static_cast<unsigned char>(note[i])) != 0; };
  std::size_t from = at;
  while (from > 0 && digit(from - 1)) --from;
  if (from < at) return note.substr(from, at - from) + phi;
  std::size_t to = at + phi.size();
  while (to < note.size() && digit(to)) ++to;
  return to > at + phi.size() ? note.substr(at + phi.size(), to - at - phi.size()) + phi : std::string();
}
// "24h 100φ 75 m3/h": the airflow a person wrote in the note, when it was not given as one.
std::optional<double> flowIn(const std::string& note) {
  for (const char* unit : {"m3/h", "m³/h", "㎥/h"}) {
    std::size_t to = note.find(unit);
    if (to == std::string::npos) continue;
    while (to > 0 && note[to - 1] == ' ') --to;
    std::size_t from = to;
    while (from > 0 && (std::isdigit(static_cast<unsigned char>(note[from - 1])) != 0 || note[from - 1] == '.')) --from;
    if (from < to)
      if (const double v = std::atof(note.substr(from, to - from).c_str()); v > 0) return v;
  }
  return std::nullopt;
}
const char* markLetters(const std::string& kind) {
  return kind == "supply_vent" ? "SV-" : kind == "exhaust_fan" ? "EF-" : kind == "range_hood" ? "RH-" : kind == "ac_indoor" ? "AC-" : kind == "ac_outdoor" ? "OU-" : "";
}
std::string placeOf(const AirDevice& d) {
  const std::string room = !d.room.empty() ? d.room : d.kind == "ac_outdoor" ? std::string("屋外") : std::string();
  return d.level + (d.level.empty() || room.empty() ? "" : " ") + room;
}

struct Rect {
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  void add(double x, double y) { x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y); }
  bool hits(const Rect& o, double gap) const { return x0 < o.x1 + gap && x1 > o.x0 - gap && y0 < o.y1 + gap && y1 > o.y0 - gap; }
  bool holds(const gp_Pnt2d& p) const { return p.X() > x0 && p.X() < x1 && p.Y() > y0 && p.Y() < y1; }
  gp_Pnt2d middle() const { return gp_Pnt2d((x0 + x1) / 2, (y0 + y1) / 2); }
  Rect at(const gp_Pnt2d& c) const {  // the same size round another point
    const double w = (x1 - x0) / 2, h = (y1 - y0) / 2;
    return {c.X() - w, c.Y() - h, c.X() + w, c.Y() + h};
  }
};
double wordsWidth(const std::string& text, double height) {
  double w = 0;
  for (const unsigned char c : text) w += c >= 0xE0 ? 1.0 : c < 0x80 ? 0.6 : c >= 0xC0 ? 0.6 : 0.0;
  return w * height;
}
void addItem(Rect& r, const Item& i, double unit) {
  if (i.kind == Item::Kind::Arc) {
    r.add(i.centre.X() - i.radius, i.centre.Y() - i.radius), r.add(i.centre.X() + i.radius, i.centre.Y() + i.radius);
  } else if (i.kind == Item::Kind::Text) {
    double w = wordsWidth(i.text, i.height) * unit / 2, h = i.height * unit / 2;
    if (std::abs(i.angle) > 0.1) std::swap(w, h);
    const double cx = i.points[0].X() + (i.hAlign == 0 ? w : i.hAlign == 2 ? -w : 0.0), cy = i.points[0].Y() + (i.vAlign == 0 ? h : i.vAlign == 2 ? -h : 0.0);
    r.add(cx - w, cy - h), r.add(cx + w, cy + h);
  } else {
    for (const gp_Pnt2d& p : i.points) r.add(p.X(), p.Y());
  }
}
bool inside2d(const std::vector<gp_Pnt2d>& o, const gp_Pnt2d& p) {
  bool in = false;
  for (std::size_t i = 0, j = o.empty() ? 0 : o.size() - 1; i < o.size(); j = i++)
    if ((o[i].Y() > p.Y()) != (o[j].Y() > p.Y()) && p.X() < (o[j].X() - o[i].X()) * (p.Y() - o[i].Y()) / (o[j].Y() - o[i].Y()) + o[i].X()) in = !in;
  return in;
}

// Lane drawsmall3: a duct nearer a 筋かい than this is told on the sheet. This app's own mark of 「look here」, no rule's value: the
// duct's insulation or cover and the hole's room for work go in the gap.
constexpr double kDuctGap = 50.0;
std::string fromLevel(const std::string& level, double height) {
  std::string digits = std::to_string(std::abs(std::llround(height)));
  for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<std::size_t>(i), ",");
  const std::string name = level.size() >= 2 && level.compare(level.size() - 2, 2, "FL") == 0 ? level : "FL";
  return name + (height < 0 ? "-" : "+") + digits;
}

struct Words {
  std::vector<std::string> lines;  // the first a mark, larger
  Rect of;                         // what they name
};

// The storey's devices and lines on its light plan, with their words.
void addAir(const Document& document, const LightModel& model, int storey, const std::vector<AirDevice>& devices, const std::vector<PipeRun>& runs,
            draw::View& view, double unit) {
  const gp_Ax3& frame = view.spec.frame;
  const gp_Vec xd(frame.XDirection()), yd(frame.YDirection());
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Vec d(frame.Location(), p);
    return gp_Pnt2d(d.Dot(xd), d.Dot(yd));
  };
  const double small = textHeights(document).mark, large = std::max(3.0, small);
  std::vector<Rect> taken;
  std::vector<Words> words;
  std::vector<Item> symbols;
  std::vector<std::string> noFlow, noPartner;
  bool vents = false, conditioners = false, ductGiven = false, ductOpen = false;
  int proposed = 0;
  std::map<ObjectId, double> gaps;
  for (const DuctBraceGap& g : ductBraceGaps(document)) gaps[g.device] = g.gap;
  std::vector<std::string> tight;
  for (const AirDevice& d : devices) {
    if (d.storey != storey) continue;
    const gp_Pnt2d at = uv(d.position);
    gp_Vec2d way(d.conditioner ? 0 : 1, d.conditioner ? 1 : 0);
    if (d.way) way = gp_Vec2d(gp_Vec(*d.way).Dot(xd), gp_Vec(*d.way).Dot(yd));
    std::vector<Item> drawn = d.conditioner ? draw::lightSymbol(d.kind, at, way, unit) : draw::deviceSymbol(d.kind, at, way, unit);
    Rect box;
    for (Item& i : drawn) {
      addItem(box, i, unit);
      i.rgb = 0x000000;
      if (i.kind != Item::Kind::Text && i.kind != Item::Kind::Fill) i.width = 0.25;
      symbols.push_back(std::move(i));
    }
    taken.push_back(box);
    if (d.conditioner) {
      conditioners = true;
      LightDevice light;
      light.kind = d.kind;
      const auto [key, label] = lightLegend(light);
      view.symbols.insert(key + "|" + label);
    } else {
      view.symbols.insert("device:" + d.kind + "|");
    }
    if (d.mark.empty()) continue;
    Words w{{d.mark + (d.partners.empty() ? "" : "（" + joined(d.partners) + "）") + (d.proposed ? "（案）" : "")}, box};
    proposed += d.proposed;
    if (!d.conditioner) {
      vents = true;
      w.lines.push_back((d.flowM3h ? number(*d.flowM3h) + " m³/h" : std::string("風量 未入力")) + (d.duct.empty() ? "" : "　" + d.duct));
      if (!d.flowM3h && std::find(noFlow.begin(), noFlow.end(), d.mark) == noFlow.end()) noFlow.push_back(d.mark);
    } else if (d.partners.empty()) {
      noPartner.push_back(d.mark);
    }
    const bool ducted = !d.conditioner && d.ductGiven && !d.onCeiling;
    if (ducted) {  // the height is the duct's, through the wall
      ductGiven = true;
      w.lines.push_back("ダクト芯 " + fromLevel(d.level, d.height));
      if (const auto g = gaps.find(d.id); g != gaps.end() && g->second < kDuctGap) {
        w.lines.push_back(g->second < 0.5 ? std::string("要確認：筋かいに当たる") : "要確認：筋かいまで " + std::to_string(std::llround(g->second)) + " mm");
        if (std::find(tight.begin(), tight.end(), d.mark) == tight.end()) tight.push_back(d.mark);
      }
    } else if (d.kind != "ac_outdoor") {
      ductOpen = ductOpen || !d.conditioner;
      w.lines.push_back(d.onCeiling ? std::string("天井付け") : "H=" + std::to_string(std::llround(d.height)));
    }
    words.push_back(std::move(w));
  }

  // The lines of this storey; one straight up or down is a ring where it passes.
  std::set<std::string> drawnRuns;
  std::vector<Item> lines;
  for (const PipeRun& r : runs) {
    Item style;
    style.kind = Item::Kind::Line;
    style.pen = Pen::Visible;
    style.rgb = 0x000000;
    style.width = r.system == "duct" ? 0.5 : 0.25;
    style.dash = r.system == "duct" ? 0 : 1;
    style.legend = runSystemLabel(r.system);
    double longest = 0;
    gp_Pnt2d middle;
    for (std::size_t i = 1; i < r.points.size(); ++i) {
      const gp_Pnt &a = r.points[i - 1], &b = r.points[i];
      const auto storeyOf = [&](const gp_Pnt& p) { return std::max(0, model.storeyAt(p.Z() + 400.0)); };  // in the floor under it: its own
      const int low = std::min(storeyOf(a), storeyOf(b)), high = std::max(storeyOf(a), storeyOf(b));
      if (storey < low || storey > high) continue;
      const gp_Pnt2d pa = uv(a), pb = uv(b);
      Item line = style;
      if (pa.Distance(pb) < 1.0) {
        if (std::any_of(taken.begin(), taken.end(), [&](const Rect& t) { return Rect{pa.X(), pa.Y(), pa.X(), pa.Y()}.hits(t, 1.5 * unit); })) continue;
        line.kind = Item::Kind::Arc;
        line.centre = pa;
        line.radius = 1.0 * unit;
        line.sweep = 2 * std::acos(-1.0);
        line.dash = 0;
        line.width = 0.25;
        line.legend = "立ち上がり・立ち下がり";
      } else {
        line.points = {pa, pb};
        if (pa.Distance(pb) > longest) longest = pa.Distance(pb), middle = gp_Pnt2d((pa.XY() + pb.XY()) / 2);
      }
      drawnRuns.insert(r.system);
      lines.push_back(std::move(line));
    }
    if (longest <= 0) continue;
    const std::string said = runSystemLabel(r.system) + " " + (r.size.empty() ? std::string("太さ 未入力") : r.size) + (r.place.empty() ? "" : "　" + r.place) +
                             (r.note.empty() ? "" : "　" + r.note);
    words.push_back({{"", said}, Rect{middle.X(), middle.Y(), middle.X(), middle.Y()}});
  }

  // The rooms' names, placed before these were there: off the symbols, in their room.
  std::vector<std::vector<gp_Pnt2d>> rooms;
  for (const LightRoom& r : model.rooms) {
    if (r.storey != storey) continue;
    rooms.emplace_back();
    for (const gp_Pnt& p : r.outline) rooms.back().push_back(uv(p));
  }
  for (Item& i : view.items) {
    if (i.kind != Item::Kind::Text || i.points.empty()) continue;
    Rect box;
    addItem(box, i, unit);
    const auto free = [&](const Rect& b) { return std::none_of(taken.begin(), taken.end(), [&](const Rect& t) { return b.hits(t, 0.5 * unit); }); };
    if (!free(box)) {
      const gp_Pnt2d from = box.middle();
      const auto room = std::find_if(rooms.begin(), rooms.end(), [&](const auto& o) { return inside2d(o, from); });
      double best = 1e300;
      gp_Vec2d by(0, 0);
      for (int x = -40; x <= 40 && room != rooms.end(); ++x)
        for (int y = -40; y <= 40; ++y) {
          const gp_Vec2d step(x * 0.5 * unit, y * 0.5 * unit);
          if (step.Magnitude() >= best) continue;
          const Rect b = box.at(from.Translated(step));
          if (!free(b)) continue;
          bool in = true;
          for (const double u : {b.x0, b.x1})
            for (const double v : {b.y0, b.y1}) in = in && inside2d(*room, gp_Pnt2d(u, v));
          if (in) best = step.Magnitude(), by = step;
        }
      for (gp_Pnt2d& p : i.points) p.Translate(by);
      box = box.at(from.Translated(by));
    }
    taken.push_back(box);
    view.blanks.push_back({gp_Pnt2d(box.x0, box.y0), gp_Pnt2d(box.x1, box.y1)});
  }

  std::vector<gp_Pnt2d> wallPoints, seenPoints;  // along the plan's lines, 0.5 mm apart
  const auto along = [&](const std::vector<Item>& items, bool ours) {
    for (const Item& i : items) {
      if ((i.pen != Pen::Cut && i.pen != Pen::Visible) || (i.kind != Item::Kind::Line && i.kind != Item::Kind::Polyline)) continue;
      for (std::size_t k = 0; k + (i.closed ? 0 : 1) < i.points.size(); ++k) {
        const gp_Pnt2d a = i.points[k], b = i.points[(k + 1) % i.points.size()];
        const int n = 1 + static_cast<int>(a.Distance(b) / (0.5 * unit));
        for (int q = 0; q <= n; ++q) (i.pen == Pen::Cut || ours ? wallPoints : seenPoints).push_back(a.Translated(gp_Vec2d(a, b) * (static_cast<double>(q) / n)));
      }
    }
  };
  along(view.items, false);
  along(lines, true);
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> leaders;
  std::vector<Item> written;
  for (const Words& w : words) {
    double wide = 0, tall = 0;
    for (std::size_t k = 0; k < w.lines.size(); ++k)
      if (!w.lines[k].empty()) wide = std::max(wide, wordsWidth(w.lines[k], k ? small : large)), tall += (k ? small : large) * 1.25;
    const double hw = (wide / 2 + 0.4) * unit, hh = tall / 2 * unit;
    const gp_Pnt2d centre = w.of.middle();
    double best = 1e300;
    gp_Pnt2d at(centre.X(), w.of.y1 + hh + unit);
    std::optional<std::pair<gp_Pnt2d, gp_Pnt2d>> leader;
    const auto gapTo = [&](const Rect& b) {
      return std::hypot(std::max({0.0, b.x0 - w.of.x1, w.of.x0 - b.x1}), std::max({0.0, b.y0 - w.of.y1, w.of.y0 - b.y1})) / unit;
    };
    for (int x = -30; x <= 30; ++x)
      for (int y = -30; y <= 30; ++y) {
        const gp_Pnt2d c(centre.X() + x * unit, centre.Y() + y * unit);
        const Rect box{c.X() - hw, c.Y() - hh, c.X() + hw, c.Y() + hh};
        const double gap = gapTo(box);
        double cost = std::abs(gap - 0.8) * 1.5 + 0.05 * centre.Distance(c) / unit + (gap > 2.0 ? 2.0 : 0.0);
        if (cost >= best || std::any_of(taken.begin(), taken.end(), [&](const Rect& t) { return box.hits(t, 0.5 * unit); })) continue;
        std::optional<std::pair<gp_Pnt2d, gp_Pnt2d>> line;
        if (gap > 2.0) {  // its leader, from its edge to what it names, over nothing else
          const auto edge = [](const Rect& b, const gp_Pnt2d& to) { return gp_Pnt2d(std::clamp(to.X(), b.x0, b.x1), std::clamp(to.Y(), b.y0, b.y1)); };
          const gp_Pnt2d to = edge(w.of, c), from = edge(box, to);
          bool through = false;
          for (int q = 1; q < 24 && !through; ++q) {
            const gp_Pnt2d on = from.Translated(gp_Vec2d(from, to) * (q / 24.0));
            through = std::any_of(taken.begin(), taken.end(), [&](const Rect& t) { return t.holds(on); });
          }
          if (through) continue;
          line = {from, to};
        }
        if (std::any_of(leaders.begin(), leaders.end(), [&](const auto& l) {
              for (int q = 0; q <= 24; ++q)
                if (box.holds(l.first.Translated(gp_Vec2d(l.first, l.second) * (q / 24.0)))) return true;
              return false;
            }))
          continue;
        for (const gp_Pnt2d& q : wallPoints)
          if (box.holds(q) && (cost += 0.6) >= best) break;
        if (cost >= best) continue;
        for (const gp_Pnt2d& q : seenPoints)
          if (box.holds(q) && (cost += 0.15) >= best) break;
        if (cost < best) best = cost, at = c, leader = line;
      }
    const Rect box{at.X() - hw, at.Y() - hh, at.X() + hw, at.Y() + hh};
    taken.push_back(box);
    view.blanks.push_back({gp_Pnt2d(box.x0, box.y0), gp_Pnt2d(box.x1, box.y1)});
    if (leader) {
      leaders.push_back(*leader);
      Item line;
      line.kind = Item::Kind::Line;
      line.pen = Pen::Visible;
      line.rgb = 0x000000;
      line.width = 0.13;
      line.points = {leader->first, leader->second};
      written.push_back(std::move(line));
    }
    double y = box.y1;
    for (std::size_t k = 0; k < w.lines.size(); ++k) {
      if (w.lines[k].empty()) continue;
      const double height = k ? small : large;
      Item text;
      text.kind = Item::Kind::Text;
      text.pen = Pen::Text;
      text.rgb = 0x000000;
      text.text = w.lines[k];
      text.height = height;
      text.hAlign = text.vAlign = 1;
      text.points = {gp_Pnt2d(at.X(), y - height * 1.25 / 2 * unit)};
      y -= height * 1.25 * unit;
      written.push_back(std::move(text));
    }
  }
  for (std::vector<Item>* list : {&lines, &symbols, &written})
    for (Item& i : *list) view.items.push_back(std::move(i));

  // The way the air goes, as on the 平面図 (the 換気経路).
  std::set<std::tuple<long long, long long, long long, long long>> seen;
  for (const VentilationPathRow& row : ventilationPaths(document))
    for (const VentilationPathRow::Step& step : row.steps) {
      if (std::max(0, model.storeyAt(step.floor + 400.0)) != storey) continue;
      const gp_Pnt2d a = uv(step.from), b = uv(step.to);
      if (!seen.insert({std::llround(a.X()), std::llround(a.Y()), std::llround(b.X()), std::llround(b.Y())}).second) continue;
      std::vector<gp_Pnt2d> outline;
      for (const gp_Pnt& p : step.outline) outline.push_back(uv(p));
      view.airflows.push_back({a, b, step.room, std::move(outline)});
    }
  if (!view.airflows.empty()) view.symbols.insert("airflow");

  std::vector<std::string>& notes = view.calculationNotes;
  notes = {std::string("記号と番号は「") + kAirTableTitle + "」と同じ。H は床から機器の位置までの高さ（mm）。"};
  if (const std::string note = proposedDevicesNote(proposed); !note.empty()) notes.push_back(note);
  if (vents) notes.push_back("風量は入力した値。足りるかどうかは、この図では見ていない。");
  if (!noFlow.empty()) notes.push_back("未入力：風量（" + joined(noFlow) + "）。");
  if (conditioners) notes.push_back("（　）の番号は、冷媒管でつながる相手の機器。");
  if (!noPartner.empty()) notes.push_back("未入力：室内機と室外機の組（" + joined(noPartner) + "）。");
  if (ductGiven) notes.push_back("ダクト芯は、入力した機器の高さをダクトの中心とした高さ。" + std::string(drawnRuns.count("duct") ? "" : "ダクトの線は描いていない（行き先は記号の矢印と機器表）。"));
  if (!tight.empty())
    notes.push_back("要確認：" + joined(tight) + " のダクトは筋かいとのすき間が小さい。ダクトの外径・巻く物の厚さ・穴のあけ方を施工の前に決める（" +
                    number(kDuctGap) + " mm 未満で書く。アプリの目安で、法令の値ではない）。");
  std::vector<std::string> open;
  if (vents && !drawnRuns.count("duct") && ductOpen) open.push_back("ダクト");
  if (conditioners && !drawnRuns.count("refrigerant")) open.push_back("冷媒管");
  if (!open.empty()) notes.push_back("未入力：" + joined(open) + "の経路（描いていないだけで、工事が無いという意味ではない）。");
  if (!drawnRuns.empty()) notes.push_back("ダクト・冷媒管は入力した経路のまま。梁・柱・筋かいとの取り合いは見ていない。");
}
}  // namespace

std::string airPlanTitle(const std::string& storey) { return (storey.empty() ? "" : storey + " ") + "換気・空調図"; }

std::vector<AirDevice> airDevices(const Document& document) {
  std::vector<AirDevice> out;
  const LightModel model = lightModel(document);
  std::map<ObjectId, VentOutlet> outlets;
  for (VentOutlet& v : ventOutlets(document)) outlets[v.id] = std::move(v);
  std::map<ObjectId, LightDevice> lights;
  for (LightDevice& l : lightDevicesIn(document)) lights[l.id] = std::move(l);
  const auto ceilings = roomCeilings(document);
  for (const Modeler::DeviceInfo& info : Modeler::devicesIn(document)) {
    AirDevice d;
    d.id = info.id;
    d.kind = d.label = info.kind;
    d.position = info.position;
    d.note = info.note;
    for (const auto& [key, label] : Modeler::deviceKinds())
      if (key == d.kind) d.label = label;
    const LightRoom* room = nullptr;
    if (const auto l = lights.find(d.id); l != lights.end()) {
      if (lightDeviceKind(d.kind)->group != "air") continue;
      d.conditioner = true;
      d.way = l->second.front;
      d.proposed = l->second.proposed;
      d.product = l->second.product;
      d.storey = std::max(0, model.storeyOf(l->second));
      d.height = model.heightOf(l->second);
      room = model.roomOf(l->second);
    } else {
      const auto v = outlets.find(d.id);
      if (v == outlets.end() && d.kind != "undercut") continue;
      d.way = info.airflow;
      d.storey = std::max(0, model.storeyAt(deviceStoreyZ(ceilings, d.position)));
      d.flowM3h = info.flowM3h ? info.flowM3h : flowIn(d.note);
      if (v != outlets.end()) {
        d.guard = v->second.guard, d.product = v->second.product;
        d.duct = v->second.duct.empty() ? diameterIn(d.note) : v->second.duct;
        d.ductGiven = !v->second.duct.empty();
      }
      room = model.roomAt(d.position);
      if (!room && d.way)  // in the wall: the room the air comes into, or leaves
        room = model.roomAt(d.position.Translated(gp_Vec(*d.way) * (d.kind == "supply_vent" ? 250.0 : -250.0)));
      const double floor = room ? room->floorZ : model.storeys.empty() ? 0.0 : model.storeys[static_cast<std::size_t>(d.storey)].second;
      d.height = d.position.Z() - floor;
      d.onCeiling = room && room->ceilingGiven && std::abs(room->ceilingZ - d.position.Z()) < 30.0;
    }
    if (room) d.room = room->name;
    if (static_cast<std::size_t>(d.storey) < model.storeys.size()) d.level = model.storeys[static_cast<std::size_t>(d.storey)].first;
    out.push_back(std::move(d));
  }
  // The marks: storey by storey, from the top left.
  const auto order = [](const AirDevice& d) {
    static const char* const kinds[] = {"supply_vent", "exhaust_fan", "range_hood", "ac_indoor", "ac_outdoor", "undercut"};
    return std::find(std::begin(kinds), std::end(kinds), d.kind) - std::begin(kinds);
  };
  std::stable_sort(out.begin(), out.end(), [&](const AirDevice& a, const AirDevice& b) {
    if (order(a) != order(b)) return order(a) < order(b);
    if (a.storey != b.storey) return a.storey < b.storey;
    if (std::abs(a.position.Y() - b.position.Y()) > 1.0) return a.position.Y() > b.position.Y();
    return a.position.X() < b.position.X();
  });
  std::map<std::string, std::string> marks;
  std::map<std::string, int> last;
  for (AirDevice& d : out) {
    const std::string letters = markLetters(d.kind);
    if (letters.empty()) continue;
    const std::string key = d.conditioner ? d.id : d.kind + "\n" + (d.flowM3h ? number(*d.flowM3h) : "") + "\n" + d.duct + "\n" + d.product + "\n" + d.guard + "\n" + d.note;
    std::string& mark = marks[key];
    if (mark.empty()) mark = letters + std::to_string(++last[letters]);
    d.mark = mark;
  }
  for (const PipeRun& r : pipeRunsIn(document)) {
    if (r.system != "refrigerant") continue;
    const auto a = std::find_if(out.begin(), out.end(), [&](const AirDevice& d) { return d.id == r.from; });
    const auto b = std::find_if(out.begin(), out.end(), [&](const AirDevice& d) { return d.id == r.to; });
    if (a == out.end() || b == out.end() || !a->conditioner || !b->conditioner || a->kind == b->kind) continue;
    for (const auto& [of, other] : {std::make_pair(a, b), std::make_pair(b, a)})
      if (std::find(of->partners.begin(), of->partners.end(), other->mark) == of->partners.end()) of->partners.push_back(other->mark);
  }
  return out;
}

bool hasAirDevices(const Document& document) {
  for (const Modeler::DeviceInfo& d : Modeler::devicesIn(document)) {
    const LightDeviceKind* light = lightDeviceKind(d.kind);
    if (opensOutside(d.kind) || d.kind == "undercut" || (light && light->group == "air")) return true;
  }
  const auto runs = pipeRunsIn(document);
  return std::any_of(runs.begin(), runs.end(), [](const PipeRun& r) { return isAirRun(r.system); });
}

draw::Table airDeviceTable(const Document& document) {
  draw::Table t;
  t.title = kAirTableTitle;
  t.headers = {"記号", "種類", "階・室", "風量（m³/h）", "ダクト・穴の径", "品番", "外の口の雨水・虫よけ", "数", "注記"};
  const auto given = [](const std::string& s) { return s.empty() ? std::string("未入力") : s; };
  struct Row {
    AirDevice first;
    std::vector<std::string> places;
    int count = 0;
  };
  std::vector<Row> rows;
  for (const AirDevice& d : airDevices(document)) {
    auto at = std::find_if(rows.begin(), rows.end(), [&](const Row& r) { return r.first.mark == d.mark && r.first.kind == d.kind && (!d.mark.empty() || r.first.note == d.note); });
    if (at == rows.end()) at = rows.insert(rows.end(), Row{d, {}, 0});
    ++at->count;
    const std::string place = placeOf(d);
    if (!place.empty() && std::find(at->places.begin(), at->places.end(), place) == at->places.end()) at->places.push_back(place);
  }
  bool conditioners = false;
  for (const Row& r : rows) {
    const AirDevice& d = r.first;
    const std::string places = r.places.empty() ? "―" : joined(r.places, "、");
    if (d.conditioner) {
      conditioners = true;
      const bool indoor = d.kind == "ac_indoor";
      t.rows.push_back({d.mark, d.label, places, "―", "―", "器具表による", "―", std::to_string(r.count),
                        std::string(indoor ? "室外機 " : "室内機 ") + (d.partners.empty() ? "未入力" : joined(d.partners)) + (d.proposed ? "（案）" : "")});
    } else if (d.mark.empty()) {  // an undercut
      t.rows.push_back({"―", d.label, places, "―", "―", "―", "―", std::to_string(r.count), d.note.empty() ? "―" : d.note});
    } else {
      t.rows.push_back({d.mark, d.label, places, d.flowM3h ? number(*d.flowM3h) : "未入力", given(d.duct), given(d.product), given(d.guard),
                        std::to_string(r.count), d.note.empty() ? "―" : d.note});
    }
  }
  t.notes = {"風量・径・品番は人が入れた値のまま。必要な換気量に足りるかは、この表では見ていない。"};
  if (conditioners) t.notes.push_back(std::string("エアコンの品番・高さは「") + kLightTableTitle + "」。");
  return t;
}

std::vector<AirPlanSheet> airPlans(const Document& document, const std::vector<draw::ViewSpec>& floorPlans, const std::string& paper, double largest) {
  std::vector<AirPlanSheet> out;
  if (!hasAirDevices(document)) return out;
  const std::vector<AirDevice> devices = airDevices(document);
  std::vector<PipeRun> runs = pipeRunsIn(document);
  runs.erase(std::remove_if(runs.begin(), runs.end(), [](const PipeRun& r) { return !isAirRun(r.system); }), runs.end());
  const LightModel model = lightModel(document);
  const auto storeyOf = [&](const draw::ViewSpec& plan) { return std::max(0, model.storeyAt(plan.frame.Location().Z())); };
  const auto has = [&](int storey) {
    if (std::any_of(devices.begin(), devices.end(), [&](const AirDevice& d) { return d.storey == storey; })) return true;
    for (const PipeRun& r : runs) {
      int low = 1000, high = -1;
      for (const gp_Pnt& p : r.points) low = std::min(low, std::max(0, model.storeyAt(p.Z() + 400.0))), high = std::max(high, std::max(0, model.storeyAt(p.Z() + 400.0)));
      if (storey >= low && storey <= high) return true;
    }
    return false;
  };
  std::vector<double> scales{largest};
  for (const double s : {50.0, 60.0, 100.0, 150.0, 200.0, 300.0})
    if (s > largest + 1e-6) scales.push_back(s);
  for (const double scale : scales) {
    out.clear();
    bool fits = true;
    for (const draw::ViewSpec& plan : floorPlans) {
      const int storey = storeyOf(plan);
      if (!has(storey)) continue;
      AirPlanSheet sheet;
      sheet.name = airPlanTitle(storeyOfPlanTitle(plan.title));
      sheet.scale = scale;
      auto view = lightStoreyPlan(document, plan, sheet.name, scale);
      if (!view) continue;
      sheet.view = std::move(*view);
      addAir(document, model, storey, devices, runs, sheet.view, scale);
      if (paper != "auto") {
        draw::SheetSpec on;
        on.scale = scale;
        on.paper = paper;
        on.title.drawing = sheet.name;
        const auto laid = draw::layoutSheetWithTables(sheet.view, {}, on);
        fits = laid && !laid->overflows;
      }
      out.push_back(std::move(sheet));
      if (!fits) break;
    }
    if (fits) break;
  }
  return out;
}

void withoutAirRows(draw::Table& equipment) {
  const std::size_t before = equipment.rows.size();
  equipment.rows.erase(std::remove_if(equipment.rows.begin(), equipment.rows.end(), [](const auto& r) { return !r.empty() && r[0] == kGuardRow; }), equipment.rows.end());
  if (equipment.rows.size() != before) equipment.notes.insert(equipment.notes.begin(), std::string("換気の外の口の雨水・虫よけは「") + kAirTableTitle + "」。");
}
}  // namespace sbr::doc
