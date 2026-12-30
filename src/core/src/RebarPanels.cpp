// Lane rebarcorner1: RebarPanels.h.
#include "RebarPanels.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "FoundationSectionDraw.h"
#include "sbr/doc/Document.h"

namespace sbr::doc::rebar {
using draw::Item;

std::string figure(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%g", std::round(v * 10) / 10);
  return b;
}
std::string joined(const std::vector<std::string>& words, const std::string& between) {
  std::string s;
  for (const std::string& w : words) s += (s.empty() ? "" : between) + w;
  return s;
}
void addOnce(std::vector<std::string>& list, const std::string& word) {
  if (!word.empty() && std::find(list.begin(), list.end(), word) == list.end()) list.push_back(word);
}

std::optional<double> Plan::number(const char* key) const {
  return bars.contains(key) && bars.at(key).is_number() ? std::optional<double>(bars.at(key).get<double>()) : std::nullopt;
}
std::optional<RebarBar> Plan::bar(const char* key) const {
  if (!bars.contains(key) || !bars.at(key).is_object()) return std::nullopt;
  return parseRebarBar(bars.at(key).value("bar", std::string()));
}
std::optional<double> Plan::length(const char* key, double dia) const {
  const auto times = number(key);
  return times ? std::optional<double>(*times * dia) : std::nullopt;
}
std::string Plan::lengthWords(const char* what, const char* key, double dia) const {
  const auto times = number(key);
  return std::string(what) + (times ? " " + figure(*times) + "d＝" + figure(*times * dia) : std::string(" 未入力"));
}
double Plan::bend(double dia) const { return number("bend") ? *number("bend") * dia / 2 : dia; }

std::vector<Plan> plansWithBars(const Document& document) {
  std::vector<Plan> out;
  for (const Object& root : document.objects()) {
    const auto stored = root.attributes.find("foundation_plan");
    if (stored == root.attributes.end()) continue;
    Plan p;
    p.manifest = json::parse(stored->second, nullptr, false);
    if (!p.manifest.is_object() || !p.manifest.contains("inputs") || !p.manifest.at("inputs").is_object()) continue;
    p.in = p.manifest.at("inputs");
    const std::string type = p.in.value("type", std::string("strip"));
    p.bars = p.in.value("rebar", json());
    if (type == "pads" || !p.bars.is_object() || p.bars.empty()) continue;
    p.id = root.id, p.name = root.name.empty() ? std::string("基礎") : root.name, p.mat = type == "mat";
    // (as FoundationGround.cpp puts them together for the sections)
    const json& in = p.in;
    const double sh = in.value("stem_height", p.mat ? 400.0 : 600.0);
    p.base = p.manifest.value("top_z", 0.0) - sh;
    StemPiece& o = p.outer;
    o.mat = p.mat, o.stem = in.value("stem_width", 150.0), o.top = sh, o.base = 0;
    o.thick = p.mat ? in.value("slab_thickness", 150.0) : in.value("footing_thickness", 150.0);
    o.ribWidth = p.mat ? in.value("edge_width", 300.0) : 0.0, o.ribDepth = p.mat ? std::max(0.0, in.value("edge_depth", 150.0)) : 0.0;
    o.footing = in.value("footing_width", 450.0), o.left = 0, o.right = 900;
    p.inner = o;
    p.inner.stem = in.value("inner_stem_width", o.stem), p.inner.top = in.value("inner_stem_height", sh), p.inner.left = 900;
    p.inner.ribWidth = p.mat ? in.value("inner_width", 300.0) : 0.0, p.inner.ribDepth = p.mat ? std::max(0.0, in.value("inner_depth", 0.0)) : 0.0;
    p.outerBars = stemBars(p.outer, p.bars), p.innerBars = stemBars(p.inner, p.bars);
    p.coverStem = p.outerBars.coverStem, p.coverBase = p.outerBars.coverBase;
    out.push_back(std::move(p));
  }
  return out;
}

std::vector<double> depthsOf(const StemPiece& piece, const StemBars& bars, const std::string& role) {
  std::vector<double> out;
  const double face = piece.at - piece.stem / 2;
  for (const StemBar& b : bars.bars) {
    if (b.role != role) continue;
    if (b.shape.cut) {
      out.push_back(b.shape.centre[0].X() - face);
      continue;
    }
    // Seen from the side: its longest upright part.
    double most = 0, at = 0;
    for (std::size_t k = 0; k + 1 < b.shape.centre.size(); ++k) {
      const gp_Pnt2d &p = b.shape.centre[k], &q = b.shape.centre[k + 1];
      if (std::abs(p.X() - q.X()) < 1e-6 && std::abs(p.Y() - q.Y()) > most) most = std::abs(p.Y() - q.Y()), at = p.X() - face;
    }
    if (most > 0) out.push_back(at);
  }
  std::sort(out.begin(), out.end());
  return out;
}

draw::BarShape straightBar(const RebarBar& bar, std::vector<gp_Pnt2d> points, double bend, bool ribs) {
  draw::BarPath path;
  path.dia = bar.dia, path.deformed = bar.deformed, path.points = std::move(points), path.bendRadius = bend;
  return draw::barFromSide(path, ribs);
}

bool Panel::put(const std::string& role, draw::BarShape shape, const std::string& name) {
  bool good = !shape.outline.empty() && draw::barCover(shape, detail.concrete, detail.open) >= -0.05;
  if (good && !detail.hole.empty())
    good = std::none_of(shape.centre.begin(), shape.centre.end(), [&](const gp_Pnt2d& p) { return draw::barCover(draw::barCut(p, 0.01), detail.hole) > 0; });
  good = good && std::none_of(detail.bars.begin(), detail.bars.end(), [&](const StemBar& b) { return barsClash(shape, b.shape); });
  if (!good) {
    if (!name.empty()) addOnce(check, name + "が、入力の寸法・かぶりのままではコンクリートの中に納まりません（その分は描いていません）");
    return false;
  }
  detail.bars.push_back({role, std::move(shape)});
  return true;
}

void Panel::wanted(const std::vector<gp_Pnt2d>& line, const gp_Pnt2d& tip, const std::string& words) {
  wanted_.push_back({line});
  name(tip, words);
}

void Panel::drawBars() {
  for (const bool cut : {true, false})
    for (const StemBar& b : detail.bars)
      if (b.shape.cut == cut) ink.bar(b.shape);
  for (const Wanted& w : wanted_) ink.path(draw::Pen::Visible, w.line, false, 0.25, 3);
}

void Panel::breakOpen() {
  for (const std::size_t k : detail.open) ink.breakLine(detail.concrete[k], detail.concrete[(k + 1) % detail.concrete.size()]);
}

void Panel::finish(double namesAt, double top, double bottom, double namesWide) {
  ink.names(names_, namesAt, U(namesWide), top, bottom);
  items = ink.take();
  x0 = y0 = 1e300, x1 = y1 = -1e300;
  const auto grow = [&](double x, double y) { x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y); };
  const auto measure = [&](const Item& i) {
    for (const gp_Pnt2d& p : i.points) grow(p.X(), p.Y());
    if (i.kind == Item::Kind::Arc) grow(i.centre.X() - i.radius, i.centre.Y() - i.radius), grow(i.centre.X() + i.radius, i.centre.Y() + i.radius);
    if (i.kind != Item::Kind::Text || i.points.empty()) return;
    const double w = U(draw::inkTextWidth(i.text, i.height)), from = i.points[0].X() - w * i.hAlign / 2;
    grow(from, i.points[0].Y() - U(i.height * 0.7)), grow(from + w, i.points[0].Y() + U(i.height * 0.7));
  };
  for (const Item& i : items) measure(i);
  for (const auto& d : dimensions)
    for (const gp_Pnt2d& p : {d.a, d.b}) {
      const gp_Pnt2d q = p.Translated(d.offset);
      const double away = d.offset.Magnitude();
      const gp_Vec2d out = away > 1e-9 ? d.offset * (U(4.5) / away) : gp_Vec2d(0, 0);
      grow(q.X(), q.Y()), grow(q.X() + out.X(), q.Y() + out.Y());
    }
  // The caption and its lines over it, as wide as the drawing.
  draw::SectionInk head(ink.scale());
  std::vector<std::string> lines;
  const double wide = std::max(x1 - x0, U(70)) / ink.scale();
  for (const std::string& b : below)
    for (std::string& l : draw::inkWrap(b, wide, 2.5)) lines.push_back(std::move(l));
  double y = y1 + U(4) + U(3.6) * static_cast<double>(lines.size());
  head.words({x0, y + U(2.5)}, caption_, 0, 1, 3.5);
  for (const std::string& l : lines) y -= U(3.6), head.words({x0, y + U(2)}, l);
  for (Item& i : head.take()) measure(i), items.push_back(std::move(i));
}

