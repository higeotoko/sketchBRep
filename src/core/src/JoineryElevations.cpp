// The 建具表 as a grid of the fittings' fronts (JoineryElevations.h).
#include "sbr/doc/JoineryElevations.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/OpeningSymbols.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/OpeningSwing.h"  // lane drawreview6
#include "sbr/doc/SashCatalog.h"
#include "sbr/doc/SashSolids.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;
using nlohmann::json;

const std::string kOpen = "未入力", kUndecided = "未定";
// mm on paper
constexpr double kWords = 2.5, kTitle = 3.5, kTier = 6.0;
constexpr double kFrame = 30.0;      // the frame's face, as the 3D view and the elevations draw it
constexpr double kSillDrawn = 2000;  // a sill higher than this is said, not drawn

std::string mm(double v) {
  std::string d = std::to_string(std::llround(std::abs(v)));
  for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return (std::llround(v) < 0 ? "-" : "") + d;
}
double wordsWidth(const std::string& text, double height) {
  double w = 0;
  for (const unsigned char c : text) w += c >= 0xE0 ? 1.0 : c < 0x80 ? 0.6 : 0.0;
  return w * height;
}
std::vector<std::string> broken(const std::string& text, double width) {  // `width`: mm on paper
  std::vector<std::string> out;
  std::string line;
  for (std::size_t p = 0; p < text.size();) {
    std::size_t next = p + 1;
    while (next < text.size() && (static_cast<unsigned char>(text[next]) & 0xC0) == 0x80) ++next;
    // Lane workset3 (例題E AD3: 「LI」「XIL」): a word or a number of the Latin letters is not cut, unless it is a line long.
    const auto latin = [&](std::size_t at) { return at < text.size() && (std::isalnum(static_cast<unsigned char>(text[at])) || text[at] == '.' || text[at] == '-'); };
    if (latin(p)) {
      std::size_t end = next;
      while (latin(end)) ++end;
      if ((p == 0 || !latin(p - 1)) && wordsWidth(text.substr(p, end - p), kWords) <= width) next = end;
    }
    const std::string piece = text.substr(p, next - p);
    // Lane workset3 (例題H WD3: a line began with 「、」): what closes the word before hangs on its line.
    static const std::set<std::string> closing = {"、", "。", "・", "）", "」", "】", "，", "．", "：", ")", ","};
    if (!line.empty() && !closing.count(piece) && wordsWidth(line + piece, kWords) > width) {
      // (例題E AD3: a line ended with 「（」): what opens the next word goes with it.
      std::string opens;
      for (const char* const o : {"（", "「", "【", "("})
        if (const std::size_t n = std::string(o).size(); line.size() > n && line.compare(line.size() - n, n, o) == 0) opens = o;
      line.resize(line.size() - opens.size());
      out.push_back(line), line = opens;
    }
    line += piece;
    p = next;
  }
  if (!line.empty()) out.push_back(line);
  return out;
}
void once(std::vector<std::string>& to, const std::string& w) {
  if (!w.empty() && std::find(to.begin(), to.end(), w) == to.end()) to.push_back(w);
}
std::string joined(const std::vector<std::string>& of, const char* by = "・") {
  std::string w;
  for (const std::string& o : of) w += (w.empty() ? "" : by) + o;
  return w;
}

struct Mark {
  const OpeningTypeRow* type = nullptr;
  std::vector<const OpeningRow*> rows;
};
json fittingOf(const Document& document, const OpeningRow& o) {
  const Object* host = document.find(o.host);
  const json none = json::object();  // never null: what is asked of it has its own default
  if (!host) return none;
  const auto stored = host->attributes.find("opening_fittings");
  if (stored == host->attributes.end()) return none;
  const json all = json::parse(stored->second, nullptr, false);
  if (!all.is_object()) return none;
  const auto it = all.find(o.openingId);
  return it != all.end() && it->is_object() ? *it : none;
}
// The rooms on the side it was cut from and on the other.
std::pair<const LightRoom*, const LightRoom*> roomsBy(const LightModel& model, const OpeningRow& o) {
  gp_Pnt p = o.center;
  p.SetZ(std::max(o.bottom, o.storeyZ()) + 100.0);
  const gp_Vec n(o.normal);
  return {model.roomAt(p.Translated(n * 150.0)), model.roomAt(p.Translated(n * -(o.depth + 150.0)))};
}

// A mark's frame in the grid: the front in its picture, the words of its lines (`lines`: 「場所」 and what is said, wrapped).
struct Cell {
  std::string mark, heading, count;
  std::vector<Item> items;  // 0, 0: the picture's middle at the floor's line (or the opening's foot)
  std::vector<draw::DimensionMark> dims;
  double left = 0, right = 0, low = 0, top = 0;  // the picture with its dimensions, model mm
  std::vector<std::pair<std::string, std::string>> said;
  std::vector<std::string> open;  // what is not decided: not on the sheet, for the list of what is left
};

struct Pen2 {
  std::vector<Item>& items;
  double left, floor;  // the opening's left edge, the floor's line
  Item& line(double x0, double z0, double x1, double z1, double width = 0, Pen pen = Pen::Visible) {
    Item i;
    i.kind = Item::Kind::Line;
    i.pen = pen;
    i.width = width;
    i.points = {gp_Pnt2d(left + x0, floor + z0), gp_Pnt2d(left + x1, floor + z1)};
    items.push_back(std::move(i));
    return items.back();
  }
  void box(double x0, double z0, double x1, double z1, double width = 0) {
    line(x0, z0, x1, z0, width), line(x1, z0, x1, z1, width), line(x1, z1, x0, z1, width), line(x0, z1, x0, z0, width);
  }
  void word(double x, double z, const std::string& text, double height, int hAlign) {
    Item i;
    i.kind = Item::Kind::Text;
    i.pen = Pen::Text;
    i.points = {gp_Pnt2d(left + x, floor + z)};
    i.text = text;
    i.height = height;
    i.hAlign = hAlign;
    i.vAlign = 1;
    items.push_back(std::move(i));
  }
};

