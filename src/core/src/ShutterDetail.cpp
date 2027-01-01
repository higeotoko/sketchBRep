// Lane sashshape3 (docs/lanes/sashshape3.md): 部分詳細図（シャッターまわり）: a garage's shutter or overhead door cut across at its head and
// its foot, as the model has it (the 3D's own parts, ShutterShapes.h), and the guide rail at the jamb cut level, twice as large.
#include <algorithm>
#include <cmath>

#include "DetailSheet.h"
#include "ShutterShapes.h"
#include "sbr/FittingExtras.h"

namespace sbr::doc::detail {
namespace {
constexpr double kTenth = 3.14159265358979323846 / 18;  // 10 degrees
Points box(double u0, double v0, double u1, double v1) { return {gp_Pnt2d(u0, v0), gp_Pnt2d(u1, v0), gp_Pnt2d(u1, v1), gp_Pnt2d(u0, v1)}; }
// A plate's outline cut: in black as the parts of a sash, by the trapezoids it is made of when it is a ring of straight sides.
void cut(Sheet& s, const Points& l, double width) { s.path(l, true, width); }
}  // namespace

std::optional<PartialDetail> shutterDetail(const DetailContext& c, const OpeningRow& row, const Object& wall, const gp_Pnt& line, const gp_Vec& in, const std::string& fitting, std::optional<double> floor, const std::string& level) {
  constexpr double k = 10.0;
  const auto f = nlohmann::json::parse(fitting, nullptr, false);
  if (!f.is_object()) return std::nullopt;
  draw::FittingPlace place;
  place.w = row.width, place.h = row.height, place.exterior = true;
  const auto ask = draw::shutterAskOf(f, place);
  if (!ask || ask->window) return std::nullopt;
  const draw::Shutter shutter = draw::shutterOf(*ask);
  const double h = row.height;
  // The wall's faces over the opening.
  std::optional<Span> faces;
  for (const double up : {120.0, 30.0}) {
    const gp_Ax3 frame(gp_Pnt(line.X(), line.Y(), row.bottom + h + up), gp_Dir(in.Crossed(gp_Vec(0, 0, 1))), gp_Dir(in));
    for (const Span& r : alongCut(cutLoops(c.document.worldShape(wall), frame), false, 0.0))
      if (!faces || r.hi - r.lo > faces->hi - faces->lo) faces = r;
    if (faces) break;
  }
  if (!faces) return std::nullopt;
  const double f0 = faces->lo, f1 = faces->hi;
  const auto uOf = [&](double d) { return f1 + d; };
  const double into = ask->overhead ? 620.0 : shutter.caseDeep + 90.0, over = ask->overhead ? 470.0 : shutter.caseHigh + 130.0;

  const gp_Pnt at(line.X(), line.Y(), row.bottom);
  const Window headWindow{f0 - 120.0, h - 190.0, f1 + into, h + over}, footWindow{f0 - 120.0, -230.0, f1 + into, 200.0};
  auto head = cutModel(c, at, in, k, headWindow, 60.0, {"room", "furnishing"}), foot = cutModel(c, at, in, k, footWindow, 60.0, {"room", "furnishing"});
  if (!head || !foot) return std::nullopt;
  nameMembers(c, *head, gp_Pnt2d((f0 + f1) / 2, h));
  nameFloor(c, *foot, 0.0, {f1 + into - 60.0});
  Sheet &top = head->sheet, &low = foot->sheet;
  // The rail past the cut (the opening's far jamb), and the names.
  const double c0 = shutter.curtain;
  if (!ask->overhead) {
    for (const double d : {0.0, 68.0}) top.line(uOf(d), headWindow[1], uOf(d), h, kThin), low.line(uOf(d), 0, uOf(d), footWindow[3], kThin);
    top.name(uOf(shutter.caseDeep) - 1.0, h + shutter.caseHigh * 0.8, {"シャッターの箱（ケース）"});
    if (shutter.coil > 0) {
      top.circle(uOf(shutter.coilD), shutter.coilZ, 50.0, kSeen);
      if (shutter.coil > 140.0) {  // dashed: all of the curtain wound
        Points round;
        for (int n = 0; n < 36; ++n) round.push_back(gp_Pnt2d(uOf(shutter.coilD) + shutter.coil / 2 * std::cos(n * kTenth), shutter.coilZ + shutter.coil / 2 * std::sin(n * kTenth)));
        top.path(round, true, kThin, 1);
        top.name(uOf(shutter.coilD) + shutter.coil / 2 * 0.94, shutter.coilZ - shutter.coil / 2 * 0.34, {"幕を全部巻いた時の大きさ（破線）"});
      }
      top.name(uOf(shutter.coilD) + 30.0, shutter.coilZ + 36.0, {"巻取りの軸（巻き始めの幕）"});
    }
    top.name(uOf(c0) + 6.0, h - 60.0, {"シャッターの幕（スラット）"});
    top.name(uOf(68.0), h - 130.0, {"ガイドレール（切った先の縦枠側）"});
    low.name(uOf(c0) + 9.0, 36.0, {"座板（下端の横材）"});
    low.name(uOf(c0) + 6.0, 4.0, {"座板の水切りゴム"});
  } else {
    top.name(uOf(c0) + 20.0, h - 70.0, {"戸のパネル（4 枚）"});
    top.name(uOf(shutter.coilD) + 20.0, shutter.coilZ + 20.0, {"軸とばね"});
    // The track beside it, past the cut.
    for (const draw::ShutterPart& p : shutter.parts)
      if (p.role == draw::ShutterRole::Rail && p.from < 0) {
        Points l;
        for (const gp_Pnt2d& q : p.outline) l.push_back(gp_Pnt2d(uOf(q.X()), q.Y()));
        top.pathIn(l, headWindow, kThin), low.pathIn(l, footWindow, kThin);
      }
    top.name(uOf(c0 + 300.0), h + 275.0, {"レール（縦枠の脇から天井の下へ曲がる）"});
    low.name(uOf(c0) + 20.0, 60.0, {"戸のパネルの下端"});
  }
  top.breaks(headWindow[0], headWindow[1], f1 + 110.0, headWindow[1]), low.breaks(headWindow[0], footWindow[3], f1 + 110.0, footWindow[3]);
  top.words(f0 - 20.0, h - 150.0, "室外", 3.0, 2);
  const double down = footWindow[3] + 4 * k - headWindow[1];
  top.move(0, down);
  low.append(std::move(top));
  low.column(f1 + into + 8 * k, true, headWindow[3] + down, 56.0);
  low.title((f0 + f1) / 2 + 60.0, footWindow[1] - 8 * k, "縦断面（上端・下端）");

  // ---- The rail at the left jamb as seen from the room, level, the outside at the bottom, 1:5 ----
  Sheet plan;
  plan.k = k / 2;
  const WallHere here = wallHere(c, wall, f0, f1);
  const double far = -210.0;
  for (const Band& b : here.bands) {
    if (b.kind == Band::Kind::Sheet || b.u1 - b.u0 < 1.0) continue;
    if (b.kind == Band::Kind::Stud) {
      plan.timberEnd(-117.5, b.u0 - f1, -12.5, b.u1 - f1);
      plan.name(-60.0, (b.u0 + b.u1) / 2 - f1, {"柱（標準の位置）"});
      plan.line(far, b.u0 - f1, -117.5, b.u0 - f1, kSeen), plan.line(far, b.u1 - f1, -117.5, b.u1 - f1, kSeen);
      continue;
    }
    cut(plan, box(far, b.u0 - f1, 0.0, b.u1 - f1), kSeen);
  }
  cut(plan, box(0.0, f0 - f1, 30.0, 0.0), kHeavy);
  plan.name(15.0, (f0 - f1) / 2, {"開口の枠（標準）"});
  bool told = false, slat = false;
  for (const draw::ShutterPart& p : shutter.parts) {
    if (p.across) {
      if ((p.role == draw::ShutterRole::Curtain || p.role == draw::ShutterRole::Panel) && !slat && p.from < 0) {  // one of them, from end to end: cut at mid-height
        slat = true;
        const double d0 = ask->overhead ? 15.0 : c0 - 6.0, d1 = ask->overhead ? 55.0 : c0 + 7.5;
        cut(plan, {gp_Pnt2d(130.0, d0), gp_Pnt2d(p.from, d0), gp_Pnt2d(p.from, d1), gp_Pnt2d(130.0, d1)}, kSeen);
        plan.name(90.0, d1, {ask->overhead ? "戸のパネル" : "スラット（レールに呑み込む）"});
      }
      continue;
    }
    if (p.outline.front().X() > row.width / 2 || told) continue;
    told = true;
    cut(plan, p.outline, kSeen);
    plan.name(p.outline.front().X() + 20.0, 67.0, {"ガイドレール"});
  }
  if (ask->overhead) cut(plan, box(-45.0, 10.0, -3.0, 60.0), kSeen), plan.name(-24.0, 59.0, {"レール"});
  plan.breaks(far, f0 - f1 - 6.0, far, 6.0), plan.breaks(130.0, -6.0, 130.0, 66.0);
  plan.column(170.0, true, 90.0, 44.0);
  plan.title(-20.0, f0 - f1 - 60.0, "横断面（縦枠とレール 1:5。下が外）");
  plan.enlarge(2.0);
  const auto e0 = low.extent(), e1 = plan.extent();
  plan.move(e0[2] + 10 * k - e1[0], (e0[1] + e0[3]) / 2 - (e1[1] + e1[3]) / 2);
  low.append(std::move(plan));

  PartialDetail made;
  made.name = std::string(kPartialDetailTitle) + (ask->overhead ? "（オーバーヘッドドアまわり）" : "（シャッターまわり）");
  made.scale = k;
  auto& notes = made.view.calculationNotes;
  const bool sized = ask->caseHigh > 0 && ask->caseDeep > 0;
  notes.push_back(std::string("標準の形で描いた所：") + (ask->overhead ? "戸のパネル、レール、軸とばね。" : "スラット、座板、ガイドレール、巻取りの軸") + (ask->overhead || sized ? (ask->overhead ? "" : "。") : "、箱（巻いた幕が入る大きさ。寸法は未入力）。") +
                  "製品の断面と寸法ではありません。取付けの下地、上の梁・天井との離れは、製品の納まり図で要確認。");
  const auto spec = head->spec;
  finish(made, std::move(low));
  made.view.spec = spec;
  made.view.spec.window.reset();
  made.view.spec.kind = draw::ViewKind::Section;
  draw::Table& t = made.table;
  t.title = ask->overhead ? "オーバーヘッドドアまわりの仕様" : "シャッターまわりの仕様";
  t.headers = {"部位", "内容"};
  t.rows.push_back({"符号", row.mark});
  t.rows.push_back({"大きさ", "幅 " + figure(row.width) + "×高さ " + figure(row.height)});
  if (floor) t.rows.push_back({"取付けの高さ", "開口の下端 " + level + (row.bottom - *floor < -0.5 ? "−" : "＋") + figure(std::abs(row.bottom - *floor))});
  if (!row.fitting.empty()) t.rows.push_back({"建具", row.fitting});
  if (!ask->overhead) t.rows.push_back({"シャッターの箱", sized ? "高さ " + figure(ask->caseHigh) + "×出 " + figure(ask->caseDeep) : "寸法は未入力"});
  if (!row.fireSpec.empty()) t.rows.push_back({"防火設備", row.fireSpec});
  return made;
}
}  // namespace sbr::doc::detail
