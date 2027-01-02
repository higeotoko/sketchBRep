// Lane structfig1 (docs/lanes/structurecalc.md): see StructuralFigures.h.
#include "sbr/doc/StructuralFigures.h"

#include "sbr/FrameLine.h"

#include <BRep_Tool.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <set>
#include <utility>

#include "sbr/doc/Document.h"
#include "sbr/doc/MemberResults.h"
#include "sbr/doc/ReportLayout.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/StructuralReport.h"

namespace sbr::doc {

const char* const kStructuralFiguresBasis =
    "平成19年国土交通省告示第817号 別記第三号様式（応力図）・第四号様式（基礎反力図）・第五号様式（断面検定比図）。国土交通省の資料"
    "（https://www.mlit.go.jp/jutakukentiku/build/kensetu.files/18kaisei/gaiyousyo.pdf、平成19年の制定時の文）を 2026-12-29 に読んだ。"
    "様式の番号も制定時の物。平成22年国土交通省告示第246号の改正（日本法令索引で確認）の後の番号は、本文を読めていないので未確認。";

namespace {
using nlohmann::json;
using P = gp_Pnt2d;

constexpr double kText = 2.5;       // every word, mm on paper
constexpr double kSameLine = 80.0;  // of one 通り, mm
constexpr int kOver = 0xC62828, kWithin = 0x1B7A34, kOpen = 0xA85A00, kFaint = 0x8A9197;

const json& part(const json& j, const char* key) {
  static const json none;
  return j.is_object() && j.contains(key) ? j.at(key) : none;
}
const json& list(const json& j, const char* key) {
  static const json none = json::array();
  const json& v = part(j, key);
  return v.is_array() ? v : none;
}
std::string words(const json& j, const char* key) {
  const json& v = part(j, key);
  return v.is_string() ? v.get<std::string>() : std::string();
}
std::optional<double> number(const json& j, const char* key) {
  const json& v = part(j, key);
  return v.is_number() ? std::optional<double>(v.get<double>()) : std::nullopt;
}
std::string fixed(double v, int decimals) {
  char out[64];
  std::snprintf(out, sizeof out, "%.*f", decimals, v);
  const std::string s = out;
  return s.rfind('-', 0) == 0 && s.find_first_not_of("-0.") == std::string::npos ? s.substr(1) : s;
}
bool begins(const std::string& s, const char* head) { return s.rfind(head, 0) == 0; }
int colourOf(const std::string& status) { return status == "over" ? kOver : status == "within" ? kWithin : status == "none" ? kFaint : kOpen; }

// ---- the model

// A member's axis, from its shape's corners: on the line it belongs to (an outline's timber whose face was set to the columns' stands beside it).
struct Bar {
  gp_Pnt a, b;
  bool known = false, post = false;
};
Bar barOf(const Document& d, const std::vector<ObjectId>& ids) {
  std::vector<gp_Pnt> all;
  for (const auto& id : ids)
    if (const Object* o = d.find(id)) {
      const gp_Trsf back = construction::toLine(d, *o);
      for (TopExp_Explorer v(d.worldShape(id), TopAbs_VERTEX); v.More(); v.Next()) all.push_back(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())).Transformed(back));
    }
  Bar out;
  if (all.size() < 2) return out;
  gp_XYZ mid(0, 0, 0);
  for (const auto& p : all) mid += p.XYZ();
  mid /= static_cast<double>(all.size());
  // The longest way through the corners: the greatest axis of their spread (power iteration).
  double m[3][3] = {};
  for (const auto& p : all) {
    const gp_XYZ r = p.XYZ() - mid;
    for (int i = 0; i < 3; ++i)
      for (int k = 0; k < 3; ++k) m[i][k] += r.Coord(i + 1) * r.Coord(k + 1);
  }
  int longest = 0;
  for (int i = 1; i < 3; ++i)
    if (m[i][i] > m[longest][longest]) longest = i;
  gp_XYZ way(longest == 0, longest == 1, longest == 2);
  for (int tries = 0; tries < 60; ++tries) {
    gp_XYZ next;
    for (int i = 0; i < 3; ++i) next.SetCoord(i + 1, m[i][0] * way.X() + m[i][1] * way.Y() + m[i][2] * way.Z());
    if (next.Modulus() < 1e-9) return out;
    way = next / next.Modulus();
  }
  for (int i = 1; i <= 3; ++i)  // a notch or a tenon turns it a little: level, plumb and square ones are so
    if (std::abs(way.Coord(i)) > std::cos(0.05)) way = gp_XYZ(i == 1, i == 2, i == 3);
  // The middle across it is the middle of the corners' extent, not their mean.
  gp_XYZ side = std::abs(way.Z()) > 0.9 ? gp_XYZ(1, 0, 0) : gp_XYZ(way.Y(), -way.X(), 0);
  side /= side.Modulus();
  const gp_XYZ up = way.Crossed(side);
  double low[3] = {1e300, 1e300, 1e300}, high[3] = {-1e300, -1e300, -1e300};
  for (const auto& p : all) {
    const gp_XYZ r = p.XYZ() - mid;
    const double t[3] = {r.Dot(way), r.Dot(side), r.Dot(up)};
    for (int i = 0; i < 3; ++i) low[i] = std::min(low[i], t[i]), high[i] = std::max(high[i], t[i]);
  }
  const gp_XYZ centre = mid + side * ((low[1] + high[1]) / 2) + up * ((low[2] + high[2]) / 2);
  out.a = gp_Pnt(centre + way * low[0]), out.b = gp_Pnt(centre + way * high[0]);
  out.post = std::abs(way.Z()) > 0.9;
  if (out.post && out.a.Z() > out.b.Z()) std::swap(out.a, out.b);
  out.known = true;
  return out;
}

// What is told of a member under a load. All: the member's own word, as in 3D.
enum class Load { All, Long, Short };
struct Told {
  std::optional<double> ratio;
  std::string status = "none";
};
Told toldOf(const MemberResult& m, Load load) {
  if (load == Load::All) return {m.ratio, m.status};
  Told out;
  bool any = false, over = false, open = !m.missing.empty();
  for (const auto& f : m.findings) {
    const bool isLong = begins(f.load, "長期"), isShort = begins(f.load, "短期");
    // One of no load (有効細長比, 偏心率): with the short term's; one that is over is over in both.
    if (load == Load::Long ? !isLong && (isShort || f.status != "over") : isLong) continue;
    any = true;
    over = over || f.status == "over", open = open || f.status == "not_evaluated";
    if (f.ratio && (!out.ratio || *f.ratio > *out.ratio)) out.ratio = f.ratio;
  }
  if (any) out.status = over ? "over" : open ? "not_evaluated" : "within";
  return out;
}
std::string labelOf(const Told& t) {
  if (t.status == "none") return {};
  return memberStatusMark(t.status) + (t.ratio ? reportRatioText(*t.ratio, t.status == "over") : std::string());
}

// ---- the paper: lines first, then words where they find room