// Lane sashshape2: the front of the sash as its section has it: the leaves, their panes, the 無目 and the light over it, seen from
// the side the opening was cut from; how it opens as below. (`o`'s left edge and foot at 0, z0.)
bool drawSashFront(Pen2& p, const json& f, const OpeningRow& o, const SashSolidsAsk& ask, bool fromRoom, double z0, double sp) {
  const SashFront front = sashFront(ask, fromRoom);
  if (front.parts.empty()) return false;
  const double w = o.width, h = o.height, up = z0 - ask.holeFoot;
  const auto xIn = [&](double x) { return std::clamp(x - ask.holeSide, 0.0, w); };
  const auto zIn = [&](double z) { return std::clamp(up + z, z0, z0 + h); };
  const auto rect = [&](double a0, double a1, double b0, double b1) {
    const double x0 = xIn(a0), x1 = xIn(a1), y0 = zIn(b0), y1 = zIn(b1);
    if (x1 - x0 > 1 && y1 - y0 > 1) p.box(x0, y0, x1, y1);
  };
  const auto sign = [&](double x, double z, double x2, double z2) { p.line(xIn(x), zIn(z), xIn(x2), zIn(z2)).dash = 3; };
  const auto arrow = [&](double x, double mid, double way, double room) {
    const double half = std::min(room * 0.3, 5.0 * sp), head = std::min(half, 1.6 * sp), c = xIn(x), z = zIn(mid);
    p.line(c - way * half, z, c + way * half, z);
    p.line(c + way * half, z, c + way * (half - head), z + head * 0.45);
    p.line(c + way * half, z, c + way * (half - head), z - head * 0.45);
  };
  const auto fix = [&](const SashFront::Part& q) { p.word(xIn((q.x0 + q.x1) / 2), zIn((q.z0 + q.z1) / 2), "FIX", kWords, 1); };
  if (front.bar)
    for (const double z : {front.bar->low, front.bar->high}) p.line(0, zIn(z), w, zIn(z));
  const auto hung = sashLeaves(ask.sash, ask.hingeLeft);
  std::size_t moving = 0, n = 0;
  for (const auto& q : front.parts) moving += q.leaf >= 0 && q.leaf != kSashLight;
  for (const auto& q : front.parts) {
    if (q.leaf >= 0) rect(q.x0, q.x1, q.z0, q.z1);
    if (q.pane()) rect(q.gx0, q.gx1, q.gz0, q.gz1);
    const double mid = (q.z0 + q.z1) / 2, wide = q.x1 - q.x0;
    if (q.leaf == kSashLight) {
      fix(q);
      continue;
    }
    if (q.leaf < 0) {
      if (o.sashWay.rfind("FIX", 0) == 0) fix(q);
      continue;
    }
    const std::size_t at = n++;
    if (ask.sash.way == SashWay::Awning) {
      sign(q.x0, q.z0, (q.x0 + q.x1) / 2, q.z1), sign(q.x1, q.z0, (q.x0 + q.x1) / 2, q.z1);
    } else if (ask.sash.way == SashWay::Sliding) {
      if (const SashSet set = ask.sash.set; set == SashSet::Parting || set == SashSet::Triple || set == SashSet::Pocket) {  // lane sashshape3
        const auto slides = sashSlides(ask.sash);
        const auto l = std::find_if(slides.begin(), slides.end(), [&](const SashSlide& s) { return s.leaf == q.leaf; });
        if (l == slides.end() || !l->slides) {
          fix(q);
        } else {
          double way = f.value("slide", std::string("left")) == "right" ? 1 : -1;  // as said from this side
          if (set == SashSet::Parting) way = (l->leaf == 1) == fromRoom ? -1 : 1;
          if (set == SashSet::Triple && ask.sash.active == SashSide::Middle) way = l->leaf == 1 ? 0 : (l->leaf == 0) == fromRoom ? 1 : -1;
          if (way != 0) arrow((q.x0 + q.x1) / 2, mid, way, wide);
        }
      } else if (ask.sash.set == SashSet::Halves) q.leaf == 0 ? fix(q) : arrow((q.x0 + q.x1) / 2, mid, f.value("slide", std::string("left")) == "right" ? 1 : -1, wide);
      else if (moving == 2) arrow((q.x0 + q.x1) / 2, mid, at == 0 ? 1 : -1, wide);
      else if (at == 1 || at == 2) arrow((q.x0 + q.x1) / 2, mid, at == 1 ? -1 : 1, wide);
    } else if (!hung.empty() && static_cast<std::size_t>(q.leaf) < hung.size()) {
      const bool left = (hung[static_cast<std::size_t>(q.leaf)].hinge == SashSide::Low) == fromRoom;  // hung on this side's left
      if (ask.sash.set == SashSet::Folding) {
        if (hung[static_cast<std::size_t>(q.leaf)].grip >= 0) {  // the free one of its leaves: the way they gather
          int with = 0;
          for (const auto& l : hung) with += l.hinge == hung[static_cast<std::size_t>(q.leaf)].hinge;
          arrow(left ? q.x1 - wide * with / 2 : q.x0 + wide * with / 2, mid, left ? -1 : 1, wide * with);
        }
      } else {
        const double hinge = left ? q.x0 : q.x1, free = left ? q.x1 : q.x0;
        sign(free, q.z0, hinge, mid), sign(free, q.z1, hinge, mid);
      }
    }
  }
  return true;
}
// The leaves and the way they open, seen from the side the opening was cut from (as OpeningSymbols.cpp has left and right).
void drawLeaves(Pen2& p, const Document& document, const json& f, const OpeningRow& o, int panels, double z0, double sp) {
  const std::string type = f.value("type", std::string("none"));
  const double w = o.width, h = o.height, z1 = z0 + h;
  const bool door = o.kind == "door";
  if (o.shape().raked()) {  // lane slopewin1: its outline and the frame's inner line; how it opens in this shape is the product's
    const auto draw = [&](const std::vector<std::pair<double, double>>& points, double pen) {
      for (std::size_t i = 0; i < points.size(); ++i) {
        const auto& [s, z] = points[i];
        const auto& [s2, z2] = points[(i + 1) % points.size()];
        pen > 0 ? p.line(s, z0 + z, s2, z0 + z2, pen) : p.line(s, z0 + z, s2, z0 + z2);
      }
    };
    draw(o.shape().outline(), 0.35);
    if (type == "none") return;
    draw(o.shape().outline(kFrame, door ? 0.0 : kFrame), 0);
    const double middle = o.shape().topAt(w / 2) - kFrame;
    if (type == "sliding_double" || type == "sliding_bi" || type == "swing_double") p.line(w / 2, z0 + (door ? 0.0 : kFrame), w / 2, z0 + middle);
    else if (type == "window" && o.sashWay.rfind("FIX", 0) == 0) p.word(w / 2, z0 + middle / 2, "FIX", kWords, 1);
    return;
  }
  p.box(0, z0, w, z1, 0.35);
  if (type == "none" || w < 4 * kFrame || h < 4 * kFrame) return;
  // Lane sashshape2: of an outer wall's window or door the front of the very sash the 3D shows.
  if (const draw::SashAsked asked = draw::openingSash(document, o.host, o.openingId)) {
    if (drawSashFront(p, f, o, *asked.ask, asked.fromRoom, z0, sp)) return;
  }
  const double x0 = kFrame, x1 = w - kFrame, b = door && o.sill < 1.0 ? z0 : z0 + kFrame;
  double t = z1 - kFrame;
  p.line(x0, b, x0, t), p.line(x1, b, x1, t), p.line(x0, t, x1, t);
  if (b > z0) p.line(x0, b, x1, b);
  if (const double transom = f.value("transom", 0.0); transom > 0 && transom < t - b - 600.0) {
    const double bar = t - transom;
    p.line(x0, bar, x1, bar), p.line(x0, bar - kFrame, x1, bar - kFrame);
    p.word(w / 2, (bar + t) / 2, "FIX", kWords, 1);
    t = bar - kFrame;
  }
  const double mid = (b + t) / 2;
  // The lines of a hung leaf meet at the side it hangs on.
  // (lane marks1: dashed, as a sign of how it opens and not an edge)
  const auto sign = [&](double x, double z, double x2, double z2) { p.line(x, z, x2, z2).dash = 3; };
  const auto hung = [&](double free, double hinge) { sign(free, b, hinge, mid), sign(free, t, hinge, mid); };
  const auto arrow = [&](double x, double way, double room) {
    const double half = std::min(room * 0.3, 5.0 * sp), head = std::min(half, 1.6 * sp);
    p.line(x - way * half, mid, x + way * half, mid);
    p.line(x + way * half, mid, x + way * (half - head), mid + head * 0.45);
    p.line(x + way * half, mid, x + way * (half - head), mid - head * 0.45);
  };
  const bool outward = f.value("swing", std::string("in")) == "out";
  const bool hingeRight = (f.value("hinge", std::string("left")) == "right") == outward;
  if (type == "swing_single") {
    hingeRight ? hung(x0, x1) : hung(x1, x0);
  } else if (type == "swing_double") {
    p.line(w / 2, b, w / 2, t), hung(w / 2, x0), hung(w / 2, x1);
  } else if (type == "swing_unequal") {
    const double child = std::min(f.value("child", 300.0), w / 2 - 1.0), meet = hingeRight ? child : w - child;
    p.line(meet, b, meet, t), hung(meet, x0), hung(meet, x1);
  } else if (type == "folding" && f.value("fold", std::string()) == "both") {  // lane fittings1
    const int n = sashFolds(w, true);
    for (int k = 1; k < n; ++k) p.line(x0 + (x1 - x0) * k / n, b, x0 + (x1 - x0) * k / n, t);
    arrow(x0 + (x1 - x0) * 0.25, -1, w / 2), arrow(x0 + (x1 - x0) * 0.75, 1, w / 2);
  } else if (type == "shutter") {
    const int n = f.value("form", std::string("roll")) == "overhead" ? 4 : std::max(2, static_cast<int>(std::lround((t - b) / 150.0)));
    for (int k = 1; k < n; ++k) p.line(x0, b + (t - b) * k / n, x1, b + (t - b) * k / n);
    if (n != 4 && b + 60.0 < t) p.line(x0, b + 60.0, x1, b + 60.0, 0.35);  // lane sashshape3: the bottom bar (座板)
  } else if (type == "sliding_pocket") {
    arrow(w / 2, f.value("slide", std::string("left")) == "right" ? 1 : -1, w);
  } else if (type == "sliding_triple") {
    const double each = (x1 - x0) / 3;
    const std::string slide = f.value("slide", std::string("left"));
    p.line(x0 + each, b, x0 + each, t), p.line(x1 - each, b, x1 - each, t);
    if (slide != "left") arrow(x0 + each / 2, 1, each);
    if (slide != "both") arrow(w / 2, slide == "right" ? 1 : -1, each);
    if (slide != "right") arrow(x1 - each / 2, -1, each);
  } else if (type == "hatch") {
    p.line(x0, b, x1, t), p.line(x0, t, x1, b);
  } else if (type == "folding") {
    const int n = sashFolds(w, false);
    for (int k = 1; k < n; ++k) p.line(x0 + (x1 - x0) * k / n, b, x0 + (x1 - x0) * k / n, t);
    arrow(w / 2, f.value("fold", std::string("left")) == "right" ? 1 : -1, w);
  } else if (type == "sliding_single") {
    arrow(w / 2, f.value("slide", std::string("left")) == "right" ? 1 : -1, w);
  } else if (type == "sliding_double") {
    const int n = panels == 4 ? 4 : 2;
    const double each = (x1 - x0) / n;
    for (int k = 1; k < n; ++k) p.line(x0 + k * each, b, x0 + k * each, t);
    if (n == 2) arrow(x0 + each / 2, 1, each), arrow(x1 - each / 2, -1, each);
    else arrow(x0 + 1.5 * each, -1, each), arrow(x0 + 2.5 * each, 1, each);
  } else if (type == "sliding_bi") {
    p.line(w / 2, b, w / 2, t), arrow((x0 + w / 2) / 2, -1, w / 2), arrow((x1 + w / 2) / 2, 1, w / 2);
  } else if (type == "projected") {
    if (f.value("pivot", std::string("vertical")) == "horizontal") sign(x0, b, w / 2, t), sign(x1, b, w / 2, t);
    else f.value("hinge", std::string("left")) == "right" ? hung(x0, x1) : hung(x1, x0);
  } else if (type == "window" && o.sashWay.rfind("FIX", 0) == 0) {
    p.word(w / 2, mid, "FIX", kWords, 1);
  }
}

}  // namespace
std::vector<Item> joineryFront(const Document& document, const OpeningRow& row, double scale) {
  std::vector<Item> out;
  Pen2 pen{out, 0, 0};
  int panels = 0;
  for (const OpeningSash& s : openingSashes(document, row.host))
    if (s.openingId == row.openingId)
      if (const SashProduct* p = sashProduct(s.choice.product)) panels = p->panels;
  drawLeaves(pen, document, fittingOf(document, row), row, panels, 0, scale);
  return out;
}
namespace {
// The way it opens, in words: what the hand of a door is, the catalogue's way of a window.
// Lane drawreview6 (例題E〜N 建具の姿図「外開き」の下に「内開き」): 内開き・外開き seen from the room it is for, as the heading and the
// 建具表 say it (`roomAtFace`: OpeningSwing.h), not from the face it was cut from.
std::string wayOf(const json& f, const OpeningRow& o, bool roomAtFace) {
  const std::string type = f.value("type", std::string("none"));
  for (const draw::FittingChoice& c : draw::fittingWays(type)) {
    const json way = json::parse(c.fitting, nullptr, false);
    if (way.is_object() && std::all_of(way.items().begin(), way.items().end(), [&](const auto& kv) { return f.contains(kv.key()) && f.at(kv.key()) == kv.value(); }))
      return f.contains("swing") ? swingWords(c.label, roomAtFace) : c.label;
  }
  if (type == "window") return o.sashWay.empty() ? kOpen : o.sashWay.substr(0, o.sashWay.find("（製品"));
  return {};
}

// Lane plainplan1: one frame of the 建具表: the front with its sizes, and what the order needs under it.
Cell cellOf(const Document& document, const LightModel& model, const Mark& m, double sp, bool work) {
  Cell c;
  const OpeningTypeRow& t = *m.type;
  const OpeningRow& first = *m.rows.front();
  const json f = fittingOf(document, first);
  c.mark = t.mark;
  c.count = std::to_string(t.count) + " か所";
  c.heading = t.kind == "opening" ? std::string("未定") : t.fitting.empty() ? std::string(t.kind == "door" ? "扉" : "窓") : t.fitting;
  for (const std::string bare : {"吊元・", "引く"})  // of both hands: 「片開き 内開き（勝手違いあり）」
    if (const auto at = c.heading.find(" " + bare); at != std::string::npos) c.heading.erase(at + 1, bare.size());
  if (const auto at = c.heading.find(" （"); at != std::string::npos) c.heading.erase(at, 1);
  if (t.floorWindow) c.heading += "（掃出し）";
  const bool sillDrawn = t.sills.size() == 1 && first.sill <= kSillDrawn;
  const double z0 = sillDrawn ? first.sill : 0.0, half = t.width / 2;
  const bool raked = first.shape().raked();  // lane slopewin1: a height at each side

  std::vector<std::string> rooms, products, glass, fires;
  std::set<std::string> uValues;
  std::map<std::string, int> ways;
  const OpeningSwing swing(document);
  int panels = 0, noProduct = 0;
  for (const OpeningRow* o : m.rows) {
    if (const std::string way = wayOf(fittingOf(document, *o), *o, swing.roomAtFace(o->host, o->openingId)); !way.empty()) ++ways[way];
    const auto [front, back] = roomsBy(model, *o);
    if (front && back) once(rooms, front->name + "―" + back->name);
    else if (front || back) once(rooms, (front ? front : back)->name);
    const std::string product = joineryProduct(document, *o);
    if (o == &first)
      for (const OpeningSash& s : openingSashes(document, o->host))
        if (s.openingId == o->openingId)
          if (const SashProduct* p = sashProduct(s.choice.product)) panels = p->panels;
    product.empty() ? static_cast<void>(++noProduct) : once(products, product);
    once(glass, o->glass);
    once(fires, o->fireSpec.empty() ? std::string() : o->fireSpec + (o->fireCertification.empty() ? "" : "（" + o->fireCertification + "）"));
    if (o->uValue >= 0) {
      char u[24];
      std::snprintf(u, sizeof u, "%.2f", o->uValue);
      uValues.insert(u);
    }
  }

  // An outer one as seen from outside: cut from the face in the room, its front is turned over. Not one with a hand (左吊元,
  // 左へ引く): its words are from the face it was cut from, on every sheet, so it is drawn from there too and says so.
  const auto [front, back] = roomsBy(model, first);
  const bool cutFromInside = !t.inner && front && !back;
  const bool handed = t.fitting.find("左") != std::string::npos || t.fitting.find("右") != std::string::npos || t.fitting.find("勝手違い") != std::string::npos;
  const bool turned = cutFromInside && !handed, fromInside = cutFromInside && handed;
  {
    std::vector<Item> drawn;
    Pen2 at{drawn, 0, 0};
    drawLeaves(at, document, f, first, panels, z0, sp);
    for (Item& i : drawn) {
      for (gp_Pnt2d& p : i.points) p.SetX(turned ? half - p.X() : p.X() - half);
      if (turned && i.kind == Item::Kind::Text) i.hAlign = i.hAlign == 1 ? 1 : 2 - i.hAlign;
      c.items.push_back(std::move(i));
    }
  }
  const auto up = [&](double za, double zb, double side, double tier) {
    c.dims.push_back({gp_Pnt2d(side * half, za), gp_Pnt2d(side * half, zb), gp_Vec2d(side * tier * sp, 0), mm(zb - za)});
  };
  // Lane fitout1: the handles' height, drawn when it is the same on all of them.
  const bool handled = work && !raked && sillDrawn && !first.handleHeight.empty() && std::all_of(m.rows.begin(), m.rows.end(), [&](const OpeningRow* o) { return o->handleHeight == first.handleHeight; });
  const double handle = handled ? std::atof(first.handleHeight.c_str()) : 0.0;
  bool leftTier = false;
  if (handled && handle > z0 && handle < z0 + t.height) {
    Item line;
    line.kind = Item::Kind::Line;
    line.pen = Pen::Hidden;
    line.dash = 1;
    line.legend = "引手・取っ手の高さ（床から）";
    line.points = {gp_Pnt2d(-half, handle), gp_Pnt2d(half, handle)};
    c.items.push_back(std::move(line));
    up(0.0, handle, -1, kTier), leftTier = true;
  }
  if (!raked) up(z0, z0 + t.height, 1, kTier);
  else {
    const double l = turned ? first.shape().rightHeight() : first.shape().leftHeight(), r = turned ? first.shape().leftHeight() : first.shape().rightHeight();
    if (r > 1.0) up(z0, z0 + r, 1, kTier);
    if (l > 1.0) up(z0, z0 + l, -1, kTier), leftTier = true;
  }
  if (sillDrawn) {
    Item fl;
    fl.kind = Item::Kind::Line;
    fl.pen = Pen::Visible;
    fl.width = 0.35;
    fl.points = {gp_Pnt2d(-half - 2.0 * sp, 0), gp_Pnt2d(half + 2.0 * sp, 0)};
    c.items.push_back(std::move(fl));
    if (std::abs(z0) > 0.5) up(std::min(0.0, z0), std::max(0.0, z0), 1, z0 < 0 ? 2 * kTier : kTier);
  }
  const double under = std::min(z0, 0.0);
  c.dims.push_back({gp_Pnt2d(-half, under), gp_Pnt2d(half, under), gp_Vec2d(0, -kTier * sp), mm(t.width)});
  c.left = half + ((leftTier ? kTier : 0.0) + 3.0) * sp;
  c.right = half + ((z0 < -0.5 ? 2 : 1) * kTier + 3.0) * sp;
  c.low = under - (kTier + 2.0) * sp;
  c.top = z0 + t.height + 2.0 * sp;

  const auto say = [&](const std::string& what, const std::string& words) { c.said.push_back({what, words}); };
  {
    std::string size = "W " + mm(t.width) + " × H " + (raked ? t.shape().heightWords() : mm(t.height));
    if (!sillDrawn) {
      std::vector<std::string> sills;
      for (const double s : t.sills) sills.push_back(mm(s));
      size += "　腰高 " + joined(sills);
    }
    say("寸法", size);
  }
  if (!ways.empty() && !(ways.size() == 1 && c.heading.find(ways.begin()->first) != std::string::npos)) {  // not what the heading says already
    std::string w;
    for (const auto& [way, n] : ways) w += (w.empty() ? "" : "、") + way + (ways.size() > 1 ? " " + std::to_string(n) : "");
    say("開き方", w);
  }
  say("場所", (rooms.empty() ? std::string("屋外") : joined(rooms, "、")) + (fromInside ? "（姿図は屋内から）" : ""));
  if (!t.inner) {
    const bool solid = glass.empty() && !first.noDaylight.empty();
    std::string g = solid ? std::string("なし") : glass.empty() ? kUndecided : joined(glass);
    if (work && !uValues.empty()) g += "　U " + joined({uValues.begin(), uValues.end()});
    say("ガラス", g);
    if (glass.empty() && !solid) c.open.push_back("ガラス");
    say("防火", fires.empty() ? std::string("―") : joined(fires));
  }
  if (const std::string cover = f.value("cover", std::string()); !cover.empty()) {  // lane fittings1
    std::string w = "窓シャッター";
    if (cover == "amado") {
      std::map<std::string, int> sides;
      for (const OpeningRow* o : m.rows) {
        const std::string side = fittingOf(document, *o).value("cover_side", std::string("right"));
        ++sides[side == "left" ? "戸袋 左" : side == "both" ? "戸袋 両側" : "戸袋 右"];
      }
      w = "雨戸・";
      for (const auto& [side, n] : sides) w += (w.size() > std::string("雨戸・").size() ? "、" : "") + side + (sides.size() > 1 ? " " + std::to_string(n) : "");
    }
    const bool given = cover == "amado" ? f.contains("case_width") && f.contains("case_depth") : f.contains("case_height") && f.contains("case_depth");
    if (!given) c.open.push_back(cover == "amado" ? "戸袋の寸法" : "シャッターのケースの寸法");
    say("外付", w);
  }
  if (f.value("type", std::string()) == "shutter" && !(f.contains("case_height") && f.contains("case_depth"))) c.open.push_back("ケースの寸法");
  if (work) {
    if (!products.empty()) say("品番", joined(products));
    if (noProduct) c.open.push_back(products.empty() ? std::string("品番") : "品番（" + std::to_string(noProduct) + " か所）");
    // Lane refcompare5: for the order, as a person gave them.
    const JoinerySpecWords spec = joinerySpecWords(m.rows);
    std::string words;
    for (const auto& [item, said] : spec.given) words += (words.empty() ? "" : "、") + item + " " + said;
    if (!words.empty()) say("仕様", words);
    for (const std::string& o : spec.open) c.open.push_back(o);
  }
  if (t.kind == "opening") c.open.push_back("建具");
  if (const auto sash = draw::openingSash(document, first.host, first.openingId); !sash.why.empty() && !raked) c.open.push_back("姿（" + sash.why + "ため、箱の形で描いた）");  // lane sashshape3
  if (raked) c.open.push_back("上の辺が傾いた形の製品があるか、開けられるか");  // lane slopewin1
  if (t.mixed) c.open.push_back("大きさ・建具・品番・防火設備の違う開口が混ざっている（姿は最初の物）");
  return c;
}

struct PaperSize {
  const char* name;
  double width, height;  // mm for the drawing inside the frame, less the notes and the caption (as FurnishingSheets.cpp)
};
const PaperSize kPapers[] = {{"A4", 251, 98}, {"A3", 374, 193}, {"A2", 548, 316}, {"A1", 795, 490}};
}  // namespace

