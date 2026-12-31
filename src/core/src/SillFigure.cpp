// Lane partshape1: SillFigure.h.
#include "SillFigure.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include "BuildingParts.h"
#include "sbr/draw/HardwareShapes.h"

namespace sbr::doc::detail {
namespace {
namespace bp = draw::parts;
using draw::Item;
using draw::Loop;
using draw::Pen;
using draw::SectionInk;
using Mark = SectionInk::Material;

std::string figure(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%g", std::round(v * 10) / 10);
  return b;
}
Loop box(double u0, double z0, double u1, double z1) { return {{u0, z0}, {u1, z0}, {u1, z1}, {u0, z1}}; }
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }

// The places worked out once for both scales.
struct Plan {
  double sillLow = 0, sillTop = 0, top = 0;        // the sill's underside and top, the foundation's top
  double fixed = 0;                                // the face the 水切り is on
  bp::SillFlashing drip;
  double shelfOut = 0;                             // the shelf's height under the finish
  double finishLow = 0;                            // the wall's finish starts here
  double finishOut = 0;                            // its outer face
};

struct Names {
  std::vector<SectionInk::Name> left, right;
};

class Drawer {
 public:
  Drawer(const Document& document, const FootScene& scene) : d_(document), s_(scene) { plan(); }
  const Plan& places() const { return p_; }

  // All of it on the ink, from what is in front. `large`: the wall's foot at 1:5 (its fixings and its names).
  void draw(SectionInk& ink, double wallTop, double right, bool large, Names& names) {
    bolt(ink, large, names);  // (its nut stands in the boards and the insulation, notched round it)
    if (s_.unit) unit(ink, wallTop, right, large, names);
    wall(ink, wallTop, large, names);
    floor(ink, right, large, names);
    foundation(ink, right, large, names);
  }

 private:
  void plan() {
    const StemPiece& stem = s_.foundation.outer;
    p_.top = stem.top;
    p_.sillLow = s_.sill ? s_.sill->z0 : stem.top + s_.foundation.parts.packing;
    p_.sillTop = s_.sill ? s_.sill->z1 : p_.sillLow;
    // The sheet that is on the columns (構造用合板), else the columns.
    p_.fixed = s_.coreOut;
    std::size_t k = 0;
    if (!s_.outside.empty() && !bp::isCavity(s_.outside[0].name) && !bp::isSiding(s_.outside[0].name) && s_.outside.size() > 1) p_.fixed -= s_.outside[0].thickness, k = 1;
    if (s_.sill && !s_.sill->along) p_.fixed = std::min(p_.fixed, s_.sill->u0);
    firstOut_ = k;
    p_.finishOut = s_.outer;
    const double face = s_.stemAt - stem.stem / 2 - (s_.foundation.parts.insulationOutside ? s_.foundation.parts.insulation : 0);
    p_.drip.inner = p_.fixed;
    p_.drip.tip = std::min(p_.finishOut - 20, face - (s_.foundationFinish.empty() ? 0 : kFinish) - bp::standard::kDripOut);
    p_.drip.z = p_.sillLow + 30;  // (as the model's, Modeler.cpp skirtPieces; its drop laps over the foundation's top)
    p_.drip.low = std::min(p_.top - 8, p_.drip.z - 38);
    const double run = p_.fixed - p_.finishOut;
    p_.shelfOut = p_.drip.z - 0.12 * std::max(0.0, run - 1);
    p_.finishLow = p_.shelfOut + bp::standard::kFootGap;
  }

  void bolt(SectionInk& ink, bool large, Names& names) {
    const auto& rod = s_.foundation.parts.bolt;
    if (!rod || !s_.sill) return;
    const double c = (s_.sill->u0 + s_.sill->u1) / 2;
    AnchorBolt bolt = *rod;
    double seat = p_.sillTop;
    if (overSill()) {
      // Boards straight on the sill: the washer and the nut sunk in it, nothing over its top.
      const double deep = bolt.washerThick + draw::hardware::nutHeight(bolt.dia) + 8, wide = bolt.washerWide / 2 + 5;
      seat -= deep, bolt.high = p_.sillTop - 2;
      drawAnchorBolt(ink, c, bolt, seat);
      ink.body({{c - wide, p_.sillTop}, {c - wide, seat}, {c + wide, seat}, {c + wide, p_.sillTop}}, Mark::None, {3}, 0.25);
      sunk_ = true;
    } else {
      bolt.high = std::min(bolt.high, std::max(seat + bolt.washerThick + draw::hardware::nutHeight(bolt.dia) + 5, s_.floor ? s_.floorUnder - 2 : bolt.high));
      drawAnchorBolt(ink, c, bolt, seat);
    }
    names.right.push_back({{c + rod->dia * 0.4, large ? p_.sillLow + (p_.sillTop - p_.sillLow) * 0.3 : p_.top - 60}, "アンカーボルト M" + figure(rod->dia) + (sunk_ && large ? "（座掘り、土台の上端に納める）" : "")});
  }

