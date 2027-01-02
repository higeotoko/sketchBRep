// The construction set's 建具の姿図 (JoineryElevations.h).
#include "sbr/doc/JoineryElevations.h"

#include <algorithm>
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

const std::string kOpen = "未入力";
// mm on paper
constexpr double kWords = 2.5, kTitle = 3.5, kLine = 4.0, kTier = 6.0, kBetween = 8.0, kLeast = 56.0;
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
  if (!host) return {};
  const auto stored = host->attributes.find("opening_fittings");
  if (stored == host->attributes.end()) return {};
  const json all = json::parse(stored->second, nullptr, false);
  if (!all.is_object()) return {};
  const auto it = all.find(o.openingId);
  return it != all.end() && it->is_object() ? *it : json();
}
// The rooms on the side it was cut from and on the other.
std::pair<const LightRoom*, const LightRoom*> roomsBy(const LightModel& model, const OpeningRow& o) {
  gp_Pnt p = o.center;
  p.SetZ(std::max(o.bottom, o.storeyZ()) + 100.0);
  const gp_Vec n(o.normal);
  return {model.roomAt(p.Translated(n * 150.0)), model.roomAt(p.Translated(n * -(o.depth + 150.0)))};
}

struct Cell {
  std::string mark;
  std::vector<Item> items;  // 0, 0: its upper left corner
  std::vector<draw::DimensionMark> dims;
  double width = 0, height = 0;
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

Cell cellOf(const Document& document, const LightModel& model, const Mark& m, double sp, double zoneLow, double zoneTop) {
  Cell c;
  const OpeningTypeRow& t = *m.type;
  const OpeningRow& first = *m.rows.front();
  const json f = fittingOf(document, first);
  c.mark = t.mark;
  const bool sillDrawn = t.sills.size() == 1 && first.sill <= kSillDrawn;
  const double z0 = sillDrawn ? first.sill : 0.0;
  const bool raked = first.shape().raked();  // lane slopewin1: a height at each side
  // Lane fitout1: the handles' height, drawn when it is the same on all of them.
  const bool handled = !first.handleHeight.empty() && std::all_of(m.rows.begin(), m.rows.end(), [&](const OpeningRow* o) { return o->handleHeight == first.handleHeight; });
  const double handle = handled ? std::atof(first.handleHeight.c_str()) : 0.0;
  const bool leftTier = raked || (handled && sillDrawn && handle > z0 && handle < z0 + t.height);
  c.width = std::max(kLeast * sp, t.width + ((leftTier ? 3 : 2) * kTier + 6.0) * sp);

  std::map<std::string, int> ways;
  std::vector<std::string> rooms, products, glass, fires;
  std::set<std::string> uValues;
  int panels = 0, noProduct = 0;
  const OpeningSwing swing(document);
  for (const OpeningRow* o : m.rows) {
    if (const std::string way = wayOf(fittingOf(document, *o), *o, swing.roomAtFace(o->host, o->openingId)); !way.empty()) ++ways[way];
    const auto [front, back] = roomsBy(model, *o);
    if (front && back) once(rooms, front->name + "―" + back->name);
    else if (front || back) once(rooms, (front ? front : back)->name);
    const std::string product = joineryProduct(document, *o);
    for (const OpeningSash& s : openingSashes(document, o->host)) {
      if (s.openingId != o->openingId) continue;
      if (const SashProduct* p = sashProduct(s.choice.product); p && o == &first) panels = p->panels;
    }
    product.empty() ? static_cast<void>(++noProduct) : once(products, product);
    once(glass, o->glass);
    once(fires, o->fireSpec.empty() ? std::string() : o->fireSpec + (o->fireCertification.empty() ? "" : "（" + o->fireCertification + "）"));
    if (o->uValue >= 0) {
      char u[24];
      std::snprintf(u, sizeof u, "%.2f", o->uValue);
      uValues.insert(u);
    }
  }

  // The heading, the front under it, the words under that.
  const double head = 7.0 * sp;
  Pen2 page{c.items, 0, 0};
  const std::string kind = t.fitting.empty() ? std::string(t.kind == "door" ? "扉" : "窓") : t.fitting;
  page.word(0, -2.5 * sp, t.mark, kTitle, 0);
  page.word(wordsWidth(t.mark + "　", kTitle) * sp, -2.6 * sp, kind + "　" + std::to_string(t.count) + " か所", kWords, 0);
  page.line(0, -5.0 * sp, c.width, -5.0 * sp, 0, Pen::Text);
  const double left = (leftTier ? kTier * sp : 0.0) + std::max(2.0 * sp, (c.width - (leftTier ? 3 : 2) * kTier * sp - t.width) / 2), floor = -head - zoneTop;
  Pen2 at{c.items, left, floor};
  drawLeaves(at, document, f, first, panels, z0, sp);
  const auto up = [&](double za, double zb, double tier) {
    c.dims.push_back({gp_Pnt2d(left + t.width, floor + za), gp_Pnt2d(left + t.width, floor + zb), gp_Vec2d(tier * sp, 0), mm(zb - za)});
  };
  if (!raked) up(z0, z0 + t.height, kTier);
  else {
    if (first.shape().rightHeight() > 1.0) up(z0, z0 + first.shape().rightHeight(), kTier);
    if (const double l = first.shape().leftHeight(); l > 1.0)
      c.dims.push_back({gp_Pnt2d(left, floor + z0), gp_Pnt2d(left, floor + z0 + l), gp_Vec2d(-kTier * sp, 0), mm(l)});
  }
  if (sillDrawn) {
    Item& fl = at.line(-2.0 * sp, 0, t.width + 2.0 * sp, 0, 0.35);
    fl.legend = "床の線（その階の FL）";
    if (std::abs(z0) > 0.5) up(std::min(0.0, z0), std::max(0.0, z0), z0 < 0 ? 2 * kTier : kTier);  // a door set under the floor: beside its own height
  }
  if (leftTier && !raked) {
    Item& line = at.line(0, handle, t.width, handle, 0, Pen::Hidden);
    line.dash = 1;
    line.legend = "引手・取っ手の高さ（床から）";
    c.dims.push_back({gp_Pnt2d(left, floor), gp_Pnt2d(left, floor + handle), gp_Vec2d(-kTier * sp, 0), mm(handle)});
  }
  const double under = std::min(z0, sillDrawn ? 0.0 : z0);
  c.dims.push_back({gp_Pnt2d(left, floor + under), gp_Pnt2d(left + t.width, floor + under), gp_Vec2d(0, -kTier * sp), mm(t.width)});

  std::vector<std::string> said;
  const auto say = [&](const std::string& what, const std::string& words) {
    for (std::string& l : broken(what + "　" + words, c.width / sp)) said.push_back(std::move(l));
  };
  say("室", rooms.empty() ? std::string("（室の外）") : joined(rooms, "、"));
  // Lane codereview4: cut from the face in the room, an outer one is drawn (and its hand said) as seen from inside.
  if (const auto [front, back] = roomsBy(model, first); !t.inner && front && !back) say("見る側", "屋内から（開口を切った面の側）。屋外からは左右が逆");
  if (!ways.empty() && !(ways.size() == 1 && kind.find(ways.begin()->first) != std::string::npos)) {  // not what the heading says already
    std::string w;
    for (const auto& [way, n] : ways) w += (w.empty() ? "" : "、") + way + (ways.size() > 1 ? " " + std::to_string(n) : "");
    say("開き方", w);
  }
  if (const auto sash = draw::openingSash(document, first.host, first.openingId); !sash.why.empty() && !raked) say("要確認", sash.why + "ため、箱の形で描いている");  // lane sashshape3
  if (const std::string cover = f.value("cover", std::string()); !cover.empty()) {  // lane fittings1
    std::string w = "窓シャッター";
    if (cover == "amado") {
      std::map<std::string, int> sides;
      for (const OpeningRow* o : m.rows) {
        const json its = fittingOf(document, *o);
        const std::string side = its.value("cover_side", std::string("right"));
        ++sides[side == "left" ? "戸袋 左" : side == "both" ? "戸袋 両側" : "戸袋 右"];
      }
      w = "雨戸・";
      for (const auto& [side, n] : sides) w += (w.size() > std::string("雨戸・").size() ? "、" : "") + side + (sides.size() > 1 ? " " + std::to_string(n) : "");
      w += "（屋外から見て）";
    }
    const bool given = cover == "amado" ? f.contains("case_width") && f.contains("case_depth") : f.contains("case_height") && f.contains("case_depth");
    say("外に付く物", w + (given ? "" : cover == "amado" ? "。戸袋の寸法は未入力" : "。ケースの寸法は未入力"));
  }
  if (f.value("type", std::string()) == "shutter" && !(f.contains("case_height") && f.contains("case_depth"))) say("ケース", "寸法は未入力");
  if (raked) say("形", "上の辺が傾く（この形の製品があるか、開けられるかは製品で確かめる。未評価）");  // lane slopewin1
  if (!sillDrawn) {
    std::vector<std::string> sills;
    for (const double s : t.sills) sills.push_back(mm(s));
    say("腰高", joined(sills));
  }
  say("品番", products.empty() ? kOpen : joined(products) + (noProduct ? "・" + kOpen + " " + std::to_string(noProduct) : ""));
  if (!t.inner) {
    say("ガラス", glass.empty() ? (first.noDaylight.empty() ? kOpen : std::string("なし（扉）")) : joined(glass));
    if (!uValues.empty()) say("熱貫流率", joined({uValues.begin(), uValues.end()}) + " W/(m2K)");
    if (!fires.empty()) say("防火設備", joined(fires));
  }
  // Lane refcompare5: for the order, as a person gave them.
  const JoinerySpecWords spec = joinerySpecWords(m.rows);
  for (const auto& [item, words] : spec.given) say(item, words);
  if (!spec.open.empty()) say(kOpen, joined(spec.open));
  if (t.mixed) say("要確認", "大きさ・建具・品番・防火設備の違う開口が混ざっている。姿は最初の物");
  double y = floor + zoneLow - (kTier + 5.0) * sp;
  for (const std::string& l : said) page.word(0, y, l, kWords, 0), y -= kLine * sp;
  c.height = -y;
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

std::vector<JoineryElevationSheet> joineryElevationSheets(const Document& document, const std::string& paper) {
  std::vector<JoineryElevationSheet> out;
  const OpeningSchedule schedule = openingSchedule(document);
  std::vector<Mark> marks;
  std::vector<std::string> bare;  // no fitting: nothing to draw
  for (const OpeningTypeRow& t : schedule.types) {
    if (t.kind == "opening") {
      once(bare, t.mark);
      continue;
    }
    Mark m{&t, {}};
    for (const OpeningRow& o : schedule.rows)
      if (o.mark == t.mark && o.kind == t.kind) m.rows.push_back(&o);
    if (!m.rows.empty()) marks.push_back(std::move(m));
  }
  if (marks.empty()) return out;
  const PaperSize* size = &kPapers[1];
  for (const PaperSize& p : kPapers)
    if (paper == p.name) size = &p;
  const LightModel model = lightModel(document);
  // One height for every front, so that the floor's lines and the heads stand in a row.
  double low = 0, top = 0, widest = 0;
  for (const Mark& m : marks) {
    const double sill = m.type->sills.size() == 1 && m.rows.front()->sill <= kSillDrawn ? m.rows.front()->sill : 0.0;
    low = std::min(low, sill), top = std::max(top, sill + m.type->height), widest = std::max(widest, m.type->width);
  }
  const double sp = widest > (size->width - 20.0) * 50.0 || top - low > (size->height - 50.0) * 50.0 ? 100.0 : 50.0;
  std::vector<Cell> cells;
  for (const Mark& m : marks) cells.push_back(cellOf(document, model, m, sp, low, top));

  double room = size->height;
  for (int tries = 0; tries < 5; ++tries, room *= 0.9) {
    out.clear();
    // Whole rows: the cells of a row, then its height.
    std::size_t next = 0;
    double y = 0;
    while (next < cells.size()) {
      std::size_t end = next;
      double x = 0, high = 0;
      while (end < cells.size() && (end == next || x + cells[end].width <= size->width * sp)) x += cells[end].width + kBetween * sp, high = std::max(high, cells[end].height), ++end;
      if (out.empty() || (y > 0 && y + high > room * sp)) {
        out.emplace_back();
        out.back().scale = sp;
        y = 0;
      }
      JoineryElevationSheet& on = out.back();
      x = 0;
      for (; next < end; ++next) {
        const auto shift = [&](gp_Pnt2d& p) { p.SetCoord(p.X() + x, p.Y() - y); };
        for (Item i : cells[next].items) {
          for (gp_Pnt2d& p : i.points) shift(p);
          on.view.items.push_back(std::move(i));
        }
        for (draw::DimensionMark d : cells[next].dims) shift(d.a), shift(d.b), on.view.dimensions.push_back(std::move(d));
        on.marks.push_back(cells[next].mark);
        ++on.view.objects;
        x += cells[next].width + kBetween * sp;
      }
      y += high + 4.0 * sp;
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
      v.calculationNotes = {"符号は建具表・建具キープランと同じ。外の建具は屋外から（「見る側　屋内から」と書いた物は屋内から）、内の建具は「室」に先に書いた室から見た姿。寸法は開口の幅と高さ、床からの腰高（mm）。",
                            "斜めの線：線の集まる側が吊元。矢印：引く向き。枠・框の太さは目安の描き方で、製品の寸法ではない。",
                            "材質・仕上げ・金物・網戸は、人が入れた事だけ（製品からは決めない）。「未入力」に並ぶ項目は、頼む前に建具ごとに決める。"};
      draw::SheetSpec spec;
      spec.scale = sp;
      spec.paper = size->name;
      spec.title.drawing = s.name;
      const auto laid = draw::layoutSheetWithTables(v, {}, spec);
      fits = fits && laid && !laid->overflows;
    }
    if (fits) break;
  }
  if (!bare.empty()) out.back().view.calculationNotes.push_back("建具の無い開口は描いていない：" + joined(bare) + "。");
  if (out.size() > 1)
    for (std::size_t k = 1; k < out.size(); ++k) out[k].name = out[k].view.spec.title = std::string(kJoineryElevationTitle) + " " + std::to_string(k + 1);
  return out;
}
}  // namespace sbr::doc
