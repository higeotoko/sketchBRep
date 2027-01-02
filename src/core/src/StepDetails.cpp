// Lane partdetail2 (docs/lanes/partdetail2.md): the 上がり框・土間・式台, 1:5: the step cut across, its board, the panel under it, the
// floor behind, the earth floor's concrete, bed and finish, the 式台 where one is placed (the 造作 itself, cut).
#include "ConcreteMark.h"  // docs/lanes/codereview17.md
#include "DetailSheet.h"
#include "SillPacking.h"  // lane drawfix3

#include <algorithm>
#include <cmath>

#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/EntrancePlatform.h"
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SectionDetailSheets.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc::detail {
StepDrawn drawStep(const DetailContext& c, Piece& p, const DetailValues& v, double half, double tall, double drop, Usual& usual) {
  Sheet& s = p.sheet;
  const Window& w = *p.spec.window;
  StepDrawn out;
  const double tile = v.number("doma_finish_thickness").value_or(10), bed = v.number("doma_bed_thickness").value_or(30), over = -drop + bed + tile, under = -tall;
  // The panel under the board, its foot down on the concrete; the finish comes up to it.
  const bool panel = v.words("step_panel") != "なし" && drop - tall > bed + tile + 8;
  const double face = -half + (panel ? 10.0 : 0.0), joint = std::max(w[0] + 60, face - 306);
  out.face = face, out.joint = joint, out.over = over, out.panel = panel;
  // On the concrete: the bed, the finish with its joint.
  s.mortar({gp_Pnt2d(w[0], -drop), gp_Pnt2d(face, -drop), gp_Pnt2d(face, -drop + bed), gp_Pnt2d(w[0], -drop + bed)});
  s.slab({gp_Pnt2d(w[0], -drop + bed), gp_Pnt2d(joint, -drop + bed), gp_Pnt2d(joint, over), gp_Pnt2d(w[0], over)}, kHeavy);
  s.slab({gp_Pnt2d(joint + 4, -drop + bed), gp_Pnt2d(face - 4, -drop + bed), gp_Pnt2d(face - 4, over), gp_Pnt2d(joint + 4, over)}, kHeavy);
  s.breaks(w[0], -drop, w[0], over);
  if (panel) {
    usual(v.words("step_panel"), {}, "框の下の板と受け木");
    s.board(face, -drop + 2, face + 15, under + 8, kHeavy);
    s.black({gp_Pnt2d(face - 4, over - tile), gp_Pnt2d(face, over - tile), gp_Pnt2d(face, over), gp_Pnt2d(face - 4, over)});  // the sealing
    // Behind the board: what it is fixed to, between it and the sill.
    double sill = 1e300;
    for (const auto& part : c.parts) {
      const Object* o = c.document.find(part.value("id", std::string()));
      if (!o || !c.document.isVisible(o->id) || worldBox(c.document, *o)[5] < p.spec.frame.Location().Z() - drop - 60) continue;
      for (const Points& loop : cutLoops(c.document.worldShape(*o), p.spec.frame))
        for (const Span& r : alongCut({loop}, false, under - 20))
          if (r.lo > face + 15 && r.lo < half + 60) sill = std::min(sill, r.lo);
    }
    const double back = face + 15, to = std::min(sill, back + 45);
    if (to - back > 14) {
      s.timberEnd(back, under - 30, to, under - 1);
      if (under - over > 72) s.timberEnd(back, over + 4, to, over + 34);
      out.batten = gp_Pnt2d((back + to) / 2, under - 18);
    }
    // The step's board, whole at its size in the model, a groove under it for the panel.
    const Points step{gp_Pnt2d(-half, under), gp_Pnt2d(face, under), gp_Pnt2d(face, under + 8), gp_Pnt2d(back, under + 8), gp_Pnt2d(back, under), gp_Pnt2d(half, under), gp_Pnt2d(half, 0), gp_Pnt2d(-half, 0)};
    s.slab(step);
    s.mark(step, draw::MarkOf::TimberFinish);
  } else {
    s.finishEnd(-half, under, half, 0);
  }
  const double r = 5;  // its nose a little round
  s.clear(-half - 1, -r, -half + r, 1);
  Points nose;
  for (int n = 0; n <= 5; ++n) nose.push_back(gp_Pnt2d(-half + r - r * std::sin(n * M_PI / 10), -r + r * std::cos(n * M_PI / 10)));
  s.path(nose, false, kHeavy);
  // The floor's finish goes into its rebate; the screw down into the sill is under it.
  constexpr double kRebate = 14;
  out.finished = floorFinish(c, p, 0, half, w[2], kRebate, usual);
  if (out.finished > 0) s.screw(half - kRebate / 2, -out.finished, 0, -1, std::min(90.0, tall - out.finished + 50), 4.5);
  return out;
}
void layTiles(Sheet& s, double tile, double bed, double u0, double u1, double top, bool sealAtEnd, const std::string& words) {
  if (u1 - u0 < 80) return;
  s.clear(u0, top - tile - bed, u1, top + 0.4);
  s.mortar({gp_Pnt2d(u0, top - tile - bed), gp_Pnt2d(u1, top - tile - bed), gp_Pnt2d(u1, top - tile), gp_Pnt2d(u0, top - tile)});
  const double a = sealAtEnd ? u0 : u0 + 5, b = sealAtEnd ? u1 - 5 : u1;
  for (double at = 0; at < b - a; at += 304) {  // whole ones from the sash
    const double x0 = sealAtEnd ? std::max(a, b - at - 300) : a + at, x1 = sealAtEnd ? b - at : std::min(b, a + at + 300);
    if (x1 - x0 > 5) s.slab({gp_Pnt2d(x0, top - tile), gp_Pnt2d(x1, top - tile), gp_Pnt2d(x1, top), gp_Pnt2d(x0, top)}, kSeen);
  }
  const double j0 = sealAtEnd ? b : u0, j1 = sealAtEnd ? u1 : a;
  s.black({gp_Pnt2d(j0, top - tile), gp_Pnt2d(j1, top - tile), gp_Pnt2d(j1, top), gp_Pnt2d(j0, top)});
  s.name(u0 + (u1 - u0) * (sealAtEnd ? 0.3 : 0.75), top - tile / 2, {words + "・下地モルタル"});
}
std::optional<SashStands> drawDoorFoot(const DetailContext& c, Piece& p, const OpeningRow& row, const Object& wall, double v, const DetailValues& values,
                                       const std::string& finish, const std::string& porchFinish) {
  const Window& w = *p.spec.window;
  Span f;
  const auto whole = [&](double level) {
    for (const Span& r : alongCut(cutLoops(c.document.worldShape(wall), p.spec.frame), false, level))
      if (r.lo < 60 && r.hi > -60 && r.hi - r.lo > f.hi - f.lo) f = r;
  };
  whole(v + row.height + 100), whole(v - 60);
  if (f.hi - f.lo < 80) return std::nullopt;
  const auto stands = standingSash(c, row, wall, wallHere(c, wall, f.lo, f.hi), p.sheet, v, w);
  if (!stands) return std::nullopt;
  // What is on both sides of its sole, and the stem under it.
  std::vector<Span> stones;
  double stem = -1e300;
  for (const Object& o : c.document.objects()) {
    const std::string kind = attribute(o, "kind");
    if ((kind != "porch" && kind != "foundation_earth_floor" && kind != "foundation_stem" && kind != "slab") || !c.document.isVisible(o.id)) continue;
    const auto loops = cutLoops(c.document.worldShape(o), p.spec.frame);
    if (kind == "foundation_stem") {
      for (const Span& r : alongCut(loops, true, (f.lo + f.hi) / 2)) stem = std::max(stem, r.hi);
      continue;
    }
    for (const Span& r : alongCut(loops, false, stands->sole - 15)) stones.push_back(r);
  }
  double from = -1e300, to = 1e300;
  for (const Span& r : stones) {
    if (r.hi < 20) from = std::max(from, r.hi);
    if (r.lo > -90 && r.lo > from) to = std::min(to, r.lo);
  }
  if (from > f.lo - 60 && to < f.hi + 60 && to - from > 5 && stem < stands->sole - 5 && stem > stands->sole - 300)
    p.sheet.mortar({gp_Pnt2d(from, stem), gp_Pnt2d(to, stem), gp_Pnt2d(to, stands->sole), gp_Pnt2d(from, stands->sole)}), p.sheet.name((from + to) / 2, stem + (stands->sole - stem) * 0.35, {"下枠の下のモルタル詰め"});
  // The finishes on their beds: the porch's under its top (the model's height is where one walks), the earth floor's over its concrete
  // when the door leaves room for it.
  Sheet& s = p.sheet;
  const double tile = values.number("doma_finish_thickness").value_or(10), bed = values.number("doma_bed_thickness").value_or(30);
  const auto laidTiles = [&](double u0, double u1, double top, bool sealAtEnd, const std::string& words) { layTiles(s, tile, bed, u0, u1, top, sealAtEnd, words); };
  for (const Object& o : c.document.objects()) {
    const std::string kind = attribute(o, "kind");
    if ((kind != "porch" && kind != "foundation_earth_floor") || !c.document.isVisible(o.id)) continue;
    const auto loops = cutLoops(c.document.worldShape(o), p.spec.frame);
    const bool porch = kind == "porch";
    const auto run = alongCut(loops, true, porch ? w[0] + 60 : w[2] - 60);
    if (run.empty() || std::abs(run.back().hi - v) > 260) continue;
    const double top = run.back().hi;
    if (porch) {
      double back = -1e300;
      for (const Span& r : alongCut(loops, false, top - 20)) back = std::max(back, r.hi);
      laidTiles(w[0], top > stands->sole ? std::min(back, stands->nose - 1) : back, top, true, "ポーチの仕上げ " + (porchFinish.empty() ? std::string("タイル（標準）") : porchFinish));
    } else if (v > top + 15) {
      laidTiles(std::max(stands->inner + 1, alongCut(loops, false, top - 20).empty() ? -1e300 : alongCut(loops, false, top - 20).front().lo), w[2], top + tile + bed, false, "土間の仕上げ " + (finish.empty() ? std::string("タイル（標準）") : finish));
      s.breaks(w[2], top - 5, w[2], top + tile + bed);
    }
  }
  return stands;
}

namespace {
// Lane entrancefit1: how the step is put on the sheet: under the door's foot, or beside it, or on a sheet of its own; and how far the earth
// floor and the floor are drawn from it before they are broken off.
struct StepPlace {
  enum class Where { Under, Beside, Apart } where = Where::Under;
  double earth = 330.0, floor = 330.0;
};
std::vector<PartialDetail> stepAt(const DetailContext& c, PartialDetail* entrance, const StepPlace& place) {
  std::vector<PartialDetail> out;
  constexpr double kScale = 5.0;
  for (const EarthFloorShape& e : earthFloorsIn(c.document)) {
    if (e.outline.size() < 3 || e.top() > e.floorZ - 1.0) continue;
    const Object* marker = c.document.find(e.room);
    // The longest 上がり框 of it; the one a 式台 stands before, first.
    std::vector<FurnishingInfo> platforms;
    for (FurnishingInfo& f : furnishingsIn(c.document))
      if (f.spec.kind == kEntrancePlatform) platforms.push_back(std::move(f));
    const Object* step = nullptr;
    const FurnishingInfo* platform = nullptr;
    std::array<double, 6> box{};
    double longest = 0;
    for (const Object& o : c.document.objects()) {
      if (attribute(o, "kind") != "entrance_step" || attribute(o, "earth_floor_room") != e.room || !c.document.isVisible(o.id)) continue;
      const auto b = worldBox(c.document, o);
      const FurnishingInfo* before = nullptr;
      for (const FurnishingInfo& f : platforms)
        if (const auto face = stepFaceNear(c.document, f.at(0, 0, 0)); face && face->step == o.id && face->away < 5.0) before = &f;
      const double l = std::max(b[3] - b[0], b[4] - b[1]) + (before ? 1e5 : 0);
      if (l > longest) step = &o, box = b, longest = l, platform = before;
    }
    if (!step) continue;
    if (longest > 1e5) longest -= 1e5;
    gp_XYZ sum(0, 0, 0);
    for (const gp_Pnt& p : e.outline) sum += p.XYZ();
    const gp_Pnt middle(sum / static_cast<double>(e.outline.size()));
    const bool alongX = box[3] - box[0] >= box[4] - box[1];
    const gp_Pnt centre((box[0] + box[3]) / 2, (box[1] + box[4]) / 2, e.floorZ);
    const gp_Vec up = alongX ? gp_Vec(0, centre.Y() > middle.Y() ? 1 : -1, 0) : gp_Vec(centre.X() > middle.X() ? 1 : -1, 0, 0);
    const gp_Vec along = alongX ? gp_Vec(1, 0, 0) : gp_Vec(0, 1, 0);
    const double half = (alongX ? box[4] - box[1] : box[3] - box[0]) / 2, tall = box[5] - box[2], drop = e.floorZ - e.top();
    // Off the posts, and off a 式台's bearers.
    const auto free = [&](const gp_Pnt& p) {
      for (const Object& o : c.document.objects()) {
        if (!o.attributes.count("frame_key") || !c.document.isVisible(o.id)) continue;
        const auto b = worldBox(c.document, o);
        if (b[0] > b[3] || b[5] < e.top() - 300 || b[2] > e.floorZ + 200) continue;
        const double a0 = alongX ? b[0] - p.X() : b[1] - p.Y(), a1 = alongX ? b[3] - p.X() : b[4] - p.Y();
        const double q = alongX ? p.Y() : p.X(), w0 = alongX ? b[1] : b[0], w1 = alongX ? b[4] : b[3];
        if (a0 < 25 && a1 > -25 && a1 - a0 < 250 && w1 > q - 500 && w0 < q + 450 && (w1 - w0 > 3 * (a1 - a0) || b[5] - b[2] > 3 * (a1 - a0))) return false;
      }
      if (platform)
        for (const auto& part : platformParts(platform->spec)) {
          if (part[3] - part[0] > 60) continue;
          const gp_Pnt a = platform->at(part[0], 0, 0), b = platform->at(part[3], 0, 0);
          const double lo = std::min(gp_Vec(p, a).Dot(along), gp_Vec(p, b).Dot(along)), hi = std::max(gp_Vec(p, a).Dot(along), gp_Vec(p, b).Dot(along));
          if (lo < 25 && hi > -25) return false;
        }
      return true;
    };
    gp_Pnt at = centre, from = centre;
    double range = longest / 2 - 60;
    if (platform) {
      from = centre.Translated(along * gp_Vec(centre, platform->at(0, 0, 0)).Dot(along));
      range = platform->spec.width / 2 - 60, at = from;
    }
    for (double off = 0; off < range; off += 25)
      if (const gp_Pnt p = from.Translated(along * off), q = from.Translated(along * -off); free(p) || free(q)) {
        at = free(p) ? p : q;
        break;
      }

    const DetailValues v = marker ? detailValuesOf(*marker) : DetailValues{};
    const double reach = platform ? furnishingReach(platform->spec) : 0;
    const auto tileGiven = v.number("doma_finish_thickness"), bedGiven = v.number("doma_bed_thickness");
    const double tile = tileGiven.value_or(10), bed = bedGiven.value_or(30), over = -drop + bed + tile;  // the finish's top
    const Window w{-half - std::max(place.earth, reach + 170.0), -drop - e.thickness - 50.0, half + place.floor, 60.0};
    auto cut = cutModel(c, at, up, kScale, w, 60.0, {"entrance_step", kFurnishing, "room"});
    if (!cut) continue;
    Sheet& s = cut->sheet;
    const std::string finish = !e.whole ? e.finish : marker ? roomFinishOf(*marker).floor : std::string();
    const auto level = [&]() -> std::string {
      for (const FloorLevel& l : c.document.settings().levels)
        if (isFloorLevelName(l.name) && std::abs(l.elevation - e.floorZ) < 1) return l.name;
      return "FL";
    }();

    // The concrete and the fill as the model has them there.
    const std::string rebar = earthFloorBarWords(c.document, e.room);  // (codereview17: the foundation's, where the 納まり has none)
    Usual usual;
    double slabEnd = -half;
    for (const Object& o : c.document.objects()) {
      const std::string kind = attribute(o, "kind");
      if ((kind != "foundation_earth_floor" && kind != "foundation_earth_fill") || !c.document.isVisible(o.id)) continue;
      const auto b = worldBox(c.document, o);
      if (b[0] > b[3] || std::abs(b[5] - e.top()) > 400) continue;
      for (const Points& loop : cutLoops(c.document.worldShape(o), cut->spec.frame)) {
        const Points in = inWindow(loop, w);
        if (in.size() < 3) continue;
        const auto run = alongCut({loop}, true, w[0] + 100);
        if (kind == "foundation_earth_fill") {
          if (!run.empty()) {
            const double lo = std::max(run.front().lo, w[1]), hi = run.front().hi;
            s.mark({gp_Pnt2d(w[0], lo), gp_Pnt2d(-half, lo), gp_Pnt2d(-half, hi), gp_Pnt2d(w[0], hi)}, draw::MarkOf::Earth);
            if (hi - lo > 15) s.name(w[0] + 120, (lo + hi) / 2, {"埋め戻し（地業は基礎の図）"});
          }
          continue;
        }
        s.clear(in);
        const std::size_t first = s.view.items.size();
        s.concrete(in, earthFloorConcrete(c.document, e.room));
        s.view.items.erase(s.view.items.begin() + static_cast<std::ptrdiff_t>(first));  // its outline: open where it goes on
        s.pathIn(loop, {w[0] + 0.01, w[1] + 0.01, w[2] - 0.01, w[3]}, kHeavy);
        if (run.empty()) continue;
        for (const gp_Pnt2d& q : in) slabEnd = std::max(slabEnd, std::min(q.X(), half));
        const double mid = (run.back().lo + run.back().hi) / 2;
        s.breaks(w[0], run.back().lo, w[0], run.back().hi);
        if (!rebar.empty()) {  // told, so drawn: one layer at the middle, the bars across it
          s.line(w[0], mid - 5, -half, mid - 5, 0.2), s.line(w[0], mid + 5, -half, mid + 5, 0.2);
          for (double u = w[0] + 60; u < -half; u += 200) s.circle(u, mid + 11, 5, 0.2);
        }
        s.name(std::min(w[0] + 190, -half - 60), mid - 22, {"土間コンクリート 厚 " + figure(run.back().hi - run.back().lo) + "（上端 " + level + figure(std::round(-drop)) + "）", "配筋" + (rebar.empty() ? std::string("は構造の図") : " " + rebar)});
      }
    }
    const std::string panelWords = v.words("step_panel"), fixing = v.words("step_fixing");
    const StepDrawn drawn = drawStep(c, *cut, v, half, tall, drop, usual);
    const double face = drawn.face, joint = drawn.joint;
    if (drawn.panel) s.name(face + 7, (-tall + over) / 2, {"框の下の板（幕板。框の裏の溝に差す）" + (panelWords.empty() ? std::string() : " " + panelWords)});
    if (drawn.batten) s.name(drawn.batten->X(), drawn.batten->Y(), {"幕板の受け木（土台・框に木ねじ）"});
    {
      std::vector<std::string> lines{"上がり框 幅 " + figure(half * 2) + "×せい " + figure(tall)};
      if (const std::string m = usual(v.words("step_material"), {}, "框の材と仕上げ"); !m.empty()) lines.push_back("材 " + m);
      if (const std::string m = usual(v.words("step_finish"), {}, "框の材と仕上げ"); !m.empty()) lines.push_back("仕上げ " + m);
      s.name(-half * 0.35, -tall * 0.4, std::move(lines));
    }
    if (drawn.finished > 0) s.name(half - 7, -tall - 22, {"框の留め方 " + usual(fixing, "接着剤と木ねじ（床の仕上げに隠れる所）", "框の留め方")});
    else if (!fixing.empty()) s.name(half * 0.4, -tall + 6, {"框の留め方 " + fixing});
    s.name(joint - 60, over - tile / 2, {"土間の仕上げ " + usual(finish, "タイル（標準）", "土間の仕上げ") + usual.size("　厚 ", tileGiven, "土間の仕上げと下地モルタルの厚さ")});
    s.name(joint + 90, -drop + bed / 2, {"下地モルタル" + usual.size(" 厚 ", bedGiven, "土間の仕上げと下地モルタルの厚さ")});
    // The platform's boards, cut or seen beyond.
    if (platform) {
      const gp_Ax3& f = cut->spec.frame;
      std::vector<std::array<double, 5>> bodies;  // u0, v0, u1, v1, 1: cut
      for (const auto& part : platformParts(platform->spec)) {
        double b[6] = {1e300, 1e300, 1e300, -1e300, -1e300, -1e300};
        for (const int n : {0, 1, 2, 3, 4, 5, 6, 7}) {
          const gp_Vec q(f.Location(), platform->at(part[n & 1 ? 3 : 0], part[n & 2 ? 4 : 1], part[n & 4 ? 5 : 2]));
          const double at_[3] = {q.Dot(gp_Vec(f.XDirection())), q.Dot(gp_Vec(f.YDirection())), q.Dot(gp_Vec(f.Direction()))};
          for (int i = 0; i < 3; ++i) b[i] = std::min(b[i], at_[i]), b[i + 3] = std::max(b[i + 3], at_[i]);
        }
        if (b[2] > 1) continue;  // on the viewer's side
        bodies.push_back({b[0], b[1], b[3], b[4], b[5] > 1 ? 1.0 : 0.0});
      }
      // It stands on the finish (the model's stands on the concrete: its foot is cut to it on the site).
      const auto foot = [&](double z) { return std::max(z, over); };
      std::stable_sort(bodies.begin(), bodies.end(), [](const auto& a, const auto& b) { return a[4] < b[4]; });
      bool seen = false;
      double front = 0, topV = 0, thick = 0;
      for (const auto& b : bodies) {
        if (b[3] - foot(b[1]) < 3) continue;
        if (b[4] < 0.5) {
          if (seen) continue;
          seen = true;
          s.clear(b[0], foot(b[1]), b[2], b[3]);
          s.path({gp_Pnt2d(b[0], foot(b[1])), gp_Pnt2d(b[2], foot(b[1])), gp_Pnt2d(b[2], b[3]), gp_Pnt2d(b[0], b[3])}, true, kSeen);
          s.name((b[0] + b[2]) / 2, (foot(b[1]) + b[3]) / 2, {"式台の受け " + usual(v.words("platform_support"), "側の板（床に木ねじ）", "式台の受け")});
        } else {
          s.finishEnd(b[0], foot(b[1]), b[2], b[3]);
          if (b[2] - b[0] > b[3] - b[1]) front = b[0], topV = b[3], thick = b[3] - b[1];
        }
      }
      if (thick > 0) {
        s.name(front + 90, topV - thick / 2, {platform->label + "（" + platform->spec.mark + "） 踏板 厚 " + figure(thick), "材 " + usual(platform->spec.material, "框と同じ", "式台の材と仕上げ"), "仕上げ " + usual(platform->spec.finish, "框と同じ", "式台の材と仕上げ")});
        s.dim(front, topV, -half, topV, 0, topV < -60 ? (30 - topV + 9 * kScale) : 9 * kScale, "式台の出 " + figure(-half - front));
        if (tileGiven && bedGiven) s.dim(front, over, front, topV, -(6.0 * kScale), 0, figure(topV - over));
      }
    }
    nameMembers(c, *cut, gp_Pnt2d(0, -120));
    // Lane drawfix3: the stem under the step by its name, and where the earth floor's concrete stands over its top.
    if (const auto gaps = sillGaps(c.document, cut->spec.frame); !gaps.empty()) {
      const auto& g = *std::min_element(gaps.begin(), gaps.end(), [](const auto& a, const auto& b) { return std::abs(a.u0 + a.u1) < std::abs(b.u0 + b.u1); });
      const double v = std::max(g.v0 - 70, w[1] + 15), over_ = -drop - g.v0;
      if (std::abs(g.u0 + g.u1) / 2 < 200 && v < g.v0)
        s.name((g.u0 + g.u1) / 2, v, {std::string("基礎の立上り") + (over_ > 1 ? "（天端は土間コンクリートの上端より " + figure(std::round(over_)) + " 低い）" : "")});
    }
    if (drawn.finished <= 0) nameFloor(c, *cut, e.floorZ, {half + 200.0, half + 120.0, half + 280.0});
    s.breaks(w[2], -60, w[2], 14);
    // Left column: what is over the earth floor; right: the rest.
    // (The step, its panel and its batten too: out to the right their leaders would cross the sill's.)
    std::vector<Sheet::Name> right;
    for (auto it = s.pending.begin(); it != s.pending.end();)
      if (it->at.X() > (it->at.Y() > over ? half * 0.6 : -half - 1)) right.push_back(*it), it = s.pending.erase(it);
      else ++it;
    s.column(w[0] - 26.0 * kScale, false, w[3]);
    s.pending = std::move(right);
    s.column(w[2] + 14.0 * kScale, true, w[3]);
    // The heights: from the floor to the concrete (the model's) and to the finish.
    s.dim(w[0], -drop, w[0], 0, -8.0 * kScale, 0, "コンクリートまで " + figure(drop));
    if (tileGiven && bedGiven) s.dim(w[0], over, w[0], 0, -15.0 * kScale, 0, "仕上げまで " + figure(-over));
    s.line(w[0] - 16.0 * kScale, 0, -half - 6, 0, kThin, 1);
    s.dim(-half, 0, half, 0, 0, 7.0 * kScale, figure(half * 2));
    s.dim(half, -tall, half, 0, 4.0 * kScale + half * 0.0, 0, figure(tall));
    s.words(w[0] + 8, 2.2 * kScale, level);
    if (const auto slope = v.number("doma_slope")) {
      const double u = w[0] + 40, y = over + 24;
      s.path({gp_Pnt2d(u + 130, y), gp_Pnt2d(u, y), gp_Pnt2d(u + 14, y + 5)}, false, 0.18), s.line(u, y, u + 14, y - 5, 0.18);
      s.words(u + 65, y + 14, "1/" + figure(*slope), 2.5, 1);
    }
    const bool apart = place.where == StepPlace::Where::Apart;
    const bool below = entrance && !entrance->view.items.empty() && !apart;  // with the door's foot, on its sheet
    s.title((w[0] + w[2]) / 2, w[1] - 7.0 * kScale, (below ? "b 上がり框" : "上がり框") + std::string(platform ? "と式台" : "") + "（断面）" + (below ? "　縮尺 1:5" : ""));
    if (below) usual({}, {}, "ポーチと土間の仕上げの下地と目地");

    PartialDetail d;
    d.name = std::string(kPartialDetailTitle) + "（上がり框・土間）";
    d.scale = kScale;
    d.view.keyPlan = sectionKeyPlan(c.document, cut->spec, below ? "b" : "a");
    d.view.calculationNotes.push_back("「コンクリートまで」はモデルの床の高さの差。歩く所の段差は、仕上げの分だけ小さくなります。");
    if (const std::string note = usual.note("玄関の室"); !note.empty()) d.view.calculationNotes.push_back(note);
    if (platform && platform->spec.height + platform->spec.mount > 0 && !(tileGiven && bedGiven))
      d.view.calculationNotes.push_back("式台の脚は、土間の仕上げの厚さが決まってから、仕上げの上に合わせて切ります。");
    draw::Table& t = d.table;
    t.title = "上がり框・土間の仕様";
    t.headers = {"部位", "内容"};
    const auto told = [&](const std::string& part, std::vector<std::pair<std::string, std::string>> all) {  // what is given of it
      std::string words;
      for (const auto& [what, is] : all)
        if (!is.empty()) words += (words.empty() ? "" : "、") + what + " " + is;
      if (!words.empty()) t.rows.push_back({part, words});
    };
    told("框の留め方・下の板", {{"留め方", fixing}, {"下の板", panelWords}});
    told("土間の仕上げ・下地の厚さ", {{"仕上げ", tileGiven ? figure(*tileGiven) : std::string()}, {"下地モルタル", bedGiven ? figure(*bedGiven) : std::string()}});
    told("土間の勾配・配筋", {{"勾配", v.number("doma_slope") ? "1/" + figure(*v.number("doma_slope")) : std::string()}, {"配筋", rebar}});
    t.rows.push_back({"式台", platform ? platform->spec.mark + "　幅 " + figure(platform->spec.width) + "×出 " + figure(platform->spec.depth) + "×高さ " + figure(platform->spec.height) + "（コンクリートから）" + (v.words("platform_support").empty() ? std::string() : "、受け " + v.words("platform_support"))
                                      : std::string("なし（モデルに無い）")});
    usual.row(t);
    if (platform)
      for (const std::string& q : platform->problems) t.notes.push_back("要確認：式台が" + q + "。");
    if (entrance)  // the same part on the 玄関まわり's table: what was given there too
      for (auto& row : entrance->table.rows)
        if (row.size() > 1 && row[0] == "上がり框")
          for (const auto& [what, key] : {std::pair{"材", "step_material"}, std::pair{"仕上げ", "step_finish"}})
            if (const std::string is = v.words(key); !is.empty()) row[1] += "、" + std::string(what) + " " + is;
    if (!entrance || apart) {
      if (apart) {
        Usual porch;
        porch({}, {}, "ポーチと土間の仕上げの下地と目地");
        entrance->view.calculationNotes.push_back("上がり框は「" + d.name + "」。土間の高さはコンクリートの上端。");
        entrance->view.calculationNotes.push_back(porch.note("玄関の室"));
      }
      detail::finish(d, std::move(s));
      out.push_back(std::move(d));
      return out;
    }
    for (auto& row : t.rows) entrance->table.rows.push_back(std::move(row));
    for (auto& note : t.notes) entrance->table.notes.push_back(std::move(note));
    if (!below) {
      entrance->scale = kScale;
      entrance->view.keyPlan = std::move(d.view.keyPlan);
      entrance->view.calculationNotes = std::move(d.view.calculationNotes);
      detail::finish(*entrance, std::move(s));
      return out;
    }
    // On the 1:10 sheet: twice as large, the paper's sizes as they are.
    Sheet all;
    all.k = kScale * 2;
    joinKeyPlans(entrance->view, std::move(d.view.keyPlan));
    for (auto& note : d.view.calculationNotes) entrance->view.calculationNotes.push_back(std::move(note));
    entrance->view.calculationNotes.push_back("a と b は別々の所の断面（キープラン）。土間の高さはコンクリートの上端。");
    all.view = std::move(entrance->view);
    s.enlarge(2.0);
    s.k = all.k;
    for (auto& m : s.view.dimensions) m.offset *= 2.0;
    const auto over_ = all.extent();
    auto own = s.extent();
    for (const auto& m : s.view.dimensions) own[3] = std::max(own[3], std::max(m.a.Y(), m.b.Y()) + m.offset.Y() + 4.0 * all.k);  // its dimensions' lines and values
    if (place.where == StepPlace::Where::Beside) s.move(over_[2] + 8.0 * all.k - own[0], over_[3] - own[3]);
    else s.move((over_[0] + over_[2]) / 2 - (own[0] + own[2]) / 2, over_[1] - 5.0 * all.k - own[3]);
    all.append(std::move(s));
    detail::finish(*entrance, std::move(all));
    entrance->view.secondScale = kScale;
    return out;
  }
  return out;
}
bool onPaper(const PartialDetail& d) {
  draw::SheetSpec paper;
  paper.paper = "A3", paper.scale = d.scale, paper.title.drawing = d.name;
  const auto laid = draw::layoutSheet(d.view, paper);
  return laid && !laid->overflows;
}
}  // namespace

// Lane entrancefit1 (例題 F・G・N: a few mm too wide beside the notes): tried until the A3 sheet holds it, the scales as they are: under the door's
// foot, beside it, then with the floors broken off nearer the step, and only then on a sheet of its own.
std::vector<PartialDetail> stepDetails(const DetailContext& c, PartialDetail* entrance) {
  using Where = StepPlace::Where;
  const bool foot = entrance && !entrance->view.items.empty();
  std::vector<StepPlace> places;
  for (const auto& [earth, floor] : {std::pair{330.0, 330.0}, std::pair{330.0, 200.0}, std::pair{240.0, 170.0}}) {
    places.push_back({Where::Under, earth, floor});
    if (foot) places.push_back({Where::Beside, earth, floor});
  }
  if (foot)
    for (const auto& [earth, floor] : {std::pair{330.0, 330.0}, std::pair{330.0, 200.0}, std::pair{240.0, 170.0}}) places.push_back({Where::Apart, earth, floor});
  for (const StepPlace& place : places) {
    std::optional<PartialDetail> sheet;
    if (entrance) sheet = *entrance;
    auto out = stepAt(c, sheet ? &*sheet : nullptr, place);
    const bool last = &place == &places.back();
    if (!last && ((sheet && !sheet->view.items.empty() && !onPaper(*sheet) && place.where != Where::Apart) ||
                  !std::all_of(out.begin(), out.end(), onPaper)))
      continue;
    if (sheet) *entrance = std::move(*sheet);
    return out;
  }
  return {};
}
}  // namespace sbr::doc::detail
