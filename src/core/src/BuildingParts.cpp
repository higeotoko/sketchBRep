// Lane partshape1: BuildingParts.h.
#include "BuildingParts.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace sbr::draw::parts {
namespace {
using Mark = SectionInk::Material;
constexpr double kSheetMetal = 0.35, kLight = 0.18, kEdge = 0.35;
Loop box(double u0, double z0, double u1, double z1) { return {{std::min(u0, u1), z0}, {std::max(u0, u1), z0}, {std::max(u0, u1), z1}, {std::min(u0, u1), z1}}; }
bool has(const std::string& s, std::initializer_list<const char*> words) {
  return std::any_of(words.begin(), words.end(), [&](const char* w) { return s.find(w) != std::string::npos; });
}
// The body of a cement board: close short slants, not one of the legend's materials (its name tells it).
void cement(SectionInk& ink, const Loop& loop) {
  double u0 = 1e300, z0 = 1e300, u1 = -1e300, z1 = -1e300;
  for (const gp_Pnt2d& p : loop) u0 = std::min(u0, p.X()), u1 = std::max(u1, p.X()), z0 = std::min(z0, p.Y()), z1 = std::max(z1, p.Y());
  const double step = ink.paper(2.2), w = u1 - u0;
  for (double z = z0 - w; z < z1; z += step) {
    // the slant's part inside the loop (its sides are level or upright)
    std::vector<double> at{0, 1};
    const gp_Pnt2d a(u0, z), b(u1, z + w);
    for (std::size_t k = 0; k < loop.size(); ++k) {
      const gp_Pnt2d &p = loop[k], &q = loop[(k + 1) % loop.size()];
      const double t = std::abs(p.X() - q.X()) < 1e-9 ? (p.X() - u0) / w : (p.Y() - z) / w;
      if (t > 0 && t < 1) at.push_back(t);
    }
    std::sort(at.begin(), at.end());
    for (std::size_t k = 0; k + 1 < at.size(); ++k) {
      const double m = (at[k] + at[k + 1]) / 2, u = u0 + w * m, v = z + w * m;
      bool in = false;
      for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
        if ((loop[i].Y() > v) != (loop[j].Y() > v) && u < (loop[j].X() - loop[i].X()) * (v - loop[i].Y()) / (loop[j].Y() - loop[i].Y()) + loop[i].X()) in = !in;
      if (in) ink.line(Pen::Visible, {u0 + w * at[k], z + w * at[k]}, {u0 + w * at[k + 1], z + w * at[k + 1]}, 0.09);
    }
  }
}
}  // namespace

SidingPlaces siding(SectionInk& ink, const Siding& s) {
  SidingPlaces out;
  const double o = s.out, face = s.inner + o * s.thick, mid = s.inner + o * s.thick * 0.45;  // the shiplap's step
  constexpr double kLap = 12, kPlay = 1.5;  // (the lap's height and its play: a usual shape)
  const auto metal = [&](const Loop& points) { ink.path(Pen::Visible, points, false, 0.25); };
  std::vector<double> joints;
  for (double z = s.z0 + s.width; z < s.z1 - 30; z += s.width) joints.push_back(z);
  // The clips and the starter, in front: on the batten's face, a hook in the board's rebate.
  const auto clip = [&](double z, bool first) {
    const double b = s.inner + o * 0.6;
    screw(ink, {s.inner + o * 1.2, z + kLap + 20}, -o, 38);
    if (first) metal({{b, z + kLap + 32}, {b, z + kLap - 2}, {mid - o * 1.5, z + kLap - 2}, {mid - o * 1.5, z + kLap + 7}});
    else {
      metal({{b, z + kLap + 32}, {b, z + kLap}, {mid - o * 1.5, z + kLap}, {mid - o * 1.5, z + kLap + 8}});
      metal({{mid - o * 1.5, z + kLap}, {mid - o * 1.5, z + 3}});
    }
  };
  if (s.clips) {
    if (s.starter) clip(s.z0, true), out.starter = {s.inner + o * 1.0, s.z0 + kLap + 28};
    for (const double z : joints) clip(z, false);
    if (!joints.empty()) out.clip = {s.inner + o * 1.0, joints.front() + kLap + 28}, out.joint = true;
  } else {
    // 釘留め: near each board's edges.
    std::vector<double> at{s.z0 + 28};
    for (const double z : joints) at.push_back(z - 28), at.push_back(z + kLap + 28);
    for (const double z : at)
      if (z < s.z1) screw(ink, {face, z}, -o, s.thick + 27, 2.5);
    out.starter = {face, at.front()};
  }
  // The boards: outside down to the joint, inside from the lap's top (the lower board's tongue is behind).
  std::vector<double> from{s.z0};
  from.insert(from.end(), joints.begin(), joints.end());
  for (std::size_t k = 0; k < from.size(); ++k) {
    const bool last = k + 1 == from.size();
    const double lo = from[k], hi = last ? s.z1 : from[k + 1];
    Loop l{{face, lo}, {mid, lo}, {mid, lo + kLap + kPlay}, {s.inner + o * (s.clips ? 1.2 : 0.0), lo + kLap + kPlay}};
    const double back = l.back().X();
    if (last) l.push_back({back, hi}), l.push_back({face, hi});
    else l.push_back({back, hi + kLap - kPlay}), l.push_back({mid - o * 2.5, hi + kLap - kPlay}), l.push_back({mid - o * 2.5, hi - kPlay}), l.push_back({face, hi - kPlay});
    cement(ink, l);
    ink.body(l, Mark::None, last ? std::vector<std::size_t>{4} : std::vector<std::size_t>{}, kEdge);
  }
  out.board = {face - o * s.thick * 0.3, s.z0 + std::min(s.width, s.z1 - s.z0) * 0.6};
  return out;
}

