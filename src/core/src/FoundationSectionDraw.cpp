// Lane rebardraw1: FoundationSectionDraw.h.
#include "PlainFraming.h"  // lane plainframe1
#include "FoundationSectionDraw.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "ConcreteMark.h"  // docs/lanes/codereview17.md
#include "DrawingInternal.h"
#include "GroundWork.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/SpecInputs.h"
#include "sbr/draw/HardwareShapes.h"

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

bool anchorsSunk(const Document& document) {
  int sunk = 0, all = 0;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind"), seat = o.attributes.find(kAnchorSeat);
    if (kind == o.attributes.end() || kind->second != "anchor_bolt") continue;
    ++all, sunk += seat != o.attributes.end() && seat->second == kAnchorSunk;
  }
  return sunk * 2 > all;
}

std::optional<AnchorBolt> anchorBoltOf(const Document& document, double stemTop, double seat) {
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
    // Where it is and its diameter are the model's; its embedment and washer are what the joints' details have (given, or the
    // usual example said to be one): a frame made before lane jointdraw2 has a stand-in's rod.
    namespace hw = draw::hardware;
    const AnchorSpec spec = anchorSpecOf(document);
    AnchorBolt bolt;
    bolt.dia = dia, bolt.low = z0 + gap / 2;
    bolt.washerThick = spec.washerThick, bolt.washerWide = spec.washerWide, bolt.washer = spec.washerWords();
    if (spec.sillEmbedGiven || std::abs(dia - 12) < 1.5) bolt.low = stemTop - spec.sillEmbed, bolt.embed = spec.sillEmbedWords();
    AnchorSpec own = spec;
    own.sillEmbed = stemTop - bolt.low;
    const AnchorRod sunk = sillAnchorRod(own, seat - stemTop, dia, true);
    bolt.high = bolt.low + sillAnchorRod(own, seat - stemTop, dia).length;
    bolt.sunkEmbed = sunk.embed, bolt.sunkLow = stemTop - sunk.embed, bolt.sunk = anchorsSunk(document);
    return bolt;
  }
  return std::nullopt;
}

void drawAnchorBolt(SectionInk& ink, double u, const AnchorBolt& bolt, double seat) {
  namespace hw = draw::hardware;
  const auto put = [&](const hw::Shape& shape, double v, double turn) {
    draw::View view;
    hw::put(view, shape, {{u, v}, turn});
    const double c = std::cos(turn * M_PI / 180), s = std::sin(turn * M_PI / 180);
    std::vector<Loop> outlines = shape.bodies;
    for (Loop& loop : outlines)
      for (gp_Pnt2d& p : loop) p.SetCoord(u + p.X() * c - p.Y() * s, v + p.X() * s + p.Y() * c);
    ink.part(view.items, outlines);
  };
  // From the front: the nut on its washer, then the bolt (its end over the nut is not behind it).
  ink.line(Pen::Grid, {u, bolt.high}, {u, bolt.high + ink.paper(1)}, 0.1);
  put(hw::nutSide(bolt.dia), seat + bolt.washerThick, 90);
  put(hw::washerSide(bolt.washerThick, bolt.washerWide), seat, 90);
  // Its foot lies along the wall, as on the joints' figures: here its end is seen, round as a bar cut across (across the stem it
  // would stand in the bars' cover).
  put(hw::anchorFoot(bolt.dia, bolt.high - bolt.low, ink.scale()), bolt.low, 0);
}

double drawSunkAnchorBolt(SectionInk& ink, double u, AnchorBolt bolt, double sillTop) {
  const double seat = sillTop - bolt.washerThick - draw::hardware::nutHeight(bolt.dia) - 8, wide = bolt.washerWide / 2 + 5;  // (sillAnchorRecess)
  bolt.low = bolt.sunkLow, bolt.high = sillTop;
  drawAnchorBolt(ink, u, bolt, seat);
  ink.body({{u - wide, sillTop}, {u - wide, seat}, {u + wide, seat}, {u + wide, sillTop}}, Mark::None, {3}, 0.25);
  return seat;
}