struct Label {
  std::string text;
  std::vector<std::array<double, 3>> at;  // x, y (real mm), angle: the places to try, the best first
  int rgb = 0;
  std::vector<std::string> row;  // its row in the table when there is no room (without the number); empty: left out then
  double rank = 0;               // the greater goes first
};
class Board {
 public:
  explicit Board(double scale) : s_(scale) {
    paper_.sheet.scale = scale;
    paper_.sheet.paper = "A4";
  }
  double mm(double paper) const { return paper * s_; }
  void line(const P& a, const P& b, double width, int rgb, int dash = 0) {
    draw::Item i;
    i.kind = draw::Item::Kind::Line, i.pen = draw::Pen::Visible;
    i.points = {a, b}, i.width = width, i.rgb = rgb, i.dash = dash;
    add(std::move(i));
    lines_.push_back({a, b});
  }
  void member(const P& a, const P& b, const std::string& status) {
    line(a, b, status == "over" ? 0.9 : status == "none" ? 0.18 : 0.35, colourOf(status), status == "not_evaluated" ? 3 : 0);
  }
  // A post in plan: within an open square, over a black one, 未評価 a crossed one.
  void post(const P& c, const std::string& status) {
    const double h = mm(0.8);
    const std::vector<P> ring{P(c.X() - h, c.Y() - h), P(c.X() + h, c.Y() - h), P(c.X() + h, c.Y() + h), P(c.X() - h, c.Y() + h)};
    draw::Item i;
    i.pen = draw::Pen::Visible, i.points = ring, i.closed = true, i.rgb = colourOf(status), i.width = 0.25;
    i.kind = draw::Item::Kind::Fill;
    if (status != "over") i.rgb = 0xFFFFFF;
    add(i);
    i.kind = draw::Item::Kind::Polyline, i.rgb = colourOf(status);
    add(i);
    if (status == "not_evaluated")
      for (const int k : {0, 1}) {
        draw::Item x;
        x.kind = draw::Item::Kind::Line, x.pen = draw::Pen::Visible, x.points = {ring[k], ring[k + 2]}, x.rgb = i.rgb, x.width = 0.18;
        add(std::move(x));
      }
    for (std::size_t k = 0; k < 4; ++k) lines_.push_back({ring[k], ring[(k + 1) % 4]});
  }
  void ring(const std::vector<P>& points, double width, int rgb, int dash = 0) {
    for (std::size_t k = 0; k < points.size(); ++k) line(points[k], points[(k + 1) % points.size()], width, rgb, dash);
  }
  void words(const P& at, const std::string& text, int align = 1, double angle = 0, int rgb = 0) {
    draw::Item i;
    i.kind = draw::Item::Kind::Text, i.pen = draw::Pen::Text;
    i.points = {at}, i.text = text, i.height = kText, i.angle = angle, i.hAlign = align, i.vAlign = 1, i.rgb = rgb;
    add(std::move(i));
    boxes_.push_back(boxOf(at, text, align, angle));
  }
  bool room(const P& at, const std::string& text, double angle, bool offLines) const {
    const auto b = boxOf(at, text, 1, angle);
    for (const auto& o : boxes_)
      if (b[0] < o[2] && o[0] < b[2] && b[1] < o[3] && o[1] < b[3]) return false;
    if (offLines)
      for (const auto& [p, q] : lines_)
        if (crosses(p, q, b)) return false;
    return true;
  }
  void labels(std::vector<Label> all, const std::vector<std::string>& headers) {
    std::stable_sort(all.begin(), all.end(), [](const Label& l, const Label& r) { return l.rank > r.rank; });
    std::vector<std::pair<std::string, std::vector<std::string>>> rows;
    // Where words go: their own places, then the same ones pushed off a little further across the words, either way. What finds no room clear of
    // the lines and the other words is a number in the figure and its value in the table (「―」 where even the number has no room); only what has
    // no row there is written over a line.
    const auto put = [&](const Label& l, const std::string& text) {
      for (const double off : {0.0, 0.7, -0.7, 1.4, -1.4, 2.1, -2.1})
        for (const auto& [x, y, angle] : l.at)
          if (const P at(x - std::sin(angle) * mm(off), y + std::cos(angle) * mm(off)); room(at, text, angle, true)) return words(at, text, 1, angle, l.rgb), true;
      if (l.row.empty())
        for (const auto& [x, y, angle] : l.at)
          if (room(P(x, y), text, angle, false)) return words(P(x, y), text, 1, angle, l.rgb), true;
      return false;
    };
    for (const Label& l : all) {
      if (l.text.empty() ? l.row.empty() : put(l, l.text) || l.row.empty()) continue;  // (no words but a row: numbered at once)
      const std::string n = "#" + std::to_string(rows.size() + 1);
      rows.push_back({put(l, n) ? n : "―", l.row});
    }
    if (rows.empty()) return;
    // Two members to a row.
    paper_.table.title = "図の中に書けなかった値";
    const std::size_t half = rows.size() > 6 ? (rows.size() + 1) / 2 : rows.size();
    for (std::size_t c = 0; c < (rows.size() + half - 1) / half; ++c) {
      paper_.table.headers.push_back("番号");
      paper_.table.headers.insert(paper_.table.headers.end(), headers.begin(), headers.end());
    }
    for (std::size_t r = 0; r < half; ++r) {
      std::vector<std::string> cells;
      for (std::size_t k = r; k < rows.size(); k += half) cells.push_back(rows[k].first), cells.insert(cells.end(), rows[k].second.begin(), rows[k].second.end());
      cells.resize(paper_.table.headers.size());
      paper_.table.rows.push_back(std::move(cells));
    }
  }
  // The posts' lines and the distances between them along an edge: `out` -1: under / left of `edge`. Returns where it ends.
  double chain(const Document& d, bool xAxis, const std::vector<double>& at, double edge, bool upright = false) {  // `upright`: under a frame, whichever way it runs
    if (at.empty()) return edge;
    const auto point = [&](double along, double across) { return xAxis || upright ? P(along, across) : P(across, along); };
    const double turn = xAxis || upright ? 0 : std::acos(-1.0) / 2;
    const auto rows = [&](const std::vector<std::pair<double, std::string>>& all, double from) {
      std::vector<double> end;
      for (const auto& [x, text] : all) {
        const double w = mm(reportTextWidth(text, kText) + 0.6);
        std::size_t r = 0;
        while (r < end.size() && end[r] > x - w / 2) ++r;
        if (r == end.size()) end.push_back(0);
        end[r] = x + w / 2;
        words(point(x, from - mm(1.6 + 3.0 * static_cast<double>(r))), text, 1, turn, 0x37474F);
      }
      return from - mm(3.0 * static_cast<double>(end.size()) + 0.4);
    };
    std::vector<std::pair<double, std::string>> spans, names;
    const double base = edge - mm(3.0);
    line(point(at.front(), base), point(at.back(), base), 0.13, kFaint);
    for (std::size_t k = 0; k < at.size(); ++k) {
      line(point(at[k], base - mm(0.8)), point(at[k], base + mm(0.8)), 0.13, kFaint);
      names.push_back({at[k], placeOnGrid(d, xAxis, at[k])});
      if (k) spans.push_back({(at[k - 1] + at[k]) / 2, fixed(at[k] - at[k - 1], 0)});
    }
    return rows(names, rows(spans, base));
  }
  FigurePaper take() { return std::move(paper_); }

 private:
  void add(draw::Item i) { paper_.sheet.items.push_back(std::move(i)); }
  std::array<double, 4> boxOf(const P& at, const std::string& text, int align, double angle) const {
    const double w = mm(reportTextWidth(text, kText)), h = mm(kText), x0 = -w * align / 2.0, c = std::cos(angle), k = std::sin(angle);
    std::array<double, 4> b{1e300, 1e300, -1e300, -1e300};
    for (const double x : {x0, x0 + w})
      for (const double y : {-h / 2, h / 2}) {
        const double u = at.X() + x * c - y * k, v = at.Y() + x * k + y * c;
        b = {std::min(b[0], u), std::min(b[1], v), std::max(b[2], u), std::max(b[3], v)};
      }
    return b;
  }
  static bool crosses(const P& p, const P& q, const std::array<double, 4>& b) {
    double t0 = 0, t1 = 1;
    for (const int axis : {0, 1}) {
      const double from = axis ? p.Y() : p.X(), way = (axis ? q.Y() : q.X()) - from, low = b[static_cast<std::size_t>(axis)], high = b[static_cast<std::size_t>(axis + 2)];
      if (std::abs(way) < 1e-9) {
        if (from <= low || from >= high) return false;
        continue;
      }
      double a = (low - from) / way, z = (high - from) / way;
      if (a > z) std::swap(a, z);
      t0 = std::max(t0, a), t1 = std::min(t1, z);
      if (t0 >= t1) return false;
    }
    return true;
  }
  double s_;
  FigurePaper paper_;
  std::vector<std::array<double, 4>> boxes_;
  std::vector<std::pair<P, P>> lines_;
};
// Along a line, on either side of it.
std::vector<std::array<double, 3>> beside(const Board& b, P from, P to, std::initializer_list<double> at, double off = 1.9) {
  if (to.X() < from.X() - 1e-6 || (std::abs(to.X() - from.X()) < 1e-6 && to.Y() < from.Y())) std::swap(from, to);
  const double angle = std::atan2(to.Y() - from.Y(), to.X() - from.X());
  std::vector<std::array<double, 3>> out;
  for (const double t : at)
    for (const double side : {1.0, -1.0})
      out.push_back({from.X() + (to.X() - from.X()) * t - std::sin(angle) * side * b.mm(off), from.Y() + (to.Y() - from.Y()) * t + std::cos(angle) * side * b.mm(off), angle});
  return out;
}
const auto kAlong = {0.5, 0.44, 0.56, 0.38, 0.62, 0.32, 0.68, 0.26, 0.74, 0.2, 0.8, 0.14, 0.86};  // (not all of them on the lines of an even grid)

std::vector<double> lined(std::vector<double> at) {  // one for those within kSameLine, the one most stand on
  std::sort(at.begin(), at.end());
  std::vector<double> out;
  for (std::size_t from = 0; from < at.size();) {
    std::size_t to = from + 1;
    while (to < at.size() && at[to] - at[from] <= kSameLine) ++to;
    std::map<long long, int> times;
    for (std::size_t k = from; k < to; ++k) ++times[std::llround(at[k])];
    out.push_back(static_cast<double>(std::max_element(times.begin(), times.end(), [](const auto& l, const auto& r) { return l.second < r.second; })->first));
    from = to;
  }
  return out;
}

