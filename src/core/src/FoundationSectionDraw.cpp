// Lane rebardraw1: FoundationSectionDraw.h.
#include "FoundationSectionDraw.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "DrawingInternal.h"
#include "GroundWork.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/SpecInputs.h"

namespace sbr::doc {
namespace {
using draw::BarShape;
using draw::Loop;
using draw::Pen;
using draw::SectionInk;
using nlohmann::json;
using Mark = SectionInk::Material;

std::string figure(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%g", std::round(v * 10) / 10);
  return b;
}
Loop box(double u0, double v0, double u1, double v1) { return {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}}; }
}  // namespace

std::optional<AnchorBolt> anchorBoltOf(const Document& document, double stemTop) {
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "anchor_bolt") continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    const double gap = 2 * b.GetGap();
    const double dia = std::round((std::min(x1 - x0, y1 - y0) - gap) * 10) / 10;
    if (dia < 4 || dia > 60 || z0 > stemTop || z1 < stemTop) continue;  // (another storey's, or not a bolt's shape)
    return AnchorBolt{dia, z0 + gap / 2, z1 - gap / 2};
  }
  return std::nullopt;
}

void drawAnchorBolt(SectionInk& ink, double u, const AnchorBolt& bolt, double seat) {
  const double r = bolt.dia / 2, washer = bolt.dia * 0.35;
  const double nut = std::min(bolt.dia * 0.9, std::max(bolt.dia * 0.4, bolt.high - seat - washer - bolt.dia * 0.15));
  if (bolt.high > seat + washer + nut * 0.5) {
    // The nut's three faces, on the washer.
    const Loop hexagon = box(u - bolt.dia * 0.92, seat + washer, u + bolt.dia * 0.92, seat + washer + nut);
    for (const double at : {-0.46, 0.46}) ink.line(Pen::Visible, {u + bolt.dia * at, seat + washer}, {u + bolt.dia * at, seat + washer + nut}, 0.13);
    ink.path(Pen::Visible, hexagon, true, 0.25);
    ink.hide(hexagon);
    const Loop plate = box(u - bolt.dia * 1.7, seat, u + bolt.dia * 1.7, seat + washer);
    ink.path(Pen::Visible, plate, true, 0.25);
    ink.hide(plate);
  }
  // The model's bolt is a stand-in (no product, no length given): it ends a little over its nut, not at the stand-in's end.
  const double head = std::min(bolt.high, seat + washer + nut + bolt.dia * 0.4);
  // Its end in the concrete, a shape for the picture (its length is not written): one for the sills (up to M14) bent square, its foot 50 out; a thicker one (引き寄せ金物用) has its hook
  // along the stem, seen here from its end.
  constexpr double kInside = 12.0, kFoot = 50.0;  // the bend's inner radius, the foot past the shank
  const double outside = kInside + bolt.dia;
  Loop shank{{u - r, head}}, axis{{u, head + ink.paper(1)}};
  const auto arc = [](Loop& l, const gp_Pnt2d& c, double radius, double from, double to) {
    constexpr int kParts = 8;
    for (int k = 0; k <= kParts; ++k) {
      const double t = from + (to - from) * k / kParts;
      l.emplace_back(c.X() + radius * std::cos(t), c.Y() + radius * std::sin(t));
    }
  };
  if (bolt.dia <= 14 && head - bolt.low > 2 * outside) {
    const gp_Pnt2d c(u + r + kInside, bolt.low + outside);
    const double tip = u + r + kFoot;
    arc(shank, c, outside, M_PI, 1.5 * M_PI);
    shank.emplace_back(tip, bolt.low), shank.emplace_back(tip, bolt.low + bolt.dia);
    arc(shank, c, kInside, 1.5 * M_PI, M_PI);
    arc(axis, c, kInside + r, M_PI, 1.5 * M_PI);
    axis.emplace_back(tip + ink.paper(1), bolt.low + r);
  } else {
    arc(shank, {u, bolt.low + r}, r, M_PI, 2 * M_PI);
    axis.emplace_back(u, bolt.low - ink.paper(1));
  }
  shank.emplace_back(u + r, head);
  ink.path(Pen::Visible, shank, true, 0.25);
  ink.path(Pen::Grid, axis, false, 0.1);
  ink.hide(shank);
}