std::string joineryProduct(const Document& document, const OpeningRow& row) {
  if (!row.product.empty()) return row.product;
  for (const OpeningSash& s : openingSashes(document, row.host))
    if (s.openingId == row.openingId && !s.stale)
      return s.productNo.empty() ? s.label : s.productNo + (s.choice.hand.empty() ? "" : s.choice.hand == "L" ? "（L）" : "（R）");
  return {};
}

std::map<std::string, JoineryWords> joineryWords(const Document& document) {
  std::map<std::string, JoineryWords> out;
  const LightModel model = lightModel(document);
  for (const OpeningRow& o : openingSchedule(document).rows) {
    JoineryWords& w = out[o.mark];
    w.inner = w.inner && o.inner;
    const auto [front, back] = roomsBy(model, o);
    if (front && back) once(w.rooms, front->name + "―" + back->name);
    else if (front || back) once(w.rooms, (front ? front : back)->name);
    once(w.glass, !o.glass.empty() ? o.glass : o.noDaylight.empty() ? std::string() : std::string("なし（扉）"));
  }
  return out;
}

std::string JoinerySpecWords::line() const {
  if (given.empty()) return open.empty() ? std::string("―") : kOpen;
  std::string w;
  for (const auto& [item, words] : given) w += (w.empty() ? "" : "／") + item + " " + words;
  if (!open.empty()) w += "（" + kOpen + "：" + joined(open) + "）";
  return w;
}