struct Drawn {  // a member with where it is
  const MemberResult* member = nullptr;
  Bar bar;
};
struct WallAt {
  const MemberResult* member = nullptr;
  bool x = true;
  double line = 0, from = 0, to = 0, low = 0, high = 0;
  std::string id = {}, floor = {};  // as the 鉛直構面's chapter names it
};
struct House {
  const Document* document;
  std::vector<MemberResults> results;  // beam, column, wall, foundation: what the members below point into
  std::vector<Drawn> beams, columns, sills, bolts;
  std::vector<WallAt> walls;
  std::vector<std::pair<std::string, double>> levels;  // the floors and the eaves, from below
  std::function<std::string(std::string)> words;
};

FigureMember figureMember(const House& h, const MemberResult& m, const Told& t) {
  return {m.id, m.group, m.name, h.words(m.place), t.ratio, t.status, labelOf(t)};
}
double rankOf(const Told& t) { return (t.status == "over" ? 1000.0 : 0.0) + t.ratio.value_or(-1); }
Label memberLabel(const House& h, const MemberResult& m, const Told& t) {
  Label l;
  l.text = labelOf(t);
  l.rgb = colourOf(t.status);
  l.rank = rankOf(t);
  if (t.ratio || t.status == "over") l.row = {m.name + "　" + h.words(m.place), l.text};
  return l;
}
void legend(Board& b, double x, double y, bool numbers) {
  const char* const text[] = {"○以内", "×超える", "？未評価"};
  const char* const status[] = {"within", "over", "not_evaluated"};
  for (const int k : {0, 1, 2}) {
    b.member(P(x, y), P(x + b.mm(8), y), status[k]);
    b.words(P(x + b.mm(9), y), text[k], 0, 0, colourOf(status[k]));
    x += b.mm(24);
  }
  if (numbers) b.words(P(x, y), "数字＝検定比　#＝表の番号", 0);
}

// ---- 断面検定比図: the plans

struct Floor {
  std::string title;
  double z = -1e300;
  std::vector<const Drawn*> bars, posts, bolts;
};
FigurePaper layPlan(const House& h, const Floor& f, double scale) {
  Board b(scale);
  std::vector<Label> labels;
  std::vector<double> xs, ys;
  double x0 = 1e300, y0 = 1e300;
  const auto take = [&](const gp_Pnt& p) { x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()); };
  for (const Drawn* d : f.bars) {
    const Told t = toldOf(*d->member, Load::All);
    const P p(d->bar.a.X(), d->bar.a.Y()), q(d->bar.b.X(), d->bar.b.Y());
    b.member(p, q, t.status);
    take(d->bar.a), take(d->bar.b);
    Label l = memberLabel(h, *d->member, t);
    l.at = beside(b, p, q, kAlong);
    labels.push_back(std::move(l));
    if (std::abs(p.X() - q.X()) < 1) xs.push_back(p.X());
    if (std::abs(p.Y() - q.Y()) < 1) ys.push_back(p.Y());
  }
  for (const Drawn* d : f.posts) {
    const Told t = toldOf(*d->member, Load::All);
    const double x = (d->bar.a.X() + d->bar.b.X()) / 2, y = (d->bar.a.Y() + d->bar.b.Y()) / 2;
    b.post(P(x, y), t.status);
    take(d->bar.a);
    xs.push_back(x), ys.push_back(y);
    Label l = memberLabel(h, *d->member, t);
    const double dx = b.mm(1.4 + reportTextWidth(l.text, kText) / 2), dy = b.mm(2.4);
    for (const double sy : {1.0, -1.0})
      for (const double sx : {1.0, -1.0}) l.at.push_back({x + sx * dx, y + sy * dy, 0});
    labels.push_back(std::move(l));
  }
  for (const Drawn* d : f.bolts) {
    const Told t = toldOf(*d->member, Load::All);
    const double x = (d->bar.a.X() + d->bar.b.X()) / 2, y = (d->bar.a.Y() + d->bar.b.Y()) / 2, r = b.mm(0.6);
    b.line(P(x - r, y - r), P(x + r, y + r), t.status == "over" ? 0.6 : 0.2, colourOf(t.status));
    b.line(P(x - r, y + r), P(x + r, y - r), t.status == "over" ? 0.6 : 0.2, colourOf(t.status));
    if (t.status != "over") continue;  // (the others: their numbers are in the chapter of the 土台)
    Label l = memberLabel(h, *d->member, t);
    for (const double s : {1.0, -1.0}) l.at.push_back({x, y + s * b.mm(2.6), 0});
    labels.push_back(std::move(l));
  }
  if (xs.size() < 2 || ys.size() < 2)  // one beam by itself: its ends
    for (const Drawn* d : f.bars)
      for (const auto& p : {d->bar.a, d->bar.b}) xs.push_back(p.X()), ys.push_back(p.Y());
  const double left = b.chain(*h.document, false, lined(ys), x0 - b.mm(3)), low = b.chain(*h.document, true, lined(xs), y0 - b.mm(3));
  legend(b, std::min(left, x0), low - b.mm(3), true);
  b.labels(std::move(labels), {"部材", "検定比"});
  return b.take();
}

// ---- 断面検定比図・応力図: the frames

struct Frame {
  bool x = true;  // it runs along X
  double line = 0;
  std::string name;
  std::vector<const Drawn*> posts, bars;
  std::vector<const WallAt*> walls;
};
struct Force {  // what the 応力図 writes: per member id
  std::string text, row;
  double greatest = -1;
};
using Forces = std::map<ObjectId, std::vector<Force>>;  // a 通し柱: one a storey, from below
struct Look {  // one 応力図's load
  Forces forces;
  std::map<const MemberResult*, Force> walls;
  std::string legend;
};
FigurePaper layFrame(const House& h, const Frame& f, Load load, const Look* look, double scale) {
  Board b(scale);
  std::vector<Label> labels;
  const auto at = [&](const gp_Pnt& p) { return P(f.x ? p.X() : p.Y(), p.Z()); };
  double u0 = 1e300, u1 = -1e300, z0 = 1e300, z1 = -1e300;
  const auto take = [&](const P& p) { u0 = std::min(u0, p.X()), u1 = std::max(u1, p.X()), z0 = std::min(z0, p.Y()), z1 = std::max(z1, p.Y()); };
  std::vector<double> us;
  for (const Drawn* d : f.posts) take(at(d->bar.a)), take(at(d->bar.b)), us.push_back(at(d->bar.a).X());
  for (const Drawn* d : f.bars) take(at(d->bar.a)), take(at(d->bar.b));
  // The levels: a light line and the heights between them.
  std::vector<std::pair<std::string, double>> levels;
  for (const auto& l : h.levels)
    if (l.second > z0 - 900 && l.second < z1 + 300) levels.push_back(l);
  const double side = u0 - b.mm(3);
  double last = 1e300;
  for (std::size_t k = 0; k < levels.size(); ++k) {
    const double z = levels[k].second;
    b.line(P(side, z), P(u1, z), 0.1, kFaint, 2);
    if (std::abs(z - last) > b.mm(kText + 0.4) || k == 0) b.words(P(side - b.mm(0.8), z), levels[k].first, 2, 0, 0x37474F), last = z;
    if (k && z - levels[k - 1].second > b.mm(8)) b.words(P(side - b.mm(5.5), (z + levels[k - 1].second) / 2), fixed(z - levels[k - 1].second, 0), 1, std::acos(-1.0) / 2, 0x37474F);
  }
  std::vector<Label> later;
  for (const WallAt* w : f.walls) {
    const auto force = look ? look->walls.find(w->member) : std::map<const MemberResult*, Force>::const_iterator();
    if (look && force == look->walls.end()) continue;
    const Told t = look ? Told{std::nullopt, "none"} : toldOf(*w->member, load);
    if (!look && t.status == "none") continue;
    const double in = std::min(b.mm(0.9), (w->to - w->from) / 5);
    const P p(w->from + in, w->low + in), q(w->to - in, w->high - in);
    b.ring({p, P(q.X(), p.Y()), q, P(p.X(), q.Y())}, t.status == "over" ? 0.7 : 0.18, colourOf(t.status), t.status == "not_evaluated" ? 3 : 0);
    Label l;
    if (look) l.text = force->second.text, l.row = {force->second.row, force->second.text}, l.rank = force->second.greatest;
    else l = memberLabel(h, *w->member, t);
    const double tall = q.Y() - p.Y();
    for (const double across : {0.5, 0.25, 0.75})
      for (const double s : {0.5, 0.3, 0.7}) l.at.push_back({p.X() + (q.X() - p.X()) * across, p.Y() + tall * s, 0});
    for (const double across : {0.5, 0.25, 0.75})
      for (const double s : {0.5, 0.25, 0.75}) l.at.push_back({p.X() + (q.X() - p.X()) * across, p.Y() + tall * s, std::acos(-1.0) / 2});
    l.rank += 100;  // the narrowest room
    labels.push_back(std::move(l));
  }
  for (const auto* group : {&f.posts, &f.bars})
    for (const Drawn* d : *group) {
      const bool post = group == &f.posts;
      const P p = at(d->bar.a), q = at(d->bar.b);
      if (look) {
        b.line(p, q, 0.35, 0x37474F);
        const auto it = look->forces.find(d->member->id);
        if (it == look->forces.end()) continue;
        for (std::size_t k = 0; k < it->second.size(); ++k) {
          const Force& force = it->second[k];
          if (force.text.empty()) continue;  // (a storey this load puts nothing in)
          Label l;
          l.text = force.text, l.row = {force.row, force.text}, l.rank = force.greatest;
          const double n = static_cast<double>(it->second.size()), low = static_cast<double>(k) / n;
          l.at = post ? beside(b, P(p.X(), p.Y() + (q.Y() - p.Y()) * low), P(p.X(), p.Y() + (q.Y() - p.Y()) * (low + 1 / n)), {0.5, 0.3, 0.7}) : beside(b, p, q, kAlong);
          labels.push_back(std::move(l));
        }
        continue;
      }
      const Told t = toldOf(*d->member, load);
      b.member(p, q, t.status);
      Label l = memberLabel(h, *d->member, t);
      l.at = post ? beside(b, p, q, {0.5, 0.3, 0.7, 0.15, 0.85}) : beside(b, p, q, kAlong);
      labels.push_back(std::move(l));
    }
  const double low = b.chain(*h.document, f.x, lined(us), z0 - b.mm(2), true);
  if (!look) legend(b, side - b.mm(6), low - b.mm(3), true);
  else b.words(P(side - b.mm(6), low - b.mm(3)), look->legend, 0);
  b.labels(std::move(labels), {"部材", look ? "値" : "検定比"});
  return b.take();
}

