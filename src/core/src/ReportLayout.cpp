// Lane report1 (docs/lanes/structurecalc.md): see ReportLayout.h.
#include "sbr/doc/ReportLayout.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace sbr::doc {
namespace {

constexpr double kQuarter = 1.5707963267948966;
constexpr double kStep = 1.45;     // line to line, in heights
constexpr double kCell = 2.5;      // the tables' words, mm
constexpr double kPadX = 1.2, kPadY = 0.9;
constexpr int kGrey = 0x9AA0A6, kShade = 0xECEFF1, kStrong = 0xD5D9DD;

std::vector<std::string> characters(const std::string& s) {
  std::vector<std::string> out;
  for (std::size_t i = 0; i < s.size();) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    const std::size_t n = std::min(s.size() - i, static_cast<std::size_t>(c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1));
    out.push_back(s.substr(i, n));
    i += n;
  }
  return out;
}
bool oneOf(const std::string& c, const char* set) {
  for (const std::string& k : characters(set))
    if (k == c) return true;
  return false;
}
// The pieces a line may be broken between.
std::vector<std::string> pieces(const std::string& s) {
  static const char* kClosing = "、。，．・：；）」』】〕］？！ー〜％℃々ぁぃぅぇぉっゃゅょァィゥェォッャュョ,.:;)]}%";
  static const char* kOpening = "（「『【〔［([{";
  std::vector<std::string> out;
  bool glue = false;  // the next character goes on the last piece
  bool word = false;  // the last piece ends with an ASCII word
  for (const std::string& c : characters(s)) {
    const bool ascii = c.size() == 1;
    const bool wordy = ascii && c != " " && c != "/";
    const bool closes = oneOf(c, kClosing), opens = oneOf(c, kOpening);
    if (!out.empty() && (glue || closes || (wordy && word))) out.back() += c;
    else out.push_back(c);
    glue = opens;
    word = wordy && !opens;
  }
  return out;
}

draw::Item textItem(double x, double y, const std::string& text, double height, int align) {
  draw::Item i;
  i.kind = draw::Item::Kind::Text;
  i.pen = draw::Pen::Text;
  i.points = {gp_Pnt2d(x, y)};
  i.text = text;
  i.height = height;
  i.hAlign = align;
  i.vAlign = 1;
  return i;
}
draw::Item lineItem(double x0, double y0, double x1, double y1, double width, int rgb) {
  draw::Item i;
  i.kind = draw::Item::Kind::Line;
  i.pen = draw::Pen::Visible;
  i.points = {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y1)};
  i.width = width;
  i.rgb = rgb;
  return i;
}
draw::Item shade(double x0, double y0, double x1, double y1, int rgb) {
  draw::Item i;
  i.kind = draw::Item::Kind::Fill;
  i.pen = draw::Pen::Visible;
  i.points = {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y0), gp_Pnt2d(x1, y1), gp_Pnt2d(x0, y1)};
  i.closed = true;
  i.rgb = rgb;
  return i;
}

bool numeric(const std::string& cell) {
  if (cell.empty() || cell == "―" || cell == "—") return true;
  bool digit = false;
  for (const std::string& c : characters(cell)) {
    if (c.size() == 1 && c[0] >= '0' && c[0] <= '9') digit = true;
    else if (!oneOf(c, "+-−.,")) return false;
  }
  return digit;
}

