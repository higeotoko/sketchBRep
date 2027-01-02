// docs/247: a sheet looked over for what makes it hard to read, as a person checks a drawing
// before it goes out: words on words, lines through words, words off the paper, words too small.
#include "sbr/draw/SheetCheck.h"
#include "sbr/KeptThread.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <exception>
#include <limits>
#include <thread>

namespace sbr::draw {

namespace {

// The words' box in their own frame (x along the text, y up it), on the sheet (real mm).
struct TextBox {
  const Item* item = nullptr;
  gp_Pnt2d origin;
  double c = 1, s = 0;           // direction of the text
  double x0 = 0, x1 = 0, y0 = 0, y1 = 0;  // the box (sheet units), the inside a little shrunk
  double paperHeight = 0;
  gp_Pnt2d toLocal(const gp_Pnt2d& p) const {
    const double dx = p.X() - origin.X(), dy = p.Y() - origin.Y();
    return {dx * c + dy * s, -dx * s + dy * c};
  }
  gp_Pnt2d toSheet(double x, double y) const { return {origin.X() + x * c - y * s, origin.Y() + x * s + y * c}; }
};

// As DrawingSheet's own estimate: a full-width character is the text's height wide, others 0.6 of it.
double widthOf(const std::string& text, double height) {
  double n = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const unsigned char ch = static_cast<unsigned char>(text[i]);
    if ((ch & 0xC0) == 0x80) continue;
    n += ch >= 0xE0 ? 1.0 : 0.6;
  }
  return n * height;
}

TextBox boxOf(const Item& item, double scale, bool inside = true) {
  TextBox b;
  b.item = &item;
  b.origin = item.points.empty() ? gp_Pnt2d() : item.points[0];
  b.c = std::cos(item.angle);
  b.s = std::sin(item.angle);
  b.paperHeight = item.height;
  const double h = item.height * scale, w = widthOf(item.text, h);
  const double left = item.hAlign == 0 ? 0.0 : item.hAlign == 1 ? -w / 2 : -w;
  const double bottom = item.vAlign == 0 ? 0.0 : item.vAlign == 1 ? -h / 2 : -h;
  // The inside: words have air around them; a line touching the box's edge is not through them.
  const double mx = inside ? 0.12 * h : 0.0, my = inside ? 0.18 * h : 0.0;
  b.x0 = left + mx;
  b.x1 = left + w - mx;
  b.y0 = bottom + my;
  b.y1 = bottom + h - my;
  return b;
}

TextBox boxWithGap(const Item& item, double scale, double gap) {
  TextBox box = boxOf(item, scale, false);
  const double margin = gap * scale;
  box.x0 -= margin;
  box.x1 += margin;
  box.y0 -= margin;
  box.y1 += margin;
  return box;
}

// Whether the segment passes through the box's inside (Liang-Barsky in the text's frame).
bool through(const TextBox& b, const gp_Pnt2d& p, const gp_Pnt2d& q) {
  if (b.x1 <= b.x0 || b.y1 <= b.y0) return false;
  const gp_Pnt2d a = b.toLocal(p), e = b.toLocal(q);
  double t0 = 0, t1 = 1;
  const double dx = e.X() - a.X(), dy = e.Y() - a.Y();
  const double ps[4] = {-dx, dx, -dy, dy};
  const double qs[4] = {a.X() - b.x0, b.x1 - a.X(), a.Y() - b.y0, b.y1 - a.Y()};
  for (int i = 0; i < 4; ++i) {
    if (std::abs(ps[i]) < 1e-12) {
      if (qs[i] < 0) return false;
      continue;
    }
    const double t = qs[i] / ps[i];
    if (ps[i] < 0) t0 = std::max(t0, t);
    else t1 = std::min(t1, t);
    if (t0 > t1) return false;
  }
  return t1 - t0 > 1e-9;
}

// Whether two boxes' insides overlap (separating axes of the two rectangles).
bool overlap(const TextBox& a, const TextBox& b) {
  const auto corners = [](const TextBox& t) {
    return std::array<gp_Pnt2d, 4>{t.toSheet(t.x0, t.y0), t.toSheet(t.x1, t.y0), t.toSheet(t.x1, t.y1), t.toSheet(t.x0, t.y1)};
  };
  const auto ca = corners(a), cb = corners(b);
  const auto separated = [](const TextBox& t, const std::array<gp_Pnt2d, 4>& other) {
    double lx = 1e300, hx = -1e300, ly = 1e300, hy = -1e300;
    for (const gp_Pnt2d& p : other) {
      const gp_Pnt2d l = t.toLocal(p);
      lx = std::min(lx, l.X());
      hx = std::max(hx, l.X());
      ly = std::min(ly, l.Y());
      hy = std::max(hy, l.Y());
    }
    return hx <= t.x0 || lx >= t.x1 || hy <= t.y0 || ly >= t.y1;
  };
  return !separated(a, cb) && !separated(b, ca);
}

// docs/364: a fill as small as a mark (● of an anchor bolt: within 5 mm on paper). The large fills (cut areas) are
// left out as before: their outlines are drawn as lines anyway, and counting their many points made placing the
// labels of a drawing set take minutes.
bool markFill(const Item& item, double scale) {
  if (item.kind != Item::Kind::Fill || item.points.size() < 3 || isUnderlay(item)) return false;  // lane ceiling2: a pale one hides nothing
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const auto& p : item.points) {
    x0 = std::min(x0, p.X()); y0 = std::min(y0, p.Y()); x1 = std::max(x1, p.X()); y1 = std::max(y1, p.Y());
  }
  return std::max(x1 - x0, y1 - y0) <= 5.0 * scale;
}