// ---- 基礎反力図

struct Region {
  std::string name;
  std::vector<std::vector<P>> loops;
  std::optional<double> pressure, reaction;
  Told told;
};
P middleOf(const Region& r) {  // the place inside farthest from its lines (an L's middle is not in it), of the same the nearest to its middle
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const auto& p : r.loops.front()) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
  const P centre((x0 + x1) / 2, (y0 + y1) / 2);
  P best = centre;
  double most = -1;
  constexpr int kSteps = 24;
  for (int i = 1; i < kSteps; ++i)
    for (int k = 1; k < kSteps; ++k) {
      const P at(x0 + (x1 - x0) * i / kSteps, y0 + (y1 - y0) * k / kSteps);
      bool inside = false;
      double near = 1e300;
      for (const auto& loop : r.loops)
        for (std::size_t n = 0; n < loop.size(); ++n) {
          const P &p = loop[n], &q = loop[(n + 1) % loop.size()];
          if ((p.Y() > at.Y()) != (q.Y() > at.Y()) && at.X() < p.X() + (q.X() - p.X()) * (at.Y() - p.Y()) / (q.Y() - p.Y())) inside = !inside;
          const double dx = q.X() - p.X(), dy = q.Y() - p.Y(), long2 = dx * dx + dy * dy;
          const double t = long2 > 0 ? std::clamp(((at.X() - p.X()) * dx + (at.Y() - p.Y()) * dy) / long2, 0.0, 1.0) : 0;
          near = std::min(near, at.Distance(P(p.X() + dx * t, p.Y() + dy * t)));
        }
      const double worth = near - at.Distance(centre) * 0.05;
      if (inside && worth > most) most = worth, best = at;
    }
  return best;
}
void baseLines(Board& b, const House& h, const std::vector<Region>& regions, double& left, double& low, double& right, double& high) {
  double x0 = 1e300, y0 = 1e300;
  right = high = -1e300;
  for (const auto& r : regions)
    for (const auto& loop : r.loops) {
      b.ring(loop, 0.35, 0x37474F);
      for (const auto& p : loop) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), right = std::max(right, p.X()), high = std::max(high, p.Y());
    }
  std::vector<double> xs, ys;
  double foot = 1e300;
  for (const auto& c : h.columns) foot = std::min(foot, c.bar.a.Z());
  for (const auto& c : h.columns)
    if (c.bar.a.Z() < foot + 600) {
      b.line(P(c.bar.a.X() - b.mm(0.5), c.bar.a.Y()), P(c.bar.a.X() + b.mm(0.5), c.bar.a.Y()), 0.5, kFaint);
      xs.push_back(c.bar.a.X()), ys.push_back(c.bar.a.Y());
    }
  left = std::min(x0, b.chain(*h.document, false, lined(ys), x0 - b.mm(3))), low = b.chain(*h.document, true, lined(xs), y0 - b.mm(3));
}
FigurePaper layReactions(const House& h, const std::vector<Region>& regions, const std::string& sum, double scale) {
  Board b(scale);
  double left, low, right, high;
  baseLines(b, h, regions, left, low, right, high);
  std::vector<Label> labels;
  for (const auto& r : regions) {
    const P c = middleOf(r);
    const std::string force = r.reaction ? fixed(*r.reaction, 1) + " kN" : "", pressure = r.pressure ? "(" + fixed(*r.pressure, 1) + ")" : "", ratio = labelOf(r.told);
    std::vector<std::pair<std::string, int>> lines;
    if (!force.empty()) lines.push_back({force, 0});
    if (!pressure.empty()) lines.push_back({pressure, 0});
    lines.push_back({ratio, colourOf(r.told.status)});
    const auto placeOf = [&](std::size_t k) { return P(c.X(), c.Y() + b.mm(3.4) * (static_cast<double>(lines.size() - 1) / 2 - static_cast<double>(k))); };
    bool fits = true;
    for (std::size_t k = 0; k < lines.size(); ++k) fits = fits && b.room(placeOf(k), lines[k].first, 0, true);
    if (fits) {
      for (std::size_t k = 0; k < lines.size(); ++k) b.words(placeOf(k), lines[k].first, 1, 0, lines[k].second);
      continue;
    }
    Label l;  // too small: its number, and all of it in the table
    l.row = {h.words("区画 " + r.name), force + " " + pressure + " " + ratio};
    l.at = {{c.X(), c.Y(), 0}};
    l.rgb = colourOf(r.told.status), l.rank = rankOf(r.told);
    labels.push_back(std::move(l));
  }
  b.words(P(left, low - b.mm(3)), "上：反力 (kN)　中：接地圧 (kN/m²)　下：検定比（○以内 ×超える ？未評価）", 0);
  b.words(P(left, low - b.mm(7)), sum, 0);
  b.labels(std::move(labels), {"区画", "反力・接地圧・検定比"});
  return b.take();
}
FigurePaper layTurning(const House& h, const std::vector<Region>& regions, const std::map<std::string, std::vector<std::pair<std::string, int>>>& told, double scale) {
  Board b(scale);
  double left, low, right, high;
  baseLines(b, h, regions, left, low, right, high);
  double x0 = 1e300, y0 = 1e300;
  for (const auto& r : regions)
    for (const auto& p : r.loops.front()) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y());
  const P c((x0 + right) / 2, (y0 + high) / 2);
  const auto arrow = [&](const P& from, const P& to) {
    b.line(from, to, 0.25, 0);
    const double l = from.Distance(to), ux = (to.X() - from.X()) / l, uy = (to.Y() - from.Y()) / l, s = b.mm(2.2);
    for (const double t : {1.0, -1.0}) {
      const P& tip = t > 0 ? to : from;
      for (const double w : {0.35, -0.35}) b.line(tip, P(tip.X() - t * s * ux - w * s * uy, tip.Y() - t * s * uy + w * s * ux), 0.25, 0);
    }
  };
  for (const auto& [direction, lines] : told) {
    const bool x = direction == "X";
    if (x) arrow(P(x0 + b.mm(3), c.Y()), P(right - b.mm(3), c.Y())), b.words(P(x0 + (right - x0) * 0.25, c.Y() + b.mm(2.4)), "X 方向");
    else arrow(P(c.X(), y0 + b.mm(3)), P(c.X(), high - b.mm(3))), b.words(P(c.X() - b.mm(2.4), y0 + (high - y0) * 0.25), "Y 方向", 1, std::acos(-1.0) / 2);
    double off = 3;
    for (const auto& [text, rgb] : lines) {
      if (x) b.words(P(right + b.mm(off), c.Y()), text, 1, std::acos(-1.0) / 2, rgb);
      else b.words(P(c.X(), high + b.mm(3.6 * static_cast<double>(lines.size()) + 3 - off)), text, 1, 0, rgb);
      off += 3.6;
    }
  }
  b.words(P(left, low - b.mm(3)), "端の接地圧 (kN/m²)：右＝X 方向、上＝Y 方向の力の時（＋と −の大きい方）", 0);
  return b.take();
}

// ---- together

