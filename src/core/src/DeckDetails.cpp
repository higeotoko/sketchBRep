// Lane partdetail2 (docs/lanes/partdetail2.md): the floors outside, 1:10: a balcony standing out from the wall and a roof deck
// between its parapets, by one way of drawing: the wall and the window onto it as the model has them, the deck's fall, its
// boards and waterproofing with the upstands, the railing or the parapet with its coping, the flashings.
#include "BuildingParts.h"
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

// The metal cap over a wall u0..u1 whose top is at `top`: its head timber, the sheet saddled over it (住宅瑕疵担保責任保険 設計施工基準
// 第8条5(2)・(4): the walls' sheets lapped over the head, tape under what is screwed through), the bracket and the cap on it.
void coping(Sheet& s, double u0, double u1, double top, double wide, double tall, double wood0, double wood1) {
  const double m = (u0 + u1) / 2, a = m - wide / 2, b = m + wide / 2, t = 3.0, seat = top - 22;
  s.timberEnd(wood0, seat - 30, wood1, seat);
  s.path({gp_Pnt2d(wood0 - 1.5, seat - 90), gp_Pnt2d(wood0 - 1.5, seat + 1.5), gp_Pnt2d(wood1 + 1.5, seat + 1.5), gp_Pnt2d(wood1 + 1.5, seat - 90)}, false, 0.35);
  s.clear(a, top - tall, b, top - 0.1);
  s.timberEnd(wood0, seat - 30, wood1, seat);
  s.path({gp_Pnt2d(wood0 - 1.5, seat - 90), gp_Pnt2d(wood0 - 1.5, seat + 1.5), gp_Pnt2d(wood1 + 1.5, seat + 1.5), gp_Pnt2d(wood1 + 1.5, seat - 90)}, false, 0.35);
  s.path({gp_Pnt2d(a + 5, top - tall + 8), gp_Pnt2d(a + 5, top - 7), gp_Pnt2d(m - 24, top - 7), gp_Pnt2d(m - 24, seat + 4), gp_Pnt2d(m + 24, seat + 4), gp_Pnt2d(m + 24, top - 7), gp_Pnt2d(b - 5, top - 7), gp_Pnt2d(b - 5, top - tall + 8)}, false, kMetal);
  s.screw(m, seat + 5, 0, -1, 60, 4.5);
  for (const auto& bar : {Window{a, top - tall, a + t, top}, Window{b - t, top - tall, b, top}, Window{a, top - t, b, top}, Window{a, top - tall, a + 9, top - tall + t}, Window{b - 9, top - tall, b, top - tall + t}})
    s.black({gp_Pnt2d(bar[0], bar[1]), gp_Pnt2d(bar[2], bar[1]), gp_Pnt2d(bar[2], bar[3]), gp_Pnt2d(bar[0], bar[3])});
}
std::string enough(const std::optional<double>& v, double least, const char* how) {
  if (!v) return {};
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
  namespace bp = draw::parts;
  Usual usual;
  // The wall behind, by its layers: the waterproofing goes up on the board under its sheet, not on its cladding.
  WallHere wall;
  if (d.host && !d.nearIsParapet) {
    Span f{0, 0};
    for (const double level : {-T - 60.0, over - 30.0, vf + 40.0})
      for (const Span& q : alongCut(cutLoops(c.document.worldShape(*d.host), cut->spec.frame), false, level))
        if (q.lo > -20 && q.lo < 60 && q.hi - q.lo > 80 && q.hi - q.lo > f.hi - f.lo && q.hi - q.lo < 400) f = q;
    if (f.hi - f.lo < 80)
      for (const Object& u : c.document.objects()) {  // (whole only in the storey under)
        if (attribute(u, "kind") != "wall" || !c.document.isVisible(u.id)) continue;
        for (const Span& q : alongCut(cutLoops(c.document.worldShape(u), cut->spec.frame), false, lowest + 60))
          if (q.lo > -20 && q.lo < 60 && q.hi - q.lo > 80 && q.hi - q.lo < 400) f = q;
      }
    if (f.hi - f.lo > 80) wall = wallHere(c, *d.host, f.lo, f.hi);
  }
  const bool layered = !wall.bands.empty();
  const double back = layered ? wall.back : 0;  // the wall's sheet
  double clad = 16, batten = 18, clad1 = 0, air1 = 0;
  std::string cladding = "外壁材";
  for (const Band& q : wall.bands) {
    if (q.kind == Band::Kind::Cladding) clad = q.u1 - q.u0, clad1 = q.u1, cladding = q.name;
    if (q.kind == Band::Kind::Air) batten = q.u1 - q.u0, air1 = q.u1;
  }
  const bool vented = air1 > clad1 && clad1 > 0;
  // An outer wall's face from `foot` to `head`, its sheet on `face`, going out from there (-1).
  const auto skin = [&](double face, double foot, double head, bool drip) {
    laid(s, false, [&](draw::SectionInk& ink) {
      ink.frame(face - 200, foot - 60, face + 1, head);
      const double z = drip ? foot + bp::standard::kFootGap : foot;
      if (drip) bp::sillFlashing(ink, {face, face - batten - clad - 12, foot, foot - 26, 60, -1});
      const double inner = face - (vented || !layered ? batten : 0);
      if (bp::isSiding(cladding) || !layered) bp::siding(ink, {inner, clad, z, head + 40, -1, bp::standard::kSidingWidth, true, drip});
      else ink.body({{inner - clad, z}, {inner, z}, {inner, head + 40}, {inner - clad, head + 40}}, bp::layerMark(cladding), {2}, 0.35);
      if (inner < face) bp::beyond(ink, inner, z, face - 2, head + 40, true);
      bp::wallSheet(ink, face - 1, drip ? foot + bp::standard::kSheetOverDrip : foot, head + 40, -1, std::nullopt);
    });
  };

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
  const double run = -inside;
  // Where it stops at the wall: under the sash's nose when it lies too high for an upstand under it (as the window's own sheet has it).
  std::optional<SashStands> sash;
  const auto drawSash = [&] {
    if (d.onto && layered) sash = standingSash(c, *d.onto, *d.host, wall, s, rise, {w[0], w[1], w[2], over});
  };
  const double fall = to == "side" ? 0 : std::min(run / n, d.roof ? 400.0 : T * 0.6);
  const bool outward = to != "in";
  // The waterproofing's top. A balcony's highest is its floor's height in the model; a roof deck's lies on the slab.
  const double lift = d.roof ? B + 6 + fall : 0.0;
  const auto surface = [&](double u) { return lift - fall * (outward ? -std::min(u, 0.0) / run : 1 + std::min(u, 0.0) / run); };
  drawSash();
  const double end = !layered ? 0.0 : d.onto && sash && rise < 56 ? sash->nose - 8 : back - 12;  // the waterproofing's end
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
  water.push_back(gp_Pnt2d(end, surface(end)));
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
    Points joist{gp_Pnt2d(rimIn, foot), gp_Pnt2d(back - 1, foot), gp_Pnt2d(back - 1, lowAt(0)), gp_Pnt2d(rimIn, lowAt(rimIn))};
    if (lowAt(0) - foot > 15) {
      s.clear(joist);
      s.path(joist, true, kSeen);
      for (int i = 1; i <= 4; ++i) s.line(rimIn + 8, foot + (lowAt(rimIn) - foot) * i / 5, back - 8, foot + (lowAt(0) - foot) * i / 5, kGrain);
      std::string size;
      if (v.number("deck_joist_width") && jd) size = "　" + figure(*v.number("deck_joist_width")) + "×" + figure(*jd);
      else usual({}, {}, "床の根太の大きさと勾配の取り方");
      s.name(where(0.36), foot + (lowAt(where(0.36)) - foot) * 0.3, {"床の根太 " + usual(v.words("deck_joist"), "上の面を勾配に切る", "床の根太の大きさと勾配の取り方") + size, "桁・胴差への掛け方は構造の図"});
    }
    if (edge) (void)0;  // drawn after the boards
    else if (wallRail) s.timberEnd(inside, under, inside + 45, lowAt(inside + 22));
    else s.timberEnd(inside - 93, under, inside, lowAt(inside) - 0);
    if (!edge) s.name(wallRail ? inside + 20 : inside - 50, under + 24, {"先の桁（大きさは構造の図）"});
    laid(s, false, [&](draw::SectionInk& ink) { bp::board(ink, edge && edge->at(1) < -T + st ? inEdge + st : outer + 1, -T, back - 2, -T + st); });
    if (edge && edge->at(1) < -T + st) {  // the beam under it is wrapped: its inner side and its underside
      laid(s, false, [&](draw::SectionInk& ink) { bp::board(ink, inEdge, edge->at(1) - st, inEdge + st, -T + st), bp::board(ink, edge->at(0), edge->at(1) - st, inEdge, edge->at(1)); });
    }
    s.name(where(0.62), -T + st / 2, {"軒天 " + usual(v.words("soffit"), "けい酸カルシウム板", "軒天") + usual.size("　厚 ", v.number("soffit_thickness"), "軒天")});
  } else if (fall > 0 || lift > 0) {
    // On the slab: the furring that makes the fall.
    double furr = where(0.4);
    for (double u = inside + 60; u < -40; u += 303) {
      const double h = lowAt(u + 22);
      if (h > 8) s.timberEnd(u, 0, u + 45, h);
      if (h > 8 && (!deep || u > -keep - 50) && u < -120) furr = u + 22;
    }
    s.name(furr, lowAt(furr) / 2, {"勾配を作る下地（高い側ほど厚い）", "勾配 1/" + figure(n)});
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
  s.name(where(0.44), surface(where(0.44)) - kSheet - B * 0.5, {"床の下地板 " + usual(v.words("deck_board"), "構造用合板 2 枚", "床の下地板") + usual.size("　厚さ（計） ", boardT, "床の下地板")});
  s.name(where(0.27), surface(where(0.27)) - kSheet / 2, {"床の防水 " + usual(d.waterproof, "FRP 防水（ガラスマット 2 層、上に保護塗り）", "床の防水")});
  usual.size({}, gw, "溝と排水口");
  if (d.drain != "なし") {
    // The drain at the bottom of the gutter: its flange under the waterproofing, the pipe down through the soffit, the strainer.
    const double m = (g0 + g1) / 2, z = surface(g0) - GD, half = std::min(GW / 2 - 12, 30.0), foot = d.roof ? -T - 90 : std::min(-T, edge ? edge->at(1) : -T) - 70;
    s.clear(m - half, foot, m + half, z);
    for (const double way : {-1.0, 1.0}) {
      s.black({gp_Pnt2d(m + way * half, foot), gp_Pnt2d(m + way * (half - 3), foot), gp_Pnt2d(m + way * (half - 3), z), gp_Pnt2d(m + way * half, z)});
      s.black({gp_Pnt2d(m + way * half, z - kSheet - 3), gp_Pnt2d(m + way * (half + 14), z - kSheet - 3), gp_Pnt2d(m + way * (half + 14), z - kSheet), gp_Pnt2d(m + way * half, z - kSheet)});
      s.path({gp_Pnt2d(m + way * half, z), gp_Pnt2d(m + way * half, z + 14), gp_Pnt2d(m + way * half * 0.6, z + 24), gp_Pnt2d(m, z + 27)}, false, kMetal);
      s.line(m + way * half * 0.45, z, m + way * half * 0.45, z + 25, kThin);
    }
    s.line(m, foot - 20, m, z + 40, kThin, 1);
    s.breaks(m - half, foot, m + half, foot);
    std::string gutter;
    if (gw && gd) gutter = "溝 幅 " + figure(*gw) + "・深さ " + figure(*gd);
    s.name(m, z + 12, {"排水 " + usual(d.drain, "溝とドレン（防水をつばに重ねる）", "溝と排水口") + (gutter.empty() ? "" : "　" + gutter), "竪樋へ。位置は平面図"});
  } else {
    s.name((g0 + g1) / 2, surface(g0) - GD, {"排水 なし"});
  }
  const std::string finishWords = v.words("deck_finish");
  if (!finishWords.empty() && finishWords != "なし") {  // boards laid level on their bearers over it
    const double level = std::max(surface(0), surface(inside)) + 45;
    const double b0 = inside + (wallRail ? 30 : 20), b1 = -30;
    for (double u = b0 + 40; u < b1 - 30; u += 400) s.timberEnd(u, surface(u), u + 35, level - 20);
    for (double u = b0; u + 90 < b1; u += 96) s.finishEnd(u, level - 20, u + 90, level);
    s.name(where(0.4), level - 10, {"防水の上の仕上げ " + finishWords});
  }
  if (fall > 0) {  // the fall's arrow and figure
    const double m = where(deep ? 0.3 : 0.56), y = std::max(surface(0), surface(inside)) + (finishWords.empty() || finishWords == "なし" ? 40 : 90), tip = m + (outward ? -90 : 90), tail = m + (outward ? 90 : -90), q = outward ? 16 : -16;
    s.path({gp_Pnt2d(tail, y), gp_Pnt2d(tip, y)}, false, 0.18), s.path({gp_Pnt2d(tip + q, y + 6), gp_Pnt2d(tip, y), gp_Pnt2d(tip + q, y - 6)}, false, 0.18);
    s.words(m, y + 20, slope ? "水勾配 1/" + figure(*slope) : usual({}, "水勾配 1/50 以上", "水勾配と流す側"), 2.5, 1);
  } else {
    s.words(where(deep ? 0.3 : 0.56), surface(0) + 40, "水は横へ流す　水勾配 " + (slope ? "1/" + figure(*slope) : usual({}, "1/50 以上", "水勾配と流す側")), 2.5, 1);
  }

  // The wall's side: the upstand under the opening (never over its foot), or up the wall.
  const double wantNear = d.onto ? upOpening.value_or(kUnderOpening) : upWall.value_or(kAtWall);
  const double room = d.onto ? std::max(0.0, rise - surface(0) - 6) : 1e9, upNear = std::min(wantNear, room);
  // Lane drawfix3: what the model already tells: the height there is from the deck to the opening's foot against the basis below.
  const double upTo = std::round(std::max(0.0, rise));
  const std::string roomShort = d.onto && upTo < kUnderOpening ? "（床から建具の下端まで " + figure(upTo) + "：参考 120 に " + figure(kUnderOpening - upTo) + " 足りない）" : std::string();
  const auto fillet = [&](double u, int way) { s.black({gp_Pnt2d(u, surface(u)), gp_Pnt2d(u + way * 26, surface(u + way * 26)), gp_Pnt2d(u, surface(u) + 26)}); };
  if (layered) {
    // The wall's outer layers stop over the floor; under it they go on. The board under the upstand, on the wall's.
    s.clear(-1, surface(0) + 0.5, back - 0.3, d.onto ? (sash ? sash->sole : rise) : surface(0) + 1);
    const double head = surface(0) + upNear;
    if (!d.onto) {
      s.clear(-1, surface(0) - 1, back - 0.3, over + 1);
      skin(back, surface(0) + 50, over, true);
      s.name(-clad / 2, over - 60, {"外壁 " + cladding + "（下は水切りの上で止める）"});
    }
    if (upNear > 3 && end > back - 13) s.plywood(end, surface(0) - kSheet, back - 1, sash ? std::min(head, sash->sole - 2) : head);
    s.path({gp_Pnt2d(back - 1, d.roof ? surface(0) - kSheet : -T - 2), gp_Pnt2d(back - 1, sash ? sash->sole - 2 : head + 40)}, false, 0.35);
    // Under the balcony: the storey's own wall, its cladding up to the soffit with a sealing. (Under a roof deck there is a room.)
    if (!d.roof) s.clear(-3, lowest - 1, back - 0.3, -T - 0.5);
    if (!d.roof) laid(s, false, [&](draw::SectionInk& ink) {
      ink.frame(-60, lowest, back + 1, -T - 0.5);
      const double inner = back - (vented ? batten : 0);
      bp::sealant(ink, inner - clad, -T - 11, inner, -T - 1, 8, {1, 0});
      if (bp::isSiding(cladding)) bp::siding(ink, {inner, clad, lowest - 40, -T - 11, -1, bp::standard::kSidingWidth, true, false});
      else ink.body({{inner - clad, lowest - 40}, {inner, lowest - 40}, {inner, -T - 11}, {inner - clad, -T - 11}}, bp::layerMark(cladding), {0}, 0.35);
      if (vented) bp::beyond(ink, inner, lowest - 40, back - 2, -T - 16, true);
      bp::wallSheet(ink, back - 1, lowest - 40, -T, -1, std::nullopt);
    });
  }
  if (upNear > 3) {
    const double head = layered && sash ? std::min(surface(0) + upNear, sash->sole - 1) : surface(0) + upNear;
    s.black({gp_Pnt2d(end - kSheet, surface(0)), gp_Pnt2d(end, surface(0)), gp_Pnt2d(end, head), gp_Pnt2d(end - kSheet, head)});
    if (upNear > 40) fillet(end - kSheet, -1);
    const auto& asked = d.onto ? upOpening : upWall;
    s.name(end - kSheet / 2, surface(0) + (head - surface(0)) * 0.6, {(d.onto ? "防水の立上り（建具の下） " : "防水の立上り（壁） ") + (asked ? figure(*asked) : usual({}, d.onto ? "120 以上" : "250 以上", "防水の立上り（参考の基準の高さ）")) + (roomShort.empty() ? std::string() : "（今は " + figure(upTo) + "。要確認）")});
    if (asked) s.dim(end - kSheet, surface(0), end - kSheet, surface(0) + upNear, -(5.0 * kScale), 0, figure(upNear) + (upNear < wantNear - 1 ? "（要確認）" : ""));
  } else {
    s.name(end - 2, surface(0), {"防水の立上りを取る高さがない：要確認", rise < 0.5 ? "（建具の下端が床と同じ高さ）" : "（床から建具の下端まで " + figure(std::round(rise)) + "）"});
  }
  if (d.onto) {
    const std::string mark_ = "建具 " + d.onto->mark + (d.onto->fitting.empty() ? "" : " " + d.onto->fitting), flash = v.words("sill_flashing");
    if (sash) {
      s.name(sash->leaf.X(), sash->leaf.Y(), {mark_});
      s.name(sash->nose + 1, sash->sole + 18, {"サッシの下枠" + (flash.empty() ? std::string("（立上りの上にかぶさる）") : ""), flash.empty() ? "" : "掃出しの下の水切り " + flash});
      if (s.pending.back().lines.back().empty()) s.pending.back().lines.pop_back();
    } else {  // the flashing from under the sash over the upstand's head
      const double z = std::max(rise, surface(0) + 3);
      s.black({gp_Pnt2d(30, z), gp_Pnt2d(-22, z - 3), gp_Pnt2d(-22, z - 22), gp_Pnt2d(-19, z - 22), gp_Pnt2d(-19, z - 6), gp_Pnt2d(30, z - 4)});
      s.name(-12, z - 4, {"掃出しの下の水切り" + (usual(flash, {}, "掃出しの下の水切り").empty() ? std::string() : " " + flash)});
      s.name(35, std::min(rise + 150, over - 60), {mark_});
    }
  }

  // The outer side.
  const double wantFar = upWall.value_or(kAtWall), farU = inside, upFar = std::min(wantFar, std::max(20.0, d.railHeight - surface(inside) - 40));
  const auto copingW = v.number("coping_width"), copingH = v.number("coping_height");
  const std::string edgeWords = v.words("edge_flashing");
  if (wallRail) {
    const double ch = copingH.value_or(30), cw = std::max(copingW.value_or(d.wallThick + 50), 10.0), a = -D, b = a + 100;
    if (!d.roof) {
      // The model's wall is its frame with the board the waterproofing goes up on; the cladding stands outside it, over the edge beam.
      const double foot = kerb ? ledge + kSheet : surface(inside), seat = edge ? edge->at(3) : lowAt(inside), stud1 = b - 17, high = d.railHeight - 22;
      const double under = (edge ? std::min(edge->at(1), -T) : -T) - (edge && edge->at(1) < -T ? 12 : 0);
      s.board(a, seat + 30, stud1, high - 30, kHeavy);
      s.timberEnd(a, seat, stud1, seat + 30);
      s.plywood(stud1, seat, b - kSheet, high);
      const double reach = upWall ? surface(inside) + upFar : high;
      s.black({gp_Pnt2d(b - kSheet, foot), gp_Pnt2d(b, foot), gp_Pnt2d(b, reach), gp_Pnt2d(b - kSheet, reach)});
      if (upWall && reach < high - 5) {  // a lining over it, its foot flashed
        s.slab({gp_Pnt2d(b - kSheet, reach - 20), gp_Pnt2d(b + 4, reach - 20), gp_Pnt2d(b + 4, high), gp_Pnt2d(b - kSheet, high)}, kHeavy);
        s.black({gp_Pnt2d(b, reach - 18), gp_Pnt2d(b + 10, reach - 22), gp_Pnt2d(b + 10, reach - 34), gp_Pnt2d(b + 7, reach - 34), gp_Pnt2d(b + 7, reach - 25), gp_Pnt2d(b, reach - 21)});
      }
      if (!kerb) fillet(b, 1);
      s.clear(a - batten - clad - 30, under - 30, a - 0.3, d.railHeight);
      skin(a, under - 4, high - 6, true);
      s.name(a - batten - clad / 2, d.railHeight * 0.68, {"手すり壁の外 " + cladding, "通気胴縁・透湿防水シート（笠木の下まで）"});
      s.name(a - batten - clad - 11, under - 16, {"床の先の水切り" + (usual(edgeWords, {}, "床の先の水切り").empty() ? std::string() : " " + edgeWords)});
      s.name((a + stud1) / 2, d.railHeight * 0.5, {"手すり壁の下地 " + usual(v.words("parapet_frame"), "柱と間柱", "手すり壁の下地")});
      s.name((a + stud1) / 2, seat + 14, {"手すり壁の下枠　留め方" + (v.words("rail_fixing").empty() ? std::string("は構造の図") : " " + v.words("rail_fixing"))});
      // The overflow pipe, under the opening's foot.
      if ((!upWall || upFar > 90) && (!d.onto || rise > 60)) {
        const double z = surface(inside) + (d.onto && rise > 20 ? std::min(35.0, std::max(8.0, rise - 60)) : 12.0), tip = a - batten - clad - 45, h = 40;
        s.clear(tip, z - 1, b + 8, z + h + 1);
        s.path({gp_Pnt2d(b + 8, z), gp_Pnt2d(tip, z - 5), gp_Pnt2d(tip, z + h - 5), gp_Pnt2d(b + 8, z + h)}, false, kMetal);
        s.line(b + 8, z - 6, b + 8, z + h + 6, kHeavy);
        s.name(tip + 14, z + h * 0.6, {"オーバーフロー管", "（建具の下端より低く）"});
        usual({}, {}, "オーバーフロー管");
      }
    } else {
      s.black({gp_Pnt2d(inside, surface(inside)), gp_Pnt2d(inside + kSheet, surface(inside)), gp_Pnt2d(inside + kSheet, surface(inside) + upFar), gp_Pnt2d(inside, surface(inside) + upFar)});
      fillet(inside + kSheet, 1);
      const double z = surface(inside) + upFar;  // a cover strip over its head
      s.black({gp_Pnt2d(inside, z + 14), gp_Pnt2d(inside + 3, z + 14), gp_Pnt2d(inside + 9, z - 4), gp_Pnt2d(inside + 9, z - 18), gp_Pnt2d(inside + 6, z - 18), gp_Pnt2d(inside + 6, z - 5), gp_Pnt2d(inside, z + 6)});
      s.name(outer + d.wallThick * 0.5, d.railHeight * 0.45, {"パラペットの下地 " + usual(v.words("parapet_frame"), "柱と間柱", "パラペットの下地")});
      s.name(inside + 7, z - 10, {"立上りの上の押え・水切り" + (usual(edgeWords, {}, "立上りの上の押え").empty() ? std::string() : " " + edgeWords)});
      if (!v.words("rail_fixing").empty()) s.name(outer + d.wallThick * 0.5, d.railHeight - 30, {"手すりの取付け " + v.words("rail_fixing")});
    }
    if (d.roof) coping(s, outer, outer + d.wallThick, d.railHeight + 52, cw, ch + 22, outer + 4, outer + d.wallThick - 4);
    else coping(s, a - batten - clad, b + 4, d.railHeight, std::max(cw, batten + clad + 124.0), ch + 22, a, b - 17);
    if (d.nearIsParapet) {
      const auto far = wallBeside(c, cut->spec.frame, 60, -60, 1, 400);
      if (far) coping(s, far->near, far->far, worldBox(c.document, *far->wall)[5] - top + 52, cw, ch + 22, far->near + 4, far->far - 4);
    }
    s.name(outer + (d.roof ? d.wallThick : 100) * 0.7, d.railHeight + (d.roof ? 50 : -2), {"笠木 " + usual(v.words("coping_material"), "アルミ（受け金物にはめる）", "笠木") + usual.size("　幅 ", copingW, "笠木") + usual.size("　高さ ", copingH, "笠木"), "下に防水シートをかぶせ、ねじの所は防水テープ"});
    s.name(d.roof ? farU + 3 : -D + 97, surface(inside) + upFar * 0.55, {"防水の立上り（" + std::string(d.roof ? "パラペット" : "手すり壁") + "） " + (upWall ? figure(*upWall) : usual({}, d.roof ? "250 以上" : "笠木の下まで", "防水の立上り（参考の基準の高さ）"))});
    if (upWall) s.dim(farU, surface(inside), farU, surface(inside) + upFar, 5.0 * kScale, 0, figure(upFar) + (upFar < wantFar - 1 ? "（要確認）" : ""));
  } else {
    // The edge: the beam's face board, the waterproofing down over it, the flashing.
    const double head0 = kerb ? ledge + kSheet : surface(inside);
    // The beam's own cladding with its drip, the waterproofing over the edge and down on its sheet, the metal edge over both.
    const double under = (edge ? std::min(edge->at(1), -T) : -T) - (edge && edge->at(1) < -T ? 12 : 0), face = outer - (batten + clad);
    if (!kerb) {
      s.plywood(outer, surface(inside) - kSheet - B, inside, surface(inside) - kSheet);
      s.black({gp_Pnt2d(outer, surface(inside) - kSheet), gp_Pnt2d(inside, surface(inside) - kSheet), gp_Pnt2d(inside, surface(inside)), gp_Pnt2d(outer, surface(inside))});
    }
    s.clear(face - 30, under - 30, outer - 0.3, head0 + 1);
    skin(outer, under - 4, head0 - 14, true);
    s.black({gp_Pnt2d(outer - 4, head0 - 60), gp_Pnt2d(outer, head0 - 60), gp_Pnt2d(outer, head0), gp_Pnt2d(outer - 4, head0)});
    s.path({gp_Pnt2d(outer + 40, head0 + 1), gp_Pnt2d(face - 9, head0 - 3), gp_Pnt2d(face - 9, head0 - 38), gp_Pnt2d(face - 4, head0 - 40)}, false, 0.5);
    s.name(face - 9, head0 - 24, {"床の先の水切り" + (usual(edgeWords, {}, "床の先の水切り").empty() ? std::string() : " " + edgeWords)});
    s.name(face + clad / 2, under + 60, {"外壁 " + cladding + "・通気胴縁"});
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
      s.name(outer + 30, head - 22, {"手すりの笠木 " + usual(v.words("coping_material"), "アルミ", "手すり")});
      s.name(outer + 25, head * 0.55, {"手すりの柱" + std::string(v.words("coping_material").empty() ? "（アルミ）" : "")});
      s.name(outer + 76, foot + 14, {"手すりの取付け " + usual(v.words("rail_fixing"), "柱の足の板をボルトで先の桁に", "手すり"), "ボルト穴のまわりは止水する"});
    } else {
      s.name(outer + 30, head0, {"手すり なし（モデルに無い）"});
    }
  }

  // The frame, the wall under and beside, the floor inside.
  nameMembers(c, *cut, gp_Pnt2d(60, -200), {"rafter", "common_rafter", "stud"});
  if (!layered || d.roof || floorFinish(c, *cut, vf, sash ? sash->inner + 3 : std::max(wall.f1, 60.0), w[2], 0, usual) <= 0) nameFloor(c, *cut, d.floor, {250.0, 290.0, 200.0});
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

  // The room's lining stops under the floor, at the ceiling below.
  if (layered && d.onto)
    for (const auto& part : c.parts) {
      const Object* q = c.document.find(part.value("id", std::string()));
      if (!q || !c.document.isVisible(q->id) || part.value("role", std::string()).find("beam") == std::string::npos) continue;
      for (const Points& loop : cutLoops(c.document.worldShape(*q), cut->spec.frame)) {
        Window e{1e300, 1e300, -1e300, -1e300};
        for (const gp_Pnt2d& x : loop) e = {std::min(e[0], x.X()), std::min(e[1], x.Y()), std::max(e[2], x.X()), std::max(e[3], x.Y())};
        if (e[2] - e[0] < 260 && e[0] < wall.stud1 && e[2] > wall.stud0 && e[3] < vf + 1 && e[3] > vf - 150 && e[2] < wall.f1) s.clear(e[2] + 0.4, e[1], wall.f1 + 0.6, e[3] - 0.4), s.line(e[2], e[1], wall.f1, e[1], 0.35);
      }
    }

  // The dimensions.
  const double dimAt = d.roof ? outer : outer - batten - clad - 12;
  const std::string railWord = wallRail ? (d.roof ? "パラペット" : "手すり壁") : "手すり";
  if (d.railHeight > 0) s.dim(dimAt, 0, dimAt, d.railHeight, -(8.0 * kScale), 0, railWord + "の高さ " + [&] {
    std::string f = std::to_string(std::lround(d.railHeight));
    if (f.size() > 3) f.insert(f.size() - 3, ",");
    return f;
  }());
  s.dim(dimAt, -T, dimAt, 0, -(8.0 * kScale), 0, figure(T));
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
  s.column(dimAt - 22.0 * kScale, false, over);
  s.pending = std::move(right);
  s.column(e[2] + 8.0 * kScale, true, over + 40);
  s.title((outer + (deep ? -D + 2 * keep + 300 : 200)) / 2, lowest - 14.0 * kScale, mark);

  out.view.keyPlan = sectionKeyPlan(c.document, cut->spec, "a", d.floor);
  auto& notes = out.view.calculationNotes;
  notes.clear();
  notes.push_back("壁・建具・床の高さと、床の厚さ・出・" + railWord + "の高さはモデルの値です。高さは床の" + std::string(d.roof ? "スラブ" : "板") + "の上端から。" + (wallRail && !d.roof ? "手すり壁の厚さ 100 は下地で、外壁材はその外に描きます。" : ""));
  if (const std::string note = usual.note(d.roof ? "屋上の床" : "バルコニー"); !note.empty()) notes.push_back(note);
  if (d.roof) notes.push_back("勾配の下地・下地板・防水の厚さの分、仕上がりはスラブの上端より高くなります。");
  draw::Table& t = out.table;
  t.rows.erase(std::remove_if(t.rows.begin(), t.rows.end(), [](const auto& r) { return r[0] == "防水の立上り・水勾配"; }), t.rows.end());
  const auto told = [&](const std::string& part, std::vector<std::pair<std::string, std::string>> all) {  // what is given of it
    std::string words;
    for (const auto& [what, is] : all)
      if (!is.empty()) words += (words.empty() ? "" : "、") + what + (what.empty() ? "" : " ") + is;
    if (!words.empty()) t.rows.push_back({part, words});
  };
  const auto size = [](const std::optional<double>& x) { return x ? figure(*x) : std::string(); };
  if (slope) t.rows.push_back({"水勾配", "1/" + figure(*slope) + (*slope > kFall ? "（要確認：参考の基準は 1/50 以上の傾き）" : "") + (to.empty() ? "" : to == "out" ? "、外へ" : to == "in" ? "、建物の側へ" : "、横へ")});
  if (d.onto) {
    std::string words = enough(upOpening, kUnderOpening, "120 以上") + roomShort;
    if (upOpening && *upOpening > room + 1) words += "（要確認：建具の下端まで " + figure(std::max(0.0, room)) + " しかない）";
    if (!words.empty()) t.rows.push_back({"防水の立上り（建具の下）", words});
  }
  if (upWall) t.rows.push_back({"防水の立上り（壁・" + railWord + "）", enough(upWall, kAtWall, "250 以上")});
  told("床の下地板・根太", {{"", v.words("deck_board")}, {"厚さ（計）", size(boardT)}, {"根太", v.words("deck_joist")}});
  told("水切り", {{"掃出しの下", v.words("sill_flashing")}, {d.roof ? "立上りの上" : "床の先", edgeWords}});
  told("笠木", {{"", v.words("coping_material")}, {"幅", size(copingW)}, {"高さ", size(copingH)}});
  told(railWord + "の下地・取付け", {{"下地", v.words("parapet_frame")}, {"取付け", v.words("rail_fixing")}});
  told("軒天", {{"", v.words("soffit")}, {"厚", size(v.number("soffit_thickness"))}});
  usual.row(t);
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