void sidingPiece(SectionInk& ink, const Loop& loop, const std::vector<std::size_t>& open) {
  cement(ink, loop);
  ink.body(loop, Mark::None, open, kEdge);
}

FlashingPlaces sillFlashing(SectionInk& ink, const SillFlashing& f) {
  const double o = f.out, u = f.inner + o * 0.6, fall = 0.12 * std::abs(f.tip - u);
  const Loop line{{u, f.z + f.up}, {u, f.z}, {f.tip, f.z - fall}, {f.tip, f.low}, {f.tip - o * 6, f.low + 1.5}, {f.tip - o * 5, f.low + 5}};
  ink.path(Pen::Cut, line, false, kSheetMetal);
  FlashingPlaces out;
  out.drop = {f.tip, (f.z - fall + f.low) / 2}, out.shelf = {u, f.z}, out.upstand = {u, f.z + f.up * 0.8};
  out.fall = -fall / (f.tip - u);
  return out;
}

void wallSheet(SectionInk& ink, double u, double z0, double z1, double out, std::optional<double> lap) {
  const double t = ink.paper(0.35);
  if (lap && *lap > z0 + 20 && *lap + standard::kSheetLap < z1 - 5) {
    ink.path(Pen::Visible, {{u, z0}, {u, *lap + standard::kSheetLap}}, false, 0.25);
    ink.path(Pen::Visible, {{u + out * t * 1.6, *lap}, {u + out * t * 1.6, *lap + standard::kSheetLap}, {u, *lap + standard::kSheetLap + 12}, {u, z1}}, false, 0.25);
  } else {
    ink.line(Pen::Visible, {u, z0}, {u, z1}, 0.25);
  }
}

void tape(SectionInk& ink, double u, double z0, double z1, double out) { ink.fill(box(u, z0, u + out * ink.paper(0.35), z1), 0x000000); }

void screw(SectionInk& ink, const gp_Pnt2d& head, double way, double length, double d) {
  const double h = d * 1.0, r = d / 2, u = head.X(), z = head.Y(), end = u + way * length;
  const Loop body{{u, z - h}, {u, z + h}, {u + way * 1.6, z + r}, {end - way * d, z + r}, {end, z}, {end - way * d, z - r}, {u + way * 1.6, z - r}};
  if (ink.scale() < 8)
    for (double at = length * 0.35; at < length - d; at += d * 0.8) ink.line(Pen::Visible, {u + way * at, z - r}, {u + way * (at + d * 0.4), z + r}, 0.09);
  ink.path(Pen::Visible, body, true, 0.13);
  ink.hide(body);
}