House houseOf(StructuralChain& chain) {
  House h;
  const Document& d = chain.document();
  h.document = &d;
  h.words = bookWords(d);
  for (const char* group : {"beam", "column", "wall", "foundation"}) h.results.push_back(memberResults(chain, group));
  for (const auto& m : h.results[0].members)
    if (const Bar bar = barOf(d, m.ids); bar.known && !bar.post) h.beams.push_back({&m, bar});
  for (const auto& m : h.results[1].members)
    if (const Bar bar = barOf(d, m.ids); bar.known) h.columns.push_back({&m, bar});
  for (const auto& m : h.results[3].members)
    if (m.kind == "sill" || m.kind == "anchor_bolt")
      if (const Bar bar = barOf(d, m.ids); bar.known) (m.kind == "sill" ? h.sills : h.bolts).push_back({&m, bar});
  std::set<long long> heights;
  for (const auto& l : d.settings().levels) {
    const std::string label = levelLabel(d, l.name);
    if ((floorLevelStorey(l.name) != 0 || label.find("軒") != std::string::npos || label.find("桁") != std::string::npos) && heights.insert(std::llround(l.elevation)).second) h.levels.push_back({label, l.elevation});
  }
  std::sort(h.levels.begin(), h.levels.end(), [](const auto& l, const auto& r) { return l.second < r.second; });
  const json walls = json::parse(chain.answer("wall_lines"), nullptr, false);
  std::map<std::string, std::string> storeys;
  for (const auto& s : list(walls, "storeys")) storeys[words(s, "floor")] = words(s, "name");
  for (const auto& w : list(walls, "walls")) {
    const std::string floor = words(w, "floor"), id = words(w, "id"), storey = storeys.count(floor) ? storeys[floor] : floor + "階";
    for (const auto& m : h.results[2].members) {
      if (m.storey != storey || m.name != (part(w, "semi") == json(true) ? "準耐力壁等 " : "耐力壁 ") + id) continue;
      WallAt at{&m, words(w, "direction") == "X", number(w, "line_mm").value_or(0), number(w, "from_mm").value_or(0), number(w, "to_mm").value_or(0), 0, 0};
      at.id = id, at.floor = floor;
      const int n = floorLevelStorey(floor + "FL");
      bool low = false, high = false;
      for (const auto& l : d.settings().levels)
        if (n != 0 && floorLevelStorey(l.name) == n && (!low || l.elevation < at.low)) at.low = l.elevation, low = true;
      for (const auto& l : d.settings().levels)
        if (low && floorLevelStorey(l.name) > n && (!high || l.elevation < at.high)) at.high = l.elevation, high = true;
      if (!high) at.high = at.low + number(w, "height_mm").value_or(2700);
      if (low) h.walls.push_back(at);
      break;
    }
  }
  return h;
}

std::vector<Frame> framesOf(const House& h, std::vector<std::string>& alone) {
  std::vector<Frame> out;
  for (const bool x : {true, false}) {
    const auto across = [&](const gp_Pnt& p) { return x ? p.Y() : p.X(); };
    std::vector<double> at;
    for (const auto& c : h.columns) at.push_back(across(c.bar.a));
    for (const auto& w : h.walls)
      if (w.x == x) at.push_back(w.line);
    for (const double line : lined(at)) {
      Frame f;
      f.x = x, f.line = line, f.name = placeOnGrid(*h.document, !x, line);
      const auto on = [&](double v) { return std::abs(v - line) <= kSameLine; };
      std::set<long long> stands;
      for (const auto& c : h.columns)
        if (on(across(c.bar.a))) f.posts.push_back(&c), stands.insert(std::llround((x ? c.bar.a.X() : c.bar.a.Y()) / 50));
      for (const auto* bars : {&h.sills, &h.beams})
        for (const auto& b : *bars)
          if (on(across(b.bar.a)) && on(across(b.bar.b))) f.bars.push_back(&b);
      for (const auto& w : h.walls)
        if (w.x == x && on(w.line)) f.walls.push_back(&w);
      if (stands.size() < 2 && f.walls.empty()) {
        alone.push_back(f.name);
        continue;
      }
      out.push_back(std::move(f));
    }
  }
  return out;
}
std::string joined(const std::vector<std::string>& all) {
  std::string out;
  for (const auto& s : all) out += (out.empty() ? "" : "・") + s;
  return out;
}
bool shows(const std::vector<FigureMember>& members) {
  return std::any_of(members.begin(), members.end(), [](const auto& m) { return m.ratio || m.status == "over"; });
}

void ratioFigures(const std::shared_ptr<const House>& h, const std::vector<Frame>& frames, const std::vector<std::string>& alone, StructuralFigures& out) {
  // The plans: the 土台, then the beams of each level; a post on the highest of them it stands on.
  auto floors = std::make_shared<std::vector<Floor>>();
  Floor ground;
  ground.title = "土台・1 階の柱";
  for (const auto& s : h->sills) ground.bars.push_back(&s);
  for (const auto& s : h->bolts) ground.bolts.push_back(&s);
  double sill = -1e300;
  for (const auto& s : h->sills) sill = std::max(sill, s.bar.a.Z());
  std::map<std::string, Floor> by;
  for (const auto& b : h->beams)
    if (std::max(b.bar.a.Z(), b.bar.b.Z()) < sill + 400) ground.bars.push_back(&b);  // (a beam at the sills' level: on their plan)
    else by[b.member->storey].bars.push_back(&b);
  for (auto& [storey, f] : by) {
    std::vector<double> z;
    for (const Drawn* b : f.bars) z.push_back((b->bar.a.Z() + b->bar.b.Z()) / 2);
    std::nth_element(z.begin(), z.begin() + static_cast<std::ptrdiff_t>(z.size() / 2), z.end());
    f.z = z[z.size() / 2];
    f.title = levelLabel(*h->document, storey) + " の梁";
  }
  floors->push_back(std::move(ground));
  for (auto& [storey, f] : by) floors->push_back(std::move(f));
  std::stable_sort(floors->begin(), floors->end(), [](const Floor& l, const Floor& r) { return l.z < r.z; });
  for (const auto& c : h->columns) {
    Floor* on = &floors->front();
    for (auto& f : *floors)
      if (f.z <= c.bar.a.Z() + 400 && f.z > c.bar.a.Z() - 900) on = &f;  // (the beams it stands on, or the 土台)
    on->posts.push_back(&c);
  }
  int n = 0;
  for (std::size_t k = 0; k < floors->size(); ++k) {
    Floor& f = (*floors)[k];
    if (f.bars.empty() && f.posts.empty()) continue;
    if (k > 0 && !f.posts.empty()) f.title += "と、その上に立つ柱";
    StructuralFigure one;
    one.id = "ratio_plan/" + std::to_string(++n), one.kind = "ratio_plan", one.load = "長期・短期の大きい方";
    one.title = "断面検定比図（伏図）　" + f.title;
    for (const auto* all : {&f.bars, &f.posts, &f.bolts})
      for (const Drawn* d : *all) one.members.push_back(figureMember(*h, *d->member, toldOf(*d->member, Load::All)));
    one.lay = [h, floors, k](double scale) { return layPlan(*h, (*floors)[k], scale); };
    out.ratio.push_back(std::move(one));
  }
  std::map<std::string, std::vector<std::string>> empty;
  for (const auto& f : frames)
    for (const auto& [load, id, word] : {std::tuple<Load, const char*, const char*>{Load::Long, "long", "長期"}, {Load::Short, "short", "短期"}}) {
      StructuralFigure one;
      one.id = std::string("ratio_frame/") + id + "/" + f.name, one.kind = "ratio_frame", one.load = word;
      one.title = std::string("断面検定比図（") + word + "荷重時）　" + f.name + " 通り";
      for (const auto* all : {&f.posts, &f.bars})
        for (const Drawn* d : *all) one.members.push_back(figureMember(*h, *d->member, toldOf(*d->member, load)));
      for (const WallAt* w : f.walls) one.members.push_back(figureMember(*h, *w->member, toldOf(*w->member, load)));
      if (!shows(one.members)) {
        empty[word].push_back(f.name);
        continue;
      }
      one.lay = [h, f, load = load](double scale) { return layFrame(*h, f, load, nullptr, scale); };
      out.ratio.push_back(std::move(one));
    }
  out.ratioNotes = {
      "書き方の考え方：部材 1 つに数字を 1 つ、その部材を見る全部の章の検定比の一番大きい物を書きます（様式の凡例のように、端・中央・曲げ・せん断に分けていません。分けた数字は各章の表にあります）。"
      "伏図は長期・短期の大きい方、軸組図は長期と短期を分けています。",
      "「？」（未評価）の数字は、今入っている力だけの比です。足りない入力を入れると大きくなる事があります。長期・短期のどちらの入力が足りない時も、両方の図で「？」にしています。",
      "有効細長比・階の偏心率のように荷重の組合せによらない物は、短期の図に入れています（超える時は長期の図でも「×」）。耐力壁は短期だけです。灰色の細い線は、その荷重の検定が無い部材です。",
      "基礎梁・底盤は基礎の章、アンカーボルトの数字は土台の章の表にあります（伏図の小さい×印がアンカーボルト。超える物だけ数字を書きます）。"};
  if (!alone.empty()) out.ratioNotes.push_back("軸組図を省いた通り（柱が 1 か所だけで、耐力壁が無い。部材の数字は伏図にあります）：" + joined(alone));
  for (const auto& [word, names] : empty) out.ratioNotes.push_back(word + "の軸組図を省いた通り（検定比の出た部材がまだ 1 つも無い）：" + joined(names));
}