std::vector<GroundLayer> groundLayers(const Document& document, double scale) {
  const SpecInputs inputs = specInputsOf(document);
  std::vector<GroundLayer> out;
  struct Kind {
    const char *key, *name;
    double drawn;  // paper mm, when the thickness is not given
    Mark material;
  };
  for (const Kind& k : {Kind{"ground_blinding", "捨てコンクリート", 3.0, Mark::PlainConcrete}, Kind{"ground_damp", "防湿シート", 0.0, Mark::None},
                        Kind{"ground_base", "砕石など", 6.0, Mark::Gravel}}) {
    const auto it = inputs.items.find(k.key);
    const std::string words = it == inputs.items.end() ? std::string() : it->second;
    if (words.rfind("なし", 0) == 0 || words.rfind("無し", 0) == 0) continue;
    const auto t = thicknessIn(words);
    GroundLayer l;
    l.material = k.material;
    // (given, the 地業 says its own material: 「地業 砕石 厚 120」)
    l.name = std::string(k.material == Mark::Gravel && !words.empty() ? "地業" : k.name) + " " + (words.empty() ? k.drawn > 0 ? "厚さ 未入力" : "未入力" : words + (k.drawn > 0 && !t ? "（厚さ 未入力）" : ""));
    l.thickness = k.drawn > 0 ? t.value_or(k.drawn * scale) : 0;
    out.push_back(std::move(l));
  }
  return out;
}

double layersDepth(const std::vector<GroundLayer>& layers) {
  double all = 0;
  for (const GroundLayer& l : layers) all += l.thickness;
  return all;
}

void closeDimension(SectionInk& ink, const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& words, const std::string& text, int hAlign) {
  const auto draw = [&](const gp_Pnt2d& p, const gp_Pnt2d& q, double width) {
    // (in front of the parts: measured inside them)
    SectionInk over(ink.scale());
    over.line(Pen::Dimension, p, q, width);
    ink.overlay(over.take());
  };
  const gp_Vec2d d(a, b);
  const double l = d.Magnitude(), t = ink.paper(0.8);
  if (l < 1e-6) return;
  const gp_Vec2d u = d / l;
  draw(a.Translated(u * -ink.paper(1.2)), b.Translated(u * ink.paper(1.2)), 0.13);
  for (const gp_Pnt2d& p : {a, b}) draw({p.X() - t, p.Y() - t}, {p.X() + t, p.Y() + t}, 0.25);
  ink.words(words, text, hAlign, 1, 2.5);
}

std::string coverWords(double cover, bool given) { return given ? "かぶり " + figure(cover) : std::string("かぶり 未入力"); }

std::string barWords(const json& rebar, const std::string& role) {
  static const std::vector<std::pair<std::string, std::string>> names{{"top", "上端主筋"}, {"bottom", "下端主筋"}, {"web", "腹筋"}, {"vertical", "縦筋"},
                                                                      {"slab", "底盤筋"}, {"footing", "底盤筋"}, {"footing_edge", "底盤の両端の筋"}};
  const auto name = std::find_if(names.begin(), names.end(), [&](const auto& n) { return n.first == role; });
  if (name == names.end() || !rebar.contains(role)) return {};
  const json& j = rebar.at(role);
  const std::string bar = j.value("bar", std::string());
  if (role == "footing_edge") return name->second + " " + bar;
  if (!j.contains("pitch")) return name->second + " " + std::to_string(j.value("count", 1)) + "-" + bar;
  std::string out = name->second + " " + bar + "@" + figure(j.value("pitch", 0.0));
  if (j.contains("hook")) out += j.at("hook").get<bool>() ? "（フック付き）" : "（フック無し）";
  if (role == "slab") out += std::string(j.value("both_ways", false) ? " 縦横" : "") + (j.value("layers", 1) == 2 ? " ダブル" : " シングル");
  return out;
}