void beyond(SectionInk& ink, double u0, double z0, double u1, double z1, bool grain) {
  const Loop l = box(u0, z0, u1, z1);
  if (grain) {
    const bool level = u1 - u0 > z1 - z0;
    const double across = level ? z1 - z0 : u1 - u0;
    const int n = std::max(1, static_cast<int>(across / ink.paper(2.0)));
    for (int k = 1; k <= n; ++k) {
      const double c = across * k / (n + 1);
      if (level) ink.line(Pen::Visible, {u0, z0 + c}, {u1, z0 + c}, 0.09);
      else ink.line(Pen::Visible, {u0 + c, z0}, {u0 + c, z1}, 0.09);
    }
  }
  ink.path(Pen::Visible, l, true, kLight);
  ink.hide(l);
}

void timberAlong(SectionInk& ink, double u0, double z0, double u1, double z1, const std::vector<std::size_t>& open, double width) {
  const bool level = u1 - u0 > z1 - z0;
  const double across = level ? z1 - z0 : u1 - u0, from = level ? u0 : z0, to = level ? u1 : z1;
  const int n = std::max(2, static_cast<int>(across / ink.paper(2.6)));
  for (int k = 1; k <= n; ++k) {
    Loop p;
    const double c = across * (k - 0.5 + 0.12 * ((k * 7) % 3 - 1)) / n, a = std::min(across * 0.05, 1.4 + 0.5 * (k % 3));
    const int steps = std::max(4, static_cast<int>((to - from) / 30));
    for (int s = 0; s <= steps; ++s) {
      const double l = from + (to - from) * s / steps, w = a * std::sin((l + 90.0 * k) / 85.0);
      p.push_back(level ? gp_Pnt2d(l, z0 + c + w) : gp_Pnt2d(u0 + c + w, l));
    }
    ink.path(Pen::Visible, p, false, 0.09);
  }
  ink.body(box(u0, z0, u1, z1), Mark::None, open, width);
}

void board(SectionInk& ink, double u0, double z0, double u1, double z1, const std::vector<std::size_t>& open) {
  // its paper faces, close inside its edges when they can be told
  const double a = std::min(std::abs(u1 - u0), z1 - z0), t = ink.paper(0.4);
  if (a > 4 * t) {
    if (std::abs(u1 - u0) < z1 - z0) ink.line(Pen::Visible, {u0 + t, z0}, {u0 + t, z1}, 0.09), ink.line(Pen::Visible, {u1 - t, z0}, {u1 - t, z1}, 0.09);
    else ink.line(Pen::Visible, {u0, z0 + t}, {u1, z0 + t}, 0.09), ink.line(Pen::Visible, {u0, z1 - t}, {u1, z1 - t}, 0.09);
  }
  ink.body(box(u0, z0, u1, z1), Mark::None, open, kEdge);
}

SectionInk::Material layerMark(const std::string& name) {
  if (has(name, {"断熱", "フォーム", "グラスウール", "ロックウール"})) return insulationMarkOf(name) == Mark::None ? Mark::Board : insulationMarkOf(name);
  if (has(name, {"石膏", "せっこう", "サイディング", "ケイ酸", "けい酸"})) return Mark::None;
  if (has(name, {"合板", "OSB", "ＯＳＢ", "パーティクル", "MDF", "ＭＤＦ", "ダイライト", "面材"})) return Mark::Plywood;
  return finishMarkOf(name);
}
bool isCavity(const std::string& name) { return has(name, {"胴縁", "通気", "空気層"}); }
bool isSiding(const std::string& name) { return name.find("サイディング") != std::string::npos; }

void skirting(SectionInk& ink, double face, double z, double height, double thick, double in) {
  Loop l{{face, z}, {face + in * thick, z}, {face + in * thick, z + height - 3}, {face + in * (thick - 3), z + height}, {face, z + height}};
  if (in < 0) std::reverse(l.begin(), l.end());
  ink.body(l, Mark::TimberFinish, {}, kEdge);
}

void finishFloor(SectionInk& ink, double u0, double u1, double top, double thick, bool boards, bool broken) {
  // Boards of 75 to 303 wide are cut across or along: here the tongue and groove of one joint tells what it is.
  if (boards && thick > 8) {
    const double at = u0 + (u1 - u0) * 0.42, m = top - thick * 0.55, t = thick * 0.14;
    ink.path(Pen::Visible, {{at, top}, {at, m + t}, {at + thick * 0.4, m + t}, {at + thick * 0.4, m - t}, {at, m - t}, {at, top - thick}}, false, 0.18);
  }
  ink.body(box(u0, top - thick, u1, top), boards ? Mark::TimberFinish : Mark::None, broken ? std::vector<std::size_t>{1} : std::vector<std::size_t>{}, kEdge);
}

