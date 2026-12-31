// Lane partdetail2 (docs/lanes/partdetail2.md): the floors outside, 1:10: a balcony standing out from the wall and a roof deck
// between its parapets, by one way of drawing: the wall and the window onto it as the model has them, the deck's fall, its
// boards and waterproofing with the upstands, the railing or the parapet with its coping, the flashings.
#include "DetailSheet.h"

#include <algorithm>
#include <cmath>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetailSheets.h"
#include "sbr/draw/HardwareShapes.h"

namespace sbr::doc::detail {
namespace {
constexpr double kScale = 10.0;
// 住宅瑕疵担保責任保険 設計施工基準 第8条 (read 2026-12-30, docs/lanes/partdetail2.md): an insurance's basis, no law.
constexpr double kFall = 50, kAtWall = 250;

struct Deck {
  bool roof = false;
  const Object* object = nullptr;
  gp_Pnt at;      // on the wall's outer face where it is cut, at the deck's top
  gp_Vec in;      // into the house (roof: into the higher part)
  double depth = 0, thickness = 0, floor = 0;  // `floor`: the storey's FL
  std::string rail, drain, waterproof, level;
  double railHeight = 0;
  double wallThick = 100;                // the railing wall's or the parapet's
  const Object* host = nullptr;          // the wall at u = 0
  std::optional<OpeningRow> onto;
  bool nearIsParapet = false;
};
const FloorLevel* levelNear(const Document& d, double z) {
  const FloorLevel* best = nullptr;
  for (const FloorLevel& l : d.settings().levels)
    if (isFloorLevelName(l.name) && l.elevation < z + 300.0 && (!best || l.elevation > best->elevation)) best = &l;
  return best;
}
double at(const gp_Pnt& p, const gp_Pnt& from, const gp_Vec& along) { return (p.X() - from.X()) * along.X() + (p.Y() - from.Y()) * along.Y(); }

std::optional<Deck> balconyOf(const DetailContext& c, const Object& o) {
  const auto b = nlohmann::json::parse(attribute(o, "balcony"), nullptr, false);
  const Object* host = c.document.find(attribute(o, "host"));
  const auto box = worldBox(c.document, o);
  if (!b.is_object() || !host || box[0] > box[3]) return std::nullopt;
  const auto face = b.value("face", std::vector<double>{}), way = b.value("out", std::vector<double>{});
  Deck d;
  d.object = &o, d.host = host;
  d.depth = b.value("depth", 0.0), d.thickness = b.value("thickness", 0.0);
  const double width = b.value("width", 0.0), top = b.value("top", 0.0);
  if (face.size() < 2 || way.size() < 2 || d.depth < 200 || width < 100 || d.thickness < 60 || std::abs(box[2] - (top - d.thickness)) > 1) return std::nullopt;
  d.in = gp_Vec(-way[0], -way[1], 0);
  const gp_Vec along(-d.in.Y(), d.in.X(), 0);
  const gp_Pnt middle(face[0], face[1], top);
  double nearest = width / 2;
  for (const OpeningRow& r : openingSchedule(c.document).rows) {
    if (r.host != host->id || r.bottom > top + 700 || r.bottom + r.height < top + 500) continue;
    if (const double s = std::abs(at(r.center, middle, along)); s < nearest) d.onto = r, nearest = s;
  }
  d.at = middle;
  if (d.onto) d.at = middle.Translated(along * std::clamp(at(d.onto->center, middle, along) + d.onto->width * 0.25, -width / 2 + 150, width / 2 - 150));
  d.rail = b.value("rail", std::string()), d.railHeight = d.rail == "none" || d.rail.empty() ? 0 : b.value("rail_height", 0.0);
  d.drain = b.value("drain", std::string());
  std::string w = balconyWaterproof(c.document, o);  // the floor's own part of 「床 …、手すり壁 …」
  if (const auto rest = w.find("、手すり"); rest != std::string::npos && rest > 0) w.erase(rest);
  if (w.rfind("床 ", 0) == 0) w.erase(0, std::string("床 ").size());
  d.waterproof = w;
  const FloorLevel* l = levelNear(c.document, top);
  d.floor = l ? l->elevation : top, d.level = l ? l->name : "FL";
  return d;
}
std::optional<Deck> roofDeckOf(const DetailContext& c, const Object& o) {
  const auto box = worldBox(c.document, o);
  const double top = box[5];
  const gp_Pnt middle((box[0] + box[3]) / 2, (box[1] + box[4]) / 2, top);
  Deck d;
  d.roof = true, d.object = &o, d.thickness = box[5] - box[2], d.rail = "parapet";
  const DetailValues v = detailValuesOf(o);
  d.waterproof = v.words("waterproof"), d.drain = v.words("drain");
  const FloorLevel* l = levelNear(c.document, top);
  d.floor = l ? l->elevation : top, d.level = l ? l->name : "FL";
  // From the door onto it, else across from its first parapet to what stands over against it.
  double best = 1e300;
  for (const OpeningRow& r : openingSchedule(c.document).rows) {
    const Object* host = c.document.find(r.host);
    if (!host || isParapetOf(c.document, *host, o) || r.bottom > top + 700 || r.bottom < top - 100 || r.bottom + r.height < top + 500) continue;
    if (r.center.X() < box[0] - 400 || r.center.X() > box[3] + 400 || r.center.Y() < box[1] - 400 || r.center.Y() > box[4] + 400) continue;
    const gp_Vec to(r.center.X() - middle.X(), r.center.Y() - middle.Y(), 0);
    if (to.Magnitude() >= best) continue;
    best = to.Magnitude();
    d.onto = r, d.host = host;
    d.in = gp_Vec(r.normal) * (to.Dot(gp_Vec(r.normal)) > 0 ? 1 : -1);
    const gp_Vec along(-d.in.Y(), d.in.X(), 0);
    d.at = gp_Pnt(r.center.X(), r.center.Y(), top).Translated(along * (r.width * 0.25));
  }
  if (!d.host)
    for (const Object& w : c.document.objects()) {
      if (!isParapetOf(c.document, w, o)) continue;
      const auto b = worldBox(c.document, w);
      const bool alongX = b[3] - b[0] >= b[4] - b[1];
      const gp_Pnt centre((b[0] + b[3]) / 2, (b[1] + b[4]) / 2, top);
      d.in = alongX ? gp_Vec(0, centre.Y() < middle.Y() ? 1 : -1, 0) : gp_Vec(centre.X() < middle.X() ? 1 : -1, 0, 0);
      d.at = middle;
      break;
    }
  if (d.in.Magnitude() < 0.5) return std::nullopt;
  const gp_Ax3 frame = draw::sectionView(gp_Pnt(d.at.X(), d.at.Y(), top), gp_Dir(d.in.Crossed(gp_Vec(0, 0, 1)))).frame;
  // The face of the wall behind, then the parapet out from it.
  const auto near = wallBeside(c, frame, 80.0, d.host ? -400.0 : 0.0, 1, 20000);
  if (!near) return std::nullopt;
  d.host = near->wall, d.nearIsParapet = isParapetOf(c.document, *near->wall, o);
  d.at.Translate(d.in * near->near);
  const gp_Ax3 moved = draw::sectionView(gp_Pnt(d.at.X(), d.at.Y(), top), gp_Dir(d.in.Crossed(gp_Vec(0, 0, 1)))).frame;
  const auto far = wallBeside(c, moved, 80.0, -120.0, -1, 20000);
  if (!far || !isParapetOf(c.document, *far->wall, o)) return std::nullopt;
  d.depth = -far->near, d.wallThick = far->near - far->far;
  d.railHeight = worldBox(c.document, *far->wall)[5] - top;
  if (d.depth < 300) return std::nullopt;
  return d;
}

// The metal cap over a wall u0..u1 whose top is at `top`: its board, the sheet over it, the drips.
void coping(Sheet& s, double u0, double u1, double top, double wide, double tall) {
  const double m = (u0 + u1) / 2, a = m - wide / 2, b = m + wide / 2, t = 3.5;
  s.plywood(u0, top - 14, u1, top - t);
  s.black({gp_Pnt2d(a, top - tall), gp_Pnt2d(a + t, top - tall), gp_Pnt2d(a + t, top - t), gp_Pnt2d(b - t, top - t), gp_Pnt2d(b - t, top - tall), gp_Pnt2d(b, top - tall), gp_Pnt2d(b, top), gp_Pnt2d(a, top)});
  s.screw(b - t + 1, top - tall * 0.65, -1, 0, std::min(35.0, wide / 3), 3.5);
}
std::string enough(const std::optional<double>& v, double least, const char* how) {
  if (!v) return "未入力";
  return figure(*v) + (*v + 1e-9 < least ? std::string("（要確認：参考の基準は ") + how + "）" : std::string());
}

void draw(const DetailContext& c, const Deck& d, PartialDetail& out, const std::string& mark) {
  const DetailValues v = detailValuesOf(*d.object);
  const double top = d.at.Z(), T = d.thickness, D = d.depth, vf = d.floor - top;  // vf: the storey's floor from the deck's top
  const bool wallRail = d.rail == "wall" || d.roof, bars = !wallRail && d.railHeight > 0;
  const double rise = d.onto ? d.onto->bottom - top : 0;
  const double lowest = -T - 330, over = std::max({d.railHeight, 600.0, vf + 500}) + 90;
  const double outer = -D - (d.roof ? d.wallThick : 0);
  const Window w{outer - 90, lowest, 330, over};
  auto cut = cutModel(c, d.at, d.in, kScale, w, 120.0, {"balcony", "room"});
  if (!cut) return;
  Sheet& s = cut->sheet;

  // The sizes drawn; what is not given, as usually built.
  const auto slope = v.number("slope"), boardT = v.number("deck_board_thickness"), upOpening = v.number("upstand_opening"), upWall = v.number("upstand_wall");
  const double n = slope.value_or(kFall), B = boardT.value_or(24);
  const std::string to = v.words("slope_to");
  // The frame's own beam at the outer edge, where it has one.
  std::optional<Window> edge;
  if (!d.roof)
    for (const auto& part : c.parts) {
      const Object* q = c.document.find(part.value("id", std::string()));
      if (!q || !c.document.isVisible(q->id) || part.value("role", std::string()).find("beam") == std::string::npos) continue;
      const auto b = worldBox(c.document, *q);
      if (b[0] > b[3] || b[2] - top > 0 || b[5] - top < -T - 60) continue;
      for (const Points& loop : cutLoops(c.document.worldShape(*q), cut->spec.frame)) {
        Window e{1e300, 1e300, -1e300, -1e300};
        for (const gp_Pnt2d& x : loop) e = {std::min(e[0], x.X()), std::min(e[1], x.Y()), std::max(e[2], x.X()), std::max(e[3], x.Y())};
        if (e[2] - e[0] < 250 && e[0] > outer - 80 && e[2] < outer + 260) edge = e;
      }
    }
  const double inEdge = edge ? edge->at(2) : 0;
  // It stands higher than the deck: a kerb the deck ends at, the waterproofing goes up and over it.
  const bool kerb = edge && edge->at(3) > 3 && inEdge > -D + (wallRail ? 60 : 20) && inEdge < -D + 260;
  const double inside = kerb ? inEdge : -D + (wallRail && !d.roof ? 100.0 : bars ? 105.0 : 0.0);  // the deck's outer end
  const double run = -inside, fall = to == "side" ? 0 : std::min(run / n, d.roof ? 400.0 : T * 0.6);
  const bool outward = to != "in";
  // The waterproofing's top. A balcony's highest is its floor's height in the model; a roof deck's lies on the slab.
  const double lift = d.roof ? B + 6 + fall : 0.0;
  const auto surface = [&](double u) { return lift - fall * (outward ? -u / run : 1 + u / run); };
  const auto gw = v.number("gutter_width"), gd = v.number("gutter_depth");
  const double GW = std::min(gw.value_or(90), run / 3), GD = std::min(gd.value_or(20), d.roof ? B + 4 : T / 3);
  const double g0 = outward ? inside + (kerb ? 34 : 14) : -14 - GW, g1 = g0 + GW;
  // A deep one is drawn with its middle left out: where along it a thing drawn once stands (0 at the wall, 1 at the end).
  const double keep = 620;
  const bool deep = D > 1650;
  const auto where = [&](double part) { return !deep ? -run * part : part < 0.5 ? -part * 2 * keep : -D + (1 - part) * 2 * (keep - 20); };
  // Its line from the outside in, down into the gutter at the low side.
  Points water;
  water.push_back(gp_Pnt2d(inside, surface(inside)));
  water.push_back(gp_Pnt2d(g0, surface(g0))), water.push_back(gp_Pnt2d(g0 + 6, surface(g0) - GD)), water.push_back(gp_Pnt2d(g1 - 6, surface(g0) - GD)), water.push_back(gp_Pnt2d(g1, surface(g1)));
  water.push_back(gp_Pnt2d(0, surface(0)));
  const auto band = [&](double from, double thick) {
    Points loop;
    for (const gp_Pnt2d& p : water) loop.push_back(gp_Pnt2d(p.X(), p.Y() - from));
    for (auto it = water.rbegin(); it != water.rend(); ++it) loop.push_back(gp_Pnt2d(it->X(), it->Y() - from - thick));
    return loop;
  };
  constexpr double kSheet = 5.0;  // the waterproofing drawn, half a millimetre on the paper
  const auto lowAt = [&](double u) { return surface(u) - kSheet - B; };

  if (!d.roof) {
    // Under it: the soffit, the joists beyond the cut from the edge beam to the wall, the edge beam.
    const double st = v.number("soffit_thickness").value_or(12), under = -T + st;
    const auto jd = v.number("deck_joist_depth");
    const double rimIn = edge ? inEdge : inside + (bars ? 0.0 : 45.0), foot = jd ? std::max(under, std::min(lowAt(inside), lowAt(0)) - *jd) : under + 2;
    Points joist{gp_Pnt2d(rimIn, foot), gp_Pnt2d(0, foot), gp_Pnt2d(0, lowAt(0)), gp_Pnt2d(rimIn, lowAt(rimIn))};
    if (lowAt(0) - foot > 15) {
      s.clear(joist);
      s.path(joist, true, kSeen);
      for (int i = 1; i <= 4; ++i) s.line(rimIn + 8, foot + (lowAt(rimIn) - foot) * i / 5, -6, foot + (lowAt(0) - foot) * i / 5, kGrain);
      s.line(0, foot, 110, foot, 0.18, 1), s.line(0, lowAt(0), 110, lowAt(0), 0.18, 1);  // on into the house
      std::string size;
      if (v.number("deck_joist_width") || jd) size = "　" + given(v.number("deck_joist_width")) + "×" + given(jd);
      s.name(where(0.36), foot + (lowAt(where(0.36)) - foot) * 0.3, {"床の根太 " + given(v.words("deck_joist")) + size, "室内の床組へのつなぎ方は構造の図"});
    }
    if (edge) (void)0;  // drawn after the boards
    else if (wallRail) s.timberEnd(inside, under, inside + 45, lowAt(inside + 22));
    else s.timberEnd(inside - 93, under, inside, lowAt(inside) - 0);
    if (!edge) s.name(wallRail ? inside + 20 : inside - 50, under + 24, {"先の桁（大きさは構造の図）"});
    s.plywood(edge && edge->at(1) < -T + st ? inEdge : outer + 12, -T, 0, -T + st);
    s.name(where(0.62), -T + st / 2, {"軒天 " + given(v.words("soffit")) + "　厚 " + given(v.number("soffit_thickness"))});
  } else if (fall > 0 || lift > 0) {
    // On the slab: the furring that makes the fall.
    double furr = where(0.4);
    for (double u = inside + 60; u < -40; u += 303) {
      const double h = lowAt(u + 22);
      if (h > 8) s.timberEnd(u, 0, u + 45, h);
      if (h > 8 && (!deep || u > -keep - 50) && u < -120) furr = u + 22;
    }
    s.name(furr, lowAt(furr) / 2, {"勾配を作る下地（高い側ほど厚い）", slope ? "勾配 1/" + figure(*slope) : std::string("勾配 未入力")});
  }
  // The boards, the waterproofing over them.
  s.slab(band(kSheet, B), 0.35);
  {
    Points mid;
    for (const gp_Pnt2d& p : water) mid.push_back(gp_Pnt2d(p.X(), p.Y() - kSheet - B / 2));
    s.path(mid, false, kGrain);
  }
  if (edge) s.timberEnd(edge->at(0), edge->at(1), edge->at(2), edge->at(3));
  {  // in pieces, so that the middle left out takes whole ones
    std::vector<gp_Pnt2d> line = water;
    if (deep)
      for (const double cut : {-D + keep, -keep - 60.0})
        for (std::size_t i = 0; i + 1 < line.size(); ++i)
          if (line[i].X() < cut - 1 && line[i + 1].X() > cut + 1) {
            const double q = (cut - line[i].X()) / (line[i + 1].X() - line[i].X());
            line.insert(line.begin() + static_cast<std::ptrdiff_t>(i) + 1, gp_Pnt2d(cut, line[i].Y() + (line[i + 1].Y() - line[i].Y()) * q));
            break;
          }
    for (std::size_t i = 0; i + 1 < line.size(); ++i) {
      const gp_Pnt2d &a = line[i], &b = line[i + 1];
      if (deep && a.X() >= -D + keep - 1 && b.X() <= -keep - 59.0) continue;
      s.black({a, b, gp_Pnt2d(b.X(), b.Y() - kSheet), gp_Pnt2d(a.X(), a.Y() - kSheet)});
    }
  }
  const double ledge = kerb ? edge->at(3) : 0;
  if (kerb) {
    const double end = wallRail && !d.roof ? -D + 91 : edge->at(0) - 6;
    s.black({gp_Pnt2d(inside, surface(inside)), gp_Pnt2d(inside + kSheet, surface(inside)), gp_Pnt2d(inside + kSheet, ledge + kSheet), gp_Pnt2d(end, ledge + kSheet), gp_Pnt2d(end, ledge), gp_Pnt2d(inside, ledge)});
    s.black({gp_Pnt2d(inside + kSheet, surface(inside)), gp_Pnt2d(inside + kSheet + 24, surface(inside + 24)), gp_Pnt2d(inside + kSheet, surface(inside) + 24)});
    if (!wallRail) s.name(inside - 14, ledge + kSheet / 2, {"防水を先の桁の上まで巻く", "（桁が床より " + figure(std::round(ledge)) + " 高い：モデルのまま）"});
  }
  s.name(where(0.44), surface(where(0.44)) - kSheet - B * 0.5, {"床の下地板 " + given(v.words("deck_board")), "厚さ（計） " + given(boardT)});
  s.name(where(0.27), surface(where(0.27)) - kSheet / 2, {"床の防水 " + given(d.waterproof)});
  s.name((g0 + g1) / 2, surface(g0) - GD, {"溝 幅 " + given(gw) + "・深さ " + given(gd), "排水 " + given(d.drain)});
  const std::string finishWords = v.words("deck_finish");
  if (!finishWords.empty() && finishWords != "なし") {  // boards laid level on their bearers over it
    const double level = std::max(surface(0), surface(inside)) + 45;
    const double b0 = inside + (wallRail ? 30 : 20), b1 = -30;
    for (double u = b0 + 40; u < b1 - 30; u += 400) s.timberEnd(u, surface(u), u + 35, level - 20);
    for (double u = b0; u + 90 < b1; u += 96) s.finishEnd(u, level - 20, u + 90, level);
    s.name(where(0.4), level - 10, {"防水の上の仕上げ " + finishWords});
  } else {
    s.name(where(0.36), surface(where(0.36)), {"防水の上の仕上げ " + given(finishWords)});
  }
  if (fall > 0) {  // the fall's arrow and figure
    const double m = where(deep ? 0.3 : 0.56), y = std::max(surface(0), surface(inside)) + (finishWords.empty() || finishWords == "なし" ? 40 : 90), tip = m + (outward ? -90 : 90), tail = m + (outward ? 90 : -90), q = outward ? 16 : -16;
    s.path({gp_Pnt2d(tail, y), gp_Pnt2d(tip, y)}, false, 0.18), s.path({gp_Pnt2d(tip + q, y + 6), gp_Pnt2d(tip, y), gp_Pnt2d(tip + q, y - 6)}, false, 0.18);
    s.words(m, y + 20, slope ? "水勾配 1/" + figure(*slope) : std::string("水勾配 未入力"), 2.5, 1);
  } else {
    s.words(where(deep ? 0.3 : 0.56), surface(0) + 40, "水は横へ流す　水勾配 " + (slope ? "1/" + figure(*slope) : std::string("未入力")), 2.5, 1);
  }

  // The wall's side: the upstand under the opening (never over its foot), or up the wall.
  const double wantNear = d.onto ? upOpening.value_or(kUnderOpening) : upWall.value_or(kAtWall);
  const double room = d.onto ? std::max(0.0, rise - surface(0) - 6) : 1e9, upNear = std::min(wantNear, room);
  // Lane drawfix3: what the model already tells: the height there is from the deck to the opening's foot against the basis below.
  const double upTo = std::round(std::max(0.0, rise));
  const std::string roomShort = d.onto && upTo < kUnderOpening ? "（床から建具の下端まで " + figure(upTo) + "：参考 120 に " + figure(kUnderOpening - upTo) + " 足りない）" : std::string();
  const auto fillet = [&](double u, int way) { s.black({gp_Pnt2d(u, surface(u)), gp_Pnt2d(u + way * 26, surface(u + way * 26)), gp_Pnt2d(u, surface(u) + 26)}); };
  if (upNear > 3) {
    s.black({gp_Pnt2d(-kSheet, surface(0)), gp_Pnt2d(0, surface(0)), gp_Pnt2d(0, surface(0) + upNear), gp_Pnt2d(-kSheet, surface(0) + upNear)});
    if (upNear > 40) fillet(-kSheet, -1);
    s.name(-kSheet / 2, surface(0) + upNear * 0.6, {d.onto ? "防水の立上り（建具の下） " + given(upOpening) + roomShort : "防水の立上り（壁） " + given(upWall)});
    const bool ask = d.onto ? upOpening.has_value() : upWall.has_value();
    s.dim(-kSheet, surface(0), -kSheet, surface(0) + upNear, -(5.0 * kScale), 0, ask ? figure(upNear) + (upNear < wantNear - 1 ? "（要確認）" : "") : std::string("未入力"));
  } else {
    s.name(0, surface(0), {"防水の立上りを取る高さがない：要確認", "（建具の下端が床と同じ高さ）"});
  }
  if (d.onto) {  // the flashing from under the sash over the upstand's head
    const double z = std::max(rise, surface(0) + 3);
    s.black({gp_Pnt2d(30, z), gp_Pnt2d(-22, z - 3), gp_Pnt2d(-22, z - 22), gp_Pnt2d(-19, z - 22), gp_Pnt2d(-19, z - 6), gp_Pnt2d(30, z - 4)});
    s.name(-12, z - 4, {"掃出しの下の水切り " + given(v.words("sill_flashing"))});
    s.name(35, std::min(rise + 150, over - 60), {"建具 " + d.onto->mark + (d.onto->fitting.empty() ? "" : " " + d.onto->fitting)});
  }

  // The outer side.
  const double wantFar = upWall.value_or(kAtWall), farU = inside, upFar = std::min(wantFar, std::max(20.0, d.railHeight - surface(inside) - 40));
  const auto copingW = v.number("coping_width"), copingH = v.number("coping_height");
  const std::string edgeWords = v.words("edge_flashing");
  if (wallRail) {
    const double ch = copingH.value_or(30), cw = std::max(copingW.value_or(d.wallThick + 50), 10.0), head = d.railHeight - (d.roof ? -14.0 : 14.0), a = -D, b = a + 100;
    if (!d.roof) {
      // Its frame between the linings, down to the edge; the lining inside laps over the upstand.
      const double foot = kerb ? ledge + kSheet : surface(inside), lap = std::max(foot + 30, surface(inside) + std::max(60.0, upFar - 60));
      const double seat = edge ? edge->at(3) : -T + 12, skirt = edge ? seat + 6 : -T - 12;
      s.board(a + 14, seat, b - 23, head, kHeavy);
      s.plywood(b - 23, std::max(seat, lowAt(inside)), b - 14, head);
      s.slab({gp_Pnt2d(a, skirt), gp_Pnt2d(a + 14, skirt), gp_Pnt2d(a + 14, head), gp_Pnt2d(a, head)}, kHeavy);
      s.slab({gp_Pnt2d(b - 9, lap), gp_Pnt2d(b, lap), gp_Pnt2d(b, head), gp_Pnt2d(b - 9, head)}, kHeavy);
      s.black({gp_Pnt2d(b - 14, foot), gp_Pnt2d(b - 9, foot), gp_Pnt2d(b - 9, surface(inside) + upFar), gp_Pnt2d(b - 14, surface(inside) + upFar)});
      s.black({gp_Pnt2d(b - 12, lap + 2), gp_Pnt2d(b + 6, lap - 1), gp_Pnt2d(b + 6, lap - 12), gp_Pnt2d(b + 3, lap - 12), gp_Pnt2d(b + 3, lap - 4), gp_Pnt2d(b - 12, lap - 1)});
      if (!kerb) fillet(b - 9, 1), s.line(b - 9, surface(inside) - 2, b, surface(inside) - 2, kHeavy);
      // The drip under the outer lining.
      s.black({gp_Pnt2d(a - 10, skirt - 14), gp_Pnt2d(a - 7, skirt - 14), gp_Pnt2d(a - 7, skirt - 3), gp_Pnt2d(a + 16, skirt + 2), gp_Pnt2d(a + 16, skirt + 6), gp_Pnt2d(a - 10, skirt)});
      s.name(a - 7, skirt - 6, {"床の先の水切り " + given(edgeWords)});
      s.name(a + 45, d.railHeight * 0.52, {"手すり壁の下地 " + given(v.words("parapet_frame"))});
      s.name(a + 30, 60, {"手すり壁の留め方 " + given(v.words("rail_fixing"))});
    } else {
      s.black({gp_Pnt2d(inside, surface(inside)), gp_Pnt2d(inside + kSheet, surface(inside)), gp_Pnt2d(inside + kSheet, surface(inside) + upFar), gp_Pnt2d(inside, surface(inside) + upFar)});
      fillet(inside + kSheet, 1);
      const double z = surface(inside) + upFar;  // a cover strip over its head
      s.black({gp_Pnt2d(inside, z + 14), gp_Pnt2d(inside + 3, z + 14), gp_Pnt2d(inside + 9, z - 4), gp_Pnt2d(inside + 9, z - 18), gp_Pnt2d(inside + 6, z - 18), gp_Pnt2d(inside + 6, z - 5), gp_Pnt2d(inside, z + 6)});
      s.name(outer + d.wallThick * 0.5, d.railHeight * 0.45, {"パラペットの下地 " + given(v.words("parapet_frame"))});
      s.name(inside + 7, z - 10, {"立上りの上の押え・水切り " + given(edgeWords)});
      if (!v.words("rail_fixing").empty()) s.name(outer + d.wallThick * 0.5, d.railHeight - 30, {"手すりの取付け " + v.words("rail_fixing")});
    }
    coping(s, outer, outer + (d.roof ? d.wallThick : 100), d.railHeight + (d.roof ? 14 + 3.5 : 0), cw, ch);
    if (d.nearIsParapet) {
      const auto far = wallBeside(c, cut->spec.frame, 60, -60, 1, 400);
      if (far) coping(s, far->near, far->far, worldBox(c.document, *far->wall)[5] - top + 17.5, cw, ch);
    }
    s.name(outer + (d.roof ? d.wallThick : 100) * 0.7, d.railHeight + (d.roof ? 16 : -2), {"笠木 " + given(v.words("coping_material")), "幅 " + given(copingW) + "・高さ " + given(copingH)});
    s.name(d.roof ? farU + 3 : -D + 89, surface(inside) + upFar * 0.55, {"防水の立上り（" + std::string(d.roof ? "パラペット" : "手すり壁") + "） " + given(upWall)});
    s.dim(farU, surface(inside), farU, surface(inside) + upFar, 5.0 * kScale, 0, upWall ? figure(upFar) + (upFar < wantFar - 1 ? "（要確認）" : "") : std::string("未入力"));
  } else {
    // The edge: the beam's face board, the waterproofing down over it, the flashing.
    const double head0 = kerb ? ledge + kSheet : surface(inside), under0 = kerb ? ledge : head0 - kSheet - B;
    if (kerb) {
      s.black({gp_Pnt2d(outer - 10, ledge - 30), gp_Pnt2d(outer - 6, ledge - 30), gp_Pnt2d(outer - 6, ledge + kSheet), gp_Pnt2d(outer - 10, ledge + kSheet)});
    } else {
    s.plywood(outer, -T, outer + 12, surface(inside) - kSheet - B);
    s.black({gp_Pnt2d(outer - 6, surface(inside) - kSheet - B - 34), gp_Pnt2d(outer - 2, surface(inside) - kSheet - B - 34), gp_Pnt2d(outer - 2, surface(inside) - 4), gp_Pnt2d(inside, surface(inside) - kSheet), gp_Pnt2d(inside, surface(inside)), gp_Pnt2d(outer - 6, surface(inside))});
    s.plywood(outer + 12, surface(inside) - kSheet - B, inside, surface(inside) - kSheet);
    }
    s.name(outer - (kerb ? 8 : 4), under0 - 20, {"床の先の水切り " + given(edgeWords)});
    if (bars) {
      const double foot = head0, head = d.railHeight;
      // The post (50 square, the model's) on its plate, the bolts down into the edge beam, the rail it carries.
      s.slab({gp_Pnt2d(outer, foot + 8), gp_Pnt2d(outer + 50, foot + 8), gp_Pnt2d(outer + 50, head - 50), gp_Pnt2d(outer, head - 50)}, kMetal);
      s.line(outer + 3, foot + 8, outer + 3, head - 50, kThin), s.line(outer + 47, foot + 8, outer + 47, head - 50, kThin);
      s.black({gp_Pnt2d(outer - 0, foot), gp_Pnt2d(outer + 100, foot), gp_Pnt2d(outer + 100, foot + 8), gp_Pnt2d(outer - 0, foot + 8)});
      namespace hw = draw::hardware;
      hw::put(s.view, hw::boltSide(12, 105, 40, kScale), {gp_Pnt2d(outer + 76, foot + 8), -90.0, false});
      s.slab({gp_Pnt2d(outer, head - 50), gp_Pnt2d(outer + 50, head - 50), gp_Pnt2d(outer + 50, head), gp_Pnt2d(outer, head)}, kHeavy);
      s.path({gp_Pnt2d(outer + 4, head - 46), gp_Pnt2d(outer + 46, head - 46), gp_Pnt2d(outer + 46, head - 4), gp_Pnt2d(outer + 4, head - 4)}, true, kThin);
      s.name(outer + 30, head - 22, {"手すりの笠木 " + given(v.words("coping_material"))});
      s.name(outer + 25, head * 0.55, {"手すりの柱"});
      s.name(outer + 76, foot + 14, {"手すりの取付け " + given(v.words("rail_fixing")), "ボルト穴のまわりは止水する"});
    } else {
      s.name(outer + 30, head0, {"手すり なし（モデルに無い）"});
    }
  }

  // The frame, the wall under and beside, the floor inside.
  nameMembers(c, *cut, gp_Pnt2d(60, -200), {"rafter", "common_rafter", "stud"});
  nameFloor(c, *cut, d.floor, {250.0, 290.0, 200.0});
  if (d.host) nameLayers(c, *cut, *d.host, d.roof && d.nearIsParapet ? "パラペット（外の側から）" : "外壁（外から）", false, d.onto ? -T - 40 : over - 60, 60);
  for (const Object& u : c.document.objects()) {  // the storey under has a wall of its own
    if (&u == d.host || attribute(u, "kind") != "wall" || !c.document.isVisible(u.id)) continue;
    const auto runs = alongCut(cutLoops(c.document.worldShape(u), cut->spec.frame), false, lowest + 60);
    if (std::none_of(runs.begin(), runs.end(), [](const Span& q) { return q.lo > -60 && q.lo < 60 && q.hi - q.lo < 400; })) continue;
    nameLayers(c, *cut, u, "下の階の外壁（外から）", false, lowest + 60, 60);
    break;
  }
  // Broken off where the walls and the floor go on.
  const auto cutOff = [&](double v, double from = -90, double till = 300) {
    double lo = 1e300, hi = -1e300;
    for (const draw::Item& i : s.view.items)
      if (i.kind == draw::Item::Kind::Line || i.kind == draw::Item::Kind::Polyline)
        for (const gp_Pnt2d& p : i.points)
          if (std::abs(p.Y() - v) < 0.6 && p.X() > from && p.X() < till) lo = std::min(lo, p.X()), hi = std::max(hi, p.X());
    if (hi - lo > 5) s.breaks(lo, v, hi, v);
  };
  cutOff(lowest), cutOff(over);
  if (d.roof) cutOff(lowest, outer - 90, -D + 60);
  s.breaks(w[2], vf - 60, w[2], vf + 12);

  // The dimensions.
  const std::string railWord = wallRail ? (d.roof ? "パラペット" : "手すり壁") : "手すり";
  if (d.railHeight > 0) s.dim(outer, 0, outer, d.railHeight, -(8.0 * kScale), 0, railWord + "の高さ " + [&] {
    std::string f = std::to_string(std::lround(d.railHeight));
    if (f.size() > 3) f.insert(f.size() - 3, ",");
    return f;
  }());
  s.dim(outer, -T, outer, 0, -(8.0 * kScale), 0, figure(T));
  {
    std::string f = std::to_string(std::lround(D));
    if (f.size() > 3) f.insert(f.size() - 3, ",");
    s.dim(-D, lowest, 0, lowest, 0, -6.0 * kScale, (d.roof ? "パラペットの内側から壁まで " : "出 ") + f);
  }
  if (d.onto && rise > 0.5) s.dim(-kSheet, 0, -kSheet, rise, -(11.0 * kScale), 0, "床から " + figure(rise));
  const auto signedOf = [](double x) { return (x > 0.5 ? "+" : x < -0.5 ? "" : "±") + figure(std::round(x)); };
  s.words(w[2] - 12, vf + 2.2 * kScale, d.level, 2.5, 2);
  if (std::abs(vf) > 0.5) s.words(where(deep ? 0.3 : 0.56), std::max(surface(0), surface(inside)) + (finishWords.empty() || finishWords == "なし" ? 40 : 90) + 5.6 * kScale, (d.roof ? "スラブの上端 " : "床の板の上端 ") + d.level + signedOf(-vf), 2.5, 1);

  // A deep one: its middle left out.
  if (deep) s.omit(-D + keep, -keep - 60);
  const auto e = s.extent();
  std::vector<Sheet::Name> right;
  const double split = deep ? -D + keep + 10 : -run * 0.5;
  for (auto it = s.pending.begin(); it != s.pending.end();)
    if (it->at.X() > split) right.push_back(*it), it = s.pending.erase(it);
    else ++it;
  s.column(outer - 22.0 * kScale, false, over);
  s.pending = std::move(right);
  s.column(e[2] + 8.0 * kScale, true, over + 40);
  s.title((outer + (deep ? -D + 2 * keep + 300 : 200)) / 2, lowest - 14.0 * kScale, mark);

  out.view.keyPlan = sectionKeyPlan(c.document, cut->spec, "a", d.floor);
  auto& notes = out.view.calculationNotes;
  notes.clear();
  notes.push_back("壁・建具・床の高さと、床の厚さ・出・" + railWord + "の高さはモデルの値です。「未入力」と書いた部品は、標準的な組み方で描いた例です（大きさは読み取りません）。高さは床の" + std::string(d.roof ? "スラブ" : "板") + "の上端から。");
  if (d.roof) notes.push_back("勾配の下地・下地板・防水の厚さの分、仕上がりはスラブの上端より高くなります。");
  draw::Table& t = out.table;
  t.rows.erase(std::remove_if(t.rows.begin(), t.rows.end(), [](const auto& r) { return r[0] == "防水の立上り・水勾配"; }), t.rows.end());
  t.rows.push_back({"水勾配", !slope ? std::string("未入力") : "1/" + figure(*slope) + (*slope > kFall ? "（要確認：参考の基準は 1/50 以上の傾き）" : "") + (to.empty() ? "、流す側 未入力" : to == "out" ? "、外へ" : to == "in" ? "、建物の側へ" : "、横へ")});
  if (d.onto) {
    std::string words = enough(upOpening, kUnderOpening, "120 以上") + roomShort;
    if (upOpening && *upOpening > room + 1) words += "（要確認：建具の下端まで " + figure(std::max(0.0, room)) + " しかない）";
    t.rows.push_back({"防水の立上り（建具の下）", words});
  }
  t.rows.push_back({"防水の立上り（壁・" + railWord + "）", enough(upWall, kAtWall, "250 以上")});
  t.rows.push_back({"床の下地板・根太", given(v.words("deck_board")) + "　厚さ（計） " + given(boardT) + (d.roof ? "" : "、根太 " + given(v.words("deck_joist")))});
  t.rows.push_back({"水切り", "掃出しの下 " + given(v.words("sill_flashing")) + "、" + (d.roof ? "立上りの上 " : "床の先 ") + given(edgeWords)});
  t.rows.push_back({"笠木", given(v.words("coping_material")) + "　幅 " + given(copingW) + "・高さ " + given(copingH)});
  if (d.railHeight > 0) t.rows.push_back({railWord + "の下地・取付け", (wallRail ? "下地 " + given(v.words("parapet_frame")) + "、" : std::string()) + "取付け " + given(v.words("rail_fixing"))});
  if (!d.roof) t.rows.push_back({"軒天", given(v.words("soffit")) + "　厚 " + given(v.number("soffit_thickness"))});
  t.notes.erase(std::remove_if(t.notes.begin(), t.notes.end(), [](const std::string& x) { return x.find("描いていません") != std::string::npos; }), t.notes.end());
  t.notes.push_back("参考の基準：住宅瑕疵担保責任保険 設計施工基準 第8条（2026-12-30 に読んだ版：床の勾配 1/50 以上、防水の立上り 開口部の下端 120 以上・それ以外 250 以上）。保険の基準で、法令の合否ではありません。使う保険の、今の版で確かめます。");
  finish(out, std::move(s));
}
}  // namespace

std::optional<DeckBeside> deckBeside(const DetailContext& c, const OpeningRow& row) {
  for (const Object& o : c.document.objects()) {
    if (attribute(o, "kind") != "balcony" || attribute(o, "host") != row.host || !c.document.isVisible(o.id)) continue;
    const auto b = nlohmann::json::parse(attribute(o, "balcony"), nullptr, false);
    const auto d = balconyOf(c, o);
    if (!d || !b.is_object()) continue;
    const gp_Vec along(-d->in.Y(), d->in.X(), 0);
    const auto face = b.value("face", std::vector<double>{});
    if (std::abs(at(row.center, gp_Pnt(face[0], face[1], 0), along)) > b.value("width", 0.0) / 2) continue;
    if (row.bottom > d->at.Z() + 700 || row.bottom + row.height < d->at.Z() + 500) continue;
    const DetailValues v = detailValuesOf(o);
    DeckBeside k;
    k.object = &o, k.top = d->at.Z(), k.thickness = d->thickness, k.run = d->depth - (d->rail == "wall" ? 100.0 : d->railHeight > 0 ? 105.0 : 0.0);
    k.fall = v.words("slope_to") == "side" ? 0 : std::min(k.run / v.number("slope").value_or(kFall), k.thickness * 0.6), k.outward = v.words("slope_to") != "in";
    k.boards = v.number("deck_board_thickness").value_or(24), k.rise = row.bottom - k.top;
    k.up = std::max(0.0, std::min(v.number("upstand_opening").value_or(kUnderOpening), k.rise - k.surface(0) - 6)), k.waterproof = d->waterproof;
    return k;
  }
  return std::nullopt;
}

std::vector<PartialDetail> deckDetails(const DetailContext& c, PartialDetail* balcony) {
  std::vector<PartialDetail> out;
  if (balcony)
    for (const Object& o : c.document.objects()) {
      if (attribute(o, "kind") != "balcony" || !c.document.isVisible(o.id)) continue;
      const auto d = balconyOf(c, o);
      if (!d) continue;
      draw(c, *d, *balcony, "a バルコニー（" + std::string(d->onto ? "出入りの建具の所で切った" : "") + "断面）");
      break;
    }
  for (const ObjectId& id : roofDeckIds(c.document)) {
    const Object* o = c.document.find(id);
    const auto d = o ? roofDeckOf(c, *o) : std::nullopt;
    if (!d) continue;
    PartialDetail one;
    one.name = std::string(kPartialDetailTitle) + "（屋上まわり）";
    one.scale = kScale;
    one.table.title = "屋上まわりの仕様";
    one.table.headers = {"部位", "内容"};
    one.table.rows.push_back({"屋上の床", (o->name.empty() ? std::string("床") : o->name) + "　スラブの厚さ " + figure(d->thickness)});
    one.table.rows.push_back({"床の防水・排水", "防水 " + given(d->waterproof) + "、排水 " + given(d->drain)});
    if (!d->onto) one.table.rows.push_back({"出入りの建具", "未入力（屋上に出る建具がモデルに無い）"});
    draw(c, *d, one, "a 屋上の床とパラペット（断面）");
    if (one.view.items.empty()) continue;
    out.push_back(std::move(one));
    break;  // the others are made the same way
  }
  return out;
}
}  // namespace sbr::doc::detail