namespace {
constexpr double kWide = 366;  // paper mm (fitsA3 keeps the height; 14 mm of it for the sheet's title and what stands over the captions)

void moveBy(std::vector<gp_Pnt2d>& points, const gp_Vec2d& v) {
  for (gp_Pnt2d& p : points) p.Translate(v);
}
struct Row {
  double top = 0, high = 0, used = 0;
  std::vector<std::pair<Panel, double>> panels;  // and its left
};
struct Page {
  double scale = 10, used = 0;
  bool first = false;
  std::vector<Row> rows;
};
std::vector<std::string> notesOf(const Page& page, const std::vector<std::string>& common, bool firstPage) {
  std::vector<std::string> unset, check, more, out;
  for (const Row& r : page.rows)
    for (const auto& [p, left] : r.panels) {
      for (const auto& w : p.check) addOnce(check, w);
      for (const auto& w : p.unset) addOnce(unset, w);
      for (const auto& w : p.notes) addOnce(more, w);
    }
  for (const std::string& c : check) out.push_back("要確認：" + c + "。");
  if (!unset.empty()) out.push_back("未入力：" + joined(unset, "・") + "。長さや本数は示していません（破線は、入れる時の位置だけの絵です）。");
  out.insert(out.end(), more.begin(), more.end());
  // Lane drawfix3: what is said of them all is said on the first; that nothing is judged (the last), on each.
  if (firstPage) out.insert(out.end(), common.begin(), common.end());
  else if (!common.empty()) out.push_back(common.back());
  return out;
}
}  // namespace

