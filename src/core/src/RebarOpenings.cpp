// Lane rebarcorner1: the bars round what goes through the foundation: the 人通口 cut down its middle (seen from the side it has its
// own sheet, foundationPassageDetail), and the sleeves of the pipes.
#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

#include "ConcreteMark.h"  // docs/lanes/codereview17.md
#include "FoundationSectionDraw.h"
#include "FoundationStems.h"
#include "RebarPanels.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/PipeSleeves.h"

namespace sbr::doc::rebar {
namespace {
using draw::Pen;
using Mark = draw::SectionInk::Material;
gp_Pnt2d P(double u, double v) { return gp_Pnt2d(u, v); }

// The parts of a bar's line out of the opening o0..o1 of the stem's width (and `clear` off it), each long enough to be a bar.
std::vector<std::vector<gp_Pnt2d>> outOf(const std::vector<gp_Pnt2d>& line, double reach, double o0, double o1, double clear, double least) {
  std::vector<std::vector<gp_Pnt2d>> all(1);
  const auto in = [&](const gp_Pnt2d& p) { return std::abs(p.X()) < reach && p.Y() > o0 - clear && p.Y() < o1 + clear; };
  for (std::size_t k = 0; k < line.size(); ++k) {
    if (k > 0) {
      const gp_Pnt2d a = line[k - 1], b = line[k];
      std::vector<double> at;
      for (const double v : {o0 - clear, o1 + clear})
        if ((a.Y() - v) * (b.Y() - v) < 0) at.push_back((v - a.Y()) / (b.Y() - a.Y()));
      std::sort(at.begin(), at.end());
      for (const double t : at) {
        const gp_Pnt2d q(a.X() + t * (b.X() - a.X()), a.Y() + t * (b.Y() - a.Y()));
        if (std::abs(q.X()) >= reach) continue;
        if (!all.back().empty()) all.back().push_back(q), all.push_back({});
        else all.back().push_back(q);
      }
    }
    if (!in(line[k])) all.back().push_back(line[k]);
  }
  all.erase(std::remove_if(all.begin(), all.end(), [&](const auto& l) {
              double length = 0;
              for (std::size_t k = 1; k < l.size(); ++k) length += l[k - 1].Distance(l[k]);
              return length < least;
            }), all.end());
  return all;
}

// The middle of the longest straight part: where its name points.
gp_Pnt2d longest(const std::vector<std::vector<gp_Pnt2d>>& lines) {
  gp_Pnt2d at = lines[0][0];
  double most = -1;
  for (const auto& l : lines)
    for (std::size_t k = 1; k < l.size(); ++k)
      if (const double d = l[k - 1].Distance(l[k]); d > most) most = d, at = P((l[k - 1].X() + l[k].X()) / 2, (l[k - 1].Y() + l[k].Y()) / 2);
  return at;
}

std::optional<Panel> passagePanel(const Plan& plan, const json& passage, const std::string& place, double scale) {
  const json rf = passage.at("reinforcement");
  const StemPiece& piece = plan.inner;
  const double h = passage.value("height", 330.0), sh = piece.top;
  const bool fromTop = passage.value("from", std::string(plan.mat ? "bottom" : "top")) == "top";
  const double o0 = fromTop ? sh - h : 0, o1 = fromTop ? sh : h, half = piece.stem / 2, room = fromTop ? o0 : sh - o1;
  if (h <= 0 || h > sh + 0.5) return std::nullopt;
  Panel p(scale, "人通口の縦の断面　立上りの幅 " + figure(piece.stem));
  p.below = {"所：" + place + "。人通口の真ん中で切った形（横から見た配筋は「人通口まわりの補強」）"};
  StemPiece shown = piece;
  shown.at = 0;
  if (plan.mat) shown.left = shown.right = half + p.U(28);
  if (fromTop) shown.top = std::max(1.0, o0);
  p.detail.concrete = stemConcrete(shown, &p.detail.open);
  if (!fromTop) p.detail.hole = {P(-half, o0), P(half, o0), P(half, o1), P(-half, o1)};
  const double cs = plan.coverStem;
  // The stem's section as it is beside the opening, what the opening takes away left out.
  StemPiece whole = piece;
  whole.at = 0, whole.left = shown.left, whole.right = shown.right;
  const StemBars made = stemBars(whole, plan.bars, p.ribs());
  for (const std::string& w : made.check) addOnce(p.check, w);
  if (room > 1 && room < 2 * cs + 10) addOnce(p.check, "人通口の" + std::string(fromTop ? "下" : "上") + "に残るコンクリートは " + figure(room) + " mm で、かぶりを取って鉄筋を通す高さがありません（横筋は残りの真ん中に描いています。通らない鉄筋は描いていません）");
  std::map<std::string, gp_Pnt2d> named;
  for (const StemBar& b : made.bars) {
    if (b.shape.cut) {
      const gp_Pnt2d c = b.shape.centre[0];
      const double keep = b.shape.dia / 2 + cs;
      if (std::abs(c.X()) < half + 1 && c.Y() > o0 - keep + 0.5 && c.Y() < o1 + keep - 0.5) continue;
      if (p.put(b.role, b.shape, "")) named.emplace(b.role, c);
      continue;
    }
    const auto lines = outOf(b.shape.centre, half + 1, o0, o1, cs, 4 * b.shape.dia);
    if (lines.size() == 1 && lines[0].size() == b.shape.centre.size()) {
      if (p.put(b.role, b.shape, "")) named.emplace(b.role, longest({b.shape.centre}));
      continue;
    }
    const auto bar = parseRebarBar((b.shape.dia > 0 && plan.bar(b.role.c_str())) ? plan.bar(b.role.c_str())->text : std::string());
    std::vector<std::vector<gp_Pnt2d>> placed;
    for (const auto& l : lines)
      if (bar && p.put(b.role, straightBar(*bar, l, 0, p.ribs()), "")) placed.push_back(l);
    if (!placed.empty()) named.emplace(b.role, longest(placed));
  }
  // The 横筋 over (under) the opening, inside the 縦筋 as the main bars are.
  const auto level = rf.contains("bar") && rf.at("bar").is_string() ? parseRebarBar(rf.at("bar").get<std::string>()) : std::nullopt;
  if (level) {
    const double d = level->dia, edge = fromTop ? o0 : o1, way = fromTop ? -1 : 1, v = edge + way * std::min(cs + d / 2, room / 2);
    const auto mains = depthsOf(piece, plan.innerBars, "top");
    double u = mains.empty() ? 0 : -half + mains.front();
    const auto clear = [&](double x) { return std::none_of(p.detail.bars.begin(), p.detail.bars.end(), [&](const StemBar& b) { return barsClash(draw::barCut(P(x, v), d), b.shape); }); };
    for (double off = 0; !clear(u) && off < piece.stem; off += 1)
      if (u + off < half - cs - d / 2 && clear(u + off)) u += off;
    if (p.put("bar", draw::barCut(P(u, v), d), "開口の横筋")) p.name(P(u, v), "開口の横筋 " + level->text);
    if (room >= 2 * cs + d - 0.5) closeDimension(p.ink, P(half * 0.6, std::min(edge, edge + way * cs)), P(half * 0.6, std::max(edge, edge + way * cs)), P(half + p.U(1.5), edge + way * cs / 2), coverWords(cs, plan.number("cover_stem").has_value()), 0);
  } else addOnce(p.unset, "開口の横筋");
  for (const auto& [role, at] : named)
    if (role != "slab_across") p.name(at, barWords(plan.bars, role) + (role == "vertical" ? "（開口の所は切る）" : ""));
  p.name(P(half, fromTop ? o0 + h * 0.4 : (o0 + o1) / 2), "人通口 高さ " + figure(h) + "（奥に開口の脇が見える）");
  if (!plan.number("cover_stem")) addOnce(p.unset, "立上りのかぶり厚さ");
  p.dimension(P(-half, o0), P(-half, o1), gp_Vec2d(-(std::max(shown.reach(), plan.mat ? shown.left : 0.0) - half) - p.U(6), 0), figure(h));
  if (!fromTop && room > 1) p.dimension(P(-half, o1), P(-half, sh), gp_Vec2d(-(std::max(shown.reach(), plan.mat ? shown.left : 0.0) - half) - p.U(6), 0), figure(room));
  p.drawBars();
  if (!fromTop) p.ink.body(p.detail.hole, Mark::None, {}, 0.25);
  else p.ink.path(Pen::Visible, {P(-half, o0), P(-half, sh), P(half, sh), P(half, o0)}, false);
  p.breakOpen();
  p.ink.body(p.detail.concrete, foundationConcrete(plan.in), p.detail.open);
  p.finish(std::max(shown.reach(), plan.mat ? shown.right : 0.0) + p.U(9), sh, shown.foot());
  return p;
}

// The largest figure in the words that can be a diameter (a water pipe's 「13・16A」 too: its nominal size).
std::optional<double> diameterIn(const std::string& words) {
  std::optional<double> most;
  for (std::size_t k = 0; k < words.size();) {
    if (words[k] < '0' || words[k] > '9') { ++k; continue; }
    std::size_t end = k;
    while (end < words.size() && ((words[end] >= '0' && words[end] <= '9') || words[end] == '.')) ++end;
    const double v = std::strtod(words.substr(k, end - k).c_str(), nullptr);
    if (v >= 10 && v <= 800) most = std::max(most.value_or(0), v);
    k = end;
  }
  return most;
}

// Lane drawfix3: the stem a sleeve goes through, as it is there: its own height and width, on the house's outside or within it.
struct Through {
  StemPiece piece;
  StemBars made;
  std::string side;                  // 「外周」「内部」; empty: it cannot be told and makes no difference
};
std::optional<Through> stemThrough(const Plan& plan, const FoundationStems& stems, const PipeSleeve& s) {
  const auto here = stems.at(s.at, s.way);
  // (standing on another height than the plan's: a place dug down or a step, whose bars are not these)
  if (!here || std::abs(here->low - plan.base) > 1.0) return std::nullopt;
  if (!here->outer && plan.mat && (plan.outer.ribWidth != plan.inner.ribWidth || plan.outer.ribDepth != plan.inner.ribDepth)) return std::nullopt;
  Through t;
  t.piece = here->outer.value_or(true) ? plan.outer : plan.inner;
  t.piece.stem = std::round(here->width * 10) / 10, t.piece.top = std::round((here->top - plan.base) * 10) / 10;
  t.made = stemBars(t.piece, plan.bars);
  t.side = !here->outer ? "" : *here->outer ? "外周" : "内部";
  return t;
}

struct Pierced {
  std::vector<PipeSleeve> sleeves;
  Through stem;                      // of one through a stem
  double dia = 0;
  bool given = false;                // the sleeve's own diameter (else the pipe's)
};

std::optional<Panel> sleevePanel(const Document& document, const Plan& plan, const Pierced& all, double scale) {
  const PipeSleeve& s = all.sleeves[0];
  const bool flat = s.upright();
  std::vector<std::string> places;
  bool alike = true;
  for (const PipeSleeve& one : all.sleeves) {
    places.push_back(one.name() + "（" + gridPlace(document, one.at) + "）");
    alike = alike && std::abs(one.at.Z() - s.at.Z()) < 5;
  }
  const double R = all.dia / 2, cs = flat ? plan.coverBase : plan.coverStem;
  const StemPiece& piece = all.stem.piece;
  const StemBars& made = all.stem.made;
  std::string part = s.part;
  if (const auto word = part.find("立上り"); word != std::string::npos && !flat && !all.stem.side.empty()) part.insert(word, all.stem.side + "の");
  std::vector<std::string> pipes;
  for (const PipeSleeve& one : all.sleeves)
    for (const std::string& pipe : one.pipes) addOnce(pipes, pipe);
  Panel p(scale, "スリーブの補強（" + part + (flat ? "を上から見る" : "を横から見る") + "）");
  p.below = {"所：" + joined(places, "、")};
  std::string rest;
  std::vector<SleeveBar> bars = sleeveBarsOf(s.bars, &rest);
  const auto hold = [&](double dia) { return plan.length("anchorage", dia); };
  double half = R + p.U(38);
  for (const SleeveBar& b : bars) half = std::max(half, (R + cs + b.bar.dia) * 1.42 + (hold(b.bar.dia) ? *hold(b.bar.dia) * (b.way == 'd' ? 0.71 : 1.0) : 0.0) + p.U(8));
  // The middle of the sleeve is 0,0 of the opening; v is the plan's heights in a stem.
  const double z = flat ? 0 : s.at.Z() - plan.base, top = flat ? half : piece.top, low = flat ? -half : piece.foot();
  if (z + R > top - 1 || z - R < low + 1) return std::nullopt;
  p.detail.concrete = {P(-half, low), P(half, low), P(half, top), P(-half, top)};
  p.detail.open = flat ? std::vector<std::size_t>{0, 1, 2, 3} : std::vector<std::size_t>{1, 3};
  for (int k = 0; k < 48; ++k) p.detail.hole.push_back(P(R * std::cos(k * M_PI / 24), z + R * std::sin(k * M_PI / 24)));
  // The bars round it.
  bool bentLevel = false;
  std::map<char, int> done;
  for (const SleeveBar& b : bars) {
    const double d = b.bar.dia, l = hold(d).value_or(p.U(11));
    const auto off = [&](int k) { return R + cs + d / 2 + k * 3 * d; };
    std::optional<gp_Pnt2d> tip;
    for (int k = 0; k < b.count; ++k) {
      if (b.way == 'd') {
        // Side k of a lozenge round it, `l` on past each of its corners at 45°; at the cover bent level, the rest along it.
        const double r = off(k / 4), sx = k % 4 == 0 || k % 4 == 3 ? 1 : -1, sy = k % 4 < 2 ? 1 : -1, c = r * std::sqrt(2.0), more = l / std::sqrt(2.0);
        const double hi = flat ? 1e9 : top - plan.coverStem - d / 2, lo = flat ? -1e9 : low + plan.coverBase + d / 2;
        const auto end = [&](double x, double v, double wx, double wv) {
          const double room = std::max(0.0, wv > 0 ? hi - v : v - lo), go = std::min(more, room);
          std::vector<gp_Pnt2d> points{P(x + wx * go, v + wv * go)};
          if (more - go > 0.5) {
            bentLevel = true;
            if (hold(d)) points.push_back(P(points[0].X() + wx * (more - go) * std::sqrt(2.0), points[0].Y()));
          }
          return points;
        };
        std::vector<gp_Pnt2d> line = end(sx * c, z, sx, -sy);
        std::reverse(line.begin(), line.end());
        for (const gp_Pnt2d& q : end(0, z + sy * c, -sx, sy)) line.push_back(q);
        if (p.put("sleeve_d", straightBar(b.bar, line, plan.bend(d), p.ribs()), "スリーブの斜め筋") && sx > 0) {
          const double part = std::min(more, sy > 0 ? z - lo : hi - z) * 0.6;
          const gp_Pnt2d at(c + part, z - sy * part);
          if (!tip || at.X() > tip->X()) tip = at;
        }
      } else if (b.way == 'v') {
        const double x = (k % 2 ? -1 : 1) * off(k / 2);
        const double v0 = flat ? z - R - l : low + plan.coverBase + d, v1 = flat ? z + R + l : top - plan.coverStem;
        if (p.put("sleeve_v", straightBar(b.bar, {P(x, v0), P(x, v1)}, 0, p.ribs()), "スリーブの縦の補強筋") && x > 0) tip = P(x, v0 + (v1 - v0) * 0.12);
      } else {
        const double v = z + (k % 2 ? -1 : 1) * off(k / 2), x = R + l + cs;
        if (p.put("sleeve_h", straightBar(b.bar, {P(-x, v), P(x, v)}, 0, p.ribs()), "スリーブの横の補強筋")) tip = P(x - p.U(2), v);
      }
    }
    if (tip) p.name(*tip, std::string(b.way == 'd' ? "斜め " : b.way == 'v' ? "縦 " : "横 ") + std::to_string(b.count) + "-" + b.bar.text +
                              (hold(d) ? b.way == 'v' && !flat ? std::string() : "（" + plan.lengthWords("定着", "anchorage", d) + "）"
                                       : b.way == 'v' && !flat ? std::string() : std::string("（定着 未入力）")));
    if (!hold(d) && !(b.way == 'v' && !flat)) addOnce(p.unset, "定着の長さ");
  }
  if (s.bars.empty()) {
    const double r = (R + cs) * std::sqrt(2.0);
    std::vector<gp_Pnt2d> ring{P(r, z)};  // kept in the stem
    for (const double way : {1.0, -1.0}) {
      const double most = flat ? 1e9 : way > 0 ? top - cs - z : z - low - cs, x = -way * std::max(0.0, r - std::max(most, 0.0));
      if (most < r) ring.push_back(P(-x, z + way * most)), ring.push_back(P(x, z + way * most));
      else ring.push_back(P(0, z + way * r));
      ring.push_back(P(-way * r, z));
    }
    p.wanted(ring, P(r, z), "補強筋 未入力");
    addOnce(p.unset, "スリーブの補強筋");
  } else if (!rest.empty()) {
    p.name(P(R, z), "補強（入力の字）：" + s.bars);
    addOnce(p.check, s.name() + " の補強の字「" + rest + "」は、鉄筋の形に読めないため描いていません（「斜め 4-D13・縦 2-D13・横 2-D10」の形で入れると描きます）");
  }
  if (bentLevel) addOnce(p.check, "スリーブの斜め筋は 45° のままでは立上りの高さに納まらず、かぶりの所で水平に折って描いています（納まりは設計で決めます）");
  // The concrete's own bars, clear of the sleeve.
  const auto across = [&](const char* role, const RebarBar& bar, double v) {
    const double d = bar.dia, off = std::abs(v - z), need = R + cs + d / 2;
    if (off >= need - 0.5) return p.put(role, straightBar(bar, {P(-half, v), P(half, v)}, 0, p.ribs()), "");
    const double x = R + cs;
    p.put(role, straightBar(bar, {P(-half, v), P(-x, v)}, 0, p.ribs()), "");
    addOnce(p.check, std::string("スリーブに") + (role == std::string("top") ? "上端主筋" : role == std::string("bottom") ? "下端主筋" : role == std::string("web") ? "腹筋" : "底盤筋") + "が当たる所があります（切った形で描いています。高さをずらすか、補強を決めます）");
    return p.put(role, straightBar(bar, {P(x, v), P(half, v)}, 0, p.ribs()), "");
  };
  const auto upright = [&](const char* role, const RebarBar& bar, double pitch, double v0, double v1) {
    double last = -1e300;
    std::vector<double> at;
    const double d = bar.dia, clear = R + cs + d / 2;
    for (double x = -std::floor((half - d) / pitch - 0.5) * pitch - pitch / 2; x < half - d; x += pitch) {
      if (x < -half + d) continue;
      double u = x;
      if (std::abs(u) < clear) u = u < 0 ? -clear : clear, addOnce(p.notes, "スリーブに当たる縦の鉄筋は、切らずに脇へ寄せて描いています。");
      // (beside the sleeve's own upright bars, not on them)
      for (const SleeveBar& b : bars)
        if (b.way == 'v')
          for (int k = 0; k < b.count; k += 2)
            if (const double w = R + cs + b.bar.dia / 2 + (k / 2) * 3 * b.bar.dia; std::abs(std::abs(u) - w) < b.bar.dia + d) u = (u < 0 ? -1 : 1) * (w + b.bar.dia + d);
      if (std::any_of(at.begin(), at.end(), [&](double o) { return std::abs(o - u) < 2 * d; })) continue;
      if (p.put(role, straightBar(bar, {P(u, v0), P(u, v1)}, 0, p.ribs()), "")) at.push_back(u), last = u;
    }
    if (last > -1e299) p.name(P(last, v0 + (v1 - v0) * 0.22), barWords(plan.bars, role));
  };
  if (flat) {
    if (const auto slab = plan.bar("slab")) {
      const double pitch = std::max(50.0, plan.bars.at("slab").value("pitch", 300.0)), clear = R + cs + slab->dia / 2;
      std::optional<double> last;
      for (double v = -std::floor(half / pitch - 0.5) * pitch - pitch / 2; v < half - slab->dia; v += pitch) {
        const double at = std::abs(v) < clear ? (v < 0 ? -clear : clear) : v;
        if (v > -half + slab->dia && across("slab", *slab, at)) last = last ? *last : at;
      }
      if (last) p.name(P(half - p.U(5), *last), barWords(plan.bars, "slab"));
      if (plan.bars.at("slab").value("both_ways", false)) {
        for (double x = -std::floor(half / pitch - 0.5) * pitch - pitch / 2; x < half - slab->dia; x += pitch)
          if (x > -half + slab->dia) p.put("slab", straightBar(*slab, {P(std::abs(x) < clear ? (x < 0 ? -clear : clear) : x, -half), P(std::abs(x) < clear ? (x < 0 ? -clear : clear) : x, half)}, 0, p.ribs()), "");
        addOnce(p.notes, "耐圧盤のスリーブに当たる鉄筋は、切らずに脇へ寄せて描いています。");
      }
    }
  } else {
    for (const char* role : {"top", "web", "bottom"}) {
      const auto bar = plan.bar(role);
      if (!bar) continue;
      std::vector<double> at;
      for (const StemBar& b : made.bars)
        if (b.role == role && b.shape.cut && std::none_of(at.begin(), at.end(), [&](double v) { return std::abs(v - b.shape.centre[0].Y()) < 1; })) at.push_back(b.shape.centre[0].Y());
      for (const double v : at)
        if (across(role, *bar, v) && v == at.front()) p.name(P(half - p.U(role[0] == 'w' ? 7 : 4), v), barWords(plan.bars, role));
    }
    if (const auto v = plan.bar("vertical")) {
      double v0 = 1e300, v1 = -1e300;
      for (const StemBar& b : made.bars)
        if (b.role == "vertical")
          for (const gp_Pnt2d& q : b.shape.centre) v0 = std::min(v0, q.Y()), v1 = std::max(v1, q.Y());
      if (v1 > v0) upright("vertical", *v, std::max(50.0, plan.bars.at("vertical").value("pitch", 300.0)), v0, v1);
    }
  }
  p.drawBars();
  if (2 * R >= p.U(7)) p.ink.words(P(0, z), figure(all.dia) + "φ", 1);
  p.ink.body(p.detail.hole, Mark::None, {}, 0.35);
  if (!flat) p.ink.line(Pen::Visible, P(-half, 0), P(half, 0));
  p.breakOpen();
  p.ink.body(p.detail.concrete, flat ? Mark::None : foundationConcrete(plan.in), p.detail.open);
  p.name(P(R * 0.71, z - R * 0.71), all.given ? "スリーブ " + s.sleeve : "スリーブの径 未入力（管 " + joined(pipes, "・") + " の字の径で描く）");
  if (!all.given) addOnce(p.unset, "スリーブの径");
  if (!plan.number(flat ? "cover_base" : "cover_stem")) addOnce(p.unset, flat ? "底盤のかぶり厚さ" : "立上りのかぶり厚さ");
  if (!flat) {
    p.dimension(P(-half, low), P(-half, top), gp_Vec2d(-p.U(14), 0), figure(top - low));
    if (alike) p.dimension(P(-half, z), P(-half, top), gp_Vec2d(-p.U(7), 0), figure(top - z));
    else addOnce(p.notes, "スリーブの高さは所ごとに違います（図は " + s.name() + " の高さ。ほかは「基礎を貫くスリーブ」の表）。");
  }
  p.finish(half + p.U(9), top, low);
  return p;
}
// What a sleeve meets at its height: out of the concrete, or which of the stem's bars. Only those alike share a drawing.
std::string metBy(const Plan& plan, const Through& stem, const PipeSleeve& s, double R) {
  if (s.upright()) return {};
  const StemPiece& piece = stem.piece;
  const double z = s.at.Z() - plan.base;
  if (z + R > piece.top - 1 || z - R < piece.foot() + 1) return "out";
  std::string met;
  for (const StemBar& b : stem.made.bars)
    if (b.shape.cut && (b.role == "top" || b.role == "web" || b.role == "bottom") && std::abs(b.shape.centre[0].Y() - z) < R + plan.coverStem + b.shape.dia / 2 - 0.5) met += b.role + " ";
  return met;
}
}  // namespace

std::vector<SleeveBar> sleeveBarsOf(const std::string& words, std::string* rest) {
  std::vector<SleeveBar> out;
  std::string left, text = words;
  for (const char* mark : {"、", "・", "，", "＋", "/", ",", "+", "　"})
    for (std::size_t at; (at = text.find(mark)) != std::string::npos;) text.replace(at, std::string(mark).size(), "\n");
  for (std::size_t from = 0; from <= text.size();) {
    const std::size_t end = std::min(text.find('\n', from), text.size());
    std::string part = text.substr(from, end - from);
    from = end + 1;
    part.erase(std::remove(part.begin(), part.end(), ' '), part.end());
    if (part.empty()) continue;
    SleeveBar b;
    std::string body;
    for (const auto& [name, way] : {std::pair{"斜め筋", 'd'}, std::pair{"斜め", 'd'}, std::pair{"斜筋", 'd'}, std::pair{"縦筋", 'v'}, std::pair{"縦", 'v'}, std::pair{"横筋", 'h'}, std::pair{"横", 'h'}})
      if (part.rfind(name, 0) == 0) {
        b.way = way, body = part.substr(std::string(name).size());
        break;
      }
    const std::size_t dash = body.find('-');
    const auto bar = dash != std::string::npos && dash > 0 && dash < 3 ? parseRebarBar(body.substr(dash + 1)) : std::nullopt;
    const int count = bar && std::all_of(body.begin(), body.begin() + static_cast<std::ptrdiff_t>(dash), [](char c) { return c >= '0' && c <= '9'; }) ? std::atoi(body.c_str()) : 0;
    if (count < 1 || count > 16) {
      left += (left.empty() ? "" : "・") + part;
      continue;
    }
    b.count = count, b.bar = *bar;
    out.push_back(std::move(b));
  }
  if (rest) *rest = left;
  return out;
}

void openingPanels(const Document& document, const Plan& plan, bool first, std::vector<Make>& out, std::vector<std::string>& notes) {
  const json passages = foundationPassageRows(plan.manifest);
  std::vector<std::string> places;
  json shown;
  for (const auto& p : passages) {
    const json rf = p.value("reinforcement", json());
    if (!rf.is_object() || rf.empty() || p.value("from", std::string()) == "step") continue;
    if (shown.is_null()) shown = p;
    if (p.value("height", 330.0) == shown.value("height", 330.0) && rf == shown.at("reinforcement") && p.contains("at") && p.at("at").size() == 2)
      addOnce(places, gridPlace(document, gp_Pnt(p.at("at")[0].get<double>(), p.at("at")[1].get<double>(), 0)));
  }
  if (!shown.is_null()) out.push_back([plan, shown, places](double scale) { return passagePanel(plan, shown, joined(places, "、"), scale); });
  // The sleeves are the house's: each drawn with the plan whose stem it goes through, told (or through a slab) with the first.
  std::map<std::tuple<bool, std::string, std::string, std::string, std::string, long, long, long, std::string>, Pierced> groups;
  const FoundationStems stems(document, plan.id);
  std::vector<std::string> unread, outside, noHeight, inPassage, noStem;
  for (const PipeSleeve& s : pipeSleeves(document).sleeves) {
    if (s.upright() && !first) continue;
    // Lane drawfix3: what cannot be known is said, not drawn at a height or in a stem taken for it.
    if (!s.upright() && (s.inPassage || !s.open.empty())) {
      if (first) (s.inPassage ? inPassage : noHeight).push_back(s.name());
      continue;
    }
    std::optional<Through> stem = s.upright() ? Through{} : stemThrough(plan, stems, s);
    if (!stem) {
      const auto others = first ? plansWithBars(document) : std::vector<Plan>{};
      if (first && std::none_of(others.begin(), others.end(), [&](const Plan& other) { return other.id != plan.id && stemThrough(other, FoundationStems(document, other.id), s); })) noStem.push_back(s.name());
      continue;
    }
    const auto own = diameterIn(s.sleeve);
    std::optional<double> dia = own;
    for (const std::string& pipe : s.pipes)
      if (const auto d = own ? std::nullopt : diameterIn(pipe)) dia = std::max(dia.value_or(0), *d);
    // (of one shape, one drawing, whatever the pipes are called)
    const std::string hole = s.sleeve.empty() ? "管 " + figure(dia.value_or(0)) : s.sleeve;
    Pierced& g = groups[{s.upright(), s.part, stem->side, hole, s.bars, std::lround(s.length / 10), std::lround(stem->piece.stem), std::lround(stem->piece.top), metBy(plan, *stem, s, dia.value_or(0) / 2)}];
    g.sleeves.push_back(s), g.dia = dia.value_or(0), g.given = own.has_value(), g.stem = *stem;
  }
  for (const auto& [key, g] : groups) {
    std::vector<std::string>* told = g.dia <= 0 ? &unread : !sleevePanel(document, plan, g, 20) ? &outside : nullptr;
    if (told) for (const PipeSleeve& s : g.sleeves) told->push_back(s.name());
    else out.push_back([&document, plan, g = g](double scale) { return sleevePanel(document, plan, g, scale); });
  }
  const auto names = [](const std::vector<std::string>& list) { return "スリーブ " + joined(namesTogether(list), "・"); };
  if (!inPassage.empty()) notes.push_back("要確認：" + names(inPassage) + " は、人通口の幅の中にあります。立上りの補強の図には描いていません（未評価）。位置を動かすか、人通口まわりの補強と合わせて決めます。");
  if (!noHeight.empty()) notes.push_back(names(noHeight) + " は、高さが未入力の排水管です（勾配・ますの管底など。「基礎を貫くスリーブ」の表）。どの鉄筋に当たるかは未評価で、図は描いていません。");
  if (!noStem.empty()) notes.push_back("要確認：" + names(noStem) + " は、通る立上りの形を読み取れない所（段差・掘り下げなど）にあるため、図は描いていません（未評価）。");
  if (!unread.empty()) notes.push_back("スリーブ " + joined(unread, "・") + " は、管の径もスリーブの径も未入力のため描いていません。");
  if (!outside.empty()) notes.push_back("要確認：スリーブ " + joined(outside, "・") + " は、立上りの中に全部は入らない高さのため描いていません（「基礎を貫くスリーブ」の表で高さを確かめます）。");
}
}  // namespace sbr::doc::rebar