JoinerySpecWords joinerySpecWords(const std::vector<const OpeningRow*>& openings) {
  JoinerySpecWords out;
  const auto item = [&](const char* name, std::string OpeningRow::*of, const auto& asked) {
    std::vector<std::pair<std::string, int>> values;
    int without = 0, all = 0;
    for (const OpeningRow* o : openings) {
      std::string v = o->*of;
      if (v.empty()) {
        if (asked(*o)) ++without, ++all;
        continue;
      }
      ++all;
      if (of == &OpeningRow::screen) v = v == "yes" ? "あり" : "なし";
      if (of == &OpeningRow::handleHeight || of == &OpeningRow::clearWidth) v = mm(std::atof(v.c_str()));  // lane fitout1
      if (of == &OpeningRow::handleHeight) v = "床から " + v;
      const auto it = std::find_if(values.begin(), values.end(), [&](const auto& x) { return x.first == v; });
      if (it == values.end()) values.push_back({v, 1});
      else ++it->second;
    }
    if (without) out.open.push_back(name);
    if (values.empty()) return;
    std::string w;
    for (const auto& [v, n] : values) w += (w.empty() ? "" : "、") + v + (n < all ? "（" + std::to_string(n) + " か所）" : "");
    out.given.push_back({name, w});
  };
  const auto always = [](const OpeningRow&) { return true; };
  item("材質", &OpeningRow::material, always);
  item("仕上げ・色", &OpeningRow::finish, always);
  item("金物", &OpeningRow::hardware, always);
  // Lane fitout1: asked of a door a person works by hand; the 有効幅 is only told when it is given.
  const auto door = [](const OpeningRow& o) { return o.kind == "door" && !o.fittingType.empty() && o.fittingType != "none" && o.fittingType != "shutter" && o.fittingType != "hatch"; };
  item("引手の高さ", &OpeningRow::handleHeight, door);
  item("錠", &OpeningRow::lock, door);
  item("有効幅", &OpeningRow::clearWidth, [](const OpeningRow&) { return false; });
  item("網戸", &OpeningRow::screen, [](const OpeningRow& o) {
    return !o.inner && o.sashWay.rfind("FIX", 0) != 0 && (o.kind == "window" || o.fittingType.rfind("sliding", 0) == 0);
  });
  // Lane detailrest3: 枠まわり, asked of a door between rooms (a sash's is its maker's).
  item("枠まわり", &OpeningRow::edges, [](const OpeningRow& o) { return o.inner && o.kind == "door"; });
  item("備考", &OpeningRow::joineryNote, [](const OpeningRow&) { return false; });
  return out;
}

