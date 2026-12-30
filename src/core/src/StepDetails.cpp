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
std::vector<PartialDetail> stepDetails(const DetailContext& c, PartialDetail* entrance) {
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
    const Window w{-half - std::max(330.0, reach + 170.0), -drop - e.thickness - 110.0, half + 330.0, 120.0};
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
        s.name(w[0] + 190, mid - 22, {"土間コンクリート 厚 " + figure(run.back().hi - run.back().lo), "配筋 " + given(rebar)});
      }
    }
    // The panel under the board, its foot down on the concrete; the finish comes up to it.
    const std::string panelWords = v.words("step_panel");
    const bool panel = panelWords != "なし" && drop - tall > bed + tile + 8;
    const double face = -half + (panel ? 10.0 : 0.0), under = -tall;
    // On the concrete: the bed, the finish with its joint.
    s.mortar({gp_Pnt2d(w[0], -drop), gp_Pnt2d(face, -drop), gp_Pnt2d(face, -drop + bed), gp_Pnt2d(w[0], -drop + bed)});
    const double joint = std::max(w[0] + 60, face - 306);
    s.slab({gp_Pnt2d(w[0], -drop + bed), gp_Pnt2d(joint, -drop + bed), gp_Pnt2d(joint, over), gp_Pnt2d(w[0], over)}, kHeavy);
    s.slab({gp_Pnt2d(joint + 4, -drop + bed), gp_Pnt2d(face - 4, -drop + bed), gp_Pnt2d(face - 4, over), gp_Pnt2d(joint + 4, over)}, kHeavy);
    s.breaks(w[0], -drop, w[0], over);
    if (panel) {
      s.board(face, -drop + 2, face + 15, under + 8, kHeavy);
      s.black({gp_Pnt2d(face - 4, over - tile), gp_Pnt2d(face, over - tile), gp_Pnt2d(face, over), gp_Pnt2d(face - 4, over)});  // the sealing
      s.name(face + 7, (under + over) / 2, {"框の下の板（幕板） " + given(panelWords)});
    }
    // The step's board, whole at its size in the model, laid into the floor's edge.
    s.finishEnd(-half, -tall, half, 0);
    const double r = 5;  // its nose a little round
    s.clear(-half - 1, -r, -half + r, 1);
    Points nose;
    for (int n = 0; n <= 5; ++n) nose.push_back(gp_Pnt2d(-half + r - r * std::sin(n * M_PI / 10), -r + r * std::cos(n * M_PI / 10)));
    s.path(nose, false, kHeavy);
    const std::string fixing = v.words("step_fixing");
    s.screw(half * 0.45, -tall - 26, -0.35, 1, std::min(65.0, tall + 5), 4.5);
    s.name(-half * 0.35, -tall * 0.4, {"上がり框 幅 " + figure(half * 2) + "×せい " + figure(tall), "材 " + given(v.words("step_material")), "仕上げ " + given(v.words("step_finish"))});
    s.name(half * 0.4, -tall - 14, {"框の留め方 " + given(fixing)});
    s.name(joint - 60, over - tile / 2, {"土間の仕上げ " + given(finish), "厚 " + given(tileGiven)});
    s.name(joint + 90, -drop + bed / 2, {"下地モルタル 厚 " + given(bedGiven)});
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
          s.name((b[0] + b[2]) / 2, (foot(b[1]) + b[3]) / 2, {"式台の受け " + given(v.words("platform_support"))});
        } else {
          s.finishEnd(b[0], foot(b[1]), b[2], b[3]);
          if (b[2] - b[0] > b[3] - b[1]) front = b[0], topV = b[3], thick = b[3] - b[1];
        }
      }
      if (thick > 0) {
        s.name(front + 90, topV - thick / 2, {platform->label + "（" + platform->spec.mark + "） 踏板 厚 " + figure(thick), "材 " + given(platform->spec.material), "仕上げ " + given(platform->spec.finish)});
        s.dim(front, topV, -half, topV, 0, topV < -60 ? (30 - topV + 9 * kScale) : 9 * kScale, "式台の出 " + figure(-half - front));
        s.dim(front, over, front, topV, -(6.0 * kScale), 0, tileGiven && bedGiven ? figure(topV - over) : std::string("仕上げの厚さ 未入力"));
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
    nameFloor(c, *cut, e.floorZ, {half + 200.0, half + 120.0, half + 280.0});
    s.breaks(w[2], -60, w[2], 14);
    // Left column: what is over the earth floor; right: the rest.
    std::vector<Sheet::Name> right;
    for (auto it = s.pending.begin(); it != s.pending.end();)
      if (it->at.X() > -half - 1) right.push_back(*it), it = s.pending.erase(it);
      else ++it;
    s.column(w[0] - 26.0 * kScale, false, w[3]);
    s.pending = std::move(right);
    s.column(w[2] + 14.0 * kScale, true, w[3]);
    // The heights: from the floor to the concrete (the model's) and to the finish.
    s.dim(w[0], -drop, w[0], 0, -8.0 * kScale, 0, "コンクリートまで " + figure(drop));
    s.dim(w[0], over, w[0], 0, -15.0 * kScale, 0, tileGiven && bedGiven ? "仕上げまで " + figure(-over) : std::string("仕上げまで 未入力"));
    s.line(w[0] - 16.0 * kScale, 0, -half - 6, 0, kThin, 1);
    s.dim(-half, 0, half, 0, 0, 7.0 * kScale, figure(half * 2));
    s.dim(half, -tall, half, 0, 4.0 * kScale + half * 0.0, 0, figure(tall));
    s.words(w[0] + 8, 2.2 * kScale, level);
    if (const auto slope = v.number("doma_slope")) {
      const double u = w[0] + 40, y = over + 24;
      s.path({gp_Pnt2d(u + 130, y), gp_Pnt2d(u, y), gp_Pnt2d(u + 14, y + 5)}, false, 0.18), s.line(u, y, u + 14, y - 5, 0.18);
      s.words(u + 65, y + 14, "1/" + figure(*slope), 2.5, 1);
    }
    s.title((w[0] + w[2]) / 2, w[1] - 11.0 * kScale, "上がり框" + std::string(platform ? "と式台" : "") + "（断面）");

    PartialDetail d;
    d.name = std::string(kPartialDetailTitle) + "（上がり框・土間）";
    d.scale = kScale;
    d.view.keyPlan = sectionKeyPlan(c.document, cut->spec, "a");
    d.view.calculationNotes.push_back("框の大きさ・段差・土間コンクリートの厚さはモデルの値です。「未入力」と書いた部品は、標準的な組み方で描いた例です（大きさは読み取りません）。寸法「コンクリートまで」が床の高さの差で、歩く所の段差は仕上げの分だけ小さくなります。");
    if (platform && platform->spec.height + platform->spec.mount > 0 && !(tileGiven && bedGiven))
      d.view.calculationNotes.push_back("式台の脚は、土間の仕上げの厚さが決まってから、仕上げの上に合わせて切ります。");
    draw::Table& t = d.table;
    t.title = "上がり框・土間の仕様";
    t.headers = {"部位", "内容"};
    t.rows.push_back({"框の留め方・下の板", "留め方 " + given(fixing) + "、下の板 " + given(panelWords)});
    t.rows.push_back({"土間の仕上げ・下地の厚さ", "仕上げ " + given(tileGiven) + "、下地モルタル " + given(bedGiven)});
    t.rows.push_back({"土間の勾配・配筋", "勾配 " + (v.number("doma_slope") ? "1/" + figure(*v.number("doma_slope")) : std::string("未入力")) + "、配筋 " + given(rebar)});
    t.rows.push_back({"式台", platform ? platform->spec.mark + "　幅 " + figure(platform->spec.width) + "×出 " + figure(platform->spec.depth) + "×高さ " + figure(platform->spec.height) + "（コンクリートから）、受け " + given(v.words("platform_support"))
                                      : std::string("なし（モデルに無い）")});
    if (platform)
      for (const std::string& q : platform->problems) t.notes.push_back("要確認：式台が" + q + "。");
    if (entrance)  // the same part on the 玄関まわり's table: what was given there too
      for (auto& row : entrance->table.rows)
        if (row.size() > 1 && row[0] == "上がり框")
          if (const auto pos = row[1].find("、材・仕上げ 未入力"); pos != std::string::npos && !(v.words("step_material").empty() && v.words("step_finish").empty()))
            row[1] = row[1].substr(0, pos) + "、材 " + given(v.words("step_material")) + "、仕上げ " + given(v.words("step_finish"));
    detail::finish(d, std::move(s));
    out.push_back(std::move(d));
    return out;
  }
  return out;
}
}  // namespace sbr::doc::detail