std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> segmentsOf(const Item& item, double scale, bool marks = false) {
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> out;
  if (isFloorPattern(item) && !(marks && item.pen == Pen::Hatch)) return out;  // lane draftfix: an earth floor's pattern is under the words
  if (item.kind == Item::Kind::Line || item.kind == Item::Kind::Polyline || markFill(item, scale)) {
    // docs/364: a mark's fill too (a ● under a word hides it as a line does).
    for (std::size_t i = 0; i + 1 < item.points.size(); ++i) out.emplace_back(item.points[i], item.points[i + 1]);
    if ((item.closed || item.kind == Item::Kind::Fill) && item.points.size() > 2) out.emplace_back(item.points.back(), item.points.front());
  } else if (item.kind == Item::Kind::Arc && item.radius > 0) {
    const int n = std::max(8, static_cast<int>(std::abs(item.sweep) / (3.14159265358979323846 / 16)));
    gp_Pnt2d last(item.centre.X() + item.radius * std::cos(item.start), item.centre.Y() + item.radius * std::sin(item.start));
    for (int i = 1; i <= n; ++i) {
      const double t = item.start + item.sweep * i / n;
      const gp_Pnt2d p(item.centre.X() + item.radius * std::cos(t), item.centre.Y() + item.radius * std::sin(t));
      out.emplace_back(last, p);
      last = p;
    }
  }
  return out;
}

// Lane perf6: what a box of words may reach at all (upright on the sheet, a little wider than it is), so that the lines and
// words nowhere near it are left out before anything is worked out of them: almost all of a sheet's. What is left out could
// not have been through or over it, so the answers are the same.
struct Reach {
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  void add(const gp_Pnt2d& p) { x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y()); }
  bool apartFrom(const Reach& o) const { return o.x1 < x0 || o.x0 > x1 || o.y1 < y0 || o.y0 > y1; }
  bool apartFrom(const gp_Pnt2d& p, const gp_Pnt2d& q) const {
    return (p.X() < x0 && q.X() < x0) || (p.X() > x1 && q.X() > x1) || (p.Y() < y0 && q.Y() < y0) || (p.Y() > y1 && q.Y() > y1);
  }
};
Reach reachOf(const TextBox& b) {
  Reach r;
  for (const gp_Pnt2d& p : {b.toSheet(b.x0, b.y0), b.toSheet(b.x1, b.y0), b.toSheet(b.x1, b.y1), b.toSheet(b.x0, b.y1)}) r.add(p);
  const double air = 1e-3 + 1e-9 * (std::abs(r.x0) + std::abs(r.x1) + std::abs(r.y0) + std::abs(r.y1));
  r.x0 -= air, r.y0 -= air, r.x1 += air, r.y1 += air;
  return r;
}
// Of words, without their angle: they are within their width and height of their point.
Reach reachOfWords(const Item& item, double scale) {
  const double away = (static_cast<double>(item.text.size()) + 2.0) * std::abs(item.height * scale);
  Reach r;
  r.x0 = item.points[0].X() - away, r.x1 = item.points[0].X() + away;
  r.y0 = item.points[0].Y() - away, r.y1 = item.points[0].Y() + away;
  return r;
}
// Of the lines segmentsOf gives (or more).
Reach reachOfLines(const Item& item) {
  Reach r;
  if (item.kind == Item::Kind::Arc) {
    if (item.radius > 0) {
      const double around = item.radius * (1 + 1e-9);
      r.x0 = item.centre.X() - around, r.x1 = item.centre.X() + around;
      r.y0 = item.centre.Y() - around, r.y1 = item.centre.Y() + around;
    }
  } else if (item.kind != Item::Kind::Text) {
    for (const gp_Pnt2d& p : item.points) r.add(p);
  }
  return r;
}
// Whether one of the item's lines passes through the box (`reach`: reachOf(box)).
bool linesThrough(const TextBox& box, const Reach& reach, const Item& item, double scale) {
  if (item.kind == Item::Kind::Line || item.kind == Item::Kind::Polyline) {
    if (item.points.size() < 2 || isFloorPattern(item)) return false;
    const auto hit = [&](const gp_Pnt2d& p, const gp_Pnt2d& q) { return !reach.apartFrom(p, q) && through(box, p, q); };
    for (std::size_t i = 0; i + 1 < item.points.size(); ++i)
      if (hit(item.points[i], item.points[i + 1])) return true;
    return item.closed && item.points.size() > 2 && hit(item.points.back(), item.points.front());
  }
  if (item.kind != Item::Kind::Fill && item.kind != Item::Kind::Arc) return false;
  if (reach.apartFrom(reachOfLines(item))) return false;
  for (const auto& [p, q] : segmentsOf(item, scale))
    if (through(box, p, q)) return true;
  return false;
}