std::map<std::string, JoinerySpecWords> joinerySpecs(const Document& document) {
  std::map<std::string, std::vector<const OpeningRow*>> by;
  const OpeningSchedule schedule = openingSchedule(document);
  for (const OpeningRow& o : schedule.rows)
    if (o.kind != "opening") by[o.mark].push_back(&o);
  std::map<std::string, JoinerySpecWords> out;
  for (const auto& [mark, rows] : by) out[mark] = joinerySpecWords(rows);
  return out;
}

std::vector<JoineryElevationSheet> joineryElevationSheets(const Document& document, const std::string& paper, bool work) {
  std::vector<JoineryElevationSheet> out;
  const OpeningSchedule schedule = openingSchedule(document);
  std::vector<Mark> marks;
  for (const OpeningTypeRow& t : schedule.types) {
    Mark m{&t, {}};
    for (const OpeningRow& o : schedule.rows)
      if (o.mark == t.mark && o.kind == t.kind && !o.forStair) m.rows.push_back(&o);
    // No fitting, and chosen so: nothing to order. One not decided yet has its frame (種類 未定).
    if (t.kind == "opening" && std::all_of(m.rows.begin(), m.rows.end(), [](const OpeningRow* o) { return o->noFitting; })) continue;
    if (!m.rows.empty()) marks.push_back(std::move(m));
  }
  if (marks.empty()) return out;
  const PaperSize* size = &kPapers[1];
  for (const PaperSize& p : kPapers)
    if (paper == p.name) size = &p;
  const LightModel model = lightModel(document);
  double high = 0, widest = 0;
  for (const Mark& m : marks) high = std::max(high, m.type->height), widest = std::max(widest, m.type->width);
  const double sp = widest > (size->width - 20.0) * 50.0 || high > (size->height - 50.0) * 50.0 ? 100.0 : 50.0;
  std::vector<Cell> cells;
  for (const Mark& m : marks) cells.push_back(cellOf(document, model, m, sp, work));

  // The grid, in mm on paper: the frames' least width, the heading's strip, the labels' column, a line of words.
  // (A cell's words are broken 4.5 mm short of it: what closes a word, 「、」, hangs on its line and is to stay off the rule.)
  constexpr double kLeastCell = 70.0, kHead = 7.0, kLabel = 12.0, kRow = 4.4, kThin = 0.13, kThick = 0.25;
  const int columns = std::max(1, static_cast<int>(size->width / kLeastCell));
  const double cellW = size->width / columns;
  struct Placed {
    std::size_t cell;
    int column, span;
  };
  struct Band {
    std::vector<Placed> cells;
    double low = 0, top = 0;            // the pictures', model mm
    std::vector<std::pair<std::string, int>> rows;  // the lines of words: the label, how many lines it takes
    int used = 0;
  };
  static const std::vector<std::string> kRows = {"寸法", "開き方", "場所", "ガラス", "防火", "外付", "品番", "仕様"};
  const auto lines = [&](const Cell& c, const std::string& label, int span) {
    std::vector<std::string> w;
    for (const auto& [what, words] : c.said)
      if (what == label) w = broken(words, span * cellW - kLabel - 4.5);
    return w;
  };
  std::vector<Band> bands;
  for (std::size_t k = 0; k < cells.size(); ++k) {
    const Cell& c = cells[k];
    const int span = std::clamp(static_cast<int>(std::ceil((c.left + c.right) / sp / cellW - 1e-6)), 1, columns);
    if (bands.empty() || bands.back().used + span > columns) bands.emplace_back();
    Band& b = bands.back();
    b.cells.push_back({k, b.used, span});
    b.used += span;
    b.low = std::min(b.low, c.low), b.top = std::max(b.top, c.top);
  }
  for (Band& b : bands)
    for (const std::string& label : kRows) {
      std::size_t most = 0;
      for (const Placed& p : b.cells) most = std::max(most, lines(cells[p.cell], label, p.span).size());
      if (most) b.rows.push_back({label, static_cast<int>(most)});
    }
  const auto wordsHeight = [&](const Band& b) {
    double h = 0;
    for (const auto& row : b.rows) h += row.second * kRow + 0.8;
    return h;
  };
  const auto heightOf = [&](const Band& b) { return kHead + (b.top - b.low) / sp + wordsHeight(b); };

  double room = size->height;
  for (int tries = 0; tries < 6; ++tries, room *= 0.93) {
    out.clear();
    double y = 0;
    for (const Band& b : bands) {
      const double tall = heightOf(b);
      if (out.empty() || (y > 0 && y + tall > room)) {
        out.emplace_back();
        out.back().scale = sp;
        y = 0;
      }
      JoineryElevationSheet& on = out.back();
      Pen2 page{on.view.items, 0, 0};
      const auto line = [&](double x0, double y0, double x1, double y1, double width) { page.line(x0 * sp, -y0 * sp, x1 * sp, -y1 * sp, width, Pen::Text); };
      const double right = b.used * cellW, words = y + tall - wordsHeight(b);
      for (const auto& [x0, y0, x1, y1] : {std::array{0.0, y, right, y}, std::array{0.0, y + tall, right, y + tall}, std::array{0.0, y, 0.0, y + tall}})
        line(x0, y0, x1, y1, kThick);
      line(0, y + kHead, right, y + kHead, kThin);
      double at = words;
      for (const auto& row : b.rows) line(0, at, right, at, kThin), at += row.second * kRow + 0.8;
      for (const Placed& p : b.cells) {
        const Cell& c = cells[p.cell];
        const double x = p.column * cellW, w = p.span * cellW;
        line(x + w, y, x + w, y + tall, kThick);
        // The heading: the mark in its box, the kind, how many.
        const double box = std::max(16.0, wordsWidth(c.mark, kTitle) + 4.0);
        line(x + box, y, x + box, y + kHead, kThin);
        page.word((x + box / 2) * sp, -(y + kHead / 2) * sp, c.mark, kTitle, 1);
        page.word((x + w - 1.5) * sp, -(y + kHead / 2) * sp, c.count, kWords, 2);
        {
          const double wide = w - box - 4.0 - wordsWidth(c.count, kWords);
          const auto kind = broken(c.heading, wide);
          const double step = 3.0;
          for (std::size_t n = 0; n < kind.size() && n < 2; ++n)
            page.word((x + box + 1.5) * sp, -(y + kHead / 2 + (static_cast<double>(n) - (std::min<std::size_t>(kind.size(), 2) - 1) / 2.0) * step) * sp, kind[n], kWords, 0);
        }
        // The front: in the middle of its frame, the floors' lines of a row at one height.
        const double middle = (x + w / 2) * sp + (c.left - c.right) / 2, floor = -(words * sp) - b.low;
        const auto shift = [&](gp_Pnt2d& q) { q.SetCoord(q.X() + middle, q.Y() + floor); };
        for (Item i : c.items) {
          for (gp_Pnt2d& q : i.points) shift(q);
          on.view.items.push_back(std::move(i));
        }
        for (draw::DimensionMark d : c.dims) shift(d.a), shift(d.b), on.view.dimensions.push_back(std::move(d));
        // What is said of it.
        line(x + kLabel, words, x + kLabel, y + tall, kThin);
        double row = words;
        for (const auto& [label, most] : b.rows) {
          auto said = lines(c, label, p.span);
          if (said.empty() && label == "開き方") said = broken(c.heading, p.span * cellW - kLabel - 4.5);  // the heading says it whole
          if (static_cast<int>(said.size()) > most) said.resize(static_cast<std::size_t>(most));
          const double first = row + 0.4 + kRow / 2;
          page.word((x + kLabel / 2) * sp, -first * sp, label, kWords, 1);
          for (std::size_t n = 0; n < said.size(); ++n) page.word((x + kLabel + 1.0) * sp, -(first + static_cast<double>(n) * kRow) * sp, said[n], kWords, 0);
          if (said.empty()) page.word((x + kLabel + 1.0) * sp, -first * sp, "―", kWords, 0);
          row += most * kRow + 0.8;
        }
        on.marks.push_back(c.mark);
        ++on.view.objects;
        if (!c.open.empty()) on.view.leftOutWords.push_back("建具 " + c.mark + "：" + joined(c.open) + "が未入力");
      }
      y += tall;
    }
    bool fits = true;
    for (JoineryElevationSheet& s : out) {
      draw::View& v = s.view;
      v.spec = draw::sectionView(gp_Pnt(0, 0, 0), gp_Dir(0, -1, 0));
      v.spec.paperScale = v.spec.hatchScale = sp;
      v.spec.annotations = v.spec.grid = v.spec.levels = false;
      v.spec.withoutSite = true;
      v.spec.title = s.name = kJoineryElevationTitle;
      double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
      for (const Item& i : v.items)
        for (const gp_Pnt2d& p : i.points) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
      v.minU = x0, v.minV = y0, v.maxU = x1, v.maxV = y1;
      v.calculationNotes = {"姿図は、外部の建具は特記なき限り屋外から、内部の建具は「場所」に先に書いた室から見た図。太い横線は床（FL）。",
                            "破線の斜線は集まる側が吊元、矢印は引く向き。"};
      draw::SheetSpec spec;
      spec.scale = sp;
      spec.paper = size->name;
      spec.title.drawing = s.name;
      const auto laid = draw::layoutSheetWithTables(v, {}, spec);
      fits = fits && laid && !laid->overflows;
    }
    if (fits) break;
  }
  if (out.size() > 1)
    for (std::size_t k = 0; k < out.size(); ++k)
      out[k].name = out[k].view.spec.title = std::string(kJoineryElevationTitle) + "（" + std::to_string(k + 1) + "/" + std::to_string(out.size()) + "）";
  return out;
}
}  // namespace sbr::doc