void sealant(SectionInk& ink, double u0, double z0, double u1, double z1, double depth, const gp_Vec2d& inward) {
  // The face is the side `inward` starts at: the sealant `depth` deep, then the backer.
  const bool level = std::abs(inward.X()) > std::abs(inward.Y());
  const double way = level ? (inward.X() > 0 ? 1 : -1) : (inward.Y() > 0 ? 1 : -1);
  Loop seal, back;
  if (level) {
    const double f = way > 0 ? std::min(u0, u1) : std::max(u0, u1), e = way > 0 ? std::max(u0, u1) : std::min(u0, u1), m = f + way * depth;
    seal = {{f, z0}, {f + way * depth * 0.25, (z0 + z1) / 2}, {f, z1}, {m, z1}, {m, z0}};
    back = box(m, z0, e, z1);
  } else {
    const double f = way > 0 ? std::min(z0, z1) : std::max(z0, z1), e = way > 0 ? std::max(z0, z1) : std::min(z0, z1), m = f + way * depth;
    seal = {{u0, f}, {(u0 + u1) / 2, f + way * depth * 0.25}, {u1, f}, {u1, m}, {u0, m}};
    back = {{u0, std::min(m, e)}, {u1, std::min(m, e)}, {u1, std::max(m, e)}, {u0, std::max(m, e)}};
  }
  ink.fill(seal, 0x000000), ink.path(Pen::Visible, seal, true, 0.13), ink.hide(seal);
  ink.body(back, Mark::Packing, {}, 0.13);
}

gp_Pnt2d RoofLine::at(double s, double n) const {
  const double c = 1 / std::sqrt(1 + slope * slope);
  return {tip.X() + (s - n * slope) * c, tip.Y() + (s * slope + n) * c};
}
Roofing roofingOf(const std::string& name) {
  if (has(name, {"瓦"})) return Roofing::Tile;
  if (has(name, {"スレート", "コロニアル"})) return Roofing::Slate;
  if (has(name, {"横葺", "横ぶき"})) return Roofing::Horizontal;
  if (has(name, {"立平", "金属", "瓦棒", "鋼板", "ガルバ"})) return Roofing::StandingSeam;
  return Roofing::Other;
}

void bodyUpTo(SectionInk& ink, const Loop& loop, Mark mark, double at, double width) {
  Loop l;
  for (std::size_t k = 0; k < loop.size(); ++k) {
    const gp_Pnt2d &p = loop[k], &q = loop[(k + 1) % loop.size()];
    const bool in = p.X() <= at, next = q.X() <= at;
    if (in) l.push_back(p);
    if (in != next) l.push_back({at, p.Y() + (q.Y() - p.Y()) * (at - p.X()) / (q.X() - p.X())});
  }
  if (l.size() < 3) return;
  std::vector<std::size_t> open;
  for (std::size_t k = 0; k < l.size(); ++k)
    if (std::abs(l[k].X() - at) < 1e-6 && std::abs(l[(k + 1) % l.size()].X() - at) < 1e-6) open.push_back(k);
  ink.body(l, mark, open, width);
}