// The widths of a table too wide for its page, evened by the height its rows come to: what a column with short words has to
// spare goes to the one whose words are long (a 「計算」 of many lines beside a 「所」 of half a line). The sum stays.
void balance(const std::vector<std::vector<std::string>>& rows, const std::vector<double>& natural, const std::vector<double>& least, std::vector<double>& width) {
  const std::size_t n = width.size();
  std::vector<std::vector<double>> area;  // a cell's words end to end, mm (each line of its own a line at least)
  std::vector<std::vector<double>> breaks;
  for (const auto& r : rows) {
    std::vector<double> a(n, 0), b(n, 0);
    for (std::size_t c = 0; c < n && c < r.size(); ++c) a[c] = reportTextWidth(r[c], kCell), b[c] = static_cast<double>(std::count(r[c].begin(), r[c].end(), '\n'));
    area.push_back(std::move(a)), breaks.push_back(std::move(b));
  }
  const auto tall = [&](const std::vector<double>& w) {
    double sum = 0;
    for (std::size_t r = 0; r < area.size(); ++r) {
      double most = 1;
      // (a broken line is not full: a whole one more for a long cell's half lines)
      for (std::size_t c = 0; c < n; ++c)
        if (const double lines = area[r][c] / (w[c] - 2 * kPadX - kCell / 2); lines > 1) most = std::max(most, lines + 0.5 + breaks[r][c] / 2);
        else most = std::max(most, 1 + breaks[r][c]);
      sum += most;
    }
    return sum;
  };
  std::vector<double> floor(n);
  for (std::size_t c = 0; c < n; ++c) floor[c] = std::min(width[c], std::max(least[c], std::min(natural[c], 6 * kCell + 2 * kPadX + 0.1)));
  double now = tall(width);
  for (const double step : {16.0, 8.0, 4.0, 2.0, 1.0})
    for (int tries = 0; tries < 60; ++tries) {
      double best = now - 1e-6;
      std::size_t from = n, to = n;
      for (std::size_t a = 0; a < n; ++a)
        for (std::size_t b = 0; b < n; ++b) {
          if (a == b || width[a] - step < floor[a] || width[b] >= natural[b]) continue;
          auto w = width;
          w[a] -= step, w[b] += step;
          if (const double h = tall(w); h < best) best = h, from = a, to = b;
        }
      if (from == n) break;
      width[from] -= step, width[to] += step, now = best;
    }
}

// The cells whose words say something a reader must stop at.
int emphasis(const std::string& cell) {
  for (const char* k : {"超える", "NG", "規定外", "不足"})
    if (cell.rfind(k, 0) == 0) return kStrong;
  for (const char* k : {"未計算", "未評価", "未入力", "要確認"})
    if (cell.rfind(k, 0) == 0) return kShade;
  return -1;
}

}  // namespace

double reportTextWidth(const std::string& text, double height) {
  double n = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    if ((c & 0xC0) == 0x80) continue;
    n += c >= 0xC0 ? 1.0 : 0.6;
  }
  return n * height;
}

std::vector<std::string> reportLines(const std::string& text, double width, double height) {
  std::vector<std::string> out;
  std::size_t from = 0;
  while (true) {
    const std::size_t at = text.find('\n', from);
    std::string line;
    double used = 0;
    for (const std::string& p : pieces(text.substr(from, at == std::string::npos ? std::string::npos : at - from))) {
      const double w = reportTextWidth(p, height);
      if (used + w <= width + 1e-9) {
        line += p, used += w;
        continue;
      }
      if (!line.empty()) out.push_back(line);
      line.clear(), used = 0;
      if (p == " ") continue;
      if (w <= width) {
        line = p, used = w;
        continue;
      }
      for (const std::string& c : characters(p)) {  // one piece alone wider than the line
        const double cw = reportTextWidth(c, height);
        if (used + cw > width + 1e-9 && !line.empty()) out.push_back(line), line.clear(), used = 0;
        line += c, used += cw;
      }
    }
    out.push_back(line);
    if (at == std::string::npos) break;
    from = at + 1;
  }
  return out;
}

void ReportPaper::newPage() {
  pages_.push_back({{}, chapter_, ++part_});
  y_ = kTop;
}
void ReportPaper::need(double mm) {
  if (pages_.empty() || (y_ - mm < kBottom && y_ < kTop - 1e-6)) newPage();
}
void ReportPaper::gap(double mm) { y_ -= mm; }
void ReportPaper::words(double x, double y, const std::string& text, double height, int align) {
  pages_.back().items.push_back(textItem(x, y, text, height, align));
}
void ReportPaper::rule(double x0, double y0, double x1, double y1, double width, int rgb) {
  pages_.back().items.push_back(lineItem(x0, y0, x1, y1, width, rgb));
}

void ReportPaper::chapter(const std::string& title) {
  flushSection(0);
  chapter_ = title;
  part_ = 0;
  newPage();
  for (const std::string& l : reportLines(title, kRight - kLeft, 5.6)) {
    words(kLeft, y_ - 4.0, l, 5.6);
    y_ -= 8.2;
  }
  rule(kLeft, y_ - 0.4, kRight, y_ - 0.4, 0.5);
  y_ -= 5.0;
}

void ReportPaper::section(const std::string& title) {
  flushSection(0);
  section_ = title;
}

