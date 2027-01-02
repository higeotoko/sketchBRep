// Lane rebarcorner1: the stems' joints and the base's corners, seen from above. The shapes were settled by looking at public drawings
// (their addresses in docs/lanes/rebarcorner1.md); no figure of theirs is used.
#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

#include <BRepAdaptor_Surface.hxx>
#include <BRepTools.hxx>
#include <BRep_Tool.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Pln.hxx>

#include "ConcreteMark.h"  // docs/lanes/codereview17.md
#include "FoundationSectionDraw.h"
#include "FoundationStems.h"
#include "RebarPanels.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/SiteFit.h"

namespace sbr::doc {
namespace {
// An upright face of a stem in plan: on the line m·P = c, from t0 to t1 along u; the concrete is on its minus side when `plus`.
struct Side {
  gp_Vec2d u;
  double c = 0, t0 = 0, t1 = 0;
  bool plus = true;
};
struct Run {
  gp_Vec2d u;
  double c = 0, width = 0, t0 = 0, t1 = 0;
};
gp_Vec2d normalOf(const gp_Vec2d& u) { return {-u.Y(), u.X()}; }

std::vector<Side> sidesOf(const Document& document, const std::string& plan) {
  std::vector<Side> out;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "foundation_stem" || !document.isAncestor(plan, o.id) || o.shape.IsNull()) continue;
    for (TopExp_Explorer e(document.worldShape(o), TopAbs_FACE); e.More(); e.Next()) {
      const TopoDS_Face face = TopoDS::Face(e.Current());
      BRepAdaptor_Surface surface(face);
      if (surface.GetType() != GeomAbs_Plane) continue;
      gp_Dir n = surface.Plane().Axis().Direction();
      if (!surface.Plane().Direct()) n.Reverse();
      if (face.Orientation() == TopAbs_REVERSED) n.Reverse();
      if (std::abs(n.Z()) > 1e-6) continue;
      gp_Vec2d u(-n.Y(), n.X());
      if (u.X() < -1e-6 || (std::abs(u.X()) <= 1e-6 && u.Y() < 0)) u.Reverse();
      Side s;
      s.u = u;
      const gp_Vec2d m = normalOf(u);
      s.plus = m.X() * n.X() + m.Y() * n.Y() > 0;
      s.t0 = 1e300, s.t1 = -1e300;
      for (TopExp_Explorer v(face, TopAbs_VERTEX); v.More(); v.Next()) {
        const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
        const double t = p.X() * u.X() + p.Y() * u.Y();
        s.t0 = std::min(s.t0, t), s.t1 = std::max(s.t1, t), s.c = p.X() * m.X() + p.Y() * m.Y();
      }
      if (s.t1 - s.t0 > 1) out.push_back(s);
    }
  }
  return out;
}

std::vector<Run> runsOf(const std::vector<Side>& sides) {
  constexpr double least = 80, most = 450;
  std::vector<Run> out;
  for (const Side& a : sides) {
    if (!a.plus) continue;
    for (const Side& b : sides) {
      const double w = a.c - b.c, t0 = std::max(a.t0, b.t0), t1 = std::min(a.t1, b.t1);
      if (b.plus || w < least || w > most || t1 - t0 < 1 || std::abs(a.u.Crossed(b.u)) > 1e-4) continue;
      // The nearest face behind it, not one past a gap.
      if (std::any_of(sides.begin(), sides.end(), [&](const Side& s) {
            return std::abs(s.u.Crossed(a.u)) < 1e-4 && s.c < a.c - 1 && s.c > b.c + 1 && std::min(s.t1, t1) - std::max(s.t0, t0) > 1;
          }))
        continue;
      out.push_back({a.u, (a.c + b.c) / 2, w, t0, t1});
    }
  }
  // Pieces of one run, parted by the runs that meet it and by its openings.
  std::sort(out.begin(), out.end(), [](const Run& a, const Run& b) {
    return std::make_tuple(std::llround(std::atan2(a.u.Y(), a.u.X()) * 1e4), std::llround(a.c), std::llround(a.width), a.t0) <
           std::make_tuple(std::llround(std::atan2(b.u.Y(), b.u.X()) * 1e4), std::llround(b.c), std::llround(b.width), b.t0);
  });
  std::vector<Run> joined;
  for (const Run& r : out) {
    if (!joined.empty()) {
      Run& l = joined.back();
      if (std::abs(l.u.Crossed(r.u)) < 1e-4 && std::abs(l.c - r.c) < 2 && std::abs(l.width - r.width) < 2 && r.t0 < l.t1 + most) {
        l.t1 = std::max(l.t1, r.t1);
        continue;
      }
    }
    joined.push_back(r);
  }
  // (an opening's ends face one another too: as short as the stem is wide)
  joined.erase(std::remove_if(joined.begin(), joined.end(), [](const Run& r) { return r.t1 - r.t0 < std::max(300.0, 2 * r.width); }), joined.end());
  return joined;
}
}  // namespace