  // Where the floor's boards lie on the sill: their top; else the sill's.
  bool overSill() const { return s_.floor && s_.sill && std::abs(s_.floorUnder - p_.sillTop) < 5; }
  double boardsTop() const { return s_.floorTop - (s_.floorLayers.size() > 1 ? s_.floorLayers[0].thickness : 0); }
  bool bearerNeeded() const {
    if (!s_.floor || !s_.sill || s_.floorUnder - p_.sillTop < 5 || s_.floorUnder - p_.sillTop > 130) return false;
    return std::none_of(s_.members.begin(), s_.members.end(), [&](const FootMember& m) { return !m.beyond && !m.along && m.u0 < s_.coreIn + 5 && m.u1 > s_.coreOut && std::abs(m.z1 - s_.floorUnder) < 5; });
  }

  void wall(SectionInk& ink, double top, bool large, Names& names) {
    const double z = s_.foot;
    ink.breakLine({s_.outer, top}, {s_.inner, top});
    const auto left = [&](double u, double v, const std::string& t) { if (large) names.left.push_back({{u, v}, t}); };
    const auto right = [&](double u, double v, const std::string& t) { if (large) names.right.push_back({{u, v}, t}); };
    if (!s_.layered) {
      // Its build-up is not known: its outline alone.
      const bp::FlashingPlaces f = bp::sillFlashing(ink, p_.drip);
      left(f.drop.X(), f.drop.Y(), "土台水切り");
      ink.body(box(s_.outer, p_.finishLow, s_.inner, top), Mark::None, {2});
      right(s_.inner - 20, z + 180, "壁：構成 未入力（厚さ " + figure(s_.inner - s_.outer) + "）");
      return;
    }
    // From the outside in; each is in front of what is on its inner side only where it laps over it.
    const bp::FlashingPlaces f = bp::sillFlashing(ink, p_.drip);
    left(f.drop.X(), f.drop.Y(), "土台水切り（カラー鋼板）");
    double u = s_.coreOut;
    const double sheetFrom = p_.drip.z + bp::standard::kSheetOverDrip;
    const double t = ink.paper(0.35);
    bool sheet = false;
    std::vector<std::pair<double, double>> at;  // each layer's inner and outer face
    for (const FootLayer& l : s_.outside) at.push_back({u, u - l.thickness}), u -= l.thickness;
    // the sheet on the innermost face, over the upstand, on a tape
    if (!s_.outside.empty()) {
      const double on = p_.fixed - 1.2;
      bp::tape(ink, on, sheetFrom + 3, p_.drip.z + p_.drip.up - 6, -1);
      bp::wallSheet(ink, on - t, sheetFrom, top, -1, large ? std::optional<double>() : std::optional<double>(z + 330));
      left(on - t, std::max(p_.sillTop + 24, p_.drip.z + p_.drip.up + 26), "透湿防水シート（水切りの立上りにかぶせる。上下の重ね 90 以上）");
      left(on - t * 0.5, p_.drip.z + p_.drip.up * 0.55, "両面粘着防水テープ");
      sheet = true;
    }
    for (std::size_t k = s_.outside.size(); k-- > firstOut_;) {
      const FootLayer& l = s_.outside[k];
      const auto [in, out] = at[k];
      const std::string words = l.name + " " + figure(l.thickness);
      if (bp::isSiding(l.name)) {
        const bool clips = l.thickness >= 15;
        bp::Siding board;
        board.inner = in, board.thick = l.thickness, board.z0 = p_.finishLow, board.z1 = top, board.clips = clips;
        const bp::SidingPlaces places = bp::siding(ink, board);
        left(places.board.X(), z + 235, words + (clips ? "（横張り・金具留め）" : "（横張り・くぎ留め）"));
        left(places.starter.X(), places.starter.Y(), clips ? "スターター（留付け金具）" : "くぎ");
      } else if (bp::isCavity(l.name)) {
        // The battens are upright: between them the way of the air, the next one seen past it.
        const double w = in - out, from = p_.finishLow + 2;
        if (large) arrow(ink, (in + out) / 2, from + 40, top - 40);
        bp::beyond(ink, out + 0.3, from, in - (sheet ? 1.5 : 0.3), top, w > 8);
        left((in + out) / 2, z + 165, l.name + " " + figure(l.thickness) + (has(l.name, "胴縁") && std::abs(l.thickness - bp::standard::kBattenDepth) < 0.5 ? "×45 @500 以下" : ""));
      } else {
        const Mark m = bp::layerMark(l.name);
        const Loop body = box(out, p_.finishLow, in - (k == firstOut_ && sheet ? 1.5 : 0), top);
        ink.body(body, m, {2}, 0.35);
        left(out + (in - out) * 0.35, z + 235 - 24.0 * static_cast<double>(s_.outside.size() - k), words);
      }
    }
    // The sheet on the columns goes down over the sill.
    if (firstOut_ == 1) {
      // (a sill farther out than the columns stops it)
      const double low = s_.sill && s_.sill->u0 < s_.coreOut - 0.6 ? p_.sillTop : p_.sillLow;
      ink.body(box(at[0].second, low, at[0].first, top), bp::layerMark(s_.outside[0].name), {2}, 0.35);
      left((at[0].first + at[0].second) / 2, z + 130, s_.outside[0].name + " " + figure(s_.outside[0].thickness));
    }
    // Inside: the boards down to the floor, the skirting on them.
    double v = s_.coreIn, face = s_.inner;
    const double floorTop = s_.floor ? s_.floorTop : s_.earthFloor ? s_.earthTop : z;
    const double skirt = 60;
    if (!s_.inside.empty() && (s_.floor || s_.earthFloor)) {
      bp::skirting(ink, face, floorTop, skirt, has(s_.skirtingName, "ソフト") || has(s_.skirtingName, "ビニル") ? 2 : 9, 1);
      right(face + 1.5, floorTop + skirt * 0.72, s_.skirtingName.empty() ? std::string("巾木（標準）") : "巾木：" + s_.skirtingName);
    }
    bool film = s_.insulation > 0;
    if (film) {
      // (防湿 on the warm side: between the columns and the board)
      ink.line(Pen::Visible, {v + 0.8, overSill() || bearerNeeded() ? boardsTop() : p_.sillTop}, {v + 0.8, top}, 0.25);
      right(v + 0.8, z + 150, "防湿フィルム（室内側）");
    }
    for (std::size_t k = 0; k < s_.inside.size(); ++k) {
      const FootLayer& l = s_.inside[k];
      const double low = s_.floor ? floorTop - (s_.floorLayers.size() > 1 ? s_.floorLayers[0].thickness : 0) : floorTop;
      if (bp::isCavity(l.name)) bp::beyond(ink, v, low, v + l.thickness, top, true);
      else bp::board(ink, v + (k == 0 && film ? 1.6 : 0), low, v + l.thickness, top, {2});
      right(v + l.thickness * 0.6, z + 235 - 30.0 * static_cast<double>(k), l.name + " " + figure(l.thickness) + (k + 1 == s_.inside.size() && !s_.wallFinish.empty() ? "（仕上げ：" + s_.wallFinish + "）" : ""));
      v += l.thickness;
    }
    // Between the columns.
    const double from = overSill() || bearerNeeded() ? boardsTop() : s_.sill ? p_.sillTop : std::max(p_.sillTop, z);
    if (s_.insulation > 0) {
      const double thick = std::min(s_.insulation, s_.coreIn - s_.coreOut);
      ink.body(box(s_.coreIn - thick, from, s_.coreIn, top), bp::layerMark(s_.insulationName) == Mark::None ? Mark::Fibre : bp::layerMark(s_.insulationName), {2}, 0.18);
      if (bearerNeeded() && s_.coreIn - 45 - (s_.coreIn - thick) > 15)  // down to the sill beside the joist on it
        ink.body(box(s_.coreIn - thick, p_.sillTop, s_.coreIn - 45, from), bp::layerMark(s_.insulationName) == Mark::None ? Mark::Fibre : bp::layerMark(s_.insulationName), {2}, 0.18);
      right(s_.coreIn - thick * 0.45, z + 190, "断熱材 " + s_.insulationName);
    }
    // The column (or the 間柱) past the cut.
    if (s_.exposedInside) ink.line(Pen::Visible, {s_.coreIn, from}, {s_.coreIn, top}, 0.35);
  }

