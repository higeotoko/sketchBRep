// The 造作's marks outside the views (FitoutMarks.h).
#include "FitoutMarks.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "InteriorRooms.h"
#include "MarkPlacing.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Lighting.h"

namespace sbr::doc {
using draw::Item;
using draw::Pen;
using draw::placing::thousands;

namespace {
Item loop(Pen pen, std::vector<gp_Pnt2d> points) {
  Item i;
  i.kind = Item::Kind::Polyline;
  i.pen = pen;
  i.closed = true;
  i.points = std::move(points);
  return i;
}
}  // namespace

std::vector<Item> backingInPlan(const FurnishingInfo& f, double unit, const std::function<gp_Pnt2d(const gp_Pnt&)>& uv) {
  if (!f.needsBacking() || f.spec.backingWidth <= 0) return {};
  const double w = f.spec.backingWidth / 2, in = 0.8 * unit;  // in the wall: a mark, not where the board is in it
  Item line = draw::placing::segment(Pen::Hidden, uv(f.at(-w, in, 0)), uv(f.at(w, in, 0)));
  line.dash = 3;
  line.width = 0.5;
  line.legend = "壁の下地（合板・受け材）の範囲（入力）";
  std::vector<Item> out{line};
  for (const double x : {-w, w}) {
    Item end = draw::placing::segment(Pen::Hidden, uv(f.at(x, in - 0.7 * unit, 0)), uv(f.at(x, in + 0.7 * unit, 0)));
    end.width = 0.25;
    out.push_back(end);
  }
  return out;
}

std::string backingNotGiven(const std::vector<FurnishingInfo>& of) {
  std::vector<std::string> marks;
  for (const FurnishingInfo& f : of)
    if (f.needsBacking() && !f.spec.backingGiven() && std::find(marks.begin(), marks.end(), f.spec.mark) == marks.end()) marks.push_back(f.spec.mark);
  std::string w;
  for (const std::string& m : marks) w += (w.empty() ? "" : "・") + m;
  return w;
}

std::string backingRangeWords(const FurnishingSpec& s) {
  if (s.backingWidth <= 0 && s.backingBottom < 0 && s.backingTop < 0) return "範囲 未入力";
  const auto given = [](double v) { return v >= 0 ? thousands(v) : std::string("未入力"); };
  return "幅 " + given(s.backingWidth) + "・床から " + given(s.backingBottom) + "〜" + given(s.backingTop);
}

void addCeilingFurnishings(const Document& document, double floor, double next, double unit, const std::function<gp_Pnt2d(const gp_Pnt&)>& uv,
                           draw::View& view, std::vector<Item>& marks) {
  constexpr double kHigh = 1800.0;
  std::vector<FurnishingInfo> here;
  for (FurnishingInfo& f : furnishingsIn(document)) {
    const double z = f.place.TranslationPart().Z();
    if (!furnishingSmall(f.spec.kind) || z < floor - 700.0 || z >= next - 700.0) continue;
    if (f.spec.kind == "curtain_rail" || f.spec.kind == "laundry_bar" || furnishingTop(f.spec) >= kHigh) here.push_back(std::move(f));
  }
  if (here.empty()) return;
  const auto add = [&](Item i) { marks.push_back(i), view.items.push_back(std::move(i)); };
  for (const FurnishingInfo& f : here) {
    const FurnishingSpec& s = f.spec;
    const double w = s.width / 2, r = furnishingBar(s.kind) ? s.board / 2 : 0.0;
    const double y0 = furnishingBar(s.kind) ? r - s.depth : s.kind == "niche" ? s.depth : 0.0, y1 = s.kind == "niche" ? 0.0 : -s.depth - r;
    Item box = loop(Pen::Visible, {uv(f.at(-w, y0, 0)), uv(f.at(w, y0, 0)), uv(f.at(w, y1, 0)), uv(f.at(-w, y1, 0))});
    box.width = 0.25;
    box.legend = "壁に付く造作（造…。床から 1,800 以上・カーテンレール・物干し金物）";
    add(std::move(box));
    for (Item& i : backingInPlan(f, unit, uv)) add(std::move(i));
  }
  std::vector<Item> drawn = view.items;
  drawn.insert(drawn.end(), marks.begin(), marks.end());
  draw::placing::Ground ground(drawn, unit);
  std::string missing;
  for (const FurnishingInfo& f : here) {
    std::optional<std::vector<Item>> placed;
    const gp_Pnt2d at = uv(f.at(0, -furnishingReach(f.spec) / 2, 0));
    const std::string height = (furnishingBar(f.spec.kind) ? " 芯 " : " 上端 ") + thousands(furnishingBar(f.spec.kind) ? f.spec.mount : furnishingTop(f.spec));
    for (const std::string& words : {f.spec.mark + " " + f.label + height, f.spec.mark + height, f.spec.mark})
      if ((placed = draw::placing::placeWordNear(at, words, 2.5, ground, unit, 14.0, nullptr))) break;
    if (!placed) {
      missing += (missing.empty() ? "" : "・") + f.spec.mark + "（" + f.label + "）";
      continue;
    }
    for (Item& i : *placed) ground.add(i), add(std::move(i));
  }
  view.calculationNotes.push_back("造…は造作の符号（平面詳細図・造作表と同じ）。芯・上端は床からの高さ（mm）。" + (missing.empty() ? std::string() : "符号を書く場所が無いもの：" + missing + "。"));
  if (const std::string open = backingNotGiven(here); !open.empty()) view.calculationNotes.push_back("壁の下地の範囲が未入力の造作：" + open + "。");
}

void addSectionGuards(const Document& document, draw::View& view) {
  std::vector<FurnishingInfo> guards;
  for (FurnishingInfo& f : furnishingsIn(document))
    if (furnishingGuard(f.spec.kind)) guards.push_back(std::move(f));
  if (guards.empty()) return;
  const gp_Ax3& frame = view.spec.frame;
  const LightModel model = lightModel(document);
  bool drawn = false;
  for (const FurnishingInfo& f : guards) {
    struct Seen {
      double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300, d0 = 1e300, d1 = -1e300;  // d: towards the one who looks
    };
    std::vector<Seen> parts;
    Seen all;
    for (const auto& p : furnishingGuardParts(f.spec)) {
      Seen s;
      for (const double x : {p[0], p[3]})
        for (const double y : {p[1], p[4]})
          for (const double z : {p[2], p[5]}) {
            const gp_Vec v(frame.Location(), f.at(x, y, z));
            const double u = v.Dot(gp_Vec(frame.XDirection())), h = v.Dot(gp_Vec(frame.YDirection())), d = v.Dot(gp_Vec(frame.Direction()));
            for (Seen* to : {&s, &all}) {
              to->u0 = std::min(to->u0, u), to->u1 = std::max(to->u1, u), to->v0 = std::min(to->v0, h), to->v1 = std::max(to->v1, h);
              to->d0 = std::min(to->d0, d), to->d1 = std::max(to->d1, d);
            }
          }
      parts.push_back(s);
    }
    const bool cut = all.d0 < -0.1 && all.d1 > 0.1;
    if (!cut) {
      if (all.d0 > -0.1) continue;  // behind
      // Ahead: in the room the section cuts, or over the hole beside it (a room of its own, or none).
      const gp_Pnt middle = f.at(0, -f.spec.depth / 2, 60.0);
      const double away = gp_Vec(frame.Location(), middle).Dot(gp_Vec(frame.Direction()));
      const LightRoom* own = model.roomAt(middle);
      bool open = own != nullptr;
      const int n = 1 + static_cast<int>(-away / 100.0);
      for (int k = 0; k <= n && open; ++k) {
        const LightRoom* r = model.roomAt(middle.Translated(gp_Vec(frame.Direction()) * (-away * k / n)));
        open = r && r->id == own->id;
      }
      if (!open) continue;
    }
    // Cut: its posts and its rail as they are cut are smaller than a line's width at 1:50: the outline of the piece, heavy.
    const auto rect = [&](const Seen& s, Pen pen, double width) {
      Item i = loop(pen, {gp_Pnt2d(s.u0, s.v0), gp_Pnt2d(s.u1, s.v0), gp_Pnt2d(s.u1, s.v1), gp_Pnt2d(s.u0, s.v1)});
      i.width = width;
      i.legend = cut ? "手すり・柵（切断）" : "手すり・柵（奥に見える）";
      view.items.push_back(std::move(i));
    };
    if (cut && gp_Dir(1, 0, 0).Transformed(f.place).IsParallel(frame.Direction(), 0.02)) rect(all, Pen::Visible, 0.35);
    else
      for (const Seen& s : parts) rect(s, Pen::Visible, 0.18);
    // Named on its rail, once for each.
    view.members.push_back({gp_Pnt2d((all.u0 + all.u1) / 2, all.v1 - std::min(f.spec.board, all.v1 - all.v0) / 2), f.spec.mark + " " + f.label + " H=" + thousands(furnishingTop(f.spec))});
    drawn = true;
  }
  if (drawn) view.calculationNotes.push_back("造…の手すり・柵の H は、立つ床の仕上げから上端まで（造作表）。");
}

std::vector<std::string> furnishingInsideWords(const FurnishingSpec& s) {
  std::vector<std::string> out;
  if (s.kind == "shelf" || (furnishingCabinet(s.kind) && s.tiers > 0))
    out.push_back("棚板は" + std::string(s.shelfType == "movable" ? "可動" : s.shelfType == "fixed" ? "固定" : "可動・固定が未入力"));
  if (s.drawers > 0) out.push_back("引出し " + std::to_string(s.drawers) + " 段" + (s.doors > 0 ? s.drawersLeft ? "（左）" : "（右）" : "") + "・段の割りは等分で描いた");
  if (furnishingGuard(s.kind))
    out.push_back(s.bars > 0 ? "縦格子 " + std::to_string(s.bars) + " 本（芯々 " + thousands((s.width - s.board) / (s.bars + 1)) + "）" : s.note.empty() ? "中の作り（縦格子・板など）未入力" : "");
  if (s.kind == "niche") out.push_back("壁の中へ " + thousands(s.depth));
  out.erase(std::remove(out.begin(), out.end(), std::string()), out.end());
  return out;
}

std::string guardHeightNote(const std::vector<FurnishingInfo>& of) {
  std::set<std::string> low, okay;
  for (const FurnishingInfo& f : of)
    if (furnishingGuard(f.spec.kind)) (furnishingTop(f.spec) < 1100.0 - 1e-6 ? low : okay).insert(f.spec.mark + " " + thousands(furnishingTop(f.spec)));
  if (low.empty() && okay.empty()) return {};
  const auto joined = [](const std::set<std::string>& s) {
    std::string w;
    for (const std::string& o : s) w += (w.empty() ? "" : "・") + o;
    return w;
  };
  std::string w = "手すり・柵の高さ（床から上端）：";
  if (!low.empty()) w += "1,100 未満 " + joined(low);
  if (!okay.empty()) w += (low.empty() ? "" : "／") + std::string("1,100 以上 ") + joined(okay);
  return w + "。1,100 は 2 階以上のバルコニー等の手すりの高さ（令第126条第1項）で、参考に並べただけです。吹抜け・階段の上り口にそのまま掛かる決まりではないので、合否は「未評価」です。";
}
}  // namespace sbr::doc