void ReportPaper::flushSection(double following) {
  if (section_.empty()) {
    if (following > 0) need(following);
    return;
  }
  const std::string title = std::move(section_);
  section_.clear();
  const auto lines = reportLines(title, kRight - kLeft - 3, 3.8);
  const double h = lines.size() * 5.4 + 4.5;
  need(h + following);
  if (y_ < kTop - 1e-6) y_ -= 2.5;
  pages_.back().items.push_back(shade(kLeft, y_ - lines.size() * 5.4 - 0.2, kLeft + 1.4, y_ - 0.2, 0x37474F));
  for (const std::string& l : lines) {
    words(kLeft + 3, y_ - 2.8, l, 3.8);
    y_ -= 5.4;
  }
  y_ -= 2.0;
}

void ReportPaper::paragraph(const std::string& text, double height) {
  if (text.empty()) return;
  const auto lines = reportLines(text, kRight - kLeft, height);
  const double step = height * 1.6;
  flushSection(std::min<std::size_t>(lines.size(), 3) * step);
  for (std::size_t k = 0; k < lines.size(); ++k) {
    // no line of a paragraph alone at a page's head or foot
    need(k + 2 == lines.size() ? 2 * step : step);
    words(kLeft, y_ - step / 2, lines[k], height);
    y_ -= step;
  }
  y_ -= 1.4;
}

void ReportPaper::bullets(const std::vector<std::string>& texts) {
  constexpr double height = 2.8, step = height * 1.55, in = 4.0;
  for (const std::string& t : texts) {
    if (t.empty()) continue;
    const auto lines = reportLines(t, kRight - kLeft - in, height);
    flushSection(std::min<std::size_t>(lines.size(), 2) * step);
    for (std::size_t k = 0; k < lines.size(); ++k) {
      need(k + 2 == lines.size() ? 2 * step : step);
      if (k == 0) words(kLeft + 0.4, y_ - step / 2, "・", height);
      words(kLeft + in, y_ - step / 2, lines[k], height);
      y_ -= step;
    }
    y_ -= 0.7;
  }
  y_ -= 0.8;
}