  // A unit bath: its panels and its pan (its outer size is the product's), on its feet on the foundation's slab.
  void unit(SectionInk& ink, double top, double right, bool large, Names& names) {
    const FootScene::Unit& b = *s_.unit;
    constexpr double panel = 12, pan = 24;
    if (b.u0 + 60 > right) return;
    ink.breakLine({b.u0, top}, {b.u0 + panel, top});
    ink.breakLine({right, b.z - pan}, {right, b.z});
    ink.body({{b.u0, b.z - pan}, {right, b.z - pan}, {right, b.z}, {b.u0 + panel, b.z}, {b.u0 + panel, top}, {b.u0, top}}, Mark::None, {1, 4}, 0.5);
    const double ground = s_.foundation.outer.mat || s_.foundation.parts.damp > 0 ? s_.foundation.outer.base + (s_.foundation.outer.mat ? 0 : s_.foundation.parts.dampRaise + s_.foundation.parts.damp) : b.z - 1e9;
    names.right.push_back({{b.u0 + panel, b.z + (large ? 110 : 190)}, b.name + "（外形は品番の寸法）"});
    if (b.z - pan - ground < 60 || b.z - pan - ground > 1500) return;
    for (double u = b.u0 + 90; u + 30 < right; u += 520) {
      ink.body(box(u - 35, ground, u + 35, ground + 5), Mark::None, {}, 0.25);
      ink.body(box(u - 6, ground + 5, u + 6, b.z - pan - 40), Mark::None, {}, 0.25);
      ink.body(box(u - 25, b.z - pan - 40, u + 25, b.z - pan), Mark::None, {}, 0.35);
      if (u < b.u0 + 100) names.right.push_back({{u + 6, large ? std::max(ground + 60, b.z - pan - 110) : (ground + b.z) / 2}, "支持脚（位置・高さは製造者の施工図）"});
    }
  }