void laySheets(const std::string& title, const std::vector<Make>& makes, const std::vector<std::string>& notes, std::vector<RebarSheet>& out) {
  std::vector<Page> pages;
  for (const Make& make : makes) {
    std::optional<Panel> panel;
    const auto fits = [&](const Page& page) {
      double high = 0;
      for (const Row& r : page.rows) high += r.high;
      double wide = 0;
      for (const Row& r : page.rows) wide = std::max(wide, r.used);
      return wide <= kWide * page.scale && fitsA3(wide, high + 14 * page.scale, page.scale, notesOf(page, notes, page.first));
    };
    double scale = 10;
    for (const double s : {10.0, 20.0}) {
      panel = make(scale = s);
      if (!panel) break;
      Page alone{s, 0, pages.empty(), {}};
      alone.rows.push_back({0, panel->y1 - panel->y0, panel->x1 - panel->x0, {{*panel, 0.0}}});
      if (fits(alone)) break;
    }
    if (!panel) continue;
    const double w = panel->x1 - panel->x0, h = panel->y1 - panel->y0, gap = scale * 7;
    const auto place = [&](Page& page) {
      for (std::size_t k = 0; k <= page.rows.size(); ++k) {
        Page trial = page;
        if (k == page.rows.size()) trial.rows.push_back({});
        Row& row = trial.rows[k];
        const double left = row.panels.empty() ? 0.0 : row.used + gap;
        row.panels.push_back({*panel, left});
        row.used = left + w, row.high = std::max(row.high, h + (k > 0 ? gap : 0));
        if (!fits(trial)) continue;
        page = std::move(trial);
        return true;
      }
      return false;
    };
    bool placed = false;
    for (Page& page : pages)
      if (page.scale == scale && (placed = place(page))) break;
    if (placed) continue;
    pages.push_back({scale, 0, pages.empty(), {}});
    if (!place(pages.back())) pages.back().rows.push_back({0, h, w, {{*panel, 0.0}}});  // (larger than a sheet: the sheet chooses its scale)
  }
  int no = 0;
  for (Page& page : pages) {
    RebarSheet sheet;
    draw::View& view = sheet.view;
    view.spec.kind = draw::ViewKind::Section;
    ++no;
    view.spec.title = "構造詳細図（" + title + (no > 1 ? "・その" + std::to_string(no) : std::string()) + "）";
    view.spec.paperScale = page.scale;
    double y = 0;
    for (std::size_t k = 0; k < page.rows.size(); ++k) {
      Row& row = page.rows[k];
      if (k > 0) y -= page.scale * 7;
      for (auto& [p, left] : row.panels) {
        view.hatchPatterns.insert(p.ink.patterns().begin(), p.ink.patterns().end());  // lane marks1: the legend
        const gp_Vec2d by(left - p.x0, y - p.y1);
        for (Item& i : p.items) {
          moveBy(i.points, by), i.centre.Translate(by), i.labelAnchor.Translate(by);
          for (auto& h : i.holes) moveBy(h, by);
          view.items.push_back(std::move(i));
        }
        for (auto& d : p.dimensions) d.a.Translate(by), d.b.Translate(by), view.dimensions.push_back(std::move(d));
        sheet.parts.push_back(std::move(p.detail));
      }
      y -= row.high - (k > 0 ? page.scale * 7 : 0);
    }
    // The fills are painted first: on one drawing they stay behind its own lines, and no two drawings lie on one another.
    view.calculationNotes = notesOf(page, notes, page.first);
    out.push_back(std::move(sheet));
  }
}
}  // namespace sbr::doc::rebar
