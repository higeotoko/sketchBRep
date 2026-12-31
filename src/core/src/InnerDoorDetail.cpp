// Lane sashshape1 (docs/lanes/sashshape1.md): what is round an inner door, as its real parts: the frame with its stop, the leaf
// (its stiles and the boards on both faces), the ケーシング, the packing and the screws to the timber behind, the floor's finish
// under it, the hinges and the latch. The sizes that are given are those of the fitting in the model (draw::fittingSolids); the
// others are drawn as usual and told once.
#include "DetailSheet.h"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "BuildingParts.h"
#include "sbr/OpeningSymbols.h"

namespace sbr::doc::detail {
namespace {
namespace bp = draw::parts;
using draw::MarkOf;
using draw::Pen;
using draw::SectionInk;
constexpr double kSkin = 3, kStile = 30, kStopThick = 12, kStopWide = 35, kGap = 3, kCasing = 55, kCasingThick = 11, kReveal = 6, kPacking = 12;

Points box(double u0, double v0, double u1, double v1) {
  if (u0 > u1) std::swap(u0, u1);
  if (v0 > v1) std::swap(v0, v1);
  return {gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)};
}
Window boundsOf(const Points& loop) {
  Window b{1e300, 1e300, -1e300, -1e300};
  for (const gp_Pnt2d& q : loop) b = {std::min(b[0], q.X()), std::min(b[1], q.Y()), std::max(b[2], q.X()), std::max(b[3], q.Y())};
  return b;
}
std::vector<Window> cutOf(const InnerDoor& d, const char* part, const Piece& p) {
  std::vector<Window> out;
  for (const draw::FittingSolid& s : d.solids)
    if (s.part == part)
      for (const Points& loop : cutLoops(s.shape, p.spec.frame)) out.push_back(boundsOf(loop));
  return out;
}
// The fitting's frame has the ケーシング and the 敷居 among its members: those past the opening's edge are the casing.
std::pair<std::vector<Window>, std::vector<Window>> framesOf(const InnerDoor& d, const Piece& p, bool upright, double way) {
  std::pair<std::vector<Window>, std::vector<Window>> out;
  for (const Window& b : cutOf(d, "frame", p)) (way * (upright ? b[1] + b[3] : b[0] + b[2]) > 0 ? out.second : out.first).push_back(b);
  return out;
}
// A leaf cut: the stile at the end `end` (an edge of the box: 0 low v, 1 high u, 2 high v, 3 low u), open at the other end.
void leaf(SectionInk& ink, const Window& r, std::size_t end) {
  const bool upright = end == 0 || end == 2;
  const auto [u0, v0, u1, v1] = r;
  const double skin = std::min(kSkin, (upright ? u1 - u0 : v1 - v0) / 5);
  if (upright) {
    ink.body(end == 0 ? box(u0 + skin, v0, u1 - skin, v0 + kStile) : box(u0 + skin, v1 - kStile, u1 - skin, v1), MarkOf::TimberMinor, {}, 0.18);
    ink.line(Pen::Visible, {u0 + skin, v0}, {u0 + skin, v1}, 0.18), ink.line(Pen::Visible, {u1 - skin, v0}, {u1 - skin, v1}, 0.18);
  } else {
    ink.body(end == 3 ? box(u0, v0 + skin, u0 + kStile, v1 - skin) : box(u1 - kStile, v0 + skin, u1, v1 - skin), MarkOf::TimberMinor, {}, 0.18);
    ink.line(Pen::Visible, {u0, v0 + skin}, {u1, v0 + skin}, 0.18), ink.line(Pen::Visible, {u0, v1 - skin}, {u1, v1 - skin}, 0.18);
  }
  ink.body(box(u0, v0, u1, v1), MarkOf::None, {(end + 2) % 4}, 0.5);
}
// The boards of the wall (its layers but the posts'), from the opening's edge on. `upright`: a section; else a plan, `way` along u.
void boards(SectionInk& ink, const WallHere& wall, bool upright, double way, double to) {
  const auto one = [&](const std::string& name, double a, double b) {
    if (bp::isCavity(name)) return;
    const Points loop = upright ? box(a, 0, b, to) : box(0, a, way * to, b);
    const std::size_t open = upright ? 2 : way > 0 ? 1 : 3;
    if (upright && name.find("ボード") != std::string::npos) bp::board(ink, a, 0, b, to, {2});
    else ink.body(loop, name.find("ボード") != std::string::npos ? MarkOf::None : bp::layerMark(name), {open}, 0.35);
  };
  if (wall.usual || wall.bands.empty()) {
    one("石膏ボード", wall.f0, wall.f0 + 12.5), one("石膏ボード", wall.f1 - 12.5, wall.f1);
    return;
  }
  for (const Band& b : wall.bands)
    if (b.kind != Band::Kind::Stud) one(b.name, b.u0, b.u1);
}
std::pair<double, double> studs(const WallHere& w) { return w.usual || w.stud1 - w.stud0 < 20 ? std::pair{w.f0 + 12.5, w.f1 - 12.5} : std::pair{w.stud0, w.stud1}; }
// The frame's timbers cut in the wall within `reach` of the opening's edge: their boxes, away from the edge first.
std::vector<Window> timbers(const DetailContext& c, const Piece& p, const WallHere& wall, bool upright, double way, double reach) {
  std::vector<Window> out;
  for (const auto& part : c.parts) {
    const Object* o = c.document.find(part.value("id", std::string()));
    const std::string role = part.value("role", std::string());
    if (!o || !c.document.isVisible(o->id) || role.find("sheathing") != std::string::npos || role.find("brace") != std::string::npos) continue;
    for (const Points& loop : cutLoops(c.document.worldShape(*o), p.spec.frame)) {
      Window b = boundsOf(loop);
      const double n0 = upright ? b[1] : std::min(way * b[0], way * b[2]), n1 = upright ? b[3] : std::max(way * b[0], way * b[2]);
      const double m = upright ? (b[0] + b[2]) / 2 : (b[1] + b[3]) / 2;
      if (n1 < 1 || n0 > reach || n0 < -5 || m < wall.f0 || m > wall.f1) continue;
      out.push_back(b);
    }
  }
  std::sort(out.begin(), out.end(), [&](const Window& a, const Window& b) {
    const auto near = [&](const Window& x) { return upright ? x[1] : std::min(way * x[0], way * x[2]); };
    return near(a) < near(b);
  });
  return out;
}
// What takes the frame: the timber in the model by the edge, else the usual one, and the packing between. Where the timber begins.
double behind(const DetailContext& c, const Piece& p, const InnerDoor& d, SectionInk& ink, bool upright, double way, double middle, Usual& usual) {
  const auto [s0, s1] = studs(d.here);
  std::vector<Window> all = timbers(c, p, d.here, upright, way, 200);
  double from = all.empty() ? 1e300 : upright ? all.front()[1] : std::min(way * all.front()[0], way * all.front()[2]);
  if (from > 45) {
    usual({}, {}, upright ? "まぐさ" : "戸の両側の間柱");
    all.insert(all.begin(), upright ? Window{s0, kPacking, s1, kPacking + 45} : way > 0 ? Window{kPacking, s0, kPacking + 45, s1} : Window{-kPacking - 45, s0, -kPacking, s1});
    from = kPacking;
  }
  if (from > 2) {
    ink.body(upright ? box(middle - 20, 0, middle + 20, from) : box(0, middle - 20, way * from, middle + 20), MarkOf::TimberMinor, {}, 0.25);
    usual({}, {}, "枠の留め方");
  }
  for (const Window& t : all) ink.body(box(t[0], t[1], t[2], t[3]), MarkOf::Timber, {}, 0.5);
  return from;
}
struct Across {  // across the wall: the frame, the leaf in it, the stop beside it (`stop0` == `stop1`: none)
  double f0 = 0, f1 = 0, l0 = 0, l1 = 0, stop0 = 0, stop1 = 0, middle = 0;
  bool leaf = false, within = false, flush = false;
};
Across acrossOf(const InnerDoor& d, const std::vector<Window>& frames, const std::vector<Window>& leaves, bool upright) {
  Across a;
  const int i = upright ? 0 : 1;
  a.f0 = 1e300, a.f1 = -1e300;
  for (const Window& f : frames) a.f0 = std::min(a.f0, f[i]), a.f1 = std::max(a.f1, f[i + 2]);
  if (frames.empty()) a.f0 = d.here.f0, a.f1 = d.here.f1;
  a.leaf = !leaves.empty();
  a.l0 = 1e300, a.l1 = -1e300;
  for (const Window& l : leaves) a.l0 = std::min(a.l0, l[i]), a.l1 = std::max(a.l1, l[i + 2]);
  a.within = a.leaf && a.l0 > a.f0 - 1 && a.l1 < a.f1 + 1;
  if (a.within && d.swings) {
    const bool low = (a.l0 + a.l1) / 2 < (a.f0 + a.f1) / 2;
    const double room = low ? a.f1 - a.l1 : a.l0 - a.f0, wide = std::min(kStopWide, room);
    if (wide > 8) (low ? a.stop0 : a.stop1) = low ? a.l1 : a.l0, (low ? a.stop1 : a.stop0) = low ? a.l1 + wide : a.l0 - wide;
  }
  a.middle = a.stop1 > a.stop0 ? (a.stop0 + a.stop1) / 2 : (a.f0 + a.f1) / 2;
  a.flush = std::abs(a.f0 - d.here.f0) < 3 && std::abs(a.f1 - d.here.f1) < 3;
  return a;
}
// The ケーシング on both faces, over the joint of the frame and the boards; `n0`, `n1`: from the opening's edge into the wall.
std::optional<gp_Pnt2d> casings(SectionInk& ink, const InnerDoor& d, const std::vector<Window>& given, const Across& a, bool upright, double way, double face, Usual& usual) {
  std::optional<gp_Pnt2d> at;
  const auto one = [&](const Points& loop) {
    ink.body(loop, MarkOf::TimberFinish, {}, 0.35);
    const Window b = boundsOf(loop);
    at = gp_Pnt2d((b[0] + b[2]) / 2, (b[1] + b[3]) / 2);
  };
  if (!given.empty()) {
    for (const Window& b : given) one(box(b[0], b[1], b[2], b[3]));
  } else if (!d.noCasing && a.flush) {
    for (const double side : {-1.0, 1.0}) {
      const double from = side < 0 ? a.f0 : a.f1, to = from + side * kCasingThick, n0 = -(face - kReveal), n1 = n0 + kCasing;
      one(upright ? box(from, n0, to, n1) : box(way * n0, from, way * n1, to));
    }
    usual({}, {}, "ケーシング");
  }
  return at;
}
// The jamb and what is on it, seen beyond the cut.
void beyond(SectionInk& ink, const Across& a, double v0, double v1) {
  for (const double u : {a.f0, a.f1}) ink.line(Pen::Visible, {u, v0}, {u, v1}, 0.18);
  if (a.stop1 > a.stop0)
    for (const double u : {a.stop0, a.stop1}) ink.line(Pen::Visible, {u, v0}, {u, v1}, 0.18);
}
}  // namespace