  void arrow(SectionInk& ink, double u, double z0, double z1) {
    if (z1 - z0 < 40) return;
    for (double z = z0; z + 60 < z1; z += 150) {
      ink.line(Pen::Text, {u, z}, {u, z + 45}, 0.18);
      ink.path(Pen::Text, {{u - 3.2, z + 36}, {u, z + 45}, {u + 3.2, z + 36}}, false, 0.18);
    }
  }

  void floor(SectionInk& ink, double right, bool large, Names& names) {
    const auto name = [&](double u, double v, const std::string& t) { if (large) names.right.push_back({{u, v}, t}); };
    if (s_.earthFloor && !s_.floor) {
      const double from = s_.stemAt + s_.foundation.outer.stem / 2 + (s_.foundation.parts.insulationOutside ? 0 : s_.foundation.parts.insulation);
      const double finish = s_.earthFinish.empty() ? 0 : 20, low = s_.earthTop - s_.earthThick;
      ink.breakLine({right, low}, {right, s_.earthTop});
      if (finish > 0) ink.body(box(from, s_.earthTop - finish, right, s_.earthTop), bp::layerMark(s_.earthFinish), {1}, 0.35), name(right - 60, s_.earthTop - finish / 2, "土間の仕上げ：" + s_.earthFinish);
      ink.body(box(from, low, right, s_.earthTop - finish), Mark::Concrete, {1});
      name(right - 90, (low + s_.earthTop) / 2, "土間コンクリート " + figure(s_.earthThick));
      return;
    }
    if (!s_.floor) return;
    // Its layers from the wall's core in: the finish stops at the boards, the boards go under the wall onto the sill.
    double z = s_.floorTop;
    const bool bearing = bearerNeeded();
    ink.breakLine({right, s_.floorUnder}, {right, s_.floorTop});
    for (std::size_t k = 0; k < s_.floorLayers.size(); ++k) {
      const FootLayer& l = s_.floorLayers[k];
      const bool finish = k == 0 && s_.floorLayers.size() > 1;
      const double from = finish ? s_.inner + (large ? 2 : 0) : overSill() ? s_.coreOut : bearing ? s_.coreIn - 45 : s_.sill ? s_.coreIn : s_.inner;
      const Mark m = bp::layerMark(l.name);
      if (finish || (k == 0 && m != Mark::Plywood)) bp::finishFloor(ink, from, right, z, l.thickness, m == Mark::TimberFinish, true);
      else ink.body(box(from, z - l.thickness, right, z), m == Mark::None ? Mark::Plywood : m, {1}, 0.35);
      name(right - 26.0 - 22.0 * static_cast<double>(k), z - l.thickness / 2, (finish && !s_.floorFinish.empty() && l.name == "床の仕上げ" ? "床の仕上げ " + s_.floorFinish
                                                                   : l.name + " " + figure(l.thickness) + (finish && !s_.floorFinish.empty() && !has(s_.floorFinish, l.name.c_str()) ? "（仕上げ：" + s_.floorFinish + "）" : "")));
      z -= l.thickness;
    }
    // What carries them: the joists and girders cut or seen, a bearer on the sill where the boards stand over it.
    const double gap = s_.floorUnder - p_.sillTop;
    for (const FootMember& m : s_.members)
      if (!m.beyond) member(ink, m, right, name);
    if (bearing) {
      ink.body(box(s_.coreIn - 45, p_.sillTop, s_.coreIn, s_.floorUnder), Mark::TimberMinor, {}, 0.35);
      name(s_.coreIn - 14, p_.sillTop + gap * 0.5, "際根太 " + figure(gap) + "×45（標準）");
      bearer_ = true;
    }
    if (s_.floorInsulation > 0) {
      const double from = std::max(s_.sill ? s_.sill->u1 : s_.coreIn, s_.coreIn - (gap > 5 ? 0 : 1e9)), hi = s_.floorInsulationTop, low = hi - s_.floorInsulation;
      const Mark m = bp::layerMark(s_.floorInsulationName) == Mark::None ? Mark::Board : bp::layerMark(s_.floorInsulationName);
      ink.breakLine({right, low}, {right, hi});
      ink.body(box(std::max(from, s_.sill ? s_.sill->u1 : from), low, right, hi), m, {1}, 0.18);
      name(right - 110, (hi + low) / 2, "床の断熱材 " + s_.floorInsulationName);
    }
    for (const FootMember& m : s_.members)
      if (m.beyond) member(ink, m, right, name);
  }
  template <class N>
  void member(SectionInk& ink, const FootMember& m, double right, const N& name) {
    const double u1 = std::min(m.u1, right), u0 = m.u0;
    if (u1 - u0 < 6) return;
    const bool cutOff = m.u1 > right + 1;
    if (m.beyond) {
      bp::beyond(ink, u0, m.z0, u1, m.z1, true);
    } else if (m.along) {
      if (cutOff) ink.breakLine({u1, m.z0}, {u1, m.z1});
      bp::timberAlong(ink, u0, m.z0, u1, m.z1, cutOff ? std::vector<std::size_t>{1} : std::vector<std::size_t>{}, 0.5);
    } else {
      ink.body(box(u0, m.z0, u1, m.z1), m.role == "joist" ? Mark::TimberMinor : Mark::Timber);
    }
    name(u0 + (u1 - u0) * 0.62, m.z0 + (m.z1 - m.z0) * 0.4, m.name + (m.beyond ? "（切り口の向こう）" : ""));
  }