void drawStem(SectionInk& ink, const StemPiece& p, const StemBars& bars, const StemParts& parts, const json& rebar, std::vector<SectionInk::Name>& names) {
  const double c = p.at, half = p.stem / 2;
  const auto name = [&](double u, double v, const std::string& text) {
    if (!text.empty()) names.push_back({{u, v}, text});
  };
  // The bars, then what is behind them.
  for (const StemBar& b : bars.bars) ink.bar(b.shape);
  for (const char* role : {"top", "bottom", "web", "footing_edge"})
    // The one nearest the names.
    if (const StemBar* last = [&] {
          const StemBar* found = nullptr;
          for (const StemBar& b : bars.bars)
            if (b.role == role && (!found || b.shape.centre[0].X() > found->shape.centre[0].X())) found = &b;
          return found;
        }())
      name(last->shape.centre[0].X(), last->shape.centre[0].Y(), barWords(rebar, role));
  if (const StemBar* v = bars.find("vertical")) {
    // On its straight part, between the web bar and the top.
    double low = p.base, high = p.top;
    for (const StemBar& b : bars.bars)
      if (b.role == "web") low = std::max(low, b.shape.centre[0].Y());
    double u = c;
    for (std::size_t k = 0; k + 1 < v->shape.centre.size(); ++k)
      if (std::abs(v->shape.centre[k].X() - v->shape.centre[k + 1].X()) < 1e-6 && std::abs(v->shape.centre[k].Y() - v->shape.centre[k + 1].Y()) > (p.top - p.base) / 2) u = v->shape.centre[k].X();
    name(u, low + (high - low) * 0.42, barWords(rebar, "vertical"));
  }
  if (const StemBar* s = bars.find("slab_across")) {
    const StemBar* last = s;
    for (const StemBar& b : bars.bars)
      if (b.role == "slab_across" && b.shape.centre[0].X() > last->shape.centre[0].X()) last = &b;
    name(last->shape.centre[0].X(), last->shape.centre[0].Y(), barWords(rebar, "slab"));
  }
  if (const StemBar* s = bars.find("footing")) name(c + p.footing * 0.28, s->shape.centre[0].Y(), barWords(rebar, "footing"));

  const double seat = p.top + parts.packing + parts.sillD;
  if (parts.bolt && parts.sillD > 0) {
    drawAnchorBolt(ink, c, *parts.bolt, seat);
    name(c + parts.bolt->dia * 0.8, seat + parts.bolt->dia * 0.7, "座金・ナット（製品未選定）");
    name(c + parts.bolt->dia * 0.3, std::max(parts.bolt->low + ink.paper(3), p.top - (p.top - parts.bolt->low) * 0.62),
         "アンカーボルト M" + figure(parts.bolt->dia) + "（製品未選定、埋込み長さ 未入力）");
  }
  if (parts.sillD > 0) {
    ink.body(box(c - parts.sillW / 2, p.top + parts.packing, c + parts.sillW / 2, seat), Mark::Timber);
    name(c + parts.sillW * 0.36, seat - parts.sillD * 0.3, parts.sillName);
  }
  if (parts.packing > 0) {
    ink.body(box(c - half + 10, p.top, c + half - 10, p.top + parts.packing), Mark::Packing, {}, 0.25);
    name(c + half - 16, p.top + parts.packing / 2, parts.packingName);
  }
  std::vector<std::size_t> open;
  const Loop concrete = stemConcrete(p, &open);
  for (const std::size_t k : open) ink.breakLine(concrete[k], concrete[(k + 1) % concrete.size()]);  // (before the body hides half of it)
  ink.body(concrete, Mark::Concrete, open);
  name(c + half - ink.paper(1.2), p.base + (p.top - p.base) * 0.2, parts.stemName);
  if (p.mat) name(c + p.right - ink.paper(3), p.base - p.thick * 0.5, parts.baseName);
  else name(c + p.footing / 2 - ink.paper(1.5), p.base - std::min(p.thick * 0.2, 30.0), parts.baseName);

  if (parts.insulation > 0) {
    // (a foundation's insulation is in boards, unless its words say fibre)
    const Mark material = parts.insulationName.find("ウール") != std::string::npos ? Mark::Fibre : Mark::Board;
    const auto band = [&](double u0, double from) { ink.body(box(u0, from, u0 + parts.insulation, p.top), material, {}, 0.25); };
    if (!parts.insulationOutside) band(c + half, p.base);
    if (parts.insulationOutside ? p.outer() || !p.mat : !p.outer()) band(c - half - parts.insulation, p.base);
    name(parts.insulationOutside ? c - half - parts.insulation / 2 : c + half + parts.insulation * 0.6, p.base + (p.top - p.base) * 0.36, parts.insulationName);
  }
  if (!p.mat && parts.damp > 0) {
    const double v0 = p.base + parts.dampRaise, v1 = v0 + parts.damp;
    const auto slab = [&](double from, double to) {
      const Loop l = from < to ? box(from, v0, to, v1) : Loop{{from, v0}, {to, v0}, {to, v1}, {from, v1}};
      ink.breakLine(l[1], l[2]);
      ink.body(l, Mark::PlainConcrete, {1}, 0.35);
      ink.groundMark({from, v0}, {to, v0});
    };
    const double inside = parts.insulation > 0 && !parts.insulationOutside ? parts.insulation : 0;
    slab(c + half + inside, c + p.right);
    if (!p.outer()) slab(c - half - inside, c - p.left);
    name(c + p.right - ink.paper(4), (v0 + v1) / 2, parts.dampName);
    // The sheet lies under the floor's concrete, not under the footing.
    for (const GroundLayer& l : parts.layers) {
      if (l.thickness > 0) continue;
      const double v = v0 - ink.paper(0.35);
      ink.line(Pen::Visible, {c + half, v}, {c + p.right, v}, 0.35, 3);
      if (!p.outer()) ink.line(Pen::Visible, {c - p.left, v}, {c - half, v}, 0.35, 3);
      name(c + p.right - ink.paper(2), v, l.name);
    }
  }

  // Under the concrete: the layers, one under another, along each level piece of its underside.
  struct Under {
    double u0, u1, v;
  };
  std::vector<Under> under;
  if (!p.mat) under = {{c - p.footing / 2, c + p.footing / 2, p.foot()}};
  else {
    const double v = p.base - p.thick, r = p.ribDepth > 0 ? p.ribWidth / 2 : half;
    if (p.ribDepth > 0) under.push_back({c - r, c + r, p.foot()});
    under.push_back({p.ribDepth > 0 ? c + r : p.outer() ? c - half : c - p.left, c + p.right, v});
    if (!p.outer() && p.ribDepth > 0) under.push_back({c - p.left, c - r, v});
  }
  double down = 0;
  for (const GroundLayer& l : parts.layers) {
    if (l.thickness <= 0 && !p.mat && parts.damp > 0) continue;  // (drawn with the floor's concrete)
    for (std::size_t k = 0; k < under.size(); ++k) {
      const Under& w = under[k];
      if (l.thickness > 0) ink.body(box(w.u0, w.v - down - l.thickness, w.u1, w.v - down), l.material, {}, 0.18);
      else ink.line(Pen::Visible, {w.u0, w.v - down - ink.paper(0.35)}, {w.u1, w.v - down - ink.paper(0.35)}, 0.35, 3);
    }
    const Under& at = p.mat && p.ribDepth > 0 ? under[1] : under[0];
    name(at.u1 - ink.paper(l.thickness > 0 ? 5 : 8), at.v - down - (l.thickness > 0 ? l.thickness / 2 : ink.paper(0.35)), l.name);
    down += l.thickness > 0 ? l.thickness : ink.paper(0.7);
  }
  for (const Under& w : under) ink.groundMark({w.u0, w.v - down}, {w.u1, w.v - down});
}