std::vector<StemNode> stemNodes(const Document& document, const std::string& plan) {
  const std::vector<Run> runs = runsOf(sidesOf(document, plan));
  struct Arm {
    gp_Vec2d way;
    double width;
  };
  struct Meet {
    gp_Pnt2d at;
    std::vector<Arm> arms;
  };
  std::vector<Meet> meets;
  for (std::size_t i = 0; i < runs.size(); ++i)
    for (std::size_t j = i + 1; j < runs.size(); ++j) {
      const Run &a = runs[i], &b = runs[j];
      if (std::abs(a.u.Dot(b.u)) > 1e-3) continue;
      const gp_Vec2d m = normalOf(a.u);
      const double tb = a.c * m.Dot(b.u), ta = b.c * normalOf(b.u).Dot(a.u);  // the crossing along each
      if (ta < a.t0 - b.width - 5 || ta > a.t1 + b.width + 5 || tb < b.t0 - a.width - 5 || tb > b.t1 + a.width + 5) continue;
      const gp_Pnt2d at(a.u.X() * ta + m.X() * a.c, a.u.Y() * ta + m.Y() * a.c);
      auto meet = std::find_if(meets.begin(), meets.end(), [&](const Meet& w) { return w.at.Distance(at) < 60; });
      if (meet == meets.end()) meets.push_back({at, {}}), meet = std::prev(meets.end());
      const auto arm = [&](const gp_Vec2d& way, double width) {
        for (Arm& w : meet->arms)
          if (w.way.Dot(way) > 0.99) {
            w.width = std::max(w.width, width);
            return;
          }
        meet->arms.push_back({way, width});
      };
      if (ta - a.t0 > b.width) arm(-a.u, a.width);
      if (a.t1 - ta > b.width) arm(a.u, a.width);
      if (tb - b.t0 > a.width) arm(-b.u, b.width);
      if (b.t1 - tb > a.width) arm(b.u, b.width);
    }
  std::vector<StemNode> out;
  for (const Meet& m : meets) {
    StemNode n;
    n.at = m.at;
    if (!m.arms.empty()) n.along = gp_Dir2d(m.arms[0].way);
    const auto opposite = [&](const Arm& a) { return std::any_of(m.arms.begin(), m.arms.end(), [&](const Arm& b) { return a.way.Dot(b.way) < -0.99; }); };
    if (m.arms.size() == 2 && !opposite(m.arms[0])) {
      n.kind = StemNode::Kind::Corner;
      n.through = std::max(m.arms[0].width, m.arms[1].width), n.other = std::min(m.arms[0].width, m.arms[1].width);
    } else if (m.arms.size() == 3) {
      n.kind = StemNode::Kind::Tee, n.through = n.other = 0;
      for (const Arm& a : m.arms) (opposite(a) ? n.through : n.other) = std::max(opposite(a) ? n.through : n.other, a.width);
    } else if (m.arms.size() == 4) {
      n.kind = StemNode::Kind::Cross;
      double one = 0, two = 0;
      for (const Arm& a : m.arms) (std::abs(a.way.Dot(m.arms[0].way)) > 0.5 ? one : two) = std::max(std::abs(a.way.Dot(m.arms[0].way)) > 0.5 ? one : two, a.width);
      n.through = std::max(one, two), n.other = std::min(one, two);
    } else {
      continue;
    }
    n.through = std::round(n.through), n.other = std::round(n.other);
    n.place = gridPlace(document, gp_Pnt(n.at.X(), n.at.Y(), 0));
    out.push_back(std::move(n));
  }
  std::stable_sort(out.begin(), out.end(), [](const StemNode& a, const StemNode& b) {
    return std::make_tuple(a.kind, -a.through, -a.other, std::llround(a.at.X() / 50), std::llround(a.at.Y() / 50)) <
           std::make_tuple(b.kind, -b.through, -b.other, std::llround(b.at.X() / 50), std::llround(b.at.Y() / 50));
  });
  return out;
}