void ReportPaper::table(const draw::Table& t) {
  const std::size_t n = t.headers.size();
  if (n == 0) return;
  const double room = kRight - kLeft;
  // The widths: as the words are, the widest cut down alike until the table fits; never under the longest piece that may
  // not be broken (unless even that does not fit).
  std::vector<double> natural(n, 0), least(n, 0);
  std::vector<bool> right(n, true);
  const auto measure = [&](const std::vector<std::string>& row, bool head) {
    for (std::size_t c = 0; c < n && c < row.size(); ++c) {
      for (std::size_t from = 0;;) {
        const std::size_t at = row[c].find('\n', from);
        natural[c] = std::max(natural[c], reportTextWidth(row[c].substr(from, at == std::string::npos ? at : at - from), kCell) + 2 * kPadX);
        if (at == std::string::npos) break;
        from = at + 1;
      }
      for (const std::string& p : pieces(row[c])) least[c] = std::max(least[c], std::min(reportTextWidth(p, kCell) + 2 * kPadX, 34.0));
      if (!head && !numeric(row[c])) right[c] = false;
    }
  };
  measure(t.headers, true);
  for (const auto& r : t.rows) measure(r, false);
  std::vector<double> width = natural;
  double total = std::accumulate(width.begin(), width.end(), 0.0);
  if (total > room) {
    double lo = 0, hi = room;
    const auto at = [&](double cap) {
      double sum = 0;
      for (std::size_t c = 0; c < n; ++c) sum += std::max(std::min(natural[c], cap), least[c]);
      return sum;
    };
    for (int k = 0; k < 60; ++k) {
      const double mid = (lo + hi) / 2;
      (at(mid) > room ? hi : lo) = mid;
    }
    for (std::size_t c = 0; c < n; ++c) width[c] = std::max(std::min(natural[c], lo), least[c]);
    total = std::accumulate(width.begin(), width.end(), 0.0);
    if (total > room)
      for (double& w : width) w *= room / total;  // (words are cut anywhere then)
    else
      balance(t.rows, natural, least, width);
    total = room;
  } else {
    // stretched to the page's width, a small table to at most half as wide again
    const double wide = std::min(room, std::max(total * 1.5, room * 0.55));
    for (double& w : width) w *= wide / total;
    total = wide;
  }
  using Cells = std::vector<std::vector<std::string>>;
  const auto broken = [&](const std::vector<std::string>& row) {
    Cells cells(n);
    for (std::size_t c = 0; c < n; ++c)
      if (c < row.size()) cells[c] = reportLines(row[c], width[c] - 2 * kPadX + 0.02, kCell);
    return cells;
  };
  const auto linesOf = [](const Cells& cells) {
    std::size_t k = 1;
    for (const auto& c : cells) k = std::max(k, c.size());
    return k;
  };
  const auto heightOf = [&](std::size_t lines) { return lines * kCell * kStep + 2 * kPadY; };
  const Cells head = broken(t.headers);
  const double headH = heightOf(linesOf(head));
  std::vector<Cells> rows;
  std::vector<double> heights;
  // A row taller than half a page is cut into rows.
  const std::size_t most = static_cast<std::size_t>((kTop - kBottom) * 0.5 / (kCell * kStep));
  for (const auto& r : t.rows) {
    Cells cells = broken(r);
    const std::size_t tall = linesOf(cells);
    for (std::size_t from = 0; from < tall; from += most) {
      Cells part(n);
      for (std::size_t c = 0; c < n; ++c)
        for (std::size_t k = from; k < std::min(from + most, cells[c].size()); ++k) part[c].push_back(cells[c][k]);
      heights.push_back(heightOf(linesOf(part)));
      rows.push_back(std::move(part));
    }
  }
  const double titleH = t.title.empty() ? 0.0 : 5.0;
  const double all = titleH + headH + std::accumulate(heights.begin(), heights.end(), 0.0);
  const double first = titleH + headH + std::accumulate(heights.begin(), heights.begin() + std::min<std::size_t>(rows.size(), 2), 0.0);
  // A short table is not cut where a page of its own holds it.
  flushSection(all < 70.0 ? all : first);
  const auto draw = [&](const Cells& cells, double h, bool heading) {
    double x = kLeft;
    auto& items = pages_.back().items;
    if (heading) items.push_back(shade(kLeft, y_ - h, kLeft + total, y_, kShade));
    for (std::size_t c = 0; c < n; ++c) {
      if (!heading && !cells[c].empty())
        if (const int rgb = emphasis(cells[c].front()); rgb >= 0) items.push_back(shade(x, y_ - h, x + width[c], y_, rgb));
      const double block = cells[c].size() * kCell * kStep;
      double y = y_ - h / 2 + block / 2 - kCell * kStep / 2;
      const int align = heading ? 1 : right[c] ? 2 : 0;
      const double at = align == 1 ? x + width[c] / 2 : align == 2 ? x + width[c] - kPadX : x + kPadX;
      for (const std::string& l : cells[c]) {
        if (!l.empty()) words(at, y, l, kCell, align);
        y -= kCell * kStep;
      }
      x += width[c];
    }
  };
  const auto verticals = [&](double from, double to) {
    double x = kLeft;
    for (std::size_t c = 0; c <= n; ++c) {
      rule(x, from, x, to, c == 0 || c == n ? 0.18 : 0.1, c == 0 || c == n ? 0 : kGrey);
      if (c < n) x += width[c];
    }
  };
  const auto heading = [&](bool again) {
    if (!t.title.empty()) {
      words(kLeft, y_ - 2.2, t.title + (again ? "（つづき）" : ""), 3.0);
      y_ -= titleH;
    }
    rule(kLeft, y_, kLeft + total, y_, 0.18);
    draw(head, headH, true);
    y_ -= headH;
    rule(kLeft, y_, kLeft + total, y_, 0.35);
  };
  double top = y_ - titleH;
  heading(false);
  for (std::size_t r = 0; r < rows.size(); ++r) {
    if (y_ - heights[r] < kBottom) {
      verticals(top, y_);
      newPage();
      top = y_ - titleH;
      heading(true);
    }
    draw(rows[r], heights[r], false);
    y_ -= heights[r];
    rule(kLeft, y_, kLeft + total, y_, r + 1 == rows.size() ? 0.18 : 0.1, r + 1 == rows.size() ? 0 : kGrey);
  }
  verticals(top, y_);
  y_ -= 1.6;
  for (const std::string& note : t.notes) {
    if (note.empty()) continue;
    bool begins = true;
    for (const std::string& l : reportLines(note, room - 3.0, 2.5)) {
      need(3.8);
      if (begins) words(kLeft, y_ - 1.9, "※", 2.5);
      words(kLeft + 3.0, y_ - 1.9, l, 2.5);
      begins = false;
      y_ -= 3.8;
    }
  }
  y_ -= 3.4;
}