// 応力図 of the horizontal loads: 地震 and 暴風, X and Y. In the load's own way (面内): the walls' shear and what they put in the columns and along the
// beams of their line; across it (面外): the 水平構面's edge, and the wind on the outer walls' columns and 耐風梁. All of it is the chapters' own.
void horizontalFigures(const std::shared_ptr<const House>& h, const std::vector<Frame>& frames, const json& posts, StructuralChain& chain, StructuralFigures& out) {
  const json lines = json::parse(chain.answer("wall_lines"), nullptr, false), joints = json::parse(chain.answer("joints"), nullptr, false), beams = json::parse(chain.answer("wind_beams"), nullptr, false);
  std::map<std::string, const json*> jointOf;
  for (const auto& c : list(joints, "columns"))
    if (const auto storey = number(c, "storey")) jointOf["member:" + words(c, "column") + "@" + std::to_string(static_cast<int>(*storey))] = &c;
  // What the wall has of its line's force for each push: as its 短期許容せん断耐力 is of the line's (the line's 検定比 is every wall's in it).
  const auto shearOf = [&](const WallAt& w, bool wind) {
    std::array<std::optional<double>, 2> q;
    std::map<std::string, const json*> qa;
    for (const auto& one : list(lines, "walls"))
      if (words(one, "floor") == w.floor) qa[words(one, "id")] = &list(one, "qa_kn");
    for (const auto& s : list(lines, "storeys"))
      for (const auto& d : list(s, "directions"))
        for (const auto& l : list(d, "lines")) {
          const json &ids = list(l, "walls"), &force = list(l, wind ? "qw_by_push_kn" : "qe_by_push_kn");
          if (words(s, "floor") != w.floor || words(d, "direction") != (w.x ? "X" : "Y") || std::find(ids.begin(), ids.end(), json(w.id)) == ids.end()) continue;
          for (std::size_t push = 0; push < 2; ++push) {
            double sum = 0, own = 0;
            bool whole = force.size() == 2 && force[push].is_number();
            for (const auto& id : ids) {
              const auto it = qa.find(id.get<std::string>());
              if (it == qa.end() || it->second->size() != 2 || !(*it->second)[push].is_number()) whole = false;
              else {
                const double v = (*it->second)[push].get<double>();
                sum += v;
                if (it->first == w.id) own = v;
              }
            }
            if (whole && sum > 0) q[push] = force[push].get<double>() * own / sum;
          }
        }
    return q;
  };
  std::vector<std::string> open;
  for (const bool wind : {false, true})
    for (const bool x : {true, false})
      for (const bool across : {false, true}) {
        auto look = std::make_shared<Look>();
        look->legend = !across ? "壁：せん断 Q (kN)　柱・梁：軸力 N (kN)、T＝引張り C＝圧縮　＋−＝力の向き　？＝未評価　#＝表の番号"
                       : wind ? "梁：軸力 N (kN)、風の横曲げ My (kN·m)　柱：風の曲げ M (kN·m)　？＝未評価　#＝表の番号"
                              : "梁：軸力 N (kN)　？＝未評価　#＝表の番号";
        const std::string dir = x ? "X" : "Y", load = std::string(wind ? "暴風 " : "地震 ") + dir;
        const auto rowOf = [&](const MemberResult& m) { return m.name + "　" + h->words(m.place); };
        if (!across)
          for (const auto& w : h->walls) {
            if (w.x != x) continue;
            const auto q = shearOf(w, wind);
            Force f{"？", rowOf(*w.member), -1};
            if (q[0] && q[1]) f.text = std::abs(*q[0] - *q[1]) < 0.005 ? "Q" + fixed(*q[0], 2) : "Q+" + fixed(*q[0], 2) + " -" + fixed(*q[1], 2), f.greatest = std::max(*q[0], *q[1]);
            look->walls[w.member] = std::move(f);
          }
        std::vector<std::pair<int, std::pair<ObjectId, Force>>> columns;
        for (const auto& row : list(posts, "columns")) {
          const MemberResult* m = h->results[1].find(words(row, "id"));
          if (!m || (across && !wind)) continue;
          Force f{"", rowOf(*m), -1};
          if (across) {
            for (const auto& face : list(row, "face"))
              if (words(face, "wind") == dir) {
                const auto v = number(face, "m_knm");
                f.text = v ? "M" + fixed(*v, 2) : "？", f.greatest = v.value_or(-1);
              }
          } else if (const auto it = jointOf.find(words(row, "key")); it != jointOf.end()) {
            if (part(*it->second, "shear_known") != json(true)) f.text = "？";
            else {
              bool mine = false, other = false;
              for (const auto& c : list(*it->second, "cases")) {
                if (words(c, "direction") != dir) continue;
                if ((part(c, "storm") == json(true)) != wind) {  // the other load's: not of this figure
                  other = true;
                  continue;
                }
                mine = true;
                double pull = number(c, "own_foot_kn").value_or(0);
                for (const auto& u : list(c, "upper")) pull += number(u, "kn").value_or(0);
                if (std::abs(pull) < 0.005) continue;
                f.text += (f.text.empty() ? "" : " ") + words(c, "load") + (pull > 0 ? "T" : "C") + fixed(std::abs(pull), 2);
                f.greatest = std::max(f.greatest, std::abs(pull));
              }
              if (other && !mine) f.text = "？";  // a wall is there, and this load is not known yet
            }
          } else {
            const auto none = number(part(part(part(posts, "member_forces"), words(row, "key").c_str()), wind ? "w" : "k"), "walls_kn");  // (without the roof's push)
            if (!none || *none > 0) f.text = "？";  // (0: no wall at it or over it)
          }
          columns.push_back({static_cast<int>(number(row, "storey").value_or(0)), {m->id, std::move(f)}});
        }
        std::stable_sort(columns.begin(), columns.end(), [](const auto& l, const auto& r) { return l.first < r.first; });
        for (auto& [storey, one] : columns) look->forces[one.first].push_back(std::move(one.second));
        for (const auto& row : list(beams, "axial")) {
          const MemberResult* m = h->results[0].find(words(row, "id"));
          if (!m) continue;
          std::optional<double> most;
          bool waits = false, told = false;
          for (const auto& one : list(row, "forces")) {
            const std::string label = words(one, "label");
            const bool typed = begins(label, "入力");  // the person's: of no one cause, so in each
            if (!typed && (begins(label, "水平構面") != across || (label.find("暴風") != std::string::npos) != wind)) continue;
            const auto v = number(one, "n_kn");
            told = true, waits = waits || part(one, "open") == json(true);
            if (v && *v > most.value_or(-1)) most = v;
          }
          if (told) look->forces[m->id].push_back({std::string(waits || !most ? "？" : "") + (most ? "N" + fixed(*most, 2) : ""), rowOf(*m), most.value_or(-1)});
        }
        if (across && wind)
          for (const auto& row : list(beams, "beams")) {
            const MemberResult* m = h->results[0].find(words(row, "id"));
            if (!m) continue;
            const auto w = number(row, "load_n_m"), span = number(row, "span_mm");
            const double knm = w && span ? *w * *span * *span / 8e9 : -1;  // the chapter's w L² / 8, at the middle
            look->forces[m->id].push_back({w && span ? "My" + fixed(knm, 2) : "？", rowOf(*m), knm});
          }
        std::vector<std::string> waiting;
        for (const auto& f : frames) {
          if ((f.x == x) == across) continue;
          StructuralFigure one;
          one.id = std::string("stress_frame/") + (wind ? "wind/" : "quake/") + dir + (across ? "/out/" : "/") + f.name, one.kind = "stress_frame", one.load = load;
          one.title = "応力図（水平荷重時応力：短期・" + load + " 方向" + (across ? "、面外" : "") + "）　" + f.name + " 通り";
          bool any = false;
          const auto add = [&](const MemberResult& member, const Force& force) {
            if (force.text.empty()) return;
            FigureMember m = figureMember(*h, member, {std::nullopt, "none"});
            m.text = force.text;
            any = any || force.greatest >= 0;
            one.members.push_back(std::move(m));
          };
          for (const WallAt* w : f.walls)
            if (const auto it = look->walls.find(w->member); it != look->walls.end()) add(*w->member, it->second);
          for (const auto* all : {&f.posts, &f.bars})
            for (const Drawn* d : *all)
              if (const auto it = look->forces.find(d->member->id); it != look->forces.end())
                for (const auto& force : it->second) add(*d->member, force);
          if (one.members.empty()) continue;  // this load puts nothing in it
          if (!any) {
            waiting.push_back(f.name);
            continue;
          }
          one.lay = [h, f, look](double scale) { return layFrame(*h, f, Load::All, look.get(), scale); };
          out.stress.push_back(std::move(one));
        }
        if (!waiting.empty()) open.push_back(load + " 方向" + (across ? "（面外）" : "") + "：" + joined(waiting));
      }
  out.stressNotes.push_back("水平荷重時の応力図は、地震・暴風と X・Y の方向ごと。壁のせん断 Q は、通りが負担する力を、その通りの壁の短期許容せん断耐力の比で分けた値（通りの検定比と同じ見方）。＋−は力の向きで、同じ値なら 1 つだけ書きます。"
                            "梁の軸力 N は、引張りと圧縮のどちらにもなります。面外は、荷重と直交する通りの、水平構面の縁の軸力と、外周の柱・耐風梁が受ける風の曲げです。");
  out.stressNotes.push_back("水平荷重時の柱の軸力 N は、上下の耐力壁が短期許容せん断耐力まで働いた時の柱脚の値（接合の章の引抜き力から、押さえる軸力 Nw を引く前。地震と暴風で同じ値）で、壁の Q の時の値ではありません。鉛直荷重の軸力は足していません。");
  if (!open.empty()) {
    std::string text = "水平荷重時の応力図が未評価の通り（力がまだ 1 つも出ていないので、図を省いた。足りない物は鉛直構面・接合・横架材の軸力の章）：";
    for (std::size_t k = 0; k < open.size(); ++k) text += (k ? "／" : "") + open[k];
    out.stressNotes.push_back(std::move(text));
  }
}