  void foundation(SectionInk& ink, double right, bool large, Names& names) {
    FoundationFigure f = s_.foundation;
    StemPiece& piece = f.outer;
    StemParts& parts = f.parts;
    piece.at = s_.stemAt, piece.left = 0, piece.right = right - s_.stemAt;
    if (s_.sill) parts.sillW = 0, parts.sillD = 0;
    // (the sill here is the model's own, its bolt drawn with it)
    if (s_.sill) parts.bolt.reset();
    if (s_.sill) {
      const FootMember& m = *s_.sill;
      ink.body(box(m.u0, m.z0, m.u1, m.z1), Mark::Timber);
      if (large) names.right.push_back({{m.u1 - 14, m.z0 + (m.z1 - m.z0) * 0.62}, m.name});
    }
    if (parts.packing > 0) {
      ink.body(box(piece.at - piece.stem / 2 + 10, p_.top, piece.at + piece.stem / 2 - 10, p_.sillLow), Mark::Packing, {}, 0.25);
      if (large) names.right.push_back({{piece.at + piece.stem / 2 - 16, (p_.top + p_.sillLow) / 2}, s_.packing + " " + figure(p_.sillLow - p_.top)});
      parts.packing = 0;
    }
    // The finish of the stem's face that shows.
    if (!s_.foundationFinish.empty() && parts.ground && *parts.ground < p_.top - 30) {
      const double face = piece.at - piece.stem / 2 - (parts.insulationOutside ? parts.insulation : 0);
      ink.body(box(face - kFinish, *parts.ground - 40, face, p_.top), bp::layerMark(s_.foundationFinish) == Mark::None ? Mark::Plaster : bp::layerMark(s_.foundationFinish), {}, 0.25);
      if (large) names.left.push_back({{face - kFinish / 2, p_.top - 70}, "基礎の仕上げ：" + s_.foundationFinish});
    }
    std::vector<SectionInk::Name> own;
    const StemBars bars = stemBars(piece, f.rebar, true);
    drawStem(ink, piece, bars, parts, f.rebar, own);
    if (large) {
      names.right.push_back({{piece.at + piece.stem / 2 - 10, p_.top - 90}, "基礎の" + parts.stemName});
      if (parts.insulation > 0) names.right.push_back({{piece.at + (parts.insulationOutside ? -1 : 1) * (piece.stem / 2 + parts.insulation * 0.6), p_.top - 60}, parts.insulationName});
    } else {
      for (SectionInk::Name& n : own)
        if (!n.text.empty()) names.right.push_back(std::move(n));
    }
  }