void drawInnerDoor(const DetailContext& c, Piece& p, const InnerDoor& d, DoorPart part, Usual& usual) {
  Sheet& s = p.sheet;
  const Window& w = *p.spec.window;
  const bool upright = part == DoorPart::Head || part == DoorPart::Foot;
  const double way = part == DoorPart::JambLeft ? -1 : 1;  // the wall's side of a jamb
  std::vector<Window> frames, cased;
  if (part == DoorPart::Foot) frames = cutOf(d, "frame", p);
  else std::tie(frames, cased) = framesOf(d, p, upright, way);
  const auto leaves = cutOf(d, "leaf", p);
  const double mid = (d.here.f0 + d.here.f1) / 2;
  const Across a = acrossOf(d, part == DoorPart::Foot ? (d.depth > 0 ? std::vector<Window>{{mid - d.depth / 2, 0, mid + d.depth / 2, 1}} : std::vector<Window>{}) : frames, leaves, upright);

  if (part == DoorPart::Head) {
    double low = 0;
    for (const Window& f : frames) low = std::min(low, f[1]);
    const double face = -low;
    s.clear(d.here.f0 - 60, w[1], d.here.f1 + 60, w[3]);
    double timber = kPacking;
    std::optional<gp_Pnt2d> casing;
    laid(s, false, [&](SectionInk& ink) {
      ink.frame(w[0], w[1], w[2], w[3]);
      for (const Window& l : leaves) leaf(ink, {l[0], w[1], l[2], d.swings ? std::min(l[3], low - kGap) : a.within ? low + 8 : l[3]}, 2);
      if (!d.swings && a.within)
        for (const Window& l : leaves) ink.body(box(l[0] - 2, low, l[2] + 2, low + 12), MarkOf::None, {0}, 0.35);  // its groove
      if (a.stop1 > a.stop0) ink.body(box(a.stop0, low - kStopThick, a.stop1, low), MarkOf::TimberFinish, {}, 0.35);
      casing = casings(ink, d, cased, a, true, 1, face, usual);
      for (const Window& f : frames) ink.body(box(f[0], f[1], f[2], f[3]), MarkOf::TimberFinish);
      timber = behind(c, p, d, ink, true, 1, a.middle, usual);
      boards(ink, d.here, true, 1, w[3]);
      beyond(ink, a, w[1], low);
    });
    if (!frames.empty()) s.screw(a.middle, low, 0, 1, face + timber + 35, 4);
    if (!frames.empty()) s.name(a.f0 + (a.f1 - a.f0) * 0.22, low / 2, {"上枠" + (d.material.empty() ? std::string("（化粧材）") : " " + d.material)});
    if (a.stop1 > a.stop0) s.name(a.stop1 - 5, low - kStopThick / 2, {"戸当たり（枠に留める）"});
    if (!d.swings && a.within) s.name(a.l1 + 1, low + 9, {"上枠の溝"});
    if (casing) s.name(casing->X(), casing->Y() + 10, {"ケーシング" + (d.casing.empty() ? std::string() : " " + d.casing)});
    if (timber > 2 && !frames.empty()) s.name(a.middle + 14, timber / 2, {"飼い木を入れて木ねじ"});
    const auto [s0, s1] = studs(d.here);
    if (timbers(c, p, d.here, true, 1, 45).empty()) s.name(s1 - 20, timber + 25, {"まぐさ（標準。大きさは構造の図）"});
    (void)s0;
    if (a.leaf) usual({}, {}, "戸の中身（芯と両面の板）");
    if (a.stop1 > a.stop0) usual({}, {}, "戸当たり");
    return;
  }

  if (part == DoorPart::Foot) {
    s.clear(d.here.f0 - 60, 0.3, d.here.f1 + 60, w[3]);
    const std::size_t named = s.pending.size();
    const double finish = floorFinish(c, p, 0, w[0], w[2], 0, usual);
    // (A finish over its own boards is named by the caller; one board for both only here.)
    s.pending.erase(std::remove_if(s.pending.begin() + static_cast<std::ptrdiff_t>(named), s.pending.end(), [](const auto& n) { return n.lines.empty() || n.lines[0].find("下地板") == std::string::npos; }), s.pending.end());
    const double gap = d.undercutGiven ? 0 : d.swings ? 8 : 5;
    double over = 0;
    laid(s, false, [&](SectionInk& ink) {
      ink.frame(w[0], w[1], w[2], w[3]);
      for (const Window& l : leaves) leaf(ink, {l[0], l[1] + gap, l[2], w[3]}, 0);
      for (const Window& f : frames)
        if (f[1] < 60 && f[3] < 80) ink.body(box(f[0], f[1], f[2], f[3]), MarkOf::TimberFinish), over = std::max(over, f[3]);
      beyond(ink, a, over, w[3]);
    });
    if (over < 0.5 && a.leaf) {
      const double m = (a.l0 + a.l1) / 2;
      if (d.floorsDiffer && finish > 3) {  // the two finishes meet under the leaf
        s.clear(m - 15, -finish, m + 15, 2);
        s.finishEnd(m - 15, -finish, m + 15, 1.5);
        s.name(m + 8, -finish / 2, {"床の見切り（戸の真下）"});
        usual({}, {}, "床の見切り");
      } else if (!d.swings && a.within && finish > 6) {  // a leaf on wheels: its rail let into the finish
        s.black({gp_Pnt2d(m - 7, -5), gp_Pnt2d(m + 7, -5), gp_Pnt2d(m + 7, 0), gp_Pnt2d(m + 2, 0), gp_Pnt2d(m, 3), gp_Pnt2d(m - 2, 0), gp_Pnt2d(m - 7, 0)});
        s.name(m + 5, -2, {"床に埋めたレール"});
        usual({}, {}, "引き戸のレール");
      }
      if (gap > 0) usual({}, {}, "戸の下のすき間");
      if (gap > 0 && d.swings) s.name(m, gap / 2, {"戸の下のすき間（標準の形）"});
    }
    return;
  }

  // A jamb, in plan.
  double face = 0;
  for (const Window& f : frames)
    if (std::min(std::abs(f[0]), std::abs(f[2])) < 3) face = std::max(face, f[2] - f[0]);
  const double end = way > 0 ? w[2] : -w[0], open = way > 0 ? w[0] : w[2];
  s.clear(std::min(open, way * end), d.here.f0 - 60, std::max(open, way * end), d.here.f0 - 0.3);
  s.clear(std::min(open, way * end), d.here.f0 - 0.4, std::max(open, way * end), d.here.f1 + 0.4);
  s.clear(std::min(open, way * 2), d.here.f1, std::max(open, way * 2), d.here.f1 + 60);
  const bool hinged = d.swings && (d.side == 0 || d.side == way), latched = d.swings && d.side == -way, pulled = !d.swings && d.side == -way;
  double timber = kPacking;
  std::optional<gp_Pnt2d> casing;
  laid(s, false, [&](SectionInk& ink) {
    ink.frame(w[0], d.here.f0 - 60, w[2], d.here.f1 + 60);
    for (const Window& l : leaves) {
      const double edge = way > 0 ? l[2] : l[0];
      if (way * edge < -face - 60) {  // a leaf that does not come to this jamb
        leaf(ink, l, way > 0 ? 1 : 3);
        continue;
      }
      const double at = d.swings && a.within ? -way * (face + kGap) : edge;
      if (latched) {  // the bolt into its plate on the frame
        const double m = (l[1] + l[3]) / 2;
        ink.body(box(at, m - 5, at + way * (kGap + 9), m + 5), MarkOf::None, {}, 0.25);
        ink.body(box(-way * face, m - 14, -way * (face - 2), m + 14), MarkOf::None, {}, 0.25);
      }
      leaf(ink, way > 0 ? Window{open, l[1], at, l[3]} : Window{at, l[1], open, l[3]}, way > 0 ? 1 : 3);
    }
    if (a.stop1 > a.stop0) ink.body(box(-way * face, a.stop0, -way * (face + kStopThick), a.stop1), MarkOf::TimberFinish, {}, 0.35);
    casing = casings(ink, d, cased, a, false, way, face, usual);
    for (const Window& f : frames)
      if (std::min(std::abs(f[0]), std::abs(f[2])) < 3) ink.body(box(f[0], f[1], f[2], f[3]), MarkOf::TimberFinish);
    if (face > 0) timber = behind(c, p, d, ink, false, way, a.middle, usual);
    boards(ink, d.here, false, way, end);
  });
  if (face > 0) s.screw(-way * face, a.middle, way, 0, face + timber + 35, 4);
  const bool low = (a.l0 + a.l1) / 2 < (a.f0 + a.f1) / 2;
  const double outer = low ? a.l0 : a.l1, off = low ? -1 : 1;  // the leaf's face on the side it opens to
  if (hinged && a.within) {
    const double u = -way * (face + kGap / 2);
    s.black(box(u - 0.8, outer, u + 0.8, outer - off * 28));
    s.circle(u, outer + off * 5, 5, kSeen);
    s.name(u, outer + off * 5, {"丁番（標準 3 枚）"});
    usual({}, {}, "丁番・錠・取っ手の位置");
  }
  if (latched && a.within) {
    const double u = -way * (face + kGap + 55);
    for (const double f : {a.l0, a.l1}) {
      const double o = f == a.l0 ? -1 : 1;
      s.slab(box(u - 20, f, u + 20, f + o * 6), kSeen);
      s.slab(box(u - 7, f + o * 6, u + 7, f + o * 40), kSeen);
      s.slab(box(u + way * 9, f + o * 40, u - way * 36, f + o * 54), kSeen);
    }
    s.name(u - way * 20, outer + off * 47, {"取っ手・ラッチ（受け座は縦枠）"});
    usual({}, {}, "丁番・錠・取っ手の位置");
  }
  if (pulled && a.leaf) {
    const double u = -way * (face + 60);
    for (const double f : {a.l0, a.l1}) {
      const double o = f == a.l0 ? 1 : -1;
      s.slab(box(u - 13, f, u + 13, f + o * 9), kSeen);
    }
    s.name(u, outer - off * 5, {"引手（両面に彫り込む）"});
    usual({}, {}, "引手の位置");
  }
  if (face > 0) s.name(-way * face * 0.5, a.f0 + (a.f1 - a.f0) * (low ? 0.8 : 0.2), {"縦枠"});
  if (way > 0 && face > 0 && timbers(c, p, d.here, false, way, 45).empty()) s.name(timber + 25, (d.here.f0 + d.here.f1) / 2 + 15, {"間柱（標準）"});
}
}  // namespace sbr::doc::detail