RoofingPlaces roofing(SectionInk& ink, const RoofLine& line, Roofing kind, double thick, double to, double named) {
  RoofingPlaces out;
  const double c = 1 / std::sqrt(1 + line.slope * line.slope), whole = (to - line.tip.X()) / c;
  const auto quad = [&](double s0, double a0, double s1, double a1, double t) { return Loop{line.at(s0, a0), line.at(s1, a1), line.at(s1, a1 + t), line.at(s0, a0 + t)}; };
  const auto shingles = [&](double step, double length, double t, bool starter) {
    // Each on the one under it: its tail lies step below the next one's.
    const double lift = t * length / step;
    std::vector<double> at;
    for (double s = 0; s < whole; s += step) at.push_back(s);
    for (std::size_t k = at.size(); k-- > 0;) bodyUpTo(ink, quad(at[k], k == 0 && !starter ? 0 : k == 0 ? t * 1.05 : lift, at[k] + length, 0, t), Mark::None, to, 0.25);
    if (starter) bodyUpTo(ink, quad(0, 0, length - step, 0, t), Mark::None, to, 0.25);
    out.thick = lift + t;
  };
  switch (kind) {
    case Roofing::Slate:
      shingles(182, 414, std::min(thick, 5.5), true);  // (a usual size, drawn only)
      break;
    case Roofing::Horizontal: {
      // Sheets hooked one over the other, each with its fold at the lower edge.
      constexpr double step = 260, fold = 14;
      for (double s = 0; s < whole; s += step) {
        const double e = std::min(s + step, whole);
        ink.path(Pen::Cut, {line.at(s + 12, 2), line.at(s, 2), line.at(s, fold), line.at(e, e < whole ? 4 : 4 + (fold - 4) * (1 - (e - s) / step))}, false, kSheetMetal);
      }
      ink.hide(quad(0, 0, whole, 0, fold));
      out.thick = fold;
      break;
    }
    case Roofing::StandingSeam: {
      constexpr double seam = 25;  // (the next one's side seen past the cut)
      ink.path(Pen::Cut, {line.at(16, -4), line.at(-3, -4), line.at(-3, 1), line.at(whole, 1)}, false, kSheetMetal);
      ink.path(Pen::Visible, {line.at(4, 1), line.at(10, seam), line.at(whole, seam)}, false, 0.18);
      ink.line(Pen::Visible, line.at(9, seam - 6), line.at(whole, seam - 6), 0.13);
      ink.hide(quad(0, 0, whole, 0, seam));
      out.thick = seam;
      out.top = line.at((named - line.tip.X()) / c, 1);
      return out;
    }
    case Roofing::Tile: {
      constexpr double step = 235, length = 305, t = 14, up = 34;
      std::vector<double> at;
      for (double s = 0; s < whole; s += step) at.push_back(s);
      for (std::size_t k = at.size(); k-- > 0;) {
        const double s = at[k];
        // its thick lower lip, its back, the hook over the batten
        bodyUpTo(ink, {line.at(s, k == 0 ? -14 : up - t - 4), line.at(s + 12, k == 0 ? -14 : up - t - 4), line.at(s + 14, up - t), line.at(s + length - 40, 16), line.at(s + length - 38, 4), line.at(s + length - 26, 4),
                       line.at(s + length, 15), line.at(s + length, 15 + t), line.at(s + 20, up), line.at(s, up - 2)}, Mark::None, to, 0.3);
        if (s + length - 24 < whole) bodyUpTo(ink, quad(s + length - 66, 0, s + length - 42, 0, 15), Mark::TimberMinor, to, 0.25);
      }
      out.thick = up;
      break;
    }
    default:
      bodyUpTo(ink, quad(0, 0, whole + 60, 0, std::max(thick, 1.0)), Mark::None, to, 0.35);
      out.thick = std::max(thick, 1.0);
  }
  out.top = line.at((named - line.tip.X()) / c, out.thick * 0.6);
  return out;
}

RoofingPlaces roofingAcross(SectionInk& ink, double u0, double z, Roofing kind, double thick, double to, double named) {
  RoofingPlaces out;
  switch (kind) {
    case Roofing::Slate: {
      const double t = std::min(thick, 5.5);  // two deep, their joints apart
      for (const auto& [low, first] : {std::pair{z + t, 455.0}, std::pair{z, 910.0}})
        for (double a = u0, b = u0 + first; a < to; a = b, b += 910) ink.body(box(a, low, std::min(b, to), low + t), Mark::None, {}, 0.25);
      out.thick = 2 * t;
      break;
    }
    case Roofing::StandingSeam: {
      constexpr double seam = 25, pitch = 333;  // (a usual pitch, drawn only)
      Loop l{{u0 - 4, z - 5}, {u0 - 4, z + 1}};
      for (double u = u0 + 70; u < to; u += pitch) {
        l.insert(l.end(), {{u, z + 1}, {u, z + seam}, {u + 9, z + seam}, {u + 9, z + seam - 8}, {u + 5, z + seam - 8}});
        ink.path(Pen::Cut, l, false, kSheetMetal);
        l = {{u + 3, z + seam - 3}, {u + 3, z + 1}};
      }
      l.push_back({to, z + 1});
      ink.path(Pen::Cut, l, false, kSheetMetal);
      out.top = {named, z + 1}, out.thick = seam;
      return out;
    }
    case Roofing::Horizontal:
      ink.path(Pen::Cut, {{u0 - 4, z - 5}, {u0 - 4, z + 9}, {to, z + 9}}, false, kSheetMetal);
      ink.hide(box(u0 - 4, z, to, z + 9));
      out.thick = 9;
      break;
    case Roofing::Tile: {
      // The edge's own tile with its hanging side, the others in their wave.
      constexpr double pitch = 265, t = 14, up = 16;
      Loop low, high;
      for (double u = u0 + 26; u <= to + 1; u += 8) {
        const double w = 9 * std::sin((u - u0) / pitch * 2 * M_PI);
        low.push_back({u, z + up + w}), high.push_back({u, z + up + t + w});
      }
      Loop l{{u0 - 40, z - 62}, {u0 - 27, z - 62}, {u0 - 27, z + up}};
      l.insert(l.end(), low.begin(), low.end());
      l.insert(l.end(), high.rbegin(), high.rend());
      l.push_back({u0 - 30, z + up + t}), l.push_back({u0 - 40, z + up + t - 8});
      ink.body(l, Mark::None, {}, 0.3);
      out.thick = up + t;
      break;
    }
    default:
      ink.body(box(u0, z, to, z + std::max(thick, 1.0)), Mark::None, {}, 0.35);
      out.thick = std::max(thick, 1.0);
  }
  out.top = {named, z + out.thick * 0.6};
  return out;
}