 public:
  bool bearer() const { return bearer_; }
  bool sunk() const { return sunk_; }
  static constexpr double kFinish = 10;

 private:
  const Document& d_;
  const FootScene& s_;
  Plan p_;
  std::size_t firstOut_ = 0;
  bool bearer_ = false, sunk_ = false;
};
}  // namespace

FootFigure sillFigure(const Document& document, FootScene s) {
  constexpr double scale = 10.0, large = 5.0, twice = scale / large;
  FootFigure out;
  out.scale = scale;
  StemParts& parts = s.foundation.parts;
  // What is laid under the concrete: the usual layers where they are not given (その 42), told by the note.
  parts.layers = groundLayers(document, scale);
  for (GroundLayer& l : parts.layers)
    if (const auto at = l.name.find("未入力"); at != std::string::npos) {
      l.name = l.material == Mark::PlainConcrete ? "捨てコンクリート（標準）" : l.material == Mark::Gravel ? "砕石（標準）" : "防湿シート（標準）";
      if (l.material == Mark::PlainConcrete) l.thickness = 50;
      if (l.material == Mark::Gravel) l.thickness = 100;
      out.standard.push_back(l.material == Mark::PlainConcrete ? "捨てコンクリート" : l.material == Mark::Gravel ? "砕石" : "防湿シート");
    }
  Drawer drawer(document, s);
  const Plan& p = drawer.places();
  const StemPiece& stem = s.foundation.outer;
  const double floorTop = s.floor ? s.floorTop : s.earthFloor ? s.earthTop : s.foot;
  const double laid = layersDepth(parts.layers) + (parts.layers.empty() ? 0 : 10);
  draw::View& view = out.view;
  std::set<int> patterns;

  // ---- the whole, 1:10 ----
  // (a deep foundation takes the wall's height: the whole goes on A3)
  const double depth = floorTop - stem.foot() + laid;
  const double wholeTop = floorTop + std::clamp(1580.0 - depth, 200.0, 350.0), wholeRight = std::max({400.0, s.stemAt + stem.reach() + 220, s.unit ? s.unit->u0 + 330 : 0.0});
  const double low = stem.foot() - laid, reach = std::max(stem.reach(), stem.stem / 2) - s.stemAt;
  Names names;
  {
    SectionInk ink(scale);
    drawer.draw(ink, wholeTop, wholeRight, false, names);
    const double from = -reach - 330;
    StemPiece piece = stem;
    piece.at = s.stemAt, piece.left = 0, piece.right = wholeRight - s.stemAt;
    drawOutside(ink, piece, parts, from, true);
    ink.line(Pen::Grid, {0, low - 30}, {0, wholeTop + 60}, 0.13);
    names.right.push_back({{s.inner - 4, wholeTop - 30}, "外壁（構成は A 部）"});
    if (s.floor) names.right.push_back({{wholeRight - 60, s.floorUnder}, "床（構成は A 部）"});
    ink.names(names.right, wholeRight + 70, 400, wholeTop - 10, low - 40);
    view.items = ink.take();
    patterns.insert(ink.patterns().begin(), ink.patterns().end());
    const auto dim = [&](gp_Pnt2d a, gp_Pnt2d b, gp_Vec2d offset, std::string text = {}) {
      if (a.Distance(b) < 1) return;
      view.dimensions.push_back({a, b, offset, text.empty() ? figure(a.Distance(b)) : std::move(text)});
    };
    const double face = s.stemAt - stem.stem / 2, tier = -reach - 190, tier2 = -reach - 280;
    const auto upright = [&](double u, double a, double b, double at, std::string text = {}) { dim({u, a}, {u, b}, gp_Vec2d(at - u, 0), std::move(text)); };
    if (parts.ground) {
      upright(face, *parts.ground, p.top, tier2, "地上高さ " + figure(p.top - *parts.ground));
      upright(-reach, stem.foot(), *parts.ground, tier2, "根入れ深さ " + figure(*parts.ground - stem.foot()));
    }
    upright(face, stem.base, p.top, tier);
    upright(face, stem.base - stem.thick, stem.base, tier);
    if (stem.mat && stem.ribDepth > 0) upright(-reach, stem.foot(), stem.base - stem.thick, tier);
    upright(face, p.top, floorTop, tier);
    dim({face, low}, {s.stemAt + stem.stem / 2, low}, gp_Vec2d(0, -60));
    if (!stem.mat || stem.ribDepth > 0) dim({s.stemAt - stem.reach(), low}, {s.stemAt + stem.reach(), low}, gp_Vec2d(0, -120));
    dim({s.outer, wholeTop}, {0, wholeTop}, gp_Vec2d(0, 70)), dim({0, wholeTop}, {s.inner, wholeTop}, gp_Vec2d(0, 70));
    // The heights by the GL, their lines short: another drawing stands beside this one.
    const auto level = [&](double z, std::string name) {
      const double u = tier2 - 130;
      if (parts.ground && std::abs(z - *parts.ground) > 0.5) name += " GL" + std::string(z > *parts.ground ? "+" : "-") + figure(std::abs(z - *parts.ground));
      Item line, mark, text;
      line.pen = mark.pen = Pen::Level;
      line.points = {{u, z}, {tier2 - 25, z}};
      mark.kind = Item::Kind::Polyline, mark.closed = true;
      mark.points = {{u + 20, z}, {u + 10, z + 17}, {u + 30, z + 17}};
      text.kind = Item::Kind::Text, text.pen = Pen::Text, text.text = name, text.height = 2.5, text.hAlign = 2, text.vAlign = 1;
      text.points = {{u - 6, z}};
      view.items.push_back(line), view.items.push_back(mark), view.items.push_back(text);
    };
    if (parts.ground) level(*parts.ground, "GL");
    level(p.top, "基礎天端");
    if (!s.level.empty()) level(s.levelZ, s.level);
  }

  // ---- the wall's foot, 1:5 ----
  const double u0 = std::min(p.drip.tip, s.outer) - 30, u1 = std::max(s.inner + 150, s.stemAt + stem.stem / 2 + std::max(60.0, parts.insulation + 25)) + (s.unit ? std::clamp(s.unit->u0 - s.inner, 0.0, 150.0) : 0.0), z0 = p.top - 150, z1 = floorTop + 300;
  Names near;
  SectionInk ink(large);
  ink.frame(u0, z0, u1 + 8, z1 + 8);
  ink.breakLine({s.stemAt - stem.stem / 2, z0 + 0.5}, {s.stemAt + stem.stem / 2, z0 + 0.5});
  drawer.draw(ink, z1, u1, true, near);
  ink.line(Pen::Grid, {0, z0}, {0, z1 + 8}, 0.13);
  const double namesLeft = u0 - 55, namesRight = u1 + 62;
  ink.names(near.right, namesRight, 235, z1, z0, false);
  ink.names(near.left, namesLeft, 210, z1, z0, true);
  // Small sizes beside the drip.
  closeDimension(ink, {p.finishOut - 16, p.shelfOut}, {p.finishOut - 16, p.finishLow}, {u0 - 6, (p.shelfOut + p.finishLow) / 2 + 3}, "あき 10〜15", 2);
  // The 水切り's drop stands off the foundation's face for the water to fall free (国総研資料 第779号).
  {
    const double face = s.stemAt - stem.stem / 2 - (parts.insulationOutside ? parts.insulation : 0) - (s.foundationFinish.empty() ? 0 : Drawer::kFinish), z = p.drip.low - 14;
    closeDimension(ink, {p.drip.tip, z}, {face, z}, {p.drip.tip - 6, z}, "出 12 以上", 2);
  }
  std::vector<Item> items = ink.take();
  patterns.insert(ink.patterns().begin(), ink.patterns().end());
  std::vector<draw::DimensionMark> dims;
  const auto dim = [&](gp_Pnt2d a, gp_Pnt2d b, gp_Vec2d offset, std::string text = {}) {
    if (a.Distance(b) < 1) return;
    dims.push_back({a, b, offset, text.empty() ? figure(a.Distance(b)) : std::move(text)});
  };
  // The wall's layers across, over it.
  if (s.layered) {
    const double at = 40;
    double u = s.coreOut;
    std::vector<double> edges{s.coreOut, s.coreIn};
    for (const FootLayer& l : s.outside) u -= l.thickness, edges.insert(edges.begin(), u);
    u = s.coreIn;
    for (const FootLayer& l : s.inside) u += l.thickness, edges.push_back(u);
    for (std::size_t k = 0; k + 1 < edges.size(); ++k) dim({edges[k], z1}, {edges[k + 1], z1}, gp_Vec2d(0, at));
    dim({s.outer, z1}, {s.inner, z1}, gp_Vec2d(0, at + 45));
  }

  // The heights at its right: the floor's layers, the sill, what is under it.
  {
    std::vector<double> edges{p.top, p.sillLow, p.sillTop};
    if (s.floor) {
      edges.push_back(s.floorUnder);
      double z = s.floorTop;
      for (const FootLayer& l : s.floorLayers) edges.push_back(z), z -= l.thickness;
    } else if (s.earthFloor) {
      edges.push_back(s.earthTop);
    }
    std::sort(edges.begin(), edges.end());
    edges.erase(std::unique(edges.begin(), edges.end(), [](double a, double b) { return std::abs(a - b) < 0.6; }), edges.end());
    for (std::size_t k = 0; k + 1 < edges.size(); ++k) dim({u1, edges[k]}, {u1, edges[k + 1]}, gp_Vec2d(22, 0));
  }

  // Beside the whole, its middle level with the whole's; everything twice as large in the drawing's own mm.
  const double nameWidth = 42;  // paper mm, each side
  const double startU = wholeRight + 70 + 400 + 30;          // where the second drawing's left names begin
  const double du = startU + nameWidth * scale - namesLeft * twice, dv = (wholeTop + low) / 2 - (z0 + z1) / 2 * twice;
  const auto put = [&](gp_Pnt2d& q) { q.SetCoord(q.X() * twice + du, q.Y() * twice + dv); };
  for (Item& i : items) {
    for (gp_Pnt2d& q : i.points) put(q);
    for (auto& h : i.holes)
      for (gp_Pnt2d& q : h) put(q);
    put(i.centre), put(i.labelAnchor);
    i.radius *= twice;
    view.items.push_back(std::move(i));
  }
  for (draw::DimensionMark& m : dims) {
    put(m.a), put(m.b);
    m.offset *= twice;
    view.dimensions.push_back(std::move(m));
  }
  const auto words = [&](double u, double v, const std::string& text, double height) {
    Item t;
    t.kind = Item::Kind::Text;
    t.pen = Pen::Text;
    t.points = {{u, v}};
    t.text = text, t.height = height, t.vAlign = 1;
    view.items.push_back(std::move(t));
  };
  // The part that is drawn large, marked on the whole.
  {
    Item ring;
    ring.kind = Item::Kind::Polyline;
    ring.pen = Pen::Text;
    ring.closed = true;
    ring.width = 0.25;
    ring.dash = 1;
    ring.points = box(u0, z0, u1, z1);
    view.items.push_back(std::move(ring));
    words(u0 - 105, z1 - 24, "A 部", 3.0);
  }
  const double foot = std::min(low - 195, z0 * twice + dv - 120);
  words(-reach - 330, foot, "全体　1:10", 3.5);
  words(startU, foot, s.unit ? "A 部（土台水切り・ユニットバスの際）　1:5" : "A 部（土台水切り・床の端）　1:5", 3.5);
  view.hatchPatterns = patterns;
  if (drawer.bearer()) out.standard.push_back("際根太");
  if (drawer.sunk()) out.standard.push_back("アンカーボルトの座掘り");
  view.secondScale = large;
  double a0 = 1e300, b0 = 1e300, a1 = -1e300, b1 = -1e300;
  for (const Item& i : view.items)
    for (const gp_Pnt2d& q : i.points) a0 = std::min(a0, q.X()), b0 = std::min(b0, q.Y()), a1 = std::max(a1, q.X()), b1 = std::max(b1, q.Y());
  view.minU = a0, view.minV = b0, view.maxU = a1, view.maxV = b1;
  view.spec.kind = draw::ViewKind::Section;
  view.spec.paperScale = scale;
  return out;
}
}  // namespace sbr::doc::detail