void stressFigures(const std::shared_ptr<const House>& h, const std::vector<Frame>& frames, StructuralChain& chain, StructuralFigures& out) {
  auto look = std::make_shared<Look>();
  look->legend = "梁：曲げ M (kN·m)（せん断 Q (kN)）　柱：軸力 N (kN)、C＝圧縮 T＝引張り　？＝未評価　#＝表の番号";
  Forces* const forces = &look->forces;
  const json members = json::parse(chain.answer("members"), nullptr, false), posts = json::parse(chain.answer("posts"), nullptr, false), details = json::parse(chain.answer("beam_details"), nullptr, false);
  const auto own = [&](const MemberResults& r, const json& row) { return r.find(words(row, "id")); };
  const auto always = [](const json& row) -> const json& {
    static const json none;
    for (const auto& c : list(row, "cases"))
      if (words(c, "case") == "long_always") return c;
    return none;
  };
  struct Greatest {
    std::optional<double> m, q, mRatio, qRatio, sag, over, span;
    std::string mLoad, qLoad;
  };
  std::map<ObjectId, Greatest> greatest;
  for (const auto& row : list(members, "members")) {
    if (words(row, "group") != "beam") continue;
    const MemberResult* m = own(h->results[0], row);
    if (!m) continue;
    const json& c = always(row);
    const auto bending = number(part(c, "bending"), "m_knm"), shear = number(part(c, "shear"), "q_kn");
    const bool open = !list(c, "missing").empty() || words(c, "status") == "not_evaluated" || (bending.value_or(0) == 0 && shear.value_or(0) == 0);
    Force f;
    f.text = std::string(open ? "？" : "") + (bending ? fixed(*bending, 2) : "") + (shear ? "(" + fixed(*shear, 2) + ")" : "");
    f.row = m->name + "　" + h->words(m->place);
    f.greatest = bending.value_or(-1);
    if (bending || shear) (*forces)[m->id].push_back(std::move(f));
    Greatest& g = greatest[m->id];
    for (const auto& k : list(row, "cases"))
      for (const bool isBending : {true, false}) {
        const json& one = part(k, isBending ? "bending" : "shear");
        const auto v = number(one, isBending ? "m_knm" : "q_kn"), ratio = number(one, "ratio");
        auto& kept = isBending ? g.m : g.q;
        auto& keptRatio = isBending ? g.mRatio : g.qRatio;
        // (the combination that decides: the greatest ratio, of the same the greatest force)
        if (v && (!kept || ratio.value_or(-1) > keptRatio.value_or(-1) || (ratio == keptRatio && std::abs(*v) > std::abs(*kept)))) kept = v, keptRatio = ratio, (isBending ? g.mLoad : g.qLoad) = words(k, "label");
      }
  }
  for (const auto& row : list(details, "beams"))
    if (const MemberResult* m = own(h->results[0], row))
      for (const auto& s : list(row, "spans"))
        if (const auto over = number(part(s, "deflection"), "span_over"), mm = number(part(s, "deflection"), "with_creep_mm"); over && mm && *over > 0) {
          Greatest& g = greatest[m->id];
          if (!g.over || *over < *g.over) g.over = over, g.sag = mm, g.span = number(s, "span_mm");
        }
  std::vector<std::pair<int, std::pair<const MemberResult*, Force>>> axial;
  for (const auto& row : list(posts, "columns")) {
    const MemberResult* m = own(h->results[1], row);
    const json& c = always(row);
    const auto n = number(c, "n_kn");
    if (!m || !n) continue;
    // (a pull is known as it is: what waits there is who looks at it, not the force)
    const bool open = words(c, "kind") != "tension" && (!list(c, "missing").empty() || words(c, "status") == "not_evaluated");
    const json& storey = part(row, "storey");
    axial.push_back({storey.is_number() ? storey.get<int>() : 0, {m, {std::string(open ? "？" : "") + fixed(std::abs(*n), 2) + (*n >= 0 ? "C" : "T"), m->name + "　" + h->words(m->place), std::abs(*n)}}});
  }
  std::stable_sort(axial.begin(), axial.end(), [](const auto& l, const auto& r) { return l.first < r.first; });
  for (auto& [storey, one] : axial) (*forces)[one.first->id].push_back(std::move(one.second));
  std::vector<std::string> empty;
  for (const auto& f : frames) {
    StructuralFigure one;
    one.id = "stress_frame/" + f.name, one.kind = "stress_frame", one.load = "鉛直";
    one.title = "応力図（鉛直荷重時応力：長期・常時）　" + f.name + " 通り";
    for (const auto* all : {&f.posts, &f.bars})
      for (const Drawn* d : *all)
        if (const auto it = forces->find(d->member->id); it != forces->end())
          for (const auto& force : it->second) {
            FigureMember m = figureMember(*h, *d->member, {std::nullopt, "none"});
            m.text = force.text;
            one.members.push_back(std::move(m));
          }
    if (one.members.empty()) {
      empty.push_back(f.name);
      continue;
    }
    one.lay = [h, f, look](double scale) { return layFrame(*h, f, Load::All, look.get(), scale); };
    out.stress.push_back(std::move(one));
  }
  constexpr std::size_t kMost = 30;
  std::size_t left = 0;
  out.beams.title = "梁の曲げ・せん断・たわみの一番大きい所";
  out.beams.headers = {"階", "部材", "M (kN·m)", "組合せ", "比", "Q (kN)", "組合せ", "比", "たわみ (mm)", "間／たわみ", "状態"};
  for (const auto& m : h->results[0].members) {
    const auto it = greatest.find(m.id);
    if (it == greatest.end() || (!it->second.m && !it->second.q && !it->second.sag)) continue;
    if (out.beams.rows.size() >= kMost) {
      ++left;
      continue;
    }
    const Greatest& g = it->second;
    const auto text = [](const std::optional<double>& v, int decimals) { return v ? fixed(*v, decimals) : std::string("―"); };
    const auto ratio = [](const std::optional<double>& v) { return v ? reportRatioText(*v) : std::string("―"); };
    out.beams.rows.push_back({levelLabel(*h->document, m.storey), m.name + " " + m.section + "　" + h->words(m.place), text(g.m, 2), g.mLoad.empty() ? "―" : g.mLoad, ratio(g.mRatio), text(g.q, 2),
                              g.qLoad.empty() ? "―" : g.qLoad, ratio(g.qRatio), text(g.sag, 1), g.over ? "1/" + fixed(*g.over, 0) : "―", memberStatusWord(m.status)});
  }
  if (!out.beams.rows.empty()) {
    out.beams.notes = {"組合せは、検定比が一番大きくなる物。M・Q と比は「横架材の断面検定」、たわみ（変形増大係数を掛けた値）は「継手・仕口・集中荷重」の計算の答えです。たわみは、支えの間に対して一番大きい間の値です。",
                       "状態は、その梁を見る全部の章を合わせた物です（「未評価」は足りない入力がある梁）。"};
    if (left) out.beams.notes.push_back("検定比の大きい順（超える物が先）に " + std::to_string(kMost) + " 本。ほかに " + std::to_string(left) + " 本あります。");
  }
  out.stressNotes = {"書き方の考え方：曲げモーメント図は描かず、梁は支えの間の中で一番大きい M と Q を 1 組、柱は階ごとの軸力 N を書きます。柱と梁の接合をピンと見て計算しているので、梁の端の M と柱の M はありません。土台は数字を書いていません。"};
  if (!empty.empty()) out.stressNotes.push_back("鉛直荷重時の図を省いた通り（力がまだ 1 つも出ていない）：" + joined(empty));
  horizontalFigures(h, frames, posts, chain, out);
}