gp_Pnt2d vergeFlashing(SectionInk& ink, double u0, double z, double out, double drop) {
  const double e = u0 - out;
  ink.path(Pen::Cut, {{u0 + 66, z + 3}, {u0 + 70, z + 3}, {u0 + 70, z + 0.7}, {e, z + 0.7}, {e, z - drop}, {e + 7, z - drop + 2}, {e + 6, z - drop + 6}}, false, kSheetMetal);
  return {e, z - drop * 0.7};
}

gp_Pnt2d eaveFlashing(SectionInk& ink, const RoofLine& boards, double out, double drop) {
  const gp_Pnt2d edge(boards.tip.X() - out, boards.tip.Y() - out * boards.slope);
  ink.path(Pen::Cut, {boards.at(92, 4), boards.at(95, 0.7), boards.at(0, 0.7), {edge.X(), edge.Y() + 0.7}, {edge.X(), edge.Y() - drop}, {edge.X() + 7, edge.Y() - drop + 2}, {edge.X() + 6, edge.Y() - drop + 6}}, false, kSheetMetal);
  return {edge.X(), edge.Y() - drop * 0.7};
}

GutterPlaces gutter(SectionInk& ink, double face, double z, double width, double height, bool half) {
  GutterPlaces out;
  const double back = face - 14, front = back - width, wall = 1.6;
  const auto trough = [&](double off) {
    Loop l;
    if (half) {
      const double r = width / 2, ry = std::min(height, width * 0.62);
      l.push_back({back + off, z});
      for (int k = 0; k <= 20; ++k) l.push_back({(front + back) / 2 + (r + off) * std::cos(M_PI * k / 20), z - (height - ry) - (ry + off) * std::sin(M_PI * k / 20)});
      l.push_back({front - off, z});
    } else {
      l = {{back + off, z}, {back + off, z - height - off}, {front + 8 - off, z - height - off}, {front - off, z}};
    }
    return l;
  };
  Loop inner = trough(-wall), outer = trough(0), hold = trough(2.2);
  Loop section = outer;
  section.insert(section.end(), inner.rbegin(), inner.rend());
  ink.fill(section, 0x000000), ink.path(Pen::Visible, section, true, 0.13);
  // the brims turned
  ink.path(Pen::Visible, {{front, z}, {front - 5, z + 1}, {front - 5, z - 5}}, false, 0.25);
  ink.hide(outer);
  // the holder: under it and up, its plate on the fascia
  hold.insert(hold.begin(), {{face - 3, z - 34}, {face - 3, z + 8}, {back + 2.2, z + 8}});
  hold.push_back({front - 8, z + 4}), hold.push_back({front + 6, z + 4});
  ink.path(Pen::Visible, hold, false, 0.3);
  screw(ink, {face - 3.4, z - 8}, 1, 34, 4.5), screw(ink, {face - 3.4, z - 26}, 1, 34, 4.5);
  out.trough = {front, z - height * 0.35}, out.holder = {(front + back) / 2, z - height - 2.2};
  out.low = z - height - 4, out.out = front - 8;
  return out;
}

