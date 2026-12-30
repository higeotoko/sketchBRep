// Lane partdetail2 (docs/lanes/partdetail2.md): the 階段の納まり, 1:10: A its foot and B its top (the 部分詳細図（階段） drawn part by
// part), C a section across it (the treads in the side boards, the handrail on the wall), D the side board's inner face. The
// treads' places, the side boards and the rails are those of the stair's own shape (geom::makeStair); a part the model has not
// is drawn as usually built and named 未入力.
#include "DetailSheet.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetailSheets.h"
#include "sbr/doc/StairWork.h"
#include "sbr/draw/HardwareShapes.h"
#include "sbr/geom/Stair.h"

namespace sbr::doc::detail {
namespace {
constexpr double kScale = 10.0;
struct Parts {  // the sizes drawn; not given: as usually built, never written as a figure
  double tread = 30, riser = 6, side = 36, housing = 12, groove = 5, rail = 35;
  bool risers = true, cut = false;
  std::optional<double> treadGiven, riserGiven, sideGiven, housingGiven, grooveGiven, pitch, railGiven;
  std::string treadWords, riserWords_, sideWords, fixing, sideFixing, foot, edge, railWords, bracket, backing;
  bool risersKnown = false, sideKnown = false;
};
Parts partsOf(const geom::StairSpec& s, const DetailValues& v) {
  Parts p;
  if (s.style == "boards") {
    p.treadGiven = s.thickness;
    p.risers = s.riserBoards, p.risersKnown = true;
    if (s.riserBoards) p.riserGiven = s.riserThickness;
  } else {
    p.treadGiven = v.number("tread_thickness");
    p.risersKnown = !v.words("riser_board").empty();
    p.risers = v.words("riser_board") != "no";
    p.riserGiven = v.number("riser_thickness");
  }
  p.sideKnown = s.stringer != "none" && !s.stringer.empty();
  if (p.sideKnown) p.sideGiven = s.stringerThickness, p.cut = s.stringerStyle == "cut";
  else p.sideGiven = v.number("stringer_thickness"), p.cut = v.words("stringer_form") == "cut";
  p.housingGiven = v.number("tread_housing"), p.grooveGiven = v.number("riser_groove");
  p.tread = p.treadGiven.value_or(p.tread), p.riser = p.riserGiven.value_or(p.riser), p.side = p.sideGiven.value_or(p.side);
  p.housing = std::min(p.housingGiven.value_or(p.housing), p.side - 1), p.groove = std::min(p.grooveGiven.value_or(p.groove), p.tread - 1);
  p.treadWords = v.words("tread_material"), p.riserWords_ = v.words("riser_material"), p.sideWords = v.words("stringer_material");
  p.fixing = v.words("tread_fixing"), p.sideFixing = v.words("stringer_fixing");
  p.foot = v.words("foot_support"), p.edge = v.words("top_edge");
  p.railWords = v.words("handrail_material"), p.bracket = v.words("handrail_bracket"), p.backing = v.words("handrail_backing");
  p.pitch = v.number("bracket_pitch");
  p.railGiven = v.number("handrail_diameter"), p.rail = p.railGiven.value_or(p.rail);
  return p;
}
bool sideOn(const std::string& which, bool left) { return which == "both" || which == (left ? "left" : "right"); }

// The side board as the stair's shape has it, cut along the board's middle, in the frame of the section at the stair's middle.
std::vector<Points> sideBoard(const geom::StairSpec& stair, const Parts& p, const gp_Ax3& middle, bool left, bool other = true) {
  geom::StairSpec s = stair;
  s.style = "boards", s.thickness = std::clamp(p.tread, 10.0, 100.0), s.riserBoards = false, s.handrail = "none", s.newels = false;
  s.stringerThickness = std::clamp(p.side, 15.0, 100.0), s.stringerStyle = p.cut ? "cut" : "side";
  // (Not in the model, it stands inside the stair's width; its face is the same a board's thickness further out, and the
  // stair's own lines stay where they are, which a narrower stair with a turn would move.)
  s.stringer = left ? "left" : "right";
  const auto with = geom::makeStair(s);
  if (!with) return {};
  const double off = p.cut ? s.width / 2 - s.stringerThickness / 2 : s.width / 2 + s.stringerThickness / 2;
  gp_Ax3 f = middle;  // its direction points to the viewer: the right of the stair as one goes up
  f.Translate(gp_Vec(middle.Direction()) * (left ? -off : off));
  std::vector<Points> out;
  for (Points& loop : cutLoops(with->solid, f)) {
    double v0 = 1e300, v1 = -1e300;
    for (const gp_Pnt2d& q : loop) v0 = std::min(v0, q.Y()), v1 = std::max(v1, q.Y());
    if (v1 - v0 > p.tread + 5) out.push_back(std::move(loop));
  }
  // Two flights side by side: that board runs into the other flight's. The same board stands on the other side.
  if (out.empty() && other && !p.sideKnown) return sideBoard(stair, p, middle, !left, false);
  return out;
}
// The board's height at the section's middle: this flight's alone (another flight's board may stand over it).
std::vector<Span> ownRun(const std::vector<Points>& board, double tread) {
  std::vector<Span> runs = alongCut(board, true, 0.0);
  const auto off = [&](const Span& r) { return std::max({0.0, r.lo + tread, -tread - r.hi}); };
  const auto it = std::min_element(runs.begin(), runs.end(), [&](const Span& a, const Span& b) { return off(a) < off(b); });
  return it == runs.end() ? std::vector<Span>{} : std::vector<Span>{*it};
}
// The bodies of the frame and the floors cut there: what stands before a board seen beyond.
std::vector<Points> before(const DetailContext& c, const Piece& p) {
  std::vector<Points> out;
  const gp_Pnt at = p.spec.frame.Location();
  const Window& w = *p.spec.window;
  for (const Object& o : c.document.objects()) {
    const std::string kind = attribute(o, "kind");
    if (kind == "stair" || kind == "room" || !c.document.isVisible(o.id) || (!o.attributes.count("frame_key") && kind != "slab" && kind != "wall")) continue;
    const auto b = worldBox(c.document, o);
    if (b[0] > b[3] || b[2] - at.Z() > w[3] || b[5] - at.Z() < w[1]) continue;
    for (Points& loop : cutLoops(c.document.worldShape(o), p.spec.frame)) out.push_back(std::move(loop));
  }
  return out;
}

struct Flight {
  double g = 0, r = 0, nosing = 0, width = 0;
  double railTop = 0;  // over the nosings; 0: none
  double rail = 35;    // its thickness as drawn
};
// Seen beyond (or before the cut, dash-dotted): the board and the rail with its brackets, in the piece's window.
// `held`: whether a wall is there for a bracket under the rail's middle at (u, v); `open`: where one would be and there is none.
void sideAndRail(Sheet& s, const Piece& piece, const std::vector<Points>& board, const Flight& f, bool railHere, bool sideHere, double noseU, double noseV, bool foot, const Window& w,
                 const std::vector<Points>& front, std::optional<double> pitch, const std::function<bool(double, double)>& held, gp_Pnt2d* railAt, std::optional<gp_Pnt2d>* bracketAt,
                 std::optional<gp_Pnt2d>* open, gp_Pnt2d* boardAt) {
  (void)piece;
  const std::size_t from = s.view.items.size();
  for (const Points& loop : board) {
    if (sideHere) {
      const Points in = inWindow(loop, w);
      if (in.size() > 2) s.clear(in);
    }
    s.pathIn(loop, w, kSeen, sideHere ? 0 : 1);
    if (boardAt) {
      const double u = w[0] + (w[2] - w[0]) * 0.55;
      for (const double at : {u, (w[0] + w[2]) / 2, w[0] + (w[2] - w[0]) * 0.3})
        if (const auto run = alongCut({loop}, true, at); !run.empty()) {
          const gp_Pnt2d q(at, run.front().lo + (run.front().hi - run.front().lo) * 0.18);
          if (q.Y() < w[1] || q.Y() > w[3]) continue;  // of another flight or a landing
          *boardAt = q;
          break;
        }
    }
  }
  if (f.railTop > 0) {
    const double slope = f.r / f.g, d = f.rail, tall = d * std::sqrt(1 + slope * slope);
    const auto top = [&](double u) { return noseV + (u - noseU) * slope + f.railTop; };
    // From the first nosing to the last, as the model's.
    const double a = foot ? std::max(w[0], noseU) : w[0], b = foot ? w[2] : std::min(w[2], noseU);
    const Points rail{gp_Pnt2d(a, top(a) - tall), gp_Pnt2d(b, top(b) - tall), gp_Pnt2d(b, top(b)), gp_Pnt2d(a, top(a))};
    if (railHere) {
      const Points in = inWindow(rail, w);
      if (in.size() > 2) s.clear(in);
    }
    const double step = std::max(200.0, pitch.value_or(900.0));
    for (double u = noseU + 60; u < w[2] - 60; u += step) {
      if (u < w[0] + 60) continue;
      const double v = top(u) - tall;
      if (!held(u, v + tall / 2)) {  // lane drawfix3: no bracket on a wall that is not there
        *open = gp_Pnt2d(u, v);
        continue;
      }
      // its plate on the wall under the rail, the arm up to it, the screws
      s.slab({gp_Pnt2d(u - 18, v - 75), gp_Pnt2d(u + 18, v - 75), gp_Pnt2d(u + 18, v - 15), gp_Pnt2d(u - 18, v - 15)}, kMetal);
      s.circle(u, v - 60, 4, kThin), s.circle(u, v - 30, 4, kThin);
      s.line(u - 7, v - 22, u - 7, v + slope * -7, kMetal), s.line(u + 7, v - 22, u + 7, v + slope * 7, kMetal);
      *bracketAt = gp_Pnt2d(u, v - 45);
    }
    for (const std::size_t e : {std::size_t{0}, std::size_t{2}}) {
      Points edge{rail[e], rail[e + 1]};
      s.pathIn({edge[0], edge[1]}, w, kSeen, railHere ? 0 : 1);
    }
    s.pathIn({rail[foot ? 0 : 1], rail[foot ? 3 : 2]}, w, kSeen, railHere ? 0 : 1);
    if (railAt) *railAt = gp_Pnt2d(a + (b - a) * 0.5, top(a + (b - a) * 0.5) - tall / 2);
  }
  for (const Points& loop : front) s.clear(loop, from);
}
std::vector<std::string> sideLines(const geom::StairSpec& stair, const Parts& p) {
  std::string head = p.cut ? "ささら桁" : "側板";
  if (p.sideKnown) head += sideOn(stair.stringer, true) && sideOn(stair.stringer, false) ? "（両側）" : sideOn(stair.stringer, true) ? "（上がって左）" : "（上がって右）";
  return {head + " 厚 " + given(p.sideGiven), "材 " + given(p.sideWords)};
}
std::string pairs(const std::string& a, const std::string& b) { return a + "、" + b; }

// Section along: treads from..to (their index from the piece's first nosing), the riser before each; `top`: the last riser goes to the floor.
void tread(Sheet& s, const Parts& p, const Flight& f, double front, double over) {
  const double u0 = front - f.nosing, u1 = front + f.g;
  s.finishEnd(u0, over - p.tread, u1, over);
}
void riser(Sheet& s, const Parts& p, double front, double low, double high, double into) {
  if (p.risers) s.plywood(front, low, front + p.riser, high + into);
}
}  // namespace

void refineStair(const DetailContext& c, PartialDetail& drawn, std::vector<PartialDetail>& more) {
  // The stair the drawing is of: the first from floor to floor, as PartialDetails' own.
  const auto floorAt = [&](double z) -> const FloorLevel* {
    for (const FloorLevel& l : c.document.settings().levels)
      if (isFloorLevelName(l.name) && std::abs(l.elevation - z) < 1.0) return &l;
    return nullptr;
  };
  for (const Object& o : c.document.objects()) {
    if (attribute(o, "kind") != "stair" || !c.document.isVisible(o.id)) continue;
    const auto stair = stairInWorld(c.document, o);
    if (!stair) continue;
    const auto made = geom::makeStair(*stair);
    const auto flights = stairFlights(*stair);
    const FloorLevel *level = floorAt(stair->base), *above = floorAt(stair->base + stair->rise);
    if (!made || flights.empty() || !level || !above) continue;
    std::size_t first = 0, last = made->treads.size();
    while (first < last && made->treads[first].kind != "tread") ++first;
    while (last > 0 && made->treads[last - 1].kind != "tread") --last;
    if (first >= last) continue;
    const Parts p = partsOf(*stair, detailValuesOf(o));
    const bool rail = stair->handrail != "none" && !stair->handrail.empty(), railLeft = rail && sideOn(stair->handrail, true);
    const bool sideLeft = !p.sideKnown || sideOn(stair->stringer, true);
    const StairFlight &lowF = flights.front(), &topF = flights.back();
    const auto flight = [&](const StairFlight& x) {
      return Flight{x.going > 0 ? x.going : x.length / x.treads, made->riser, stair->nosing, stair->width, rail ? stair->handrailHeight : 0.0, p.rail};
    };
    // Lane drawfix3: the wall behind a rail, asked in one way for every section of the stair: `along` the flight from `from` (its height `z`).
    const auto railWall = [&](const gp_Pnt2d& from, const gp_Vec2d& along, double z, double u, double v, bool left) {
      const gp_Vec right(along.Y(), -along.X(), 0);
      const gp_Ax3 across = draw::sectionView(gp_Pnt(from.X() + along.X() * u, from.Y() + along.Y() * u, z), gp_Dir(right.Crossed(gp_Vec(0, 0, 1)))).frame;
      const double sign = left ? -1 : 1;
      return wallBeside(c, across, v - 45, sign * (stair->width / 2 - 40.0), left ? -1 : 1, 260.0);
    };
    const std::string railName = "手すり 径 " + given(p.railGiven);
    const std::vector<std::string> noWall{"手すりの支え 未入力", "（この側に壁が無い）"};
    const std::string fl = level->name, fl2 = above->name;
    const double kMm = kScale;

    // ---- A: the foot ----
    const Flight f = flight(lowF);
    const int shown = std::min(lowF.treads, f.g > 320 ? 1 : 2);  // both parts on the A3's width
    const double right = f.g * shown + std::min(f.g * 0.45, 110.0);
    const double base = stair->base + f.r * static_cast<double>(first);
    const Window wa{-330.0, -300.0, right, f.r * shown + (rail ? stair->handrailHeight : 0.0) + 130.0};
    const gp_Vec upA(lowF.along.X(), lowF.along.Y(), 0);
    auto a = cutModel(c, gp_Pnt(lowF.from.X(), lowF.from.Y(), base), upA, kScale, wa, stair->width / 2 - 5, {"stair", "room"});
    if (!a) return;
    {
      Sheet& s = a->sheet;
      gp_Pnt2d railAt, boardAt;
      std::optional<gp_Pnt2d> bracketAt, openAt;
      const auto held = [&](double u, double v) { return railWall(lowF.from, lowF.along, base, u, v, railLeft).has_value(); };
      const auto board = sideBoard(*stair, p, a->spec.frame, sideLeft);
      sideAndRail(s, *a, board, f, railLeft, sideLeft, -f.nosing, f.r, true, {wa[0], first == 0 ? 0.0 : wa[1], wa[2], wa[3]}, before(c, *a), p.pitch, held, &railAt, &bracketAt, &openAt, &boardAt);
      // From the top down: a riser goes into the groove of the tread over it, and behind the tread under it.
      const bool more_ = lowF.treads > shown;
      for (int n = shown; n >= 0; --n) {
        const double u = f.g * n, low = f.r * n;
        if (n == shown && !more_) break;
        riser(s, p, u, n == 0 ? low : low - p.tread, low + f.r - p.tread, p.groove);
        if (n < shown) {
          tread(s, p, f, u, low + f.r);
        } else {  // broken off
          s.clear(u - f.nosing, low + f.r - p.tread, right, low + f.r);
          s.line(right, low + f.r, u - f.nosing, low + f.r, kHeavy), s.line(u - f.nosing, low + f.r, u - f.nosing, low + f.r - p.tread, kHeavy);
          s.line(u - f.nosing, low + f.r - p.tread, right, low + f.r - p.tread, kHeavy);
          s.breaks(right, low + f.r - p.tread, right, low + f.r);
        }
        if (p.risers && n < shown)  // the groove's own line in the tread
          s.path({gp_Pnt2d(u, low + f.r - p.tread), gp_Pnt2d(u, low + f.r - p.tread + p.groove), gp_Pnt2d(u + p.riser, low + f.r - p.tread + p.groove), gp_Pnt2d(u + p.riser, low + f.r - p.tread)}, false, kSeen);
        if (p.risers && n > 0) s.screw(u + p.riser, low - p.tread / 2, -1, 0, std::min(38.0, f.g / 4), 3.5);  // from behind into the tread's back
      }
      const double under = [&] {  // the underside of the floor there
        double v = 0;
        for (const Object& q : c.document.objects())
          if ((attribute(q, "kind") == "slab" || q.attributes.count("frame_key")) && c.document.isVisible(q.id)) {
            const auto b = worldBox(c.document, q);
            if (b[0] > b[3] || std::abs(b[5] - base) > 60 || (attribute(q, "kind") != "slab" && b[5] - b[2] > 40)) continue;  // its boards
            for (const Span& r : alongCut(cutLoops(c.document.worldShape(q), a->spec.frame), true, 40.0)) v = std::min(v, r.lo);
          }
        return v;
      }();
      if (first == 0) {
        s.timberEnd(0, under - 105, 105, under, p.foot.empty());
        s.name(52, under - 60, {"上り始めの下の受け材", given(p.foot)});
      }
      s.name(f.g * 0.55, f.r - p.tread / 2, {"踏板 厚 " + given(p.treadGiven) + "　材 " + given(p.treadWords), "側板への差し込み " + (p.cut ? std::string("なし（上に乗る）") : given(p.housingGiven))});
      if (p.risers) s.name(p.riser / 2, f.r * 0.45, {"蹴込み板 " + (p.risersKnown ? "" : std::string("（有無も未入力）")) + "厚 " + given(p.riserGiven), pairs("材 " + given(p.riserWords_), "溝 " + given(p.grooveGiven))});
      if (!board.empty()) {
        auto lines = sideLines(*stair, p);
        if (!sideLeft) lines.front() += "（手前側）";
        s.name(boardAt.X(), boardAt.Y(), std::move(lines));
      }
      if (rail) {
        s.name(railAt.X(), railAt.Y(), {railName + std::string(railLeft ? "" : "（手前側）"), "材 " + given(p.railWords)});
        if (openAt) s.name(openAt->X(), openAt->Y(), noWall);
        if (bracketAt) s.name(bracketAt->X(), bracketAt->Y(), {"手すりの受け " + given(p.bracket), "間隔 " + given(p.pitch)});
      }
      nameMembers(c, *a, gp_Pnt2d(0, 0));
      nameFloor(c, *a, base, {-200.0, 60.0});
      const double lineU = -f.nosing;
      for (int n = 0; n < shown; ++n) s.dim(0, f.r * n, 0, f.r * (n + 1), -(12.0 * kMm), 0, std::string(n == 0 ? "蹴上 " : "") + stairTenth(f.r));
      for (int n = 0; n < shown; ++n) s.dim(f.g * n, wa[1], f.g * (n + 1), wa[1], 0, -7.0 * kMm, std::string(n == 0 ? "踏面 " : "") + stairTenth(f.g));
      if (rail) s.dim(lineU, f.r, lineU, f.r + stair->handrailHeight, -(12.0 * kMm), 0, "手すり " + figure(stair->handrailHeight));
      if (f.nosing > 0) s.dim(-f.nosing, f.r, 0, f.r, 0, 4.0 * kMm, "段鼻 " + figure(f.nosing));
      s.words(wa[2] - 10, 2.4 * kMm, first == 0 ? fl : fl + "+" + figure(std::round(f.r * static_cast<double>(first))), 2.5, 2);
      s.breaks(wa[2], wa[3] - 30, wa[2], f.r * shown + 60);
      s.column(right + 13.0 * kMm, true, wa[3]);
      s.title((wa[0] + wa[2]) / 2, wa[1] - 15.0 * kMm, "a 上がり始め（断面）");
    }

    // ---- B: the top ----
    std::optional<Piece> b;
    const Flight e = flight(topF);
    if (last == made->treads.size()) {
      const int down = std::min(topF.treads, 1);
      const double left = -e.g * down - std::min(e.g * 0.45, 110.0);
      const gp_Pnt2d end = topF.from.Translated(topF.along * topF.length);
      const Window wb{left, -e.r * (down + 1) - 200.0, 420.0, rail ? stair->handrailHeight + 110.0 : 300.0};
      b = cutModel(c, gp_Pnt(end.X(), end.Y(), above->elevation), gp_Vec(topF.along.X(), topF.along.Y(), 0), kScale, wb, stair->width / 2 - 5, {"stair", "room"});
      if (b) {
        Sheet& s = b->sheet;
        gp_Pnt2d railAt, boardAt;
        std::optional<gp_Pnt2d> bracketAt, openAt;
        const auto held = [&](double u, double v) { return railWall(end, topF.along, above->elevation, u, v, railLeft).has_value(); };
        const auto board = sideBoard(*stair, p, b->spec.frame, sideLeft);
        sideAndRail(s, *b, board, e, railLeft, sideLeft, -e.nosing, 0, false, {wb[0], wb[1], std::min(wb[2], 60.0), wb[3]}, before(c, *b), p.pitch, held, &railAt, &bracketAt, &openAt, &boardAt);
        for (int n = 0; n <= down; ++n) {
          const double u = -e.g * n, over = -e.r * n;
          riser(s, p, u, over - e.r - (n == down ? 0 : p.tread), over - p.tread, p.groove);
          if (n > 0) tread(s, p, e, u, over);
        }
        const bool further = topF.treads > down;
        if (further) {  // the tread under the lowest riser drawn, broken off
          const double over = -e.r * (down + 1), u1 = -e.g * down;
          s.clear(left, over - p.tread, u1, over);
          s.line(left, over, u1, over, kHeavy), s.line(u1, over, u1, over - p.tread, kHeavy), s.line(u1, over - p.tread, left, over - p.tread, kHeavy);
          s.breaks(left, over - p.tread, left, over);
        }
        // The floor's own edge: a board like a tread, its back lapped with the floor's boards.
        const double wide = 105.0;
        s.finishEnd(-e.nosing, -p.tread, wide, 0);
        s.path({gp_Pnt2d(wide, -p.tread / 2), gp_Pnt2d(wide + 12, -p.tread / 2)}, false, kSeen);
        s.screw(wide * 0.6, 0, 0, -1, p.tread + 45);
        s.name(wide * 0.45, -p.tread * 0.4, {"上りきりの框（段鼻） " + given(p.edge)});
        if (further) s.name(-e.g * 0.5, -e.r - p.tread / 2, {"踏板 厚 " + given(p.treadGiven)});
        if (p.risers) s.name(p.riser / 2, -e.r * 0.55, {"最後の蹴込み板 厚 " + given(p.riserGiven), "框の裏の溝に差し、下は踏板の後ろへ"});
        if (!board.empty()) s.name(boardAt.X(), boardAt.Y(), {std::string(p.cut ? "ささら桁" : "側板") + "の上の端", "留め方 " + given(p.sideFixing)});
        nameMembers(c, *b, gp_Pnt2d(60, -100));
        nameFloor(c, *b, above->elevation, {250.0, 350.0, 180.0});
        s.dim(-e.nosing, -e.r, -e.nosing, 0, -6.0 * kMm, 0, stairTenth(e.r));
        if (rail) s.dim(-e.nosing, 0, -e.nosing, stair->handrailHeight, 13.5 * kMm, 0, "手すり " + figure(stair->handrailHeight));
        s.words(165, 2.4 * kMm, fl2);
        s.breaks(wb[2], -140, wb[2], 25);
        s.column(wb[2] + 13.0 * kMm, true, wb[3]);
        s.title((wb[0] + wb[2]) / 2, wa[1] - 15.0 * kMm + (wb[1] - wa[1]), "b 上がりきり（断面）");
      }
    }
    Sheet all;
    all.k = kScale;
    all.view.spec = a->spec;  // a section's sheet: its key plan goes to a free corner
    const auto keyA = sectionKeyPlan(c.document, a->spec, "a");
    const double rightA = a->sheet.extent()[2], bottomA = wa[1];
    all.append(std::move(a->sheet));
    drawn.view.keyPlan = keyA;
    if (b) {
      auto key = sectionKeyPlan(c.document, b->spec, "b");
      const double du = rightA + 12.0 * kMm - (*b->spec.window)[0] + 12.0 * kMm, dv = bottomA - (*b->spec.window)[1];
      b->sheet.move(du, dv);
      all.append(std::move(b->sheet));
      std::vector<draw::Item*> letters;  // further out than the first's
      for (draw::Item& i : key)
        if (i.kind == draw::Item::Kind::Text && i.text == "b") letters.push_back(&i);
      if (letters.size() == 2 && letters[0]->points.front().Distance(letters[1]->points.front()) > 1) {
        const gp_Vec2d out = gp_Vec2d(letters[0]->points.front(), letters[1]->points.front()).Normalized() * 3.0;
        letters[0]->points.front().Translate(-out), letters[1]->points.front().Translate(out);
      }
      for (draw::Item& i : key) {  // the walls are there already: its own marks only
        const bool same = std::any_of(drawn.view.keyPlan.begin(), drawn.view.keyPlan.end(), [&](const draw::Item& q) {
          if (q.kind != i.kind || q.text != i.text || q.points.size() != i.points.size()) return false;
          for (std::size_t n = 0; n < q.points.size(); ++n)
            if (q.points[n].Distance(i.points[n]) > 1e-6) return false;
          return true;
        });
        if (!same) drawn.view.keyPlan.push_back(std::move(i));
      }
    }
    std::vector<std::string> notes = std::move(drawn.view.calculationNotes);
    drawn.view.calculationNotes.clear();
    for (std::string& n : notes)
      if (n.rfind("階段の幅の真ん中で", 0) != 0) drawn.view.calculationNotes.push_back(std::move(n));
    drawn.view.calculationNotes.push_back("階段の幅の真ん中で、上る向きに切った断面。a と b は別々の所です（キープラン）。段の高さ・奥行・手すりの高さはモデルの値で、仕上げの厚さは含みません。"
                                          "「未入力」と書いた部品は、決まっていない物を標準的な組み方で描いた例です（大きさは読み取りません）。");
    if (!p.sideKnown) drawn.view.calculationNotes.push_back("側板はモデルに入っていないので、階段の幅の内側に標準的な例で描いています。");
    finish(drawn, std::move(all));

    draw::Table& t = drawn.table;
    const bool boards = stair->style == "boards";
    if (!boards || !p.treadWords.empty()) setRow(t, "踏板", "厚さ " + given(p.treadGiven) + "、材 " + given(p.treadWords) + (boards ? "、仕上げ 未入力" : ""));
    if (!(boards && !stair->riserBoards)) setRow(t, "蹴込板", !p.risers ? "なし" : p.risersKnown || p.riserGiven || !p.riserWords_.empty() ? "厚さ " + given(p.riserGiven) + "、材 " + given(p.riserWords_) + "、溝の深さ " + given(p.grooveGiven) : "未入力");
    setRow(t, "側板・ささら桁", p.sideKnown || p.sideGiven || !p.sideWords.empty() ? std::string(p.cut ? "ささら桁" : "側板") + " 厚さ " + given(p.sideGiven) + "、材 " + given(p.sideWords) : std::string("未入力"));
    setRow(t, "踏板の差し込み・留め方", (p.cut ? std::string("ささら桁の上に乗せる") : "差し込み " + given(p.housingGiven)) + "、留め方 " + given(p.fixing));
    setRow(t, "側板の留め方", given(p.sideFixing));
    setRow(t, "上り始めの受け・上りきりの框", pairs("受け材 " + given(p.foot), "框 " + given(p.edge)));
    if (rail) {
      setRow(t, "手すり", "段鼻から " + figure(stair->handrailHeight) + "（" + (stair->handrail == "both" ? "両側" : stair->handrail == "left" ? "上がって左" : "上がって右") + "）、径 " + given(p.railGiven) + "、材 " + given(p.railWords));
      setRow(t, "手すりの受け", given(p.bracket) + "、間隔 " + given(p.pitch) + "、下地 " + given(p.backing));
    }
    t.notes.erase(std::remove_if(t.notes.begin(), t.notes.end(), [](const std::string& n) { return n.find("描いていません") != std::string::npos; }), t.notes.end());
    t.notes.push_back("踏板・蹴込み板・側板の姿は、標準的な組み方（側板の溝に差す・ささら桁に乗せる）の例です。割付と留め方は階段の施工図で決めます。");

    // ---- C, D: across, and the side board's face ----
    PartialDetail two;
    two.name = std::string(kPartialDetailTitle) + "（階段の側板と手すり）";
    two.scale = kScale;
    const int at = std::min(lowF.treads - 1, 2);
    const gp_Pnt2d mid = lowF.from.Translated(lowF.along * (f.g * (at + 0.5)));
    const gp_Vec rightWay(lowF.along.Y(), -lowF.along.X(), 0);
    const double half = f.width / 2, top = base + f.r * (at + 1);
    const Window wc{-half - 230.0, -330.0, half + 230.0, (rail ? stair->handrailHeight + f.r / 2 : f.r) + 170.0};
    auto x = cutModel(c, gp_Pnt(mid.X(), mid.Y(), top), rightWay, kScale, wc, 60.0, {"stair", "room"});
    if (!x) return;
    Sheet& s = x->sheet;
    const double inner = p.cut ? half : p.sideKnown ? half : half - p.side;  // the treads' clear width between the side boards
    const auto boardA = sideBoard(*stair, p, [&] {
      gp_Ax3 fr = draw::sectionView(gp_Pnt(mid.X(), mid.Y(), top), gp_Dir(upA.Crossed(gp_Vec(0, 0, 1)))).frame;
      return fr;
    }(), true);
    const auto boardB = p.sideKnown && !sideOn(stair->stringer, true) ? sideBoard(*stair, p, draw::sectionView(gp_Pnt(mid.X(), mid.Y(), top), gp_Dir(upA.Crossed(gp_Vec(0, 0, 1)))).frame, false) : boardA;
    const auto cutRun = ownRun(boardB, p.tread);  // the board's height at the cut
    double highest = 0;
    // Beyond: the next riser and tread.
    if (at + 1 < lowF.treads) {
      s.line(-inner, f.r, inner, f.r, 0.18), s.line(-inner, f.r - p.tread, inner, f.r - p.tread, 0.18);
      s.name(inner * 0.35, f.r - p.tread - 25, {p.risers ? "向こうに見える 蹴込み板と次の踏板" : "向こうに見える 次の踏板"});
    }
    for (const bool left : {true, false}) {
      const double sign = left ? -1 : 1;
      const bool here = !p.sideKnown || sideOn(stair->stringer, left);
      if (here && !cutRun.empty()) {
        const double u0 = p.cut ? half - p.side : inner, u1 = u0 + p.side;
        const double hi = p.cut ? std::min(cutRun.front().hi, -p.tread) : cutRun.back().hi, lo = cutRun.front().lo;
        s.timberEnd(std::min(sign * u0, sign * u1), lo, std::max(sign * u0, sign * u1), hi);
        highest = std::max(highest, hi);
        if (left) s.name(sign * (u0 + p.side * 0.5), lo + 50, sideLines(*stair, p));
      }
    }
    // The tread, whole, into the grooves.
    const auto reach = [&](bool left) { return p.cut ? half : !p.sideKnown || sideOn(stair->stringer, left) ? inner + p.housing : inner; };
    s.board(-reach(true), -p.tread, reach(false), 0);
    for (const bool left : {true, false}) {
      const double sign = left ? -1 : 1;
      const bool here = !p.sideKnown || sideOn(stair->stringer, left);
      if (!here) continue;
      if (p.cut) {
        s.screw(sign * (half - p.side / 2), 0, 0, -1, p.tread + 45);
      } else if (p.housing > 3) {  // the wedge under it in the groove
        s.slab({gp_Pnt2d(sign * inner, -p.tread), gp_Pnt2d(sign * (inner + p.housing), -p.tread), gp_Pnt2d(sign * (inner + p.housing), -p.tread - 14), gp_Pnt2d(sign * inner, -p.tread - 14)}, kSeen);
        s.line(sign * inner, -p.tread, sign * (inner + p.housing), -p.tread - 14, kThin);
      }
      const double outside = p.cut ? half : inner + p.side;
      const auto wall = wallBeside(c, x->spec.frame, 60.0, sign * outside, left ? -1 : 1, 400.0);
      if (wall && !p.cut) {  // the side board to the studs behind the boards of the wall
        const double thick = std::abs(wall->near - sign * outside) < 60 ? 65.0 : 0.0;
        if (thick > 0 && !cutRun.empty()) s.screw(sign * inner, (cutRun.back().hi + 0.0) / 2 + 8, sign, 0, p.side + thick);
      }
      if (rail && sideOn(stair->handrail, left)) {
        const double axis = sign * (half - 60.0), v = stair->handrailHeight + f.r / 2 + f.nosing * f.r / f.g - p.rail / 2 * std::sqrt(1 + f.r * f.r / f.g / f.g);
        const auto by = railWall(mid, lowF.along, top, 0, v, left);
        if (by) {
          const double face = by->near;
          // the plate on the wall, the arm out and up under the rail
          s.black({gp_Pnt2d(face, v - 95), gp_Pnt2d(face - sign * 4, v - 95), gp_Pnt2d(face - sign * 4, v - 30), gp_Pnt2d(face, v - 30)});
          s.slab({gp_Pnt2d(face - sign * 4, v - 68), gp_Pnt2d(axis + sign * 6, v - 68), gp_Pnt2d(axis + sign * 6, v - 24), gp_Pnt2d(axis - sign * 6, v - 24), gp_Pnt2d(axis - sign * 6, v - 80), gp_Pnt2d(face - sign * 4, v - 80)}, kMetal);
          s.black({gp_Pnt2d(axis - 14, v - 24), gp_Pnt2d(axis + 14, v - 24), gp_Pnt2d(axis + 14, v - 20), gp_Pnt2d(axis - 14, v - 20)});
          s.screw(axis, v - 24, 0, 1, 24, 3.5);
          // the board behind the wall's lining that takes the screws
          const double lining = [&] {
            const auto usage = Modeler::layerUsage(c.document, *by->wall);
            if (!usage || usage->layers.empty()) return 12.5;
            const double t = std::min(usage->layers.front().thickness, usage->layers.back().thickness);
            return t > 3 && t < 40 ? t : 12.5;
          }();
          const double b0 = face + sign * lining, b1 = b0 + sign * 24;
          if (std::abs(by->far - face) > lining + 30) s.plywood(std::min(b0, b1), v - 200, std::max(b0, b1), v + 60);
          s.screw(face - sign * 4, v - 45, sign, 0, 50, 4), s.screw(face - sign * 4, v - 85, sign, 0, 50, 4);
          s.name(axis + sign * 14, v - 74, {"手すりの受け " + given(p.bracket), "間隔 " + given(p.pitch)});
          s.name((b0 + b1) / 2, v - 170, {"受けの下地 " + given(p.backing)});
        } else {
          // no wall on that side: what carries the rail is not known
          s.path({gp_Pnt2d(axis - 15, 0), gp_Pnt2d(axis - 15, v - 17), gp_Pnt2d(axis + 15, v - 17), gp_Pnt2d(axis + 15, 0)}, false, 0.18, 1);
          s.name(axis, v * 0.6, noWall);
        }
        s.circle(axis, v, p.rail / 2, kHeavy);
        const double q = p.rail / 2 * std::sqrt(0.5);
        s.line(axis - q, v - q, axis + q, v + q, kThin), s.line(axis - q, v + q, axis + q, v - q, kThin);
        s.name(axis, v + 12, {railName, "材 " + given(p.railWords)});
      }
      // names go to the nearer column: the left half's now
      if (left) {
        std::vector<Sheet::Name> keep;
        for (auto it = s.pending.begin(); it != s.pending.end();)
          if (it->at.X() > 0) keep.push_back(*it), it = s.pending.erase(it);
          else ++it;
        if (const auto w = wallBeside(c, x->spec.frame, 60.0, sign * (half - 40), -1, 400.0)) nameLayers(c, *x, *w->wall, "壁", false, wc[1] + 60, (w->near + w->far) / 2);
        s.column(wc[0] - 11.0 * kMm, false, wc[3] - 20);
        s.pending = std::move(keep);
      }
    }
    s.name(inner * 0.25, -p.tread / 2, {"踏板 厚 " + given(p.treadGiven), "材 " + given(p.treadWords)});
    if (!p.cut) s.name(reach(false) - p.housing / 2, -p.tread * 0.6, {"側板への差し込み " + given(p.housingGiven), "留め方 " + given(p.fixing)});
    else s.name(half - p.side / 2, -p.tread * 0.6, {"踏板の留め方 " + given(p.fixing)});
    if (!cutRun.empty() && (!p.sideKnown || sideOn(stair->stringer, false))) s.name((p.cut ? half - p.side : inner) + p.side * 0.5, cutRun.front().lo + 60, {std::string(p.cut ? "ささら桁" : "側板") + "の留め方", given(p.sideFixing)});
    nameMembers(c, *x, gp_Pnt2d(half, 0), {"stud", "column", "through_column"});
    s.column(wc[2] + 11.0 * kMm, true, wc[3] - 20);
    s.dim(-half, wc[1], half, wc[1], 0, -7.0 * kMm, "階段の幅 " + figure(f.width));
    if (!p.cut && !p.sideKnown) s.dim(-inner, 0, inner, 0, 0, 7.0 * kMm, "側板の内々 " + (p.sideGiven ? figure(2 * inner) : std::string("未入力")));
    if (rail) s.dim(0, 0, 0, stair->handrailHeight + f.r / 2 + f.nosing * f.r / f.g, 0, 0, "段鼻の線から " + figure(stair->handrailHeight) + "（ここは段の途中）");
    s.title(0, wc[1] - 15.0 * kMm, "c 段の横断（断面）");
    two.view.keyPlan = sectionKeyPlan(c.document, x->spec, "c");

    // D: the inner face of the board, two steps of it.
    Sheet d;
    d.k = kScale;
    const double g = f.g, r = f.r;
    if (!cutRun.empty()) {
      const double slope = r / g;
      const auto run = ownRun(boardB, p.tread);
      const double hi = run.back().hi, lo = run.front().lo;
      const auto edge = [&](double v0, double u) { return v0 + u * slope; };
      gp_Pnt2d boardMid;
      if (!p.cut) {
        // Its two long edges, cut off square to them, as long as the steps drawn need.
        const double lean = std::atan(slope), cs = std::cos(lean), sn = std::sin(lean);
        const auto along = [&](double u, double v) { return u * cs + v * sn; };
        const double t0 = along(-g * 0.5 - 40, -r - p.tread - 40), t1 = along(g * 0.5 + 150, r + 30);
        const double nHi = hi * cs, nLo = lo * cs;  // off the slope's line through (0, 0)
        const auto at_ = [&](double t, double off) { return gp_Pnt2d(t * cs - off * sn, t * sn + off * cs); };
        const gp_Pnt2d a0 = at_(t0, nHi), a1 = at_(t1, nHi), b0 = at_(t0, nLo), b1 = at_(t1, nLo);
        boardMid = at_(t0 + (t1 - t0) * 0.42, nLo + (nHi - nLo) * 0.1);
        d.path({a0, a1}, false, 0.35), d.path({b0, b1}, false, 0.35);
        d.breaks(a0.X(), a0.Y(), b0.X(), b0.Y()), d.breaks(a1.X(), a1.Y(), b1.X(), b1.Y());
        for (int n = 1; n <= 7; ++n) {
          const double q = n / 8.0;
          d.path({a0.Translated(gp_Vec2d(a0, b0) * q), a1.Translated(gp_Vec2d(a1, b1) * q)}, false, kGrain);
        }
        for (int n = 0; n <= 1; ++n) {  // each step: the tread's groove and the riser's, a wedge under and behind
          const double front = g * (n - 0.5), over_ = r * n, back = front + g;
          const double fade = n == 1 ? std::min(back, front + 120) : back;
          const Points groove{gp_Pnt2d(front - f.nosing, over_), gp_Pnt2d(fade, over_), gp_Pnt2d(fade, over_ - p.tread - 22), gp_Pnt2d(front + p.riser + 26, over_ - p.tread - 10), gp_Pnt2d(front - f.nosing, over_ - p.tread)};
          d.slab(groove, 0.35);
          // tread's end in it
          d.line(front - f.nosing, over_ - p.tread, fade, over_ - p.tread, 0.25);
          const Points wedge{gp_Pnt2d(front + p.riser + 40, over_ - p.tread), gp_Pnt2d(fade, over_ - p.tread), gp_Pnt2d(fade, over_ - p.tread - 21), gp_Pnt2d(front + p.riser + 40, over_ - p.tread - 9)};
          for (double q = 0.08; q < 1; q += 0.09) {
            const double uu = wedge[0].X() + (wedge[1].X() - wedge[0].X()) * q;
            d.line(uu, over_ - p.tread - 1, uu + 9, over_ - p.tread - 9 - 10 * q, kGrain);
          }
          if (p.risers) {
            const double low = over_ - r, high = over_ - p.tread + p.groove;
            {
              d.slab({gp_Pnt2d(front, low - p.tread), gp_Pnt2d(front + p.riser + 20, low - p.tread), gp_Pnt2d(front + p.riser + 11, high), gp_Pnt2d(front, high)}, 0.35);
              d.line(front + p.riser, low - p.tread, front + p.riser, high, 0.25);
              for (double v = low - p.tread + 12; v < high - 12; v += 15) d.line(front + p.riser + 1, v, front + p.riser + 13, v + 9, kGrain);
            }
          }
        }
        d.name(g * 0.05, -p.tread / 2, {"踏板の溝（深さ " + given(p.housingGiven) + "）", "踏板 厚 " + given(p.treadGiven)});
        d.name(g * 0.25, -p.tread - 13, {"くさび（裏から打つ）", "留め方 " + given(p.fixing)});
        if (p.risers) d.name(-g * 0.5 + p.riser / 2 + g, -p.tread * 0.2 + r * 0.45, {"蹴込み板の溝", "厚 " + given(p.riserGiven)});
        d.name(boardMid.X(), boardMid.Y(), {"側板 厚 " + given(p.sideGiven), "木目は長い向きに"});
      } else {
        Points steps;
        const double low = edge(lo, 0);
        const double s0 = -g * 0.8, s1 = g * 1.2;
        steps.push_back(gp_Pnt2d(s0, -p.tread - r));
        steps.push_back(gp_Pnt2d(-g * 0.5, -p.tread - r)), steps.push_back(gp_Pnt2d(-g * 0.5, -p.tread));
        steps.push_back(gp_Pnt2d(g * 0.5, -p.tread)), steps.push_back(gp_Pnt2d(g * 0.5, r - p.tread)), steps.push_back(gp_Pnt2d(s1, r - p.tread));
        d.path(steps, false, 0.35);
        d.line(s0, low + s0 * slope, s1, low + s1 * slope, 0.35);
        d.breaks(s0, -p.tread - r, s0, low + s0 * slope), d.breaks(s1, r - p.tread, s1, low + s1 * slope);
        for (const double u : {-g * 0.5, g * 0.5}) {
          const double over_ = u < 0 ? 0 : r, to = u < 0 ? g * 0.5 : s1;
          d.finishEnd(u - f.nosing, over_ - p.tread, to, over_);
          d.screw(u + g * 0.3, over_, 0, -1, p.tread + 45), d.screw(u + g * 0.62, over_, 0, -1, p.tread + 45);
          if (p.risers) d.plywood(u, over_ - r, u + p.riser, over_ - p.tread);
        }
        d.name(g * 0.1, -p.tread / 2, {"踏板 厚 " + given(p.treadGiven), "留め方 " + given(p.fixing)});
        d.name(-g * 0.2, -p.tread - r * 0.3, {"ささら桁 厚 " + given(p.sideGiven)});
      }
      d.dim(-g * 0.5, r, g * 0.5, r, 0, 9.0 * kMm, "踏面 " + stairTenth(g));
      d.dim(-g * 0.5, 0, -g * 0.5, r, -(11.0 * kMm), 0, stairTenth(r));
      const auto ce = s.extent();
      // At 1:5 when the paper has the room, else at the drawing's own scale.
      const auto placed = [&](double big) {
        Sheet q = d;
        q.enlarge(big);
        const auto now = q.extent();
        q.column(now[2] + 11.0 * kMm, true, now[3]);
        q.title((now[0] + now[2]) / 2, now[1] - 12.0 * kMm, std::string(p.cut ? "d ささら桁と踏板（姿）" : "d 側板の内側（姿）") + (big > 1 ? "　縮尺 1:5" : ""));
        const auto e2 = q.extent();
        q.move(ce[2] + 12.0 * kMm - e2[0], (ce[1] + ce[3]) / 2 - (e2[1] + e2[3]) / 2);
        return q;
      };
      Sheet q = placed(2.0);
      if (q.extent()[2] - ce[0] > 365.0 * kMm) q = placed(1.0);
      d = std::move(q);
      s.append(std::move(d));
    }
    two.view.calculationNotes.push_back("c は下から " + std::to_string(first + static_cast<std::size_t>(at) + 1) + " 段目の踏板の真ん中を、上る向きに見た断面。d は側板を階段の内側から見た姿。「未入力」と書いた部品は、標準的な組み方で描いた例です（大きさは読み取りません）。");
    two.table.title = "階段の側板と手すりの仕様";
    two.table.headers = {"部位", "内容"};
    finish(two, std::move(s));
    more.push_back(std::move(two));
    return;
  }
}
}  // namespace sbr::doc::detail