void drawOutside(SectionInk& ink, const StemPiece& p, const StemParts& parts, double from, bool dug) {
  if (!parts.ground) return;
  const double gl = *parts.ground, face = p.at - p.stem / 2 - (parts.insulationOutside && gl > p.base ? parts.insulation : 0);
  ink.line(Pen::Ground, {from, gl}, {gl >= p.base - (p.mat ? p.thick : 0) ? face : p.at - p.reach(), gl});
  ink.groundMark({from, gl}, {face, gl});
  if (dug) {
    const double u = p.at - p.reach() - ink.paper(2.5), low = p.foot() - layersDepth(parts.layers);
    ink.line(Pen::Visible, {u, low}, {u, gl}, 0.25, 3);
    ink.line(Pen::Visible, {u, low}, {p.at - p.reach(), low}, 0.25, 3);
    // Its name in the widest of the spaces between the heights' lines.
    std::vector<double> lines{gl, p.foot() + ink.paper(5)};
    for (const double v : {p.base, p.base - p.thick})
      if (v < gl && v > lines[1]) lines.push_back(v);
    std::sort(lines.begin(), lines.end());
    std::size_t widest = 0;
    for (std::size_t k = 0; k + 1 < lines.size(); ++k)
      if (lines[k + 1] - lines[k] > lines[widest + 1] - lines[widest]) widest = k;
    ink.words({u - ink.paper(1), (lines[widest] + lines[widest + 1]) / 2}, "根切り線", 2);
  }
}