namespace rebar {
namespace {
using draw::Pen;
using Mark = draw::SectionInk::Material;
gp_Pnt2d P(double u, double v) { return gp_Pnt2d(u, v); }

// The bars that run along a band, by how deep they lie from its face.
struct Lane {
  double depth = 0, dia = 0;
};
// A place for one more, as near `want` as may be, clear of those there and with the cover on both sides.
std::optional<double> freeDepth(const std::vector<Lane>& there, double want, double dia, double width, double cover) {
  std::optional<double> best;
  const auto attempt = [&](double d) {
    if (d - dia / 2 < cover - 0.5 || d + dia / 2 > width - cover + 0.5) return;
    for (const Lane& l : there)
      if (std::abs(l.depth - d) < (l.dia + dia) / 2 - 0.01) return;
    if (!best || std::abs(d - want) < std::abs(*best - want) - 1e-6) best = d;
  };
  attempt(want);
  for (const Lane& l : there) attempt(l.depth + (l.dia + dia) / 2), attempt(l.depth - (l.dia + dia) / 2);
  return best;
}
std::vector<Lane> lanesOf(const std::vector<double>& depths, double dia) {
  std::vector<Lane> out;
  for (const double d : depths) out.push_back({d, dia});
  return out;
}

struct Extra {  // 隅の補強筋
  std::optional<RebarBar> bar;
  int count = 1;
  std::optional<double> leg;
  std::string words() const {
    if (!bar) return "隅の補強筋 未入力";
    return "隅の補強筋 " + std::to_string(count) + "-" + bar->text + (leg ? "（片足 " + figure(*leg) + "）" : "（片足の長さ 未入力）");
  }
};
Extra extraOf(const Plan& plan) {
  Extra e;
  e.bar = plan.bar("corner");
  if (e.bar) {
    const json& j = plan.bars.at("corner");
    e.count = std::max(1, j.value("count", 1));
    if (j.contains("leg") && j.at("leg").is_number()) e.leg = j.at("leg").get<double>();
  }
  return e;
}
std::string sameShape(const Plan& plan) {
  std::vector<std::string> also;
  for (const char* role : {"bottom", "web"})
    if (plan.bar(role)) also.push_back(barWords(plan.bars, role));
  return barWords(plan.bars, "top") + (also.empty() ? "" : "（" + joined(also, "・") + " も同じ形）");
}
std::vector<std::string> placesOf(const std::vector<StemNode>& nodes) {
  std::vector<std::string> out;
  for (const StemNode& n : nodes) addOnce(out, n.place);
  return out;
}
std::string widthWords(const char* what, double w) { return std::string(what) + " " + figure(w); }

// What a joint is drawn from: the depths of the bars in a stem of this width.
struct Stem {
  double width = 150, upright = 0, uprightDia = 0, pitch = 300;
  std::vector<double> mains;
};
Stem stemOf(const Plan& plan, double width) {
  Stem s;
  s.width = width;
  // How deep the bars lie from the faces: a stem's width alone settles it, as high as it may be and wherever it stands.
  const bool asOuter = std::abs(width - plan.outer.stem) <= std::abs(width - plan.inner.stem);
  StemPiece piece = asOuter ? plan.outer : plan.inner;
  StemBars other;
  const StemBars* bars = asOuter ? &plan.outerBars : &plan.innerBars;
  if (std::abs(piece.stem - width) > 0.6) piece.stem = width, other = stemBars(piece, plan.bars), bars = &other;
  s.mains = depthsOf(piece, *bars, "top");
  if (const auto v = plan.bar("vertical")) {
    const auto at = depthsOf(piece, *bars, "vertical");
    if (!at.empty()) s.upright = at.front(), s.uprightDia = v->dia, s.pitch = std::max(50.0, plan.bars.at("vertical").value("pitch", 300.0));
  }
  return s;
}
std::vector<Lane> occupied(const Stem& s, double dia) {
  std::vector<Lane> out = lanesOf(s.mains, dia);
  if (s.uprightDia > 0) out.push_back({s.upright, s.uprightDia});
  return out;
}

void sayUnset(Panel& p, const Plan& plan, bool lap, bool hold) {
  if (!plan.number("cover_stem")) addOnce(p.unset, "立上りのかぶり厚さ");
  if (lap && !plan.number("lap")) addOnce(p.unset, "重ねの長さ");
  if (hold && !plan.number("anchorage")) addOnce(p.unset, "定着の長さ");
  if (!plan.number("bend")) addOnce(p.unset, "曲げの内法");
}
void coverMark(Panel& p, const Plan& plan, double x, double y, bool stem) {
  const double c = stem ? plan.coverStem : plan.coverBase;
  closeDimension(p.ink, P(x, y), P(x + c, y), P(x - p.U(2), y), coverWords(c, plan.number(stem ? "cover_stem" : "cover_base").has_value()), 2);
}

std::optional<Panel> cornerPanel(const Plan& plan, const std::vector<StemNode>& nodes, double scale) {
  const auto main = plan.bar("top");
  if (!main) return std::nullopt;
  const Stem a = stemOf(plan, nodes[0].through), b = stemOf(plan, nodes[0].other);  // along the top; down the left
  if (a.mains.empty() || b.mains.empty()) return std::nullopt;
  const Extra extra = extraOf(plan);
  Panel p(scale, "立上りの隅（L 形）　" + widthWords("立上りの幅", a.width) + (a.width != b.width ? "・" + figure(b.width) : std::string()));
  p.below = {"所：" + joined(placesOf(nodes), "、")};
  const double d = main->dia, r = plan.bend(d), lap = plan.length("lap", d).value_or(p.U(26));
  const double leg = extra.bar && extra.leg ? *extra.leg : p.U(20);
  const double end = std::max({lap, leg + 0.0}) + std::max(a.mains.back(), b.mains.back()) + p.U(12);
  p.detail.concrete = {P(0, 0), P(end, 0), P(end, -a.width), P(b.width, -a.width), P(b.width, -end), P(0, -end)};
  p.detail.open = {1, 4};
  std::vector<Lane> inA = occupied(a, d), inB = occupied(b, d);
  bool tight = false;
  std::optional<std::pair<double, double>> lapA, lapB;  // the leg's depth and its tip
  for (const double y : a.mains) {
    const auto x = freeDepth(inB, b.mains.front() + d, d, b.width, plan.coverStem);
    if (!x) { tight = true; continue; }
    const double tip = y - d / 2 + lap;
    if (p.put("main", straightBar(*main, {P(end, -y), P(*x, -y), P(*x, -tip)}, r, p.ribs()), "主筋の隅の折り曲げ")) inB.push_back({*x, d}), lapA = lapA ? lapA : std::pair{*x, tip};
  }
  for (const double x : b.mains) {
    const auto y = freeDepth(inA, a.mains.front() + d, d, a.width, plan.coverStem);
    if (!y) { tight = true; continue; }
    const double tip = x - d / 2 + lap;
    if (p.put("main", straightBar(*main, {P(x, -end), P(x, -*y), P(tip, -*y)}, r, p.ribs()), "主筋の隅の折り曲げ")) inA.push_back({*y, d}), lapB = lapB ? lapB : std::pair{*y, tip};
  }
  if (extra.bar || !tight) {
    const double dc = extra.bar ? extra.bar->dia : d;
    const auto x = freeDepth(inB, b.width / 2, dc, b.width, plan.coverStem), y = freeDepth(inA, a.width / 2, dc, a.width, plan.coverStem);
    if (x && y) {
      const std::vector<gp_Pnt2d> line{P(*x - dc / 2 + leg, -*y), P(*x, -*y), P(*x, -(*y - dc / 2 + leg))};
      const gp_Pnt2d tip(*x + leg * 0.55, -*y);
      if (!extra.bar) p.wanted(line, tip, extra.words()), addOnce(p.unset, "隅の補強筋");
      else if (p.put("corner", straightBar(*extra.bar, line, plan.bend(dc), p.ribs()), "隅の補強筋")) {
        p.name(tip, extra.words());
        if (!extra.leg) addOnce(p.unset, "隅の補強筋の長さ");
      }
    } else if (extra.bar) tight = true;
  }
  if (tight) addOnce(p.check, "立上りの幅 " + figure(std::min(a.width, b.width)) + " の中に、かぶりを取って重ねの筋・補強筋を並べる幅がありません（入る分だけ描いています）");
  if (a.uprightDia > 0 && b.uprightDia > 0) {
    const RebarBar up = *plan.bar("vertical");
    p.put("vertical", draw::barCut(P(b.upright, -a.upright), up.dia), "");
    double last = 0;
    for (double k = 1; b.upright + k * a.pitch < end - up.dia; ++k)
      if (p.put("vertical", draw::barCut(P(b.upright + k * a.pitch, -a.upright), up.dia), "")) last = b.upright + k * a.pitch;
    for (double k = 1; a.upright + k * b.pitch < end - up.dia; ++k) p.put("vertical", draw::barCut(P(b.upright, -(a.upright + k * b.pitch)), up.dia), "");
    p.name(P(last > 0 ? last : b.upright, -a.upright), barWords(plan.bars, "vertical"));
  }
  p.name(P(end - p.U(5), -a.mains.back()), sameShape(plan));
  if (lapB) p.name(P(lapB->second - p.U(3), -lapB->first), "もう一方の主筋の端：" + plan.lengthWords("重ね", "lap", d));
  p.name(P(b.width, -end + p.U(6)), "立上り（上端主筋の高さで切った形）");
  if (plan.number("lap")) {
    const std::string words = plan.lengthWords("重ね", "lap", d);
    if (lapA) p.dimension(P(0, -(a.mains.front() - d / 2)), P(0, -lapA->second), gp_Vec2d(-p.U(9), 0), words);
    if (lapB) p.dimension(P(b.mains.front() - d / 2, 0), P(lapB->second, 0), gp_Vec2d(0, p.U(7)), words);
  }
  p.dimension(P(0, -end), P(b.width, -end), gp_Vec2d(0, -p.U(8)), figure(b.width));
  coverMark(p, plan, 0, -end + p.U(4), true);
  sayUnset(p, plan, true, false);
  p.drawBars(), p.breakOpen();
  p.ink.body(p.detail.concrete, foundationConcrete(plan.in), p.detail.open);
  p.finish(end + p.U(9), p.U(2), -end);
  return p;
}

std::optional<Panel> teePanel(const Plan& plan, const std::vector<StemNode>& nodes, double scale) {
  const auto main = plan.bar("top");
  if (!main) return std::nullopt;
  const Stem a = stemOf(plan, nodes[0].through), b = stemOf(plan, nodes[0].other);
  if (a.mains.empty() || b.mains.empty()) return std::nullopt;
  const Extra extra = extraOf(plan);
  Panel p(scale, "立上りの T 字　" + widthWords("通る立上り", a.width) + "・" + widthWords("突き当たる立上り", b.width));
  p.below = {"所：" + joined(placesOf(nodes), "、")};
  const double d = main->dia, r = plan.bend(d), half = b.width / 2, bow = (2 - M_PI / 2) * (r + d / 2);
  const auto hold = plan.length("anchorage", d);
  std::vector<Lane> right = occupied(a, d), left = right;
  // The branch's bars into the run that goes on, each turned the other way from the one before; 定着 along the bar from the run's face.
  struct Leg {
    double x, y, tip;
  };
  std::vector<Leg> legs;
  bool tight = false;
  double reach = p.U(25), reachLeft = p.U(25);
  for (std::size_t k = 0; k < b.mains.size(); ++k) {
    const bool toRight = b.mains.size() == 1 || k % 2 == 1;
    const auto y = freeDepth(toRight ? right : left, a.mains.front() + d, d, a.width, plan.coverStem);
    if (!y) { tight = true; continue; }
    (toRight ? right : left).push_back({*y, d});
    const double x = -half + b.mains[k], go = hold ? *hold - (a.width - *y) + bow : p.U(24);
    legs.push_back({x, *y, go <= r + d ? x : x + (toRight ? go : -go)});
    (toRight ? reach : reachLeft) = std::max(toRight ? reach : reachLeft, std::abs(legs.back().tip) + p.U(8));
  }
  const double leg = extra.bar && extra.leg ? *extra.leg : p.U(18);
  const double down = std::max(p.U(24), leg - a.width / 2 + p.U(10));
  if (b.mains.size() == 1) reachLeft = std::max(reachLeft, leg + p.U(8));
  p.detail.concrete = {P(-reachLeft, 0), P(reach, 0), P(reach, -a.width), P(half, -a.width), P(half, -a.width - down), P(-half, -a.width - down), P(-half, -a.width), P(-reachLeft, -a.width)};
  p.detail.open = {1, 4, 7};
  for (const Leg& l : legs) {
    std::vector<gp_Pnt2d> line{P(l.x, -a.width - down), P(l.x, -l.y)};
    if (std::abs(l.tip - l.x) > 1) line.push_back(P(l.tip, -l.y));
    p.put("main", straightBar(*main, line, r, p.ribs()), "突き当たる立上りの主筋の定着");
  }
  for (const double y : a.mains) p.put("main", straightBar(*main, {P(-reachLeft, -y), P(reach, -y)}, r, p.ribs()), "通る立上りの主筋");
  if (b.mains.size() == 1 && (extra.bar || !tight)) {
    const double dc = extra.bar ? extra.bar->dia : d;
    std::vector<Lane> inB = occupied(b, d);
    const auto x = freeDepth(inB, b.width / 2, dc, b.width, plan.coverStem), y = freeDepth(left, a.mains.front() + d, dc, a.width, plan.coverStem);
    if (x && y) {
      const double u = -half + *x;
      const std::vector<gp_Pnt2d> line{P(u + dc / 2 - leg, -*y), P(u, -*y), P(u, -(*y - dc / 2 + std::max(leg, a.width + p.U(6))))};
      const gp_Pnt2d tip(u, -a.width - p.U(4));
      if (!extra.bar) p.wanted(line, tip, extra.words()), addOnce(p.unset, "隅の補強筋");
      else if (p.put("corner", straightBar(*extra.bar, {line[0], line[1], P(u, -(*y - dc / 2 + leg))}, plan.bend(dc), p.ribs()), "隅の補強筋")) {
        p.name(P(u, -std::min(a.width + p.U(4), *y + leg - p.U(1))), extra.words());
        if (!extra.leg) addOnce(p.unset, "隅の補強筋の長さ");
      }
    } else if (extra.bar) tight = true;
  }
  if (tight) addOnce(p.check, "立上りの幅 " + figure(std::min(a.width, b.width)) + " の中に、かぶりを取って定着の筋・補強筋を並べる幅がありません（入る分だけ描いています）");
  if (a.uprightDia > 0 && b.uprightDia > 0) {
    const RebarBar up = *plan.bar("vertical");
    double last = 0;
    for (double x = -std::floor((reachLeft - up.dia) / a.pitch - 0.5) * a.pitch - a.pitch / 2; x < reach - up.dia; x += a.pitch)
      if (p.put("vertical", draw::barCut(P(x, -a.upright), up.dia), "")) last = x;
    for (double y = a.width + std::min(b.pitch / 2, down / 2); y < a.width + down - up.dia; y += b.pitch) p.put("vertical", draw::barCut(P(-half + b.upright, -y), up.dia), "");
    p.name(P(last, -a.upright), barWords(plan.bars, "vertical"));
  }
  p.name(P(reach - p.U(4), -a.mains.back()), sameShape(plan));
  if (!legs.empty()) {
    const Leg& l = legs.back();
    p.name(P(l.tip - (l.tip > l.x ? 1 : -1) * p.U(3), -l.y), "突き当たる側の主筋の端：" + plan.lengthWords("定着", "anchorage", d) + (hold ? "（通る立上りの面から、鉄筋に沿って）" : ""));
  }
  p.name(P(half, -a.width - down + p.U(5)), "立上り（上端主筋の高さで切った形）");
  p.dimension(P(-half, -a.width - down), P(half, -a.width - down), gp_Vec2d(0, -p.U(8)), figure(b.width));
  p.dimension(P(-reachLeft, 0), P(-reachLeft, -a.width), gp_Vec2d(-p.U(6), 0), figure(a.width));
  coverMark(p, plan, -half, -a.width - down + p.U(4), true);
  sayUnset(p, plan, false, true);
  p.drawBars(), p.breakOpen();
  p.ink.body(p.detail.concrete, foundationConcrete(plan.in), p.detail.open);
  p.finish(reach + p.U(9), p.U(4), -a.width - down);
  return p;
}

std::optional<Panel> crossPanel(const Plan& plan, const std::vector<StemNode>& nodes, double scale) {
  const auto main = plan.bar("top");
  if (!main) return std::nullopt;
  const Stem a = stemOf(plan, nodes[0].through), b = stemOf(plan, nodes[0].other);
  if (a.mains.empty() || b.mains.empty()) return std::nullopt;
  Panel p(scale, "立上りの十字　" + widthWords("立上りの幅", a.width) + (a.width != b.width ? "・" + figure(b.width) : std::string()));
  p.below = {"所：" + joined(placesOf(nodes), "、")};
  const double d = main->dia, r = plan.bend(d), half = b.width / 2, side = half + p.U(24), up = p.U(16), low = -a.width - p.U(16);
  p.detail.concrete = {P(-side, 0),        P(-half, 0),   P(-half, up),  P(half, up),    P(half, 0),        P(side, 0),
                       P(side, -a.width), P(half, -a.width), P(half, low), P(-half, low), P(-half, -a.width), P(-side, -a.width)};
  p.detail.open = {2, 5, 8, 11};
  for (const double y : a.mains) p.put("main", straightBar(*main, {P(-side, -y), P(side, -y)}, r, p.ribs()), "主筋");
  for (const double x : b.mains) p.put("main", straightBar(*main, {P(-half + x, low), P(-half + x, up)}, r, p.ribs()), "主筋");
  if (a.uprightDia > 0 && b.uprightDia > 0) {
    const RebarBar v = *plan.bar("vertical");
    double last = 0;
    for (double x = -std::floor((side - v.dia) / a.pitch - 0.5) * a.pitch - a.pitch / 2; x < side - v.dia; x += a.pitch)
      if (p.put("vertical", draw::barCut(P(x, -a.upright), v.dia), "")) last = x;
    for (double y = -std::floor((up - v.dia) / b.pitch - 0.5) * b.pitch - b.pitch / 2; y < -low - v.dia; y += b.pitch)
      if (y < 0 || y > a.width) p.put("vertical", draw::barCut(P(-half + b.upright, -y), v.dia), "");
    if (last != 0) p.name(P(last, -a.upright), barWords(plan.bars, "vertical"));
  }
  p.name(P(side - p.U(4), -a.mains.back()), sameShape(plan));
  p.name(P(-half + b.mains.back(), low + p.U(8)), "縦横とも通し筋（上下に重ねて交差）");
  p.name(P(half, low + p.U(3)), "立上り（上端主筋の高さで切った形）");
  p.dimension(P(-half, low), P(half, low), gp_Vec2d(0, -p.U(8)), figure(b.width));
  p.dimension(P(-side, 0), P(-side, -a.width), gp_Vec2d(-p.U(6), 0), figure(a.width));
  if (!plan.number("cover_stem")) addOnce(p.unset, "立上りのかぶり厚さ");
  p.drawBars(), p.breakOpen();
  p.ink.body(p.detail.concrete, foundationConcrete(plan.in), p.detail.open);
  p.finish(side + p.U(9), up, low);
  return p;
}

// The corner of a strip's base: the bars at its edges turned and lapped, its 底盤筋 across each way.
std::optional<Panel> footingCornerPanel(const Plan& plan, const std::vector<StemNode>& nodes, double scale) {
  const auto across = plan.bar("footing"), edge = plan.bar("footing_edge");
  if (!across && !edge) return std::nullopt;
  Panel p(scale, "底盤の隅（布基礎）　底盤の幅 " + figure(plan.outer.footing));
  p.below = {"所：" + joined(placesOf(nodes), "、")};
  const double w = plan.outer.footing, s = (w - plan.outer.stem) / 2, cover = plan.coverBase;
  const double lap = edge ? plan.length("lap", edge->dia).value_or(p.U(26)) : 0;
  const double pitch = across ? std::max(50.0, plan.bars.at("footing").value("pitch", 300.0)) : 300;
  const double end = std::max(w + (across ? pitch * 1.2 : p.U(20)), lap + cover + p.U(12));
  p.detail.concrete = {P(0, 0), P(end, 0), P(end, -w), P(w, -w), P(w, -end), P(0, -end)};
  p.detail.open = {1, 4};
  std::optional<double> tipA;
  double e = 0, d = 0;
  if (edge) {
    d = edge->dia, e = cover + d / 2;
    const double r = plan.bend(d);
    p.put("footing_edge", straightBar(*edge, {P(end, -e), P(e + d, -e), P(e + d, -(e - d / 2 + lap))}, r, p.ribs()), "底盤の両端の筋");
    p.put("footing_edge", straightBar(*edge, {P(e, -end), P(e, -(e + d)), P(e - d / 2 + lap, -(e + d))}, r, p.ribs()), "底盤の両端の筋");
    tipA = e - d / 2 + lap;
    p.put("footing_edge", straightBar(*edge, {P(end, -(w - e)), P(cover, -(w - e))}, r, p.ribs()), "底盤の両端の筋");
    p.put("footing_edge", straightBar(*edge, {P(w - e, -end), P(w - e, -cover)}, r, p.ribs()), "底盤の両端の筋");
    p.name(P(end - p.U(5), -e), barWords(plan.bars, "footing_edge"));
    p.name(P(*tipA - p.U(3), -(e + d)), "外の端の筋は隅で曲げる：" + plan.lengthWords("重ね", "lap", d));
    p.name(P(end - p.U(8), -(w - e)), "内の端の筋は、直交する底盤の外の端まで通す");
  }
  if (across) {
    double last = 0;
    for (double x = pitch / 2; x < end - across->dia; x += pitch)
      if (p.put("footing", straightBar(*across, {P(x, -cover), P(x, -(w - cover))}, 0, p.ribs()), "底盤筋")) last = x;
    for (double y = pitch / 2; y < end - across->dia; y += pitch) p.put("footing", straightBar(*across, {P(cover, -y), P(w - cover, -y)}, 0, p.ribs()), "底盤筋");
    p.name(P(last, -w * 0.62), barWords(plan.bars, "footing") + "（隅では縦横とも通す）");
  }
  if (edge && plan.number("lap") && tipA) p.dimension(P(e - d / 2, 0), P(*tipA, 0), gp_Vec2d(0, p.U(7)), plan.lengthWords("重ね", "lap", d));
  p.dimension(P(0, -end), P(w, -end), gp_Vec2d(0, -p.U(8)), figure(w));
  p.name(P(w - s, -end + p.U(5)), "立上りの面（破線）");
  coverMark(p, plan, 0, -end + p.U(4), false);
  if (!plan.number("cover_base")) addOnce(p.unset, "底盤のかぶり厚さ");
  if (edge && !plan.number("lap")) addOnce(p.unset, "重ねの長さ");
  p.drawBars();
  for (const auto& [a, b] : {std::pair{s, w - s}, std::pair{w - s, s}}) {
    (void)b;
    p.ink.path(Pen::Hidden, {P(end, -a), P(a, -a), P(a, -end)}, false);
  }
  p.breakOpen();
  p.ink.body(p.detail.concrete, Mark::None, p.detail.open);
  p.finish(end + p.U(9), p.U(2), -end);
  return p;
}

// The corner of a mat: its bars out into the outer stems, their ends turned up there.
std::optional<Panel> matCornerPanel(const Plan& plan, const std::vector<StemNode>& nodes, double scale) {
  const auto bar = plan.bar("slab");
  if (!bar) return std::nullopt;
  const StemPiece& piece = plan.outer;
  const double face = piece.at - piece.stem / 2;
  double turn = 1e300;
  for (const StemBar& b : plan.outerBars.bars)
    if (b.role == "slab")
      for (const gp_Pnt2d& q : b.shape.centre) turn = std::min(turn, q.X() - face);
  Panel p(scale, "耐圧盤の隅　厚さ " + figure(piece.thick));
  p.below = {"所：" + joined(placesOf(nodes), "、")};
  const json& j = plan.bars.at("slab");
  const double pitch = std::max(50.0, j.value("pitch", 300.0)), d = bar->dia, w = piece.stem;
  const bool both = j.value("both_ways", false);
  const auto at = [&](int k) { return w / 2 + (k + 0.5) * pitch; };
  int n = 1;
  while (n < 6 && at(n) < std::max(w + p.U(40), at(1))) ++n;
  const double end = at(n - 1) + std::min(pitch * 0.45, p.U(12));
  if (turn > w) turn = w / 2;
  p.detail.concrete = {P(0, 0), P(end, 0), P(end, -end), P(0, -end)};
  p.detail.open = {1, 2};
  std::vector<gp_Pnt2d> rises;
  for (int k = 0; k < n; ++k) {
    if (p.put("slab", straightBar(*bar, {P(turn, -at(k)), P(end, -at(k))}, 0, p.ribs()), "底盤筋")) rises.push_back(P(turn, -at(k)));
  }
  for (int k = 0; both && k < n; ++k)
    if (p.put("slab", straightBar(*bar, {P(at(k), -turn), P(at(k), -end)}, 0, p.ribs()), "底盤筋")) rises.push_back(P(at(k), -turn));
  for (const gp_Pnt2d& q : rises) p.ink.bar(draw::barCut(q, d));
  p.name(P(end - p.U(4), -at(0)), barWords(plan.bars, "slab") + (j.value("layers", 1) == 2 ? "（下段。上段も同じ割付で、下段の間に置く）" : ""));
  if (both) p.name(P(at(n - 1), -turn), "端は外周の立上りの中で折り曲げる（黒丸）：" + plan.lengthWords("定着", "anchorage", d));
  else p.name(P(turn, -at(0)), "端は外周の立上りの中で折り曲げる（黒丸）：" + plan.lengthWords("定着", "anchorage", d));
  p.name(P(end - p.U(7), -w), "外周の立上りの面（破線）");
  if (piece.ribDepth > 0) p.name(piece.ribWidth > w + 4 ? P(end - p.U(10), (piece.ribWidth - w) / 2) : P(end - p.U(10), -(w / 2 + piece.ribWidth / 2)), "根入れ部 幅 " + figure(piece.ribWidth) + "（下、破線）");
  p.dimension(P(0, -end), P(w, -end), gp_Vec2d(0, -p.U(8)), figure(w));
  if (n > 1) p.dimension(P(at(n - 2), -end), P(at(n - 1), -end), gp_Vec2d(0, -p.U(8)), "@" + figure(pitch));
  if (!plan.number("anchorage")) addOnce(p.unset, "定着の長さ");
  addOnce(p.notes, "耐圧盤の端の立ち上げの断面は、構造詳細図（べた基礎の断面）にあります。");
  p.drawBars();
  p.ink.path(Pen::Hidden, {P(end, -w), P(w, -w), P(w, -end)}, false);
  if (piece.ribDepth > 0) {
    const double in = w / 2 + piece.ribWidth / 2, out = w / 2 - piece.ribWidth / 2;
    if (std::abs(in - w) > 2) p.ink.path(Pen::Hidden, {P(end, -in), P(in, -in), P(in, -end)}, false);
    if (out < -2) p.ink.path(Pen::Hidden, {P(end, -out), P(out, -out), P(out, -end)}, false);
  }
  p.breakOpen();
  p.ink.body(p.detail.concrete, Mark::None, p.detail.open);
  p.finish(end + p.U(9), p.U(2), -end);
  return p;
}

// How the slab's bars are lapped: side by side, the laps of two neighbours apart.
std::optional<Panel> slabLapPanel(const Plan& plan, double scale) {
  const auto bar = plan.bar("slab");
  if (!bar) return std::nullopt;
  Panel p(scale, "耐圧盤の鉄筋の重ね（上から）");
  const json& j = plan.bars.at("slab");
  const double d = bar->dia, pitch = std::max(50.0, j.value("pitch", 300.0));
  const auto lap = plan.length("lap", d), shift = plan.number("lap_shift");
  const std::string place = plan.bars.value("lap_place", std::string());
  p.below = {"重ねの位置：" + (place.empty() ? std::string("未入力") : place)};
  const double l = lap.value_or(p.U(30)), s = shift.value_or(l + p.U(12)), half = (l + s) / 2 + p.U(9);
  const int rows = 3;
  const double low = -(rows - 0.5) * pitch - d;
  p.detail.concrete = {P(-half, pitch / 2), P(half, pitch / 2), P(half, low), P(-half, low)};
  p.detail.open = {0, 1, 2, 3};
  std::vector<double> middles;
  for (int k = 0; k < rows; ++k) {
    const double y = -k * pitch, m = (k % 2 ? 1 : -1) * s / 2;
    middles.push_back(m);
    p.put("slab", straightBar(*bar, {P(-half, y), P(m + l / 2, y)}, 0, p.ribs()), "底盤筋");
    p.put("slab", straightBar(*bar, {P(m - l / 2, y - d), P(half, y - d)}, 0, p.ribs()), "底盤筋");
  }
  if (j.value("both_ways", false))
    for (double x = -std::floor(half / pitch) * pitch + pitch / 2; x < half - d; x += pitch)
      if (x > -half + d) p.put("slab_across", straightBar(*bar, {P(x, pitch / 2), P(x, low)}, 0, p.ribs()), "底盤筋");
  p.name(P(half - p.U(4), -d), barWords(plan.bars, "slab"));
  p.name(P(middles[0] + l / 2 - p.U(2), 0), plan.lengthWords("重ね", "lap", d));
  p.name(P(middles[1] + l / 2 - p.U(2), -pitch), "隣の鉄筋の重ねとは位置をずらす：" + (shift ? "ずらし " + figure(*shift) : std::string("ずらし 未入力")));
  if (lap) p.dimension(P(middles[0] - l / 2, 0), P(middles[0] + l / 2, 0), gp_Vec2d(0, pitch / 2 + p.U(6)), figure(l));
  if (shift) p.dimension(P(middles[0], low), P(middles[1], low), gp_Vec2d(0, -p.U(8)), "ずらし " + figure(*shift));
  if (!lap) addOnce(p.unset, "重ねの長さ");
  if (!shift) addOnce(p.unset, "隣の重ねとのずらし");
  if (place.empty()) addOnce(p.unset, "重ねの位置");
  p.drawBars();
  p.finish(half + p.U(9), pitch / 2, low);
  return p;
}
}  // namespace

void stemJointPanels(const Document& document, const Plan& plan, std::vector<Make>& out) {
  std::map<std::tuple<int, double, double>, std::vector<StemNode>> groups;
  for (StemNode& n : stemNodes(document, plan.id)) groups[{static_cast<int>(n.kind), -n.through, -n.other}].push_back(n);
  for (const auto& [key, nodes] : groups) {
    const StemNode::Kind kind = nodes[0].kind;
    out.push_back([plan, nodes = nodes, kind](double scale) {
      return kind == StemNode::Kind::Corner ? cornerPanel(plan, nodes, scale) : kind == StemNode::Kind::Tee ? teePanel(plan, nodes, scale) : crossPanel(plan, nodes, scale);
    });
  }
}

std::vector<std::string> jointNotes(const Document& document, const Plan& plan) {
  std::vector<std::string> out;
  if (plan.mat)
    if (const int n = unreadMatCorners(document, plan.id); n > 0)
      out.push_back("要確認：耐圧盤の外形が読み取れないため（耐圧盤の形が無く、外周の立上りがひと回りつながっていない）、耐圧盤の隅の配筋図は描いていません（隅 " + std::to_string(n) + " か所）。");
  if (!plan.bar("top")) {
    out.push_back("上端主筋の入力が無いため、立上りの隅・T 字・十字の図は描いていません。");
    return out;
  }
  for (const StemNode& n : stemNodes(document, plan.id))
    for (const double w : {n.through, n.other})
      if (stemOf(plan, w).mains.empty())
        addOnce(out, "要確認：幅 " + figure(w) + " の立上りには、上端主筋が入力のままでは納まりません。その立上りの隅・T 字・十字の図は描いていません。");
  return out;
}

namespace {
// Lane drawfix3: a mat ends at a corner of the house that sticks out: of the four places round the crossing one alone is on it. Where
// two interior stems meet, or where the house turns inwards, it goes on and its bars with it.
std::optional<bool> slabEndsAt(const FoundationStems& stems, const StemNode& n) {  // none: the outline cannot be read
  int on = 0;
  const double off = std::max(n.through, n.other) / 2 + 20;
  for (const double a : {0.25, 0.75, 1.25, 1.75}) {
    const double turn = std::atan2(n.along.Y(), n.along.X()) + a * M_PI;
    const auto in = stems.within(n.at.X() + off * std::sqrt(2.0) * std::cos(turn), n.at.Y() + off * std::sqrt(2.0) * std::sin(turn));
    if (!in) return std::nullopt;
    on += *in;
  }
  return on == 1;
}
}  // namespace

void basePanels(const Document& document, const Plan& plan, std::vector<Make>& out) {
  const FoundationStems stems(document, plan.id);
  std::vector<StemNode> corners;
  for (StemNode& n : stemNodes(document, plan.id))
    if (n.kind == StemNode::Kind::Corner && (!plan.mat || slabEndsAt(stems, n).value_or(false))) corners.push_back(std::move(n));
  if (!corners.empty()) out.push_back([plan, corners](double scale) { return plan.mat ? matCornerPanel(plan, corners, scale) : footingCornerPanel(plan, corners, scale); });
  if (plan.mat) out.push_back([plan](double scale) { return slabLapPanel(plan, scale); });
}
}  // namespace rebar

int unreadMatCorners(const Document& document, const ObjectId& foundation) {
  return document.kept<int>("unread_mat_corners " + foundation, [&] {
    const FoundationStems stems(document, foundation);
    int count = 0;
    for (const StemNode& n : stemNodes(document, foundation)) count += n.kind == StemNode::Kind::Corner && !rebar::slabEndsAt(stems, n);
    return count;
  });
}
}  // namespace sbr::doc