gp_Pnt2d soffitVent(SectionInk& ink, double u0, double u1, double z, double thick) {
  // A bent sheet with its slits up, a flange on the board at each side.
  const double up = 22, a = u0 + 12, b = u1 - 12;
  ink.path(Pen::Cut, {{u0 - 8, z - 1}, {a, z - 1}, {a, z + up}, {a + (b - a) * 0.3, z + up}}, false, kSheetMetal);
  ink.path(Pen::Cut, {{a + (b - a) * 0.7, z + up}, {b, z + up}, {b, z - 1}, {u1 + 8, z - 1}}, false, kSheetMetal);
  for (int k = 0; k < 4; ++k) {
    const double u = a + (b - a) * (0.36 + 0.09 * k);
    ink.line(Pen::Visible, {u, z + up - 3}, {u, z + up + 3}, 0.18);
  }
  ink.hide(box(u0, z - 1, u1, z + std::max(up, thick)));
  return {a, z + up * 0.5};
}

const std::vector<Source>& partSources() {
  static const char* const kPublic = "https://www.mlit.go.jp/gobuild/content/001888858.pdf";
  static const char* const kResearch = "https://www.nilim.go.jp/lab/bcg/siryou/tnn/tnn0779pdf/ks077904.pdf";
  static const std::vector<Source> all{
      {"窯業系サイディング（横張り・金具留め）", "金具留めは厚 15 以上、くぎ留めは厚 14 以上。幅 455。下端は土台水切りから 10〜15 あける。スターターは水平に留める（公共建築木造工事標準仕様書 令和7年版 20.3.2）",
       "合じゃくりの形、留付け金具・スターターの形と寸法", kPublic, "2026-12-31"},
      {"通気胴縁", "厚 18 以上・幅 45 以上（継目・隅は幅 90 以上）、間隔 500 以下、くぎの貫入 35 以上（公共建築木造工事標準仕様書 10.8.1・10.8.2）", "", kPublic, "2026-12-31"},
      {"土台水切り", "継目の重ね 30 以上、外壁の下端との間 10〜15（公共建築木造工事標準仕様書 10.8.2）。水が切れる出は基礎の面から 12 以上（国総研資料 第779号 No.26 参考図-5）", "立上り・見付け・勾配・折返しの寸法", kResearch, "2026-12-31"},
      {"透湿防水シート", "水切りの立上りにかぶせ、下端は立上りの下端から 15 程度、両面粘着防水テープで留める（公共建築木造工事標準仕様書 11.4.3）。上下の重ね 90 以上（国総研資料 第779号・日本窯業外装材協会）",
       "テープの幅", kPublic, "2026-12-31"},
      {"シーリング", "幅 10 程度・深さ 5 以上（公共建築木造工事標準仕様書 20.3.2 (3)(ｶ)）", "バックアップ材の形", kPublic, "2026-12-31"},
      {"鼻隠し・破風板・広小舞・登り淀・面戸板", "鼻隠しの継手は垂木の心、破風板の継手は母屋の心。広小舞・登り淀は野地板と相じゃくり。面戸板は垂木の間にはめ込む（公共建築木造工事標準仕様書 10.4.1）", "厚さ・幅・見付け", kPublic, "2026-12-31"},
      {"軒先水切り・けらば水切り・下葺き", "唐草の捨て部分 80 以上、下げの下端は広小舞の下端から 10 以上あける（公共建築木造工事標準仕様書 14 章）", "出・下げの寸法、屋根材の葺足と働き幅", kPublic, "2026-12-31"},
      {"軒どい・受金具", "受金具の間隔は 1.0 m 以下（軒どい 120 以下、公共建築木造工事標準仕様書 14 章）", "軒どいと受金具の形（モデルに軒樋が無い時は大きさも）", kPublic, "2026-12-31"},
      {"軒天の換気・壁の通気の抜け", "軒先に通気の金物か隙間を取り、防虫網を付ける（公共建築木造工事標準仕様書 10.4.2・10.8.2）。透湿防水シートは敷桁の高さまで、けらばは軒天から 100 以上立ち上げる（公共建築木造工事標準仕様書 11.4.3）", "換気材・見切縁・野縁の形", kPublic, "2026-12-31"},
  };
  return all;
}
}  // namespace sbr::draw::parts