gp_Pnt2d onPaper(const gp_Pnt2d& p, double scale) { return {p.X() / scale, p.Y() / scale}; }

}  // namespace

bool textIsClear(const Item& label, const std::vector<Item>& items, double scale, double gap) {
  const TextBox area = boxWithGap(label, scale, gap);
  const Reach reach = reachOf(area);
  for (const Item& item : items) {
    if (item.kind == Item::Kind::Text) {
      if (!item.text.empty() && !item.points.empty() && !reach.apartFrom(reachOfWords(item, scale)) &&
          overlap(area, boxOf(item, scale, false)))
        return false;
    } else if (linesThrough(area, reach, item, scale)) {
      return false;
    }
  }
  return true;
}

bool textFitsInside(const Item& label, const std::vector<gp_Pnt2d>& outline, double scale, double gap) {
  if (outline.size() < 3) return false;
  const TextBox box = boxWithGap(label, scale, gap);
  const gp_Pnt2d centre = box.toSheet((box.x0 + box.x1) / 2, (box.y0 + box.y1) / 2);
  bool inside = false;
  const gp_Pnt2d* previous = &outline.back();
  for (const gp_Pnt2d& point : outline) {
    // The box must avoid every boundary edge, including around a concave corner.
    if (through(box, *previous, point)) return false;
    if ((previous->Y() > centre.Y()) != (point.Y() > centre.Y())) {
      const double x = previous->X() + (centre.Y() - previous->Y()) * (point.X() - previous->X()) /
                                          (point.Y() - previous->Y());
      if (x > centre.X()) inside = !inside;
    }
    previous = &point;
  }
  return inside;
}