void reactionFigures(const std::shared_ptr<const House>& h, StructuralChain& chain, StructuralFigures& out) {
  const json j = json::parse(chain.answer("pressure"), nullptr, false);
  auto regions = std::make_shared<std::vector<Region>>();
  StructuralFigure one;
  one.id = "reaction/vertical", one.kind = "reaction", one.load = "鉛直", one.title = "基礎反力図（鉛直荷重時応力：長期 G＋P）";
  double sum = 0;
  bool whole = true;
  for (const auto& r : list(j, "regions")) {
    Region region;
    region.name = words(r, "name");
    for (const auto& loop : list(r, "outline")) {
      region.loops.emplace_back();
      for (const auto& p : loop) region.loops.back().push_back(P(p.at(0).get<double>(), p.at(1).get<double>()));
    }
    region.pressure = number(r, "pressure_kn_m2");
    if (const auto building = number(r, "building_kn"), stem = number(r, "stem_kn"); region.pressure && building && stem) region.reaction = *building + *stem;
    region.told.ratio = number(r, "ratio");
    region.told.status = words(r, "status") == "within" || words(r, "status") == "over" ? words(r, "status") : "not_evaluated";
    if (region.reaction) sum += *region.reaction;
    else whole = false;
    one.members.push_back({"region:" + region.name, "region", "区画", h->words(region.name), region.told.ratio, region.told.status,
                           (region.reaction ? fixed(*region.reaction, 1) + " kN" : std::string()) + (region.pressure ? "(" + fixed(*region.pressure, 1) + ")" : "") + labelOf(region.told)});
    if (!region.loops.empty() && region.loops.front().size() > 2) regions->push_back(std::move(region));
  }
  if (regions->empty()) {
    out.reactionNotes = {"基礎の区画がまだ読めないので、基礎反力図はありません。"};
    return;
  }
  const std::string total = whole ? "Σ反力の数値＝" + fixed(sum, 1) + " kN" : "Σ反力の数値＝？（反力の出ない区画があります）";
  one.lay = [h, regions, total](double scale) { return layReactions(*h, *regions, total, scale); };
  out.reaction.push_back(std::move(one));
  out.reactionNotes = {"書き方の考え方：反力は、立上りで囲んだ区画ごとに、上に載る重さ（G＋P）と底盤より上の立上りの重さの和。接地圧は、それを区画の底の面積で割った値です（底盤とその下の重さは、地盤の側から引いて比べています）。Σ も同じ範囲の和です。"};
  if (list(j, "overturning").empty()) {
    out.reactionNotes.push_back("水平荷重時の基礎反力図は、地震・風の力がまだ基礎に届いていないので、ありません。");
    return;
  }
  StructuralFigure turn;
  turn.id = "reaction/horizontal", turn.kind = "reaction", turn.load = "水平", turn.title = "基礎反力図（水平荷重時応力：短期、端の接地圧）";
  auto told = std::make_shared<std::map<std::string, std::vector<std::pair<std::string, int>>>>();
  for (const auto& o : list(j, "overturning")) {
    const std::string status = words(o, "status") == "within" || words(o, "status") == "over" ? words(o, "status") : "not_evaluated", direction = words(o, "direction");
    const bool turns = part(o, "turns") == json(true);
    const Told t{number(o, turns ? "turn_ratio" : "ratio"), status};
    const auto pressure = number(o, "pressure_kn_m2");
    const std::string text = std::string(words(o, "cause") == "wind" ? "風 " : "地震 ") + (turns ? "転倒 " : pressure ? fixed(*pressure, 1) + " " : "") + labelOf(t);
    (*told)[direction].push_back({text, colourOf(status)});
    turn.members.push_back({"overturning:" + direction + ":" + words(o, "cause"), "region", "底盤の全体", direction + " 方向", t.ratio, status, text});
  }
  turn.lay = [h, regions, told](double scale) { return layTurning(*h, *regions, *told, scale); };
  out.reaction.push_back(std::move(turn));
  out.reactionNotes.push_back("水平荷重時は、基礎の全体を 1 つの剛体と見た端の接地圧です。区画ごとの反力には分けていません。");
}
}  // namespace

StructuralFigures structuralFigures(StructuralChain& chain) {
  StructuralFigures out;
  const auto h = std::make_shared<const House>(houseOf(chain));
  std::vector<std::string> alone;
  const auto frames = framesOf(*h, alone);
  ratioFigures(h, frames, alone, out);
  stressFigures(h, frames, chain, out);
  reactionFigures(h, chain, out);
  return out;
}

bool structuralFigurePages(ReportPaper& paper, const StructuralFigures& all, FigurePart part, std::vector<std::string>& notes) {
  const auto& figures = part == FigurePart::Ratio ? all.ratio : part == FigurePart::Stress ? all.stress : all.reaction;
  const auto& told = part == FigurePart::Ratio ? all.ratioNotes : part == FigurePart::Stress ? all.stressNotes : all.reactionNotes;
  paper.section(part == FigurePart::Ratio ? "断面検定比図［参考の図］" : part == FigurePart::Stress ? "応力図［参考の図］" : "基礎反力図［参考の図］");
  if (figures.empty() && (part != FigurePart::Stress || all.beams.rows.empty())) {
    paper.paragraph(told.empty() || part != FigurePart::Reaction ? "図にする部材の答えがまだありません。" : told.front());
    return false;
  }
  paper.bullets(told);
  if (part == FigurePart::Stress && !all.beams.rows.empty()) paper.table(all.beams);
  for (const auto& f : figures) {
    bool drawn = false;
    // Upright as far as 1:100; a longer house turned a quarter. A frame starts smaller: two of them to a page.
    const bool frame = f.kind == "ratio_frame" || f.kind == "stress_frame";
    std::vector<std::pair<double, bool>> ways;
    for (const bool turned : {false, true})
      for (const double scale : {50.0, 75.0, 100.0})
        if (!frame || scale > 50) ways.push_back({scale, turned});
    for (const double scale : {125.0, 150.0, 200.0, 250.0, 300.0, 400.0, 500.0}) ways.push_back({scale, false}), ways.push_back({scale, true});
    for (const auto& [scale, turned] : ways) {
      const FigurePaper laid = f.lay(scale);
      if (!paper.figure(laid.sheet, f.title + "　縮尺 1:" + fixed(scale, 0), 1.0, turned)) continue;
      // What the page shows, for the list of the sheets: 「Y7 通り」、「Y7 通り（暴風 X・面外）」.
      if (const auto gap = f.title.rfind("　"); gap != std::string::npos) {
        const std::string place = f.title.substr(gap + std::string("　").size());
        std::string load;
        for (const char* one : {"地震 X", "地震 Y", "暴風 X", "暴風 Y", "長期"})
          if (f.kind == "stress_frame" && f.title.find(one) != std::string::npos) load = std::string("（") + one + (f.title.find("面外") != std::string::npos ? "・面外" : "") + "）";
        std::string& shows = paper.pages().back().shows;
        if (("、" + shows + "、").find("、" + place + load + "、") == std::string::npos) shows += (shows.empty() ? "" : "、") + place + load;
      }
      paper.table(laid.table);
      drawn = true;
      break;
    }
    if (drawn) continue;
    paper.paragraph("図「" + f.title + "」は A4 に入りません。");
    notes.push_back("構造計算書の図「" + f.title + "」：A4 に入りません");
  }
  return true;
}

std::string structuralFiguresJson(const Document& document) {
  StructuralChain chain(document);
  const StructuralFigures all = structuralFigures(chain);
  json figures = json::array(), notes = json::array();
  for (const auto* one : {&all.ratio, &all.stress, &all.reaction})
    for (const auto& f : *one) {
      json members = json::array(), counts = {{"within", 0}, {"over", 0}, {"not_evaluated", 0}};
      for (const auto& m : f.members) {
        if (counts.contains(m.status)) counts[m.status] = counts[m.status].get<int>() + 1;
        members.push_back({{"id", m.id}, {"group", m.group}, {"name", m.name}, {"place", m.place}, {"ratio", m.ratio ? json(*m.ratio) : json(nullptr)}, {"status", m.status}, {"text", m.text}});
      }
      figures.push_back({{"id", f.id}, {"kind", f.kind}, {"title", f.title}, {"load", f.load}, {"counts", counts}, {"members", members}});
    }
  for (const auto* one : {&all.ratioNotes, &all.stressNotes, &all.reactionNotes})
    for (const auto& n : *one) notes.push_back(n);
  return json{{"notice", kStructuralReportNotice}, {"basis", kStructuralFiguresBasis}, {"figures", figures}, {"beams", {{"title", all.beams.title}, {"headers", all.beams.headers}, {"rows", all.beams.rows}}},
              {"notes", notes}, {"paper", "render_drawing_set {\"purpose\": \"structure_figures\"} (these drawings alone) / {\"purpose\": \"structure\"} (in the 構造計算書)"}}
      .dump();
}

}  // namespace sbr::doc