void drawLayers(SectionInk& ink, const std::vector<gp_Pnt2d>& underside, const std::vector<GroundLayer>& layers, std::vector<SectionInk::Name>& names) {
  // The pieces of the underside between its upright faces: along each, level or sloped, what is laid goes on unbroken.
  std::vector<Loop> runs;
  for (std::size_t k = 0; k + 1 < underside.size(); ++k) {
    const gp_Pnt2d &a = underside[k], &b = underside[k + 1];
    if (b.X() - a.X() <= 1) continue;
    if (runs.empty() || !runs.back().back().IsEqual(a, 1e-6)) runs.push_back({a});
    runs.back().push_back(b);
  }
  const auto under = [](const Loop& top, double t) {
    const Loop loop = draw::layerUnder(top, t);
    return Loop(loop.rbegin(), loop.rbegin() + static_cast<std::ptrdiff_t>(top.size()));
  };
  for (const GroundLayer& l : layers) {
    const double t = l.thickness > 0 ? l.thickness : ink.paper(0.7);
    for (Loop& run : runs) {
      const Loop below = under(run, t);
      if (l.thickness > 0) ink.layers(run, t, l.material, 0.18);
      else ink.path(Pen::Visible, under(run, t / 2), false, 0.35, 3);
      if (&run == &runs.back() && !l.name.empty()) names.push_back({{run.back().X() - ink.paper(5), run.back().Y() - t / 2}, l.name});
      run = below;
    }
  }
  for (const Loop& run : runs) ink.groundMark(run);
}

double setLevelDatum(const Document& document, draw::View& view) {
  const double zero = draw::detail::levelDatumZ(document);
  const auto depth = foundationDepth(document);
  const auto& site = document.settings().siteBoundary;
  if (depth && depth->ground && std::abs(*depth->ground - zero) > 0.5)
    view.calculationNotes.push_back("高さの ±0 は GL ではなく、" + (site && site->ground && !site->ground->datum.empty() ? site->ground->datum : std::string("ほかの図面と同じ基準点")) + " です（ほかの図面と同じ）。");
  return zero;
}

bool fitsA3(double width, double height, double scale, const std::vector<std::string>& notes) {
  double lines = 0;
  for (const std::string& n : notes) lines += 1 + std::floor(draw::inkTextWidth(n, 1.0) / 85.0);
  return width / scale <= 420.0 - 10 - 20 - 16 && height / scale <= 297.0 - 10 - 46 - 16 - lines * 4.0;
}

}  // namespace sbr::doc