std::vector<SheetFinding> checkSheet(const Sheet& sheet, std::size_t limit) {
  std::vector<SheetFinding> out;
  const double scale = sheet.scale > 0 ? sheet.scale : 1.0;
  std::vector<TextBox> texts;
  for (const Item& item : sheet.items)
    if (item.kind == Item::Kind::Text && !item.text.empty() && !item.points.empty()) texts.push_back(boxOf(item, scale));
  const auto add = [&](SheetFinding f) {
    if (out.size() < limit) out.push_back(std::move(f));
  };
  const double paperW = sheet.paperWidth * scale, paperH = sheet.paperHeight * scale;
  // docs/257: the sheet's own word that the drawing does not fit its paper; and the frame (the
  // thick border) the words should stay inside.
  for (const std::string& note : sheet.notes)
    if (note.find("does not fit") != std::string::npos) add({"does_not_fit", note, {}, {}, 0.0});
  double fx0 = 1e300, fy0 = 1e300, fx1 = -1e300, fy1 = -1e300;
  for (const Item& item : sheet.items)
    if (item.pen == Pen::Frame)
      for (const gp_Pnt2d& p : item.points) {
        fx0 = std::min(fx0, p.X());
        fy0 = std::min(fy0, p.Y());
        fx1 = std::max(fx1, p.X());
        fy1 = std::max(fy1, p.Y());
      }
  const bool framed = fx0 < fx1 && fy0 < fy1;
  for (const TextBox& t : texts) {
    if (t.paperHeight < kSmallestTextMm)
      add({"tiny_text", t.item->text, {}, onPaper(t.origin, scale), t.paperHeight});
    bool off = false;
    for (const gp_Pnt2d& p : {t.toSheet(t.x0, t.y0), t.toSheet(t.x1, t.y0), t.toSheet(t.x1, t.y1), t.toSheet(t.x0, t.y1)})
      off = off || p.X() < 0 || p.Y() < 0 || p.X() > paperW || p.Y() > paperH;
    if (off) add({"off_paper", t.item->text, {}, onPaper(t.origin, scale), t.paperHeight});
    else if (framed && t.item->pen != Pen::Frame) {
      bool outside = false;
      for (const gp_Pnt2d& p : {t.toSheet(t.x0, t.y0), t.toSheet(t.x1, t.y0), t.toSheet(t.x1, t.y1), t.toSheet(t.x0, t.y1)})
        outside = outside || p.X() < fx0 || p.Y() < fy0 || p.X() > fx1 || p.Y() > fy1;
      if (outside) add({"off_frame", t.item->text, {}, onPaper(t.origin, scale), t.paperHeight});
    }
  }
  std::vector<Reach> reaches;
  reaches.reserve(texts.size());
  for (const TextBox& t : texts) reaches.push_back(reachOf(t));
  for (std::size_t i = 0; i < texts.size(); ++i)
    for (std::size_t j = i + 1; j < texts.size(); ++j)
      if (!reaches[i].apartFrom(reaches[j]) && overlap(texts[i], texts[j]))
        add({"text_on_text", texts[i].item->text, texts[j].item->text, onPaper(texts[i].origin, scale), texts[i].paperHeight});
  std::vector<std::pair<const Item*, Reach>> lines;
  for (const Item& item : sheet.items)
    if (item.kind == Item::Kind::Line || item.kind == Item::Kind::Polyline || item.kind == Item::Kind::Arc || item.kind == Item::Kind::Fill)
      lines.emplace_back(&item, reachOfLines(item));
  for (std::size_t i = 0; i < texts.size(); ++i) {
    const TextBox& t = texts[i];
    int crossings = 0;
    std::string pen;
    for (const auto& [item, reach] : lines)
      if (!reaches[i].apartFrom(reach) && linesThrough(t, reaches[i], *item, scale) && crossings++ == 0) pen = penName(item->pen);
    if (crossings > 0) add({"line_through_text", t.item->text, pen + (crossings > 1 ? " ほか " + std::to_string(crossings - 1) : ""),
                            onPaper(t.origin, scale), t.paperHeight});
  }
  // Lane drawpolish1: a leader's tip is on what its words name.
  for (const Item& tip : sheet.items) {
    if (!tip.leaderTip) continue;
    const gp_Pnt2d& c = tip.centre;
    const double reach = kLeaderReachMm * scale;
    // Lane drawpolish2: in a member drawn by its two edges (a beam 120 wide is 2.4 mm at 1:50), or in an area with a name of
    // its own in the legend (the 通路 of a site plan): something of it on both sides of the tip.
    const auto inside = [&] {
      std::vector<std::pair<gp_Vec2d, const std::string*>> sides;  // to the nearest of each line round the tip
      for (const Item& i : sheet.items) {
        if (i.pen == Pen::Text || i.pen == Pen::Frame || i.pen == Pen::Dimension || i.pen == Pen::GridLabel || i.pen == Pen::Grid ||
              i.kind == Item::Kind::Text)
            continue;
        for (const auto& [p, q] : segmentsOf(i, scale, true)) {
          const gp_Vec2d d(p, q);
          const double length = d.SquareMagnitude();
          if (length <= 0) continue;
          const double t = gp_Vec2d(p, c).Dot(d) / length;
          if (t < 0 || t > 1) continue;
          const gp_Vec2d to(c, p.Translated(d * t));
          const double far = to.Magnitude();
          if (far > 1e-9 && far < (i.legend.empty() ? 2.0 : 15.0) * scale) sides.push_back({to, &i.legend});
        }
      }
      for (std::size_t a = 0; a < sides.size(); ++a)
        for (std::size_t b = a + 1; b < sides.size(); ++b)
          if (sides[a].first.Dot(sides[b].first) < -0.99 * sides[a].first.Magnitude() * sides[b].first.Magnitude() &&
              (*sides[a].second == *sides[b].second || std::max(sides[a].first.Magnitude(), sides[b].first.Magnitude()) < 2.0 * scale))
            return true;
      return false;
    };
    const bool on = std::any_of(sheet.items.begin(), sheet.items.end(), [&](const Item& i) {
      if (i.pen == Pen::Text || i.pen == Pen::Frame || i.kind == Item::Kind::Text) return false;
      if (i.kind == Item::Kind::Arc && i.radius < 6.0 * scale && c.Distance(i.centre) < i.radius) return true;  // in a small symbol
      for (const auto& [p, q] : segmentsOf(i, scale, true)) {
        const gp_Vec2d d(p, q);
        const double length = d.SquareMagnitude();
        const double t = length > 0 ? std::clamp(gp_Vec2d(p, c).Dot(d) / length, 0.0, 1.0) : 0.0;
        if (c.Distance(p.Translated(d * t)) < reach) return true;
      }
      return false;
    });
    if (!on && !inside()) add({"leader_off_target", tip.text, {}, onPaper(c, scale), 0.0});
  }
  return out;
}

