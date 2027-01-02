// Lane rebardraw1: FoundationSections.h.
#include "sbr/doc/FoundationSections.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>

#include <nlohmann/json.hpp>

#include "sbr/doc/FoundationRebar.h"

namespace sbr::doc {
namespace {
using draw::BarEnd;
using draw::BarPath;
using draw::BarShape;
using nlohmann::json;

struct Given {
  double dia = 10, pitch = 300;
  bool deformed = true, hook = false, bothWays = true;
  int count = 1, layers = 1;
};
std::optional<Given> givenBar(const json& rebar, const char* key) {
  if (!rebar.contains(key) || !rebar.at(key).is_object()) return std::nullopt;
  const json& j = rebar.at(key);
  const auto b = parseRebarBar(j.value("bar", std::string()));
  if (!b) return std::nullopt;
  Given g;
  g.dia = b->dia, g.deformed = b->deformed;
  g.pitch = std::max(1.0, j.value("pitch", 300.0)), g.count = std::max(1, j.value("count", 1));
  g.hook = j.value("hook", false), g.bothWays = j.value("both_ways", false), g.layers = j.value("layers", 1);
  return g;
}
}  // namespace

double StemPiece::reach() const {
  const double wide = mat ? (ribDepth > 0 ? std::max(ribWidth, stem) : stem) : std::max(footing, stem);
  return wide / 2;
}

std::vector<gp_Pnt2d> stemConcrete(const StemPiece& p, std::vector<std::size_t>* open) {
  const double h = p.stem / 2, c = p.at;
  std::vector<gp_Pnt2d> loop;
  const auto put = [&](double u, double v) {
    if (loop.empty() || loop.back().Distance(gp_Pnt2d(c + u, v)) > 1e-6) loop.emplace_back(c + u, v);
  };
  put(-h, p.top), put(h, p.top), put(h, p.base);
  if (!p.mat) {
    const double f = p.footing / 2;
    put(f, p.base), put(f, p.base - p.thick), put(-f, p.base - p.thick), put(-f, p.base), put(-h, p.base);
    return loop;
  }
  const double under = p.base - p.thick, r = p.ribWidth / 2;
  put(p.right, p.base);
  if (open) open->push_back(loop.size() - 1);
  put(p.right, under);
  if (p.ribDepth > 0) put(r, under), put(r, p.foot()), put(-r, p.foot()), put(-r, under);
  if (p.outer()) put(-h, under);
  else {
    put(-p.left, under);
    if (open) open->push_back(loop.size() - 1);
    put(-p.left, p.base), put(-h, p.base);
  }
  return loop;
}

const StemBar* StemBars::find(const std::string& role) const {
  for (const StemBar& b : bars)
    if (b.role == role) return &b;
  return nullptr;
}

bool barsClash(const BarShape& a, const BarShape& b) { return (a.cut || b.cut) && draw::barGap(a, b) < -0.2; }

std::vector<std::string> barFaults(const BarDetail& d) {
  std::vector<std::string> out;
  for (std::size_t i = 0; i < d.bars.size(); ++i) {
    const BarShape& s = d.bars[i].shape;
    if (draw::barCover(s, d.concrete, d.open) < -0.1) out.push_back(d.bars[i].role + ": out of the concrete");
    if (!d.hole.empty() && std::any_of(s.centre.begin(), s.centre.end(), [&](const gp_Pnt2d& p) {
          return draw::barCover(draw::barCut(p, 0.01), d.hole) > 0;
        }))
      out.push_back(d.bars[i].role + ": in the opening");
    for (std::size_t j = i + 1; j < d.bars.size(); ++j)
      if (barsClash(s, d.bars[j].shape)) out.push_back(d.bars[i].role + " / " + d.bars[j].role + ": run through each other");
  }
  return out;
}

StemBars stemBars(const StemPiece& p, const json& r, bool ribs) {
  StemBars out;
  if (!r.is_object() || r.empty()) return out;
  const auto number = [&](const char* key) -> std::optional<double> {
    return r.contains(key) && r.at(key).is_number() ? std::optional<double>(r.at(key).get<double>()) : std::nullopt;
  };
  const auto top = givenBar(r, "top"), bottom = givenBar(r, "bottom"), web = givenBar(r, "web"), vertical = givenBar(r, "vertical");
  const auto slab = p.mat ? givenBar(r, "slab") : std::nullopt, footing = p.mat ? std::nullopt : givenBar(r, "footing"),
             edge = p.mat ? std::nullopt : givenBar(r, "footing_edge");
  const auto anchorage = number("anchorage"), bend = number("bend"), tail = number("hook_tail");
  out.coverStemGiven = number("cover_stem").has_value(), out.coverBaseGiven = number("cover_base").has_value();
  const double cs = out.coverStem = number("cover_stem").value_or(40.0), cb = out.coverBase = number("cover_base").value_or(60.0);
  if (!out.coverStemGiven) out.unset.push_back("立上りのかぶり厚さ");
  if (!out.coverBaseGiven) out.unset.push_back("底盤のかぶり厚さ");
  std::vector<std::size_t> open;
  const std::vector<gp_Pnt2d> concrete = stemConcrete(p, &open);
  std::vector<StemBar> cuts, sides;  // the round ones are in front
  // Whether it is in the concrete and clear of those placed.
  const auto fits = [&](const BarShape& s) {
    if (s.outline.empty() || draw::barCover(s, concrete, open) < 0) return false;
    for (const auto* all : {&cuts, &sides})
      if (std::any_of(all->begin(), all->end(), [&](const StemBar& b) { return barsClash(s, b.shape); })) return false;
    return true;
  };
  const auto told = [&](const std::string& words) {
    if (std::find(out.check.begin(), out.check.end(), words) == out.check.end()) out.check.push_back(words);
  };
  // `least`: the cover it is to have.
  const auto add = [&](const char* role, const char* name, BarShape s, double least) {
    if (!fits(s)) {
      told(std::string(name) + "が、入力の寸法・かぶりのままではコンクリートの中に納まりません（納まらない分は描いていません）");
      return false;
    }
    if (draw::barCover(s, concrete, open) < least - 0.5) told(std::string(name) + "のかぶりが、入力の厚さより小さくなります");
    (s.cut ? cuts : sides).push_back({role, std::move(s)});
    return true;
  };
  const double c = p.at, half = p.stem / 2, face = c - half, under = p.base - p.thick, foot = p.foot();
  const bool rib = p.mat && p.ribDepth > 0;
  const double dv = vertical ? vertical->dia : 0.0, uV = face + cs + dv / 2;
  const auto mainAt = [&](double d) { return vertical ? uV + dv / 2 + d / 2 : c; };
  const double topD = top ? top->dia : 0.0, bottomD = bottom ? bottom->dia : 0.0, webD = web ? web->dia : 0.0;
  const double mostD = std::max({topD, bottomD, webD});
  // A bend's inner radius: as given (内法直径, times the bar), and never less than what lies in it.
  const auto radius = [&](double d, double within) { return std::max(bend ? *bend * d / 2 : 0.0, within > 0 ? within / 2 : d); };
  const auto side = [&](const Given& g, std::vector<gp_Pnt2d> points, double inner) {
    BarPath path;
    path.dia = g.dia, path.deformed = g.deformed, path.points = std::move(points), path.bendRadius = inner;
    return path;
  };

  // The base's lowest layer: along the section.
  const double dBase = slab ? slab->dia : footing ? footing->dia : 0.0;
  const double low = under + cb + dBase / 2;
  const bool along = slab ? slab->bothWays : footing.has_value();
  const double lowAcross = slab && slab->bothWays ? low + dBase : low;
  std::vector<double> places;  // the slab's bars across the section: at their pitch, the stem between two of them
  if (slab)
    for (int k = 0; (k + 0.5) * slab->pitch < std::max(p.left, p.right); ++k)
      for (const double way : {-1.0, 1.0}) {
        const double u = way * (k + 0.5) * slab->pitch;
        if (u < (p.outer() ? half - cs : p.left - dBase) * -1 || u > p.right - dBase || (p.outer() && way < 0)) continue;
        places.push_back(c + u);
      }
  if (slab)
    for (const double u : places) add("slab_across", "底盤筋", draw::barCut({u, lowAcross}, dBase), 0);
  if (edge) {
    const double u = p.footing / 2 - cb - edge->dia / 2, v = footing ? low + dBase / 2 + edge->dia / 2 : under + cb + edge->dia / 2;
    for (const double way : {-1.0, 1.0}) add("footing_edge", "底盤の両端の筋", draw::barCut({c + way * u, v}, edge->dia), 0);
  }

  // The stem's vertical bar: where its foot lies, and how far it goes along the base.
  std::vector<double> legs;
  double legEnd = c + half - cs;
  if (rib) legs = {foot + cb + dv / 2}, legEnd = c + p.ribWidth / 2 - cb;
  else if (p.mat) {
    legs = slab ? std::vector<double>{lowAcross + dBase / 2 + dv / 2, low + dBase / 2 + dv / 2} : std::vector<double>{under + cb + dv / 2};
    legEnd = c + std::min(p.right - cb, slab ? std::max(slab->pitch * 0.5 - dBase, half) : half + 150.0);
  } else {
    legs = {footing ? low + dBase / 2 + dv / 2 : under + cb + dv / 2};
    legEnd = c + p.footing / 2 - cb - (edge ? edge->dia + dv / 2 : 0.0);
  }
  if (bottom && bottom->count > 1) legEnd = std::max(legEnd, c + half - cs);  // under every one of them
  double mainLow = foot + cb + bottomD / 2, mainStep = 0, mainFrom = mainAt(bottomD);
  const auto mains = [&](double leg) {
    if (vertical) mainLow = leg + dv / 2 + bottomD / 2, mainFrom = uV + dv / 2 + (bottom ? radius(dv, bottomD) : 0.0);
    else if (slab && !rib) mainLow = lowAcross + dBase / 2 + bottomD / 2;
    else if (footing) mainLow = low + dBase / 2 + bottomD / 2;
    if (!bottom || bottom->count < 2) return;
    // Side by side across the stem's width, further where they have no room there.
    double to = c + half - cs - bottomD / 2;
    if ((to - mainFrom) / (bottom->count - 1) < 2 * bottomD) to = std::max(to, std::min(legEnd - bottomD / 2, mainFrom + (bottom->count - 1) * 2 * bottomD));
    if (!vertical) mainFrom = 2 * c - to;
    mainStep = (to - mainFrom) / (bottom->count - 1);
  };
  const auto placeMains = [&] {
    if (!bottom) return;
    for (int k = 0; k < bottom->count; ++k) add("bottom", "下端主筋", draw::barCut({mainFrom + k * mainStep, mainLow}, bottomD), 0);
  };
  double topMain = p.top - cs - topD / 2;
  if (vertical) {
    const double inner = radius(dv, topD), crown = p.top - cs - dv / 2;
    const double over = tail ? *tail * dv : 4 * dv;  // (4 d: only to draw it; 余長 is 未入力 then)
    BarShape shape;
    double leg = legs.front();
    const auto make = [&](double at) {
      const double need = anchorage ? *anchorage * dv - (p.base - at) : 1e9;  // 定着, from the stem's foot
      double end = std::min(legEnd, uV + std::max(need, radius(dv, bottomD) + dv));
      std::vector<gp_Pnt2d> points{{end, at}, {uV, at}};
      BarPath path = side(*vertical, {}, radius(dv, bottomD));
      if (vertical->hook && (!top || top->count < 2)) {
        points.push_back({uV, crown - inner - dv / 2});
        path.end = BarEnd::Hook180, path.endLeft = false, path.endTail = over;
        path.bendRadius = inner;
      } else if (vertical->hook) {
        const double across = c + half - cs - dv / 2;
        points.push_back({uV, crown}), points.push_back({across, crown}), points.push_back({across, crown - inner - dv / 2 - over});
        path.bendRadius = inner;
      } else points.push_back({uV, p.top - cs});
      path.points = std::move(points);
      return draw::barFromSide(path, ribs);
    };
    for (const double at : legs) {
      shape = make(leg = at);
      mains(at);
      const bool clear = fits(shape) && (!bottom || [&] {
        const BarShape first = draw::barCut({mainFrom, mainLow}, bottomD);
        return fits(first) && (!slab || slab->layers < 2 || mainLow + bottomD / 2 <= p.base - cs - dBase + 0.2);
      }());
      if (clear) break;
    }
    if (add("vertical", "縦筋", shape, std::min(cs, cb)) && anchorage && *anchorage * dv - (p.base - leg) > legEnd - uV + 1)
      told("縦筋の定着（入力：径の " + std::to_string(std::lround(*anchorage)) + " 倍）が、底盤の中で曲げても入りきりません");
    if (vertical->hook) topMain = top && top->count > 1 ? crown - dv / 2 - topD / 2 : crown - dv / 2 - inner;
  } else mains(0);
  placeMains();
  if (top) {
    const double from = vertical ? mainAt(topD) + (vertical->hook && top->count > 1 ? radius(dv, topD) - topD / 2 : 0.0) : c - half + cs + topD / 2;
    const double to = vertical && vertical->hook ? c + half - cs - dv - radius(dv, topD) : c + half - cs - topD / 2;
    for (int k = 0; k < top->count; ++k)
      add("top", "上端主筋", draw::barCut({top->count > 1 ? from + (to - from) * k / (top->count - 1) : mainAt(topD), topMain}, topD), 0);
  }
  if (web)
    for (int k = 1; k <= web->count; ++k)
      add("web", "腹筋", draw::barCut({mainAt(webD), p.base + (p.top - p.base) * k / (web->count + 1)}, webD), 0);

  if (slab) {
    // The first layer's bars along the section: an outer stem's turn up into it, past its main bars.
    const double turn = (vertical ? uV + dv / 2 + mostD : c + mostD / 2) + dBase / 2, inner = radius(dBase, 0);
    const double need = anchorage ? *anchorage * dBase - (c + half - turn) : 0.0;
    bool shortOf = false;
    if (along) {
      std::vector<gp_Pnt2d> points{{c + p.right, low}};
      if (p.outer()) {
        const double most = topMain - topD / 2 - dBase, up = anchorage ? low + need : p.base + (p.top - p.base) * 0.3;
        points.push_back({turn, low}), points.push_back({turn, std::clamp(up, std::min(low + inner + dBase, most), most)});
        shortOf = anchorage && up > most + 1;
      } else points.push_back({c - p.left, low});
      add("slab", "底盤筋", draw::barFromSide(side(*slab, points, inner), ribs), 0);
    }
    if (slab->layers > 1) {
      const double high = p.base - cs - dBase / 2, highAcross = slab->bothWays ? high - dBase : high;
      bool room = true;
      for (const double shift : {0.0, slab->pitch / 2}) {
        std::vector<BarShape> all;
        for (const double u : places)
          if (u + shift < c + p.right - dBase) all.push_back(draw::barCut({u + shift, highAcross}, dBase));
        room = std::all_of(all.begin(), all.end(), fits);
        if (!room) continue;
        for (BarShape& s : all) add("slab_across", "底盤筋（上段）", std::move(s), 0);
        break;
      }
      if (!room) told("底盤筋（上段）が、入力の厚さ・かぶりのままでは下段と重なります（納まらない分は描いていません）");
      if (along && room) {
        std::vector<gp_Pnt2d> points{{c + p.right, high}};
        const double at = turn + dBase, least = mainLow + bottomD / 2 + dBase / 2, down = anchorage ? high - (*anchorage * dBase - (c + half - at)) : least;
        if (!p.outer()) points.push_back({c - p.left, high});
        else if (rib) points.push_back({at, high}), points.push_back({at, std::max(least, std::min(down, high - inner - dBase))}), shortOf = shortOf || down < least - 1;
        else points.push_back({face + cs, high}), shortOf = shortOf || (anchorage && *anchorage * dBase > p.stem - cs + 1);
        add("slab", "底盤筋（上段）", draw::barFromSide(side(*slab, points, inner), ribs), 0);
      }
    }
    if (shortOf) told("底盤筋の端の定着（入力：径の " + std::to_string(std::lround(*anchorage)) + " 倍）が、外周の立上りの中に入りきりません");
  }
  if (footing) add("footing", "底盤筋", draw::barFromSide(side(*footing, {{c - p.footing / 2 + cb, low}, {c + p.footing / 2 - cb, low}}, 0), ribs), 0);

  if (!anchorage && (vertical || (slab && p.outer()))) out.unset.push_back("定着の長さ");
  if (!bend && (vertical || (slab && p.outer()))) out.unset.push_back("曲げの内法");
  if (!tail && vertical && vertical->hook) out.unset.push_back("フックの余長");
  out.bars = std::move(cuts);
  // The vertical one in front of the base's.
  std::stable_sort(sides.begin(), sides.end(), [](const StemBar& a, const StemBar& b) { return (a.role == "vertical") > (b.role == "vertical"); });
  out.bars.insert(out.bars.end(), std::make_move_iterator(sides.begin()), std::make_move_iterator(sides.end()));
  return out;
}

}  // namespace sbr::doc