std::vector<GroundLayer> groundLayers(const Document& document, double scale) {
  std::vector<GroundLayer> out;
  for (const LaidLayer& laid : laidLayers(document)) {
    if (laid.none) continue;
    GroundLayer l;
    const bool blinding = laid.key == "ground_blinding", gravel = laid.key == "ground_base";
    l.material = blinding ? Mark::PlainConcrete : gravel ? Mark::Gravel : Mark::None;
    l.name = laid.label(), l.standard = laid.standard;
    if (blinding || gravel) l.thickness = laid.thickness.value_or((blinding ? 3.0 : 6.0) * scale);
    out.push_back(std::move(l));
  }
  return out;
}

std::vector<GroundLayer> groundLayersGiven(const Document& document, double scale) {
  auto out = groundLayers(document, scale);
  out.erase(std::remove_if(out.begin(), out.end(), [](const GroundLayer& l) { return l.standard; }), out.end());
  return out;
}

std::string groundLayersToAsk(const Document& document, bool drawnAsUsual) {
  if (drawnAsUsual) return {};  // the standard thicknesses are on the drawing with 「（標準）」 (lane basestd1): nothing is open
  std::string names;
  for (const LaidLayer& laid : laidLayers(document))
    if (laid.standard && !laid.none) names += (names.empty() ? "" : "・") + laid.name;
  if (names.empty()) return {};
  return "要確認：基礎の下の" + names + "が 未入力（基礎の断面に描いていない）。材と厚さを決めて入れる。";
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
    double nut = seat;
    if (parts.bolt->sunk) nut = drawSunkAnchorBolt(ink, c, *parts.bolt, seat);
    else drawAnchorBolt(ink, c, *parts.bolt, seat);
    name(c + parts.bolt->dia * 0.8, nut + parts.bolt->dia * 0.7, "六角ナット M" + figure(parts.bolt->dia) + "・" + (parts.bolt->washer.empty() ? "座金 未入力" : parts.bolt->washer) + (parts.bolt->sunk ? "（座掘り）" : ""));
    name(c + parts.bolt->dia * 0.3, std::max(parts.bolt->low + ink.paper(3), p.top - (p.top - parts.bolt->low) * 0.62),
         "アンカーボルト M" + figure(parts.bolt->dia) + "（製品未選定） " + (parts.bolt->embed.empty() ? "埋込み 未入力" : parts.bolt->embed + (parts.bolt->sunk ? "、図は " + figure(parts.bolt->sunkEmbed) : "")));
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
  ink.body(concrete, foundationConcrete({{"rebar", rebar}}), open);
  name(c + half - ink.paper(1.2), p.base + (p.top - p.base) * 0.2, parts.stemName);
  if (p.mat) name(c + p.right - ink.paper(3), p.base - p.thick * 0.5, parts.baseName);
  else name(c + p.footing / 2 - ink.paper(1.5), p.base - std::min(p.thick * 0.2, 30.0), parts.baseName);

  // Lane structfix1: the insulation is the outer stems', as the ranges' plan and the sections have it: none on an inner one.
  if (parts.insulation > 0 && p.outer()) {
    // (a foundation's insulation is in boards, unless its words say fibre)
    const Mark material = parts.insulationName.find("ウール") != std::string::npos ? Mark::Fibre : Mark::Board;
    const auto band = [&](double u0, double from) { ink.body(box(u0, from, u0 + parts.insulation, p.top), material, {}, 0.25); };
    band(parts.insulationOutside ? c - half - parts.insulation : c + half, p.base);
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
    const double inside = parts.insulation > 0 && p.outer() && !parts.insulationOutside ? parts.insulation : 0;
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
  // Lane plainframe1: the design GL, and how far the site's datum is from it in a note (they were from the datum, a GL beside 「+125」).
  const double zero = draw::detail::framingDatumZ(document);
  if (const std::string apart = draw::detail::datumApartWords(document); !apart.empty()) view.calculationNotes.push_back(apart + "。");
  return zero;
}

bool fitsA3(double width, double height, double scale, const std::vector<std::string>& notes) {
  double lines = 0;
  for (const std::string& n : notes) lines += 1 + std::floor(draw::inkTextWidth(n, 1.0) / 85.0);
  return width / scale <= 420.0 - 10 - 20 - 16 && height / scale <= 297.0 - 10 - 46 - 16 - lines * 4.0;
}

}  // namespace sbr::doc