bool ReportPaper::figure(const draw::Sheet& given, const std::string& caption, double reduce, bool turned) {
  draw::Sheet drawing = given;
  if (turned)
    for (draw::Item& i : drawing.items) {
      const auto turn = [](gp_Pnt2d& p) { p = gp_Pnt2d(-p.Y(), p.X()); };
      for (gp_Pnt2d& p : i.points) turn(p);
      for (auto& hole : i.holes)
        for (gp_Pnt2d& p : hole) turn(p);
      turn(i.centre);
      turn(i.labelAnchor);
      if (i.kind == draw::Item::Kind::Arc) i.start += kQuarter;
      if (i.kind == draw::Item::Kind::Text) i.angle += kQuarter;
    }
  const double s = (drawing.scale > 0 ? drawing.scale : 1.0) / reduce;
  double x0 = 1e30, y0 = 1e30, x1 = -1e30, y1 = -1e30;
  const auto take = [&](double x, double y) { x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y); };
  for (const draw::Item& i : drawing.items) {
    if (i.kind == draw::Item::Kind::Arc) {
      take((i.centre.X() - i.radius) / s, (i.centre.Y() - i.radius) / s);
      take((i.centre.X() + i.radius) / s, (i.centre.Y() + i.radius) / s);
      continue;
    }
    for (const gp_Pnt2d& p : i.points) take(p.X() / s, p.Y() / s);
    if (i.kind == draw::Item::Kind::Text && !i.points.empty()) {
      const double h = i.height * reduce, w = reportTextWidth(i.text, h), x = i.points[0].X() / s, y = i.points[0].Y() / s;
      const double u0 = -w * i.hAlign / 2.0, v0 = i.vAlign == 1 ? -h / 2 : i.vAlign == 2 ? -h : 0.0;
      const double c = std::cos(i.angle), k = std::sin(i.angle);
      for (const double u : {u0, u0 + w})
        for (const double v : {v0, v0 + h}) take(x + u * c - v * k, y + u * k + v * c);
    }
  }
  if (x1 < x0 || x1 - x0 > kRight - kLeft + 1e-6 || y1 - y0 > kTop - kBottom - 14.0) return false;
  const double h = y1 - y0;
  flushSection(h + 8.0);
  const double dx = (kLeft + kRight) / 2 - (x0 + x1) / 2, dy = y_ - y1;
  const auto at = [&](const gp_Pnt2d& p) { return gp_Pnt2d(p.X() / s + dx, p.Y() / s + dy); };
  for (draw::Item i : drawing.items) {
    for (gp_Pnt2d& p : i.points) p = at(p);
    for (auto& hole : i.holes)
      for (gp_Pnt2d& p : hole) p = at(p);
    i.centre = at(i.centre);
    i.radius /= s;
    i.height *= reduce;
    i.width *= reduce;
    i.labelAnchor = at(i.labelAnchor);
    i.labelKey.clear();  // moved by hand on the drawing itself, not here
    pages_.back().items.push_back(std::move(i));
  }
  y_ -= h + 1.5;
  words((kLeft + kRight) / 2, y_ - 2.0, caption, 2.8, 1);
  y_ -= 7.0;
  return true;
}

std::vector<draw::Sheet> reportSheets(const std::vector<ReportPaper::Page>& pages, const std::string& project, const std::string& foot) {
  std::vector<draw::Sheet> out;
  for (std::size_t k = 0; k < pages.size(); ++k) {
    draw::Sheet s;
    s.scale = 1.0;
    s.paper = "A4";
    s.paperWidth = ReportPaper::kWidth;
    s.paperHeight = ReportPaper::kHeight;
    s.title = pages[k].chapter;
    s.items = pages[k].items;
    s.notToScale = true;
    if (k > 0) {
      const double y = ReportPaper::kTop + 8.0;
      s.items.push_back(textItem(ReportPaper::kLeft, y, project, 2.5, 0));
      s.items.push_back(textItem(ReportPaper::kRight, y, pages[k].chapter, 2.5, 2));
      s.items.push_back(lineItem(ReportPaper::kLeft, y - 2.6, ReportPaper::kRight, y - 2.6, 0.13, kGrey));
      s.items.push_back(textItem(ReportPaper::kLeft, 11.0, foot, 2.5, 0));
    }
    s.items.push_back(textItem(ReportPaper::kRight, 11.0, "頁 " + std::to_string(k + 1) + "／" + std::to_string(pages.size()), 2.8, 2));
    out.push_back(std::move(s));
  }
  return out;
}

}  // namespace sbr::doc