std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> clearOfText(const gp_Pnt2d& a, const gp_Pnt2d& b, const std::vector<const Item*>& texts,
                                                       double scale, double gap) {
  // The parts of the line (as fractions 0..1) under the words, merged, then what is left.
  std::vector<std::pair<double, double>> under;
  for (const Item* item : texts) {
    if (!item || item->kind != Item::Kind::Text || item->points.empty() || item->text.empty()) continue;
    const TextBox t = boxWithGap(*item, scale, gap);
    const gp_Pnt2d p = t.toLocal(a), q = t.toLocal(b);
    double t0 = 0, t1 = 1;
    const double dx = q.X() - p.X(), dy = q.Y() - p.Y();
    const double ps[4] = {-dx, dx, -dy, dy};
    const double qs[4] = {p.X() - t.x0, t.x1 - p.X(), p.Y() - t.y0, t.y1 - p.Y()};
    bool hit = true;
    for (int i = 0; i < 4 && hit; ++i) {
      if (std::abs(ps[i]) < 1e-12) {
        if (qs[i] < 0) hit = false;
        continue;
      }
      const double r = qs[i] / ps[i];
      if (ps[i] < 0) t0 = std::max(t0, r);
      else t1 = std::min(t1, r);
      if (t0 > t1) hit = false;
    }
    if (hit && t1 > t0) under.emplace_back(t0, t1);
  }
  std::sort(under.begin(), under.end());
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> out;
  const auto at = [&](double f) { return gp_Pnt2d(a.X() + (b.X() - a.X()) * f, a.Y() + (b.Y() - a.Y()) * f); };
  double from = 0;
  for (const auto& [s, e] : under) {
    if (s > from + 1e-6) out.emplace_back(at(from), at(s));
    from = std::max(from, e);
  }
  if (from < 1 - 1e-6) out.emplace_back(at(from), at(1));
  return out;
}

const char* penName(Pen pen) {
  switch (pen) {
    case Pen::Cut: return "切断線";
    case Pen::Visible: return "見えがかり線";
    case Pen::Hidden: return "隠れ線";
    case Pen::Fill: return "塗り";
    case Pen::Grid: return "通り芯";
    case Pen::GridLabel: return "通り芯の符号";
    case Pen::Level: return "レベル";
    case Pen::Dimension: return "寸法";
    case Pen::Text: return "注記";
    case Pen::Frame: return "枠";
    case Pen::TitleBlock: return "表題欄";
    case Pen::HeightLimit: return "高さ制限線";
    case Pen::HeightReview: return "高さ未確認";
    case Pen::FireLimit3: return "延焼3m";
    case Pen::FireLimit5: return "延焼5m";
    case Pen::FireCompartment: return "防火区画";
    case Pen::Boundary: return "敷地境界線";
    case Pen::Ground: return "地盤線";
    case Pen::Insulation: return "断熱ライン";
    case Pen::Hatch: return "材料の印";
  }
  return "";
}

std::vector<std::vector<SheetFinding>> checkSheets(const std::vector<Sheet>& sheets, const std::vector<char>& asked) {
  std::vector<std::vector<SheetFinding>> out(sheets.size());
  std::vector<std::exception_ptr> failed(sheets.size());
  std::atomic<std::size_t> next{0};
  const auto work = [&] {
    for (std::size_t i = next++; i < sheets.size(); i = next++) {
      if (i >= asked.size() || !asked[i]) continue;
      try {
        out[i] = checkSheet(sheets[i], static_cast<std::size_t>(std::numeric_limits<int>::max()));
      } catch (...) {
        failed[i] = std::current_exception();
      }
    }
  };
  const std::size_t most = std::min<std::size_t>(static_cast<std::size_t>(std::max(1, drawingThreads())), sheets.size());
  std::vector<KeptThread> others;
  for (std::size_t k = 1; k < most; ++k) others.emplace_back(work);
  work();
  for (KeptThread& t : others) t.join();
  for (const std::exception_ptr& e : failed)
    if (e) std::rethrow_exception(e);  // the first sheet's, as one after another
  return out;
}

}  // namespace sbr::draw
