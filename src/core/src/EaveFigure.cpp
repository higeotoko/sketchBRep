// Lane partshape1: EaveFigure.h.
#include "EaveFigure.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "BuildingParts.h"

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
// The room a line of words takes on the paper (mm): a letter of one byte a little over half as wide as a full one.
double wordsWidth(const std::string& s, double height) {
  double w = 0;
  for (const unsigned char c : s) w += (c & 0xC0) == 0x80 ? 0.0 : c < 0x80 ? 0.62 : 1.0;
  return w * height;
}
Loop box(double u0, double z0, double u1, double z1) { return {{u0, z0}, {u1, z0}, {u1, z1}, {u0, z1}}; }
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
bool isTimberLayer(const std::string& n) { return has(n, "垂木") && !has(n, "通気垂木"); }
Mark insulationMark(const std::string& name) { return bp::layerMark(name) == Mark::None ? Mark::Fibre : bp::layerMark(name); }

enum class Part { Whole, Edge, Top };

class Drawer {
 public:
  explicit Drawer(const EaveScene& s) : s_(s), c_(1 / std::sqrt(1 + (s.verge ? s.fall * s.fall : s.slope * s.slope))) { plan(); }

  double carried() const { return s_.verge && s_.run ? s_.run->z0 : z(s_.edge, boardsLow - s_.timberDepth); }  // けらば: the lowest of what carries the boards
  double z(double u, double h) const { return s_.under + s_.slope * u + h / c_; }  // h off the roof's underside
  double boardsLow = 0, boardsTop = 0;         // off the underside
  double fasciaOut = 0, fasciaIn = 0, fasciaLow = 0, fasciaTop = 0;
  double soffit = 0;                           // its face
  bool level = false;                          // there is a level soffit
  double wallTop = 0;                          // the finish goes up to here
  double beamLow = 0, beamTop = 0, beamOut = 0, beamIn = 0;
  double gutterOut = 0, gutterLow = 0;
  bool blocked = false;                        // a 面戸 is drawn
  double covering = 25;                        // its upper face off the boards'

  void draw(SectionInk& ink, double low, double right, Part part, std::vector<SectionInk::Name>& left, std::vector<SectionInk::Name>& names) {
    const auto edgeLeft = [&](const gp_Pnt2d& p, const std::string& t) { if (part == Part::Edge) left.push_back({p, t}); };
    const auto edgeName = [&](const gp_Pnt2d& p, const std::string& t) { if (part == Part::Edge) names.push_back({p, t}); };
    const auto topLeft = [&](const gp_Pnt2d& p, const std::string& t) { if (part == Part::Top) left.push_back({p, t}); };
    const auto topName = [&](const gp_Pnt2d& p, const std::string& t) { if (part == Part::Top) names.push_back({p, t}); };
    const auto whole = [&](const gp_Pnt2d& p, const std::string& t) { if (part == Part::Whole) names.push_back({p, t}); };
    // Everything goes on past the right: its break lines first, then nothing shows past them.
    const double past = right + 700;
    const auto slab = [&](double u0, double h0, double h1, Mark mark, double width) { ink.body({{u0, z(u0, h0)}, {past, z(past, h0)}, {past, z(past, h1)}, {u0, z(u0, h1)}}, mark, {}, width); };
    const double insulated = s_.roofInsulation > 0 && part != Part::Edge ? (s_.ventLayer ? boardsLow : boardsLow - 30) - s_.roofInsulation - (s_.slopedCeiling ? s_.ceilingThick : 0) : 0;
    ink.breakLine({right, s_.verge ? std::min(carried(), z(right, insulated)) : z(right, std::min({0.0, boardsLow - s_.timberDepth, insulated}))}, {right, z(right, boardsTop + 25)});
    if (part != Part::Edge) {
      if (s_.ceiling) ink.breakLine({right, *s_.ceiling}, {right, ceilingTop()});
      for (const FootMember& m : s_.members)
        if (m.u1 > right + 1 && m.u0 < right - 20) ink.breakLine({right, m.z0}, {right, m.z1});
    } else if (level) {
      ink.breakLine({right, soffit}, {right, soffit + 12});
    }
    ink.hide(box(right, -1e6, right + 5000, 1e6));
    if (part == Part::Top) {
      const double from = s_.outer - 146;
      ink.breakLine({from, s_.verge ? carried() : z(from, std::min(0.0, boardsLow - s_.timberDepth))}, {from, z(from, boardsTop + 25)});
      if (level) ink.breakLine({from, soffit}, {from, soffit + 12});
      ink.hide(box(from - 5000, -1e6, from, 1e6));
    }
    // ---- the edge: the gutter, the flashing, the covering ----
    if (!s_.verge) {
    const bp::GutterPlaces g = bp::gutter(ink, fasciaOut, gutterTop_, s_.gutterWidth.value_or(105), s_.gutterHeight.value_or(60), s_.gutterHalf);
    edgeLeft(g.trough, s_.gutterName.empty() ? std::string("軒樋") : "軒樋：" + s_.gutterName);
    edgeLeft(g.holder, "受金具");
    }
    bp::RoofLine boards{{boardsEnd_, z(boardsEnd_, boardsTop)}, s_.slope};
    const gp_Pnt2d drip = s_.verge ? bp::vergeFlashing(ink, boardsEnd_, boards.tip.Y() + 1.5, 14, dripDrop_) : bp::eaveFlashing(ink, boards, 14, dripDrop_);
    edgeLeft(drip, s_.verge ? "けらば水切り" : "軒先水切り（下葺き材の下に入れる）");
    // The underlay runs over the flashing.
    double over = 1.5;
    const double namedAt = part == Part::Edge ? s_.edge + 150 : part == Part::Top ? s_.coreOut - 30 : s_.edge * 0.4;
    std::string roofing = s_.roof.empty() ? std::string("屋根材") : s_.roof.front().name;
    const double t = s_.roof.empty() ? 5 : s_.roof.front().thickness;
    const bp::Roofing kind = bp::roofingOf(roofing);
    double battens = 0;
    for (const FootLayer& l : s_.roof)
      if (has(l.name, "瓦桟")) battens = l.thickness;
    bp::RoofLine lay{{boardsEnd_ - 10, z(boardsEnd_ - 10, boardsTop + over)}, s_.slope};
    if (kind == bp::Roofing::StandingSeam || kind == bp::Roofing::Horizontal) lay.tip = {boardsEnd_ - 16, z(boardsEnd_ - 16, boardsTop + over)};
    if (kind == bp::Roofing::Slate) lay.tip = {boardsEnd_ - 24, z(boardsEnd_ - 24, boardsTop + over)};
    if (kind == bp::Roofing::Tile) lay.tip = {boardsEnd_ - 60, z(boardsEnd_ - 60, boardsTop + over)};
    const bp::RoofingPlaces r = s_.verge ? bp::roofingAcross(ink, boardsEnd_ + 2, boards.tip.Y() + over + 1, kind, t, past, namedAt) : bp::roofing(ink, lay, kind, t, past, namedAt);
    covering = r.thick + over;
    edgeName(r.top, roofing + (t >= 1 && kind != bp::Roofing::Tile ? " " + figure(t) : t > 0.05 && t < 1 ? " " + figure(t) : ""));
    if (battens > 0) edgeName({namedAt - 60, z(namedAt - 60, boardsTop + over + 5)}, "瓦桟木");
    ink.path(Pen::Cut, {{boardsEnd_ + 8, z(boardsEnd_ + 8, boardsTop + 1.2)}, {past, z(past, boardsTop + 1.2)}}, false, 0.4);
    edgeName({namedAt + 26, z(namedAt + 26, boardsTop + 1.2)}, "下葺き材（ルーフィング）");
    // ---- the boards; at the edge the 広小舞 ----
    double h = boardsTop;
    for (const FootLayer& l : s_.roof) {
      if (&l == &s_.roof.front() || has(l.name, "下葺") || has(l.name, "ルーフィング") || has(l.name, "瓦桟") || isTimberLayer(l.name)) continue;
      const double lowH = h - l.thickness;
      if (bp::isCavity(l.name)) {
        // (its battens run up the slope: seen past the cut)
        ink.line(Pen::Visible, {s_.edge, z(s_.edge, (h + lowH) / 2)}, {past, z(past, (h + lowH) / 2)}, 0.09);
        slab(s_.edge, lowH, h, Mark::None, 0.18);
        edgeName({namedAt + 70, z(namedAt + 70, lowH + l.thickness * 0.4)}, l.name + " " + figure(l.thickness));
      } else {
        const Mark m = bp::layerMark(l.name);
        double from = boardsEnd_;
        if (has(l.name, "野地")) {
          const double end = boardsEnd_ + 105;
          ink.body({{boardsEnd_, z(boardsEnd_, lowH)}, {end, z(end, lowH)}, {end, z(end, h)}, {boardsEnd_, z(boardsEnd_, h)}}, Mark::TimberFinish, {}, 0.35);
          edgeName({boardsEnd_ + 74, z(boardsEnd_ + 74, (h + lowH) / 2)}, s_.verge ? "登り淀" : "広小舞");
          from = end;
        }
        slab(from, lowH, h, m == Mark::None ? Mark::Plywood : m, 0.35);
        edgeName({namedAt + 50, z(namedAt + 50, (h + lowH) / 2)}, l.name + " " + figure(l.thickness));
      }
      h = lowH;
    }
    // ---- the fascia ----
    {
      const double cap = z(fasciaIn, boardsLow), capOut = z(fasciaOut, boardsLow);
      const bool bevel = fasciaTop > capOut - 1;
      if (s_.fascia && !bevelled_) {
        ink.body(box(fasciaOut, fasciaLow, fasciaIn, fasciaTop), Mark::TimberFinish);
      } else {
        const double mid = fasciaIn - 24;  // the backing and the board on it
        if (!s_.fascia) ink.body({{fasciaOut, fasciaLow}, {mid, fasciaLow}, {mid, z(mid, boardsLow)}, {fasciaOut, capOut}}, Mark::None, {}, 0.35);
        const double a = s_.fascia ? fasciaOut : mid;
        ink.body({{a, fasciaLow + (s_.fascia ? 0 : 8)}, {fasciaIn, fasciaLow + (s_.fascia ? 0 : 8)}, {fasciaIn, cap}, {a, z(a, boardsLow)}}, s_.fascia ? Mark::TimberFinish : Mark::TimberMinor, {}, 0.35);
        if (!s_.fascia) edgeName({fasciaIn - 8, fasciaLow + 26}, s_.verge ? "破風板の下地" : "鼻隠しの下地");
      }
      (void)bevel;
      edgeLeft({fasciaOut, fasciaLow + 10}, s_.fascia ? s_.fascia->name : (s_.verge ? std::string("破風板") : std::string("鼻隠し")) + (s_.fasciaName.empty() ? std::string() : "：" + s_.fasciaName));
    }
    // ---- the soffit ----
    const double finish = s_.outer;
    if (level) {
      constexpr double vent = 70, trim = 8;
      const double thick = 12, from = fasciaIn, to = finish - 1;
      const gp_Pnt2d v = bp::soffitVent(ink, to - trim - vent, to - trim, soffit, thick);
      topLeft(v, "軒裏換気材（防虫網付き）");
      ink.path(Pen::Cut, {{to, soffit + 16}, {to, soffit - 3}, {to - trim - 6, soffit - 3}}, false, 0.35);
      topLeft({to - 4, soffit - 3}, "見切縁");
      bp::board(ink, from, soffit, to - trim - vent + 8, soffit + thick);
      const std::string words = s_.soffit.empty() ? std::string("軒天") : has(s_.soffit, "軒天") ? s_.soffit : "軒天：" + s_.soffit;
      edgeName({s_.edge + 170, soffit}, words);
      // 野縁: one on the fascia's backing, one each side of the vent, between them at 455 or less.
      const double b0 = from + 1, b1 = to - trim - vent - 52;
      const int n = std::max(1, static_cast<int>(std::ceil((b1 - b0) / 455.0)));
      for (int k = 0; k <= n; ++k) {
        const double u = b0 + (b1 - b0) * k / n;
        if (s_.verge || z(u, boardsLow - s_.timberDepth) > soffit + thick + 38 || k == 0) ink.body(box(u, soffit + thick, u + 40, soffit + thick + (s_.verge ? carried() - soffit - thick : k == 0 ? std::min(38.0, std::max(12.0, z(u, boardsLow - s_.timberDepth) - soffit - thick)) : 38)), Mark::TimberMinor, {}, 0.3);
      }
      topLeft({b1 + 12, soffit + thick + 30}, "野縁");
    }
    if (s_.verge) {
      // What runs out past the wall and the 垂木 on it.
      if (s_.run) {
        bp::timberAlong(ink, fasciaIn, s_.run->z0, past, s_.run->z1, {}, 0.5);
        edgeName({s_.edge + 110, (s_.run->z0 + s_.run->z1) / 2}, s_.run->name + "（けらばまで出す）");
        topName({beamIn + 60, (s_.run->z0 + s_.run->z1) / 2}, s_.run->name);
        whole({right - 60, (s_.run->z0 + s_.run->z1) / 2}, s_.run->name);
      }
      for (const double u : s_.rafters) {
        const double w = s_.rafterWidth / 2, a = z(u, boardsLow - s_.timberDepth);
        if (u + w < fasciaIn + 1) continue;
        ink.body(box(std::max(u - w, fasciaIn), s_.run ? std::max(a, s_.run->z1) : a, u + w, z(u, boardsLow)), s_.rafterWidth >= 90 ? Mark::Timber : Mark::TimberMinor);
        const gp_Pnt2d p(u + w - 8, z(u, boardsLow - s_.timberDepth * 0.4));
        if (u < s_.edge + 240) edgeName(p, s_.timberName);
        else if (u > beamOut - 100 && u < right - 20) topName(p, s_.timberName), whole(p, s_.timberName);
      }
    }
    // ---- the 桁 and the 面戸 on it ----
    if (s_.beam) {
      ink.body(box(beamOut, beamLow, beamIn, beamTop), Mark::Timber);
      whole({beamIn - 15, beamLow + (beamTop - beamLow) * 0.35}, s_.beam->name), topName({beamIn - 15, beamLow + (beamTop - beamLow) * 0.45}, s_.beam->name);
      const double air = s_.ventLayer ? 0 : 30, u0 = beamOut + 2, u1 = u0 + 24;
      const double a = z(u0, boardsLow - air), b = z(u1, boardsLow - air);
      if (a > beamTop + 5) {
        blocked = true;
        ink.body({{u0, std::max(beamTop, z(u0, boardsLow - s_.timberDepth))}, {u1, std::max(beamTop, z(u1, boardsLow - s_.timberDepth))}, {u1, b}, {u0, a}}, Mark::TimberMinor, {}, 0.35);
        topLeft({u0 + 6, (a + std::max(beamTop, z(u0, boardsLow - s_.timberDepth))) / 2}, air > 0 ? "面戸板（上に通気の隙間）" : "面戸板");
      }
    }
    // ---- the wall ----
    wall(ink, low, part, left, names);
    // ---- the roof's insulation, over the 桁 and in ----
    if (s_.roofInsulation > 0) {
      const double top = s_.ventLayer ? boardsLow : boardsLow - 30, bottom = top - s_.roofInsulation, from = beamOut + 26;
      slab(from, bottom, top, insulationMark(s_.roofInsulationName), 0.18);
      const auto shows = [&](double u) { return s_.verge && s_.run && bottom < boardsLow ? std::min(z(u, (top + bottom) / 2), (s_.run->z0 + z(u, bottom)) / 2) : z(u, (top + bottom) / 2); };  // (under the 母屋)
      topName({beamIn + 60, shows(beamIn + 60)}, "屋根の断熱材 " + s_.roofInsulationName);
      if (s_.slopedCeiling) slab(s_.inner, bottom - s_.ceilingThick, bottom, Mark::None, 0.35), whole({right - 50, z(right - 50, bottom - s_.ceilingThick)}, "勾配天井" + (s_.ceilingName.empty() ? std::string() : "：" + s_.ceilingName));
      if (!s_.ventLayer) topName({beamIn + 30, z(beamIn + 30, boardsLow - 14)}, "通気層（屋根の通り道）");
      whole({right - 90, shows(right - 90)}, "屋根の断熱材");
    }
    // ---- the rafter past the cut ----
    if (s_.verge) {
      whole({right - 60, z(right - 60, boardsTop + 3)}, "屋根（構成は A 部）");
    } else {
      const double a = boardsLow - s_.timberDepth;
      const double u0 = s_.edge;
      for (int k = 1; k <= 3; ++k) {
        const double y = a + s_.timberDepth * k / 4.0 + (k % 2 ? 2 : -2);
        ink.line(Pen::Visible, {u0, z(u0, y)}, {past, z(past, y)}, 0.09);
      }
      // (let in where it sits on the 桁: the 桁 is drawn in front)
      slab(u0, a, boardsLow, Mark::None, 0.3);
      edgeName({namedAt + 20, z(namedAt + 20, a + s_.timberDepth * 0.4)}, s_.timberName);
      if (s_.roofInsulation <= 0) whole({right - 130, z(right - 130, a + s_.timberDepth * 0.4)}, s_.timberName);
      if (s_.roofInsulation <= 0) topName({beamIn + 70, z(beamIn + 70, a + s_.timberDepth * 0.4)}, s_.timberName);
      whole({right - 60, z(right - 60, boardsTop + 3)}, "屋根（構成は A 部）");
    }
    if (part == Part::Edge) return;
    room(ink, right, part, names);
    for (const FootMember& m : s_.members) {
      const bool on = m.u1 > right + 1;
      const double u1 = on ? past : m.u1, u0 = std::max(m.u0, beamIn);
      if (std::min(u1, right) - u0 < 20) continue;
      if (m.along || m.beyond) bp::timberAlong(ink, u0, m.z0, u1, m.z1, {}, m.beyond ? 0.18 : 0.4);
      else ink.body(box(u0, m.z0, u1, m.z1), Mark::Timber);
      whole({u0 + (std::min(u1, right) - u0) * 0.7, m.z0 + (m.z1 - m.z0) * 0.4}, m.name + (m.beyond ? "（切り口の向こう）" : ""));
    }
  }

 private:
  void plan() {
    double sum = 0;
    for (const FootLayer& l : s_.roof) sum += l.thickness;
    double above = 0;
    for (const FootLayer& l : s_.roof) {
      if (&l == &s_.roof.front() || has(l.name, "下葺") || has(l.name, "ルーフィング") || has(l.name, "瓦桟")) {
        above += l.thickness;
        continue;
      }
      break;
    }
    boardsTop = sum - above;
    boardsLow = 0;
    for (const FootLayer& l : s_.roof)
      if (isTimberLayer(l.name)) boardsLow = l.thickness;
    if (sum <= 0) boardsTop = 12;
    const double a = boardsLow - s_.timberDepth;
    fasciaIn = s_.edge;
    if (s_.fascia) {
      fasciaOut = s_.fascia->u0, fasciaIn = s_.fascia->u1, fasciaLow = s_.fascia->z0, fasciaTop = s_.fascia->z1;
      bevelled_ = std::abs(fasciaTop - z(fasciaIn, boardsLow)) < 4;
    } else {
      fasciaOut = fasciaIn - 39, fasciaLow = s_.verge ? carried() - 64 : std::min(z(s_.edge, a) - 26, z(s_.edge, boardsLow) - 120), fasciaTop = z(fasciaIn, boardsLow);
      bevelled_ = true;
    }
    boardsEnd_ = bevelled_ || fasciaTop < z(fasciaOut, boardsLow) + 1 ? fasciaOut : fasciaIn;
    dripDrop_ = boardsTop - boardsLow + 22;
    if (boardsEnd_ == fasciaIn) dripDrop_ = std::max(dripDrop_, boardsTop - boardsLow + 30);
    gutterTop_ = z(boardsEnd_ - 14, boardsTop) - dripDrop_ + 6;
    gutterOut = fasciaOut - 14 - s_.gutterWidth.value_or(105) - 10;
    gutterLow = gutterTop_ - s_.gutterHeight.value_or(60) - 6;
    beamOut = s_.beam ? s_.beam->u0 : s_.coreOut, beamIn = s_.beam ? s_.beam->u1 : s_.coreIn;
    beamTop = s_.beam ? s_.beam->z1 : z(0, a), beamLow = s_.beam ? s_.beam->z0 : beamTop;
    if (s_.verge) beamTop = z(0, a), beamLow = carried();
    if (s_.verge) gutterOut = fasciaOut - 20, gutterLow = fasciaLow;
    soffit = fasciaLow + 14;
    level = s_.outer - fasciaIn > 160 && !has(s_.soffit, "現し") && !has(s_.soffit, "あらわし") && !has(s_.soffit, "露し") && soffit < (s_.verge ? carried() : z(s_.outer, a)) - 14;
    wallTop = level ? soffit : s_.verge ? carried() : z(s_.outer, a);
  }

  void wall(SectionInk& ink, double low, Part part, std::vector<SectionInk::Name>& left, std::vector<SectionInk::Name>& names) {
    const auto topLeft = [&](double u, double v, const std::string& t) { if (part == Part::Top) left.push_back({{u, v}, t}); };
    const auto topName = [&](double u, double v, const std::string& t) { if (part == Part::Top) names.push_back({{u, v}, t}); };
    ink.breakLine({s_.outer, low}, {s_.inner, low});
    ink.hide(box(s_.outer - 20, low - 80, s_.inner + 20, low));
    if (part == Part::Whole) names.push_back({{s_.inner - 4, low + 60}, "外壁（構成は B 部）"});
    const double under = z(s_.outer, boardsLow - s_.timberDepth);
    if (!s_.layered) {
      ink.body(box(s_.outer, low, s_.inner, std::min(wallTop, beamLow)), Mark::None, {0});
      topLeft(s_.outer + 6, wallTop - 60, "外壁：構成 未入力（厚さ " + figure(s_.inner - s_.outer) + "）");
      return;
    }
    std::vector<std::pair<double, double>> at;
    double u = s_.coreOut;
    for (const FootLayer& l : s_.outside) at.push_back({u, u - l.thickness}), u -= l.thickness;
    std::size_t first = 0;
    double on = s_.coreOut;
    if (s_.outside.size() > 1 && !bp::isCavity(s_.outside[0].name) && !bp::isSiding(s_.outside[0].name)) first = 1, on = at[0].second;
    on = std::min(on, beamOut);
    // The sheet, up to the 桁's top; the air goes out over it into the roof.
    const double sheetTop = std::min(beamTop - 6, z(on, boardsLow - s_.timberDepth) - 4);
    if (!s_.outside.empty()) {
      bp::wallSheet(ink, on - 1, low, sheetTop, -1, {});
      topLeft(on - 1, s_.verge && s_.run ? std::min(sheetTop - 40, s_.run->z0 - 8) : sheetTop - 40, s_.verge ? "透湿防水シート（軒天から 100 以上立ち上げる）" : "透湿防水シート（桁の上端まで）");
    }
    const double yBase = std::max(low + 24, wallTop - 90);
    for (std::size_t k = s_.outside.size(); k-- > first;) {
      const FootLayer& l = s_.outside[k];
      const auto [in, out] = at[k];
      const std::string words = l.name + " " + figure(l.thickness);
      if (bp::isSiding(l.name)) {
        bp::Siding board;
        board.inner = in, board.thick = l.thickness, board.z0 = low - 40, board.z1 = wallTop - 2, board.width = 1e6, board.clips = l.thickness >= 15, board.starter = false;
        bp::siding(ink, board);
        topLeft(out + 4, yBase, words);
      } else if (bp::isCavity(l.name)) {
        const double up = std::min(level ? soffit + 60 : 1e300, z(out, boardsLow - s_.timberDepth) - 12);
        if (part != Part::Whole) {
          const double c = (in + out) / 2, end = level ? up + 45 : up;
          for (double v = low + 10; v + 40 < end; v += 90) {
            ink.line(Pen::Text, {c, v}, {c, v + 34}, 0.18);
            ink.path(Pen::Text, {{c - 3, v + 26}, {c, v + 34}, {c + 3, v + 26}}, false, 0.18);
          }
        }
        bp::beyond(ink, out + 0.3, low, in - 1.5, up, true);
        topLeft((in + out) / 2, yBase + 30, words);
      } else {
        ink.body(box(out, low, in - (k == first ? 1.5 : 0), k + 1 == s_.outside.size() ? wallTop : std::min(sheetTop, under)), bp::layerMark(l.name), {0}, 0.35);
        topLeft((in + out) / 2, yBase + 15 * static_cast<double>(k), words);
      }
    }
    if (first == 1) {
      // (a 桁 farther out than the columns stops the sheet under it)
      const double up = beamOut < s_.coreOut - 0.6 ? beamLow : sheetTop;
      ink.body(box(at[0].second, low, at[0].first, up), bp::layerMark(s_.outside[0].name), {0}, 0.35);
      topLeft((at[0].first + at[0].second) / 2, std::min(yBase - 24, up - 30), s_.outside[0].name + " " + figure(s_.outside[0].thickness));
    }
    // Inside: the boards on the 桁 when their faces are in one plane, else up to it.
    double v = s_.coreIn;
    const bool film = s_.insulation > 0;
    const double up = s_.verge || beamIn > s_.coreIn + 1 ? beamLow : beamLow + 40;
    if (film) ink.line(Pen::Visible, {v + 0.8, low}, {v + 0.8, up}, 0.25), topName(v + 0.8, beamLow - 26, "防湿フィルム（室内側）");
    for (std::size_t k = 0; k < s_.inside.size(); ++k) {
      const FootLayer& l = s_.inside[k];
      if (bp::isCavity(l.name)) bp::beyond(ink, v, low, v + l.thickness, up, true);
      else bp::board(ink, v + (k == 0 && film ? 1.6 : 0), low, v + l.thickness, up, {0});
      topName(v + l.thickness * 0.6, beamLow - 60 - 22.0 * static_cast<double>(k), l.name + " " + figure(l.thickness) + (k + 1 == s_.inside.size() && !s_.wallFinish.empty() ? "（仕上げ：" + s_.wallFinish + "）" : ""));
      v += l.thickness;
    }
    if (film) {
      const double thick = std::min(s_.insulation, s_.coreIn - s_.coreOut);
      ink.body(box(s_.coreIn - thick, low, s_.coreIn, beamLow), insulationMark(s_.insulationName), {0}, 0.18);
      topName(s_.coreIn - thick * 0.4, beamLow - 100, "断熱材 " + s_.insulationName + "（柱・間柱 " + figure(s_.coreIn - s_.coreOut) + " の間）");
    }
  }

  void room(SectionInk& ink, double right, Part part, std::vector<SectionInk::Name>& names) {
    if (!s_.ceiling) return;
    const double c = *s_.ceiling, t = s_.ceilingThick;
    bp::board(ink, s_.inner, c, right + 700, c + t);
    for (double u = s_.inner; u + 40 < right; u += u < s_.inner + 1 ? 300 : 455) ink.body(box(u, c + t, u + 40, c + t + 40), Mark::TimberMinor, {}, 0.3);
    if (s_.ceilingInsulation > 0) {
      const double lo = std::max(s_.ceilingInsulationLow, c + t), hi = ceilingTop(), from = lo > beamTop - 5 ? beamOut + 30 : s_.coreIn;
      ink.body(box(from, lo, right + 700, hi), insulationMark(s_.ceilingInsulationName), {}, 0.18);
      if (part == Part::Whole) names.push_back({{right - 60, (lo + hi) / 2}, "天井の断熱材 " + s_.ceilingInsulationName});
    }
    if (part == Part::Whole) names.push_back({{right - 40, c}, "天井" + (s_.ceilingName.empty() ? std::string() : "：" + s_.ceilingName)});
    if (part == Part::Whole) names.push_back({{s_.inner + 20, c + t + 30}, "野縁"});
  }

  double ceilingTop() const { return s_.ceilingInsulation > 0 ? std::max(s_.ceilingInsulationLow, *s_.ceiling + s_.ceilingThick) + s_.ceilingInsulation : *s_.ceiling + s_.ceilingThick; }

  const EaveScene& s_;
  double c_;
  double boardsEnd_ = 0, dripDrop_ = 40, gutterTop_ = 0;
  bool bevelled_ = true;
};
}  // namespace

FootFigure eaveFigure(const EaveScene& s) {
  constexpr double scale = 10.0, large = 5.0, twice = scale / large;
  FootFigure out;
  out.scale = scale;
  Drawer d(s);
  draw::View& view = out.view;
  std::set<int> patterns;
  std::vector<SectionInk::Name> left, names;
  const auto dimTo = [](std::vector<draw::DimensionMark>& to, gp_Pnt2d a, gp_Pnt2d b, gp_Vec2d offset, std::string text = {}) {
    if (a.Distance(b) < 1) return;
    to.push_back({a, b, offset, text.empty() ? figure(a.Distance(b)) : std::move(text)});
  };

  // ---- the whole, 1:10 ----
  const double right = std::max(s.inner + 160, std::min(s.timberDepth > 150 ? 320.0 : 420.0, 1080 + s.edge));
  double low = std::min(d.soffit, d.beamLow) - (s.timberDepth > 150 ? 115 : 160);
  if (s.ceiling && *s.ceiling > d.beamLow - 620) low = std::min(low, *s.ceiling - 100);
  low = std::max(low, std::min(d.soffit, d.beamLow) - 640);
  const double top = d.z(right, d.boardsTop + 45);
  {
    SectionInk ink(scale);
    ink.frame(d.gutterOut - 20, low - 22, right + 22, top + 60);
    d.draw(ink, low, right, Part::Whole, left, names);
    ink.line(Pen::Grid, {0, low - 20}, {0, top}, 0.13);
    // The slope's triangle over the roof.
    if (!s.verge) {
    const double run = 120, u = right - run - 90, v = d.z(u + run, d.boardsTop) + 65;
    ink.path(Pen::Text, {{u, v}, {u + run, v}, {u + run, v + run * s.slope}}, true, 0.18);
    ink.words({u + run / 2, v - 18}, "10", 1), ink.words({u + run + 12, v + run * s.slope / 2}, figure(s.slope * 10));
    }
    ink.names(names, right + 60, 400, top - 20, low);
    view.items = ink.take();
    patterns.insert(ink.patterns().begin(), ink.patterns().end());
    auto& dims = view.dimensions;
    const double under = std::min(d.soffit, d.fasciaLow);
    // (under the wall's own: over them its line went through the wall)
    dimTo(dims, {s.edge, under}, {0, under}, gp_Vec2d(0, low - 120 - under), (s.verge ? "けらばの出 " : "軒の出 ") + figure(-s.edge));
    dimTo(dims, {s.outer, low}, {0, low}, gp_Vec2d(0, -60)), dimTo(dims, {0, low}, {s.inner, low}, gp_Vec2d(0, -60));
    const double at = d.gutterOut - 60;
    if (s.beam) {
      dimTo(dims, {s.edge, d.z(s.edge, 0)}, {s.edge, d.beamTop}, gp_Vec2d(at - s.edge, 0));
      if (!s.beamHeight.empty()) {
        Item line, mark, text;
        const double z = d.beamTop, a = at + 40;
        line.pen = mark.pen = Pen::Level;
        line.points = {{a, z}, {std::min(d.beamOut - 60, a + 260), z}};
        mark.kind = Item::Kind::Polyline, mark.closed = true, mark.points = {{a + 20, z}, {a + 10, z + 17}, {a + 30, z + 17}};
        text.kind = Item::Kind::Text, text.pen = Pen::Text, text.text = s.beamHeight, text.height = 2.5, text.vAlign = 1, text.points = {{a, z + 40}};
        view.items.push_back(line), view.items.push_back(mark), view.items.push_back(text);
      }
    }
  }

  // ---- the parts at 1:5, one over the other ----
  struct Piece {
    std::vector<Item> items;
    std::vector<draw::DimensionMark> dims;
    double u0, z0, u1, z1;
    const char* name;
  };
  std::vector<Piece> pieces;
  constexpr double nameWidth = 41;  // paper mm, each side
  for (const Part part : {Part::Edge, Part::Top}) {
    Piece p;
    if (part == Part::Edge) p.u0 = d.gutterOut - 14, p.u1 = std::min(s.edge + (s.timberDepth > 150 ? 165.0 : 250.0), s.outer - 5 > s.edge + 120 ? s.outer - 5 : s.edge + 250), p.z0 = std::min(d.gutterLow, d.fasciaLow) - 16, p.name = s.verge ? "A 部（けらば）　1:5" : "A 部（軒先）　1:5";
    else p.u0 = s.outer - 150, p.u1 = std::max(s.inner, d.beamIn) + 95, p.z0 = std::min(d.soffit, d.beamLow) - 130, p.name = "B 部（壁の上端・軒天）　1:5";
    p.z1 = d.z(p.u1, d.boardsTop) + 42;
    SectionInk ink(large);
    ink.frame(p.u0, p.z0, p.u1 + 8, p.z1);
    left.clear(), names.clear();
    d.draw(ink, part == Part::Edge ? p.z0 - 400 : p.z0 + 8, p.u1, part, left, names);
    if (part == Part::Top) ink.line(Pen::Grid, {0, p.z0}, {0, p.z1}, 0.13);
    ink.names(names, p.u1 + 34, nameWidth * large, p.z1 - 6, p.z0);
    ink.names(left, p.u0 - 24, nameWidth * large, p.z1 - 6, p.z0, true);
    if (part == Part::Top && s.layered) {
      std::vector<double> edges{s.coreOut, s.coreIn};
      double u = s.coreOut;
      for (const FootLayer& l : s.outside) u -= l.thickness, edges.insert(edges.begin(), u);
      u = s.coreIn;
      for (const FootLayer& l : s.inside) u += l.thickness, edges.push_back(u);
      for (std::size_t k = 0; k + 1 < edges.size(); ++k) dimTo(p.dims, {edges[k], p.z0 + 8}, {edges[k + 1], p.z0 + 8}, gp_Vec2d(0, -32));
    }
    p.items = ink.take();
    patterns.insert(ink.patterns().begin(), ink.patterns().end());
    pieces.push_back(std::move(p));
  }
  const auto words = [&](double u, double v, const std::string& text, double height) {
    Item t;
    t.kind = Item::Kind::Text, t.pen = Pen::Text;
    t.points = {{u, v}}, t.text = text, t.height = height, t.vAlign = 1;
    view.items.push_back(std::move(t));
  };
  const double startU = right + 60 + 400 + 30;
  // The edge under the whole, the wall's top beside them.
  double high = low - 225;
  double foot0 = 0;
  for (Piece& p : pieces) {
    const bool edge = &p == &pieces.front();
    if (!edge) high = std::min(top + 40, foot0 + 130 + (p.z1 - p.z0) * twice);  // (their feet level: the key plan is over it)
    const double from = edge ? d.gutterOut - 130 : startU;
    const double du = from + nameWidth * scale + 24 * twice - p.u0 * twice, dv = high - p.z1 * twice;
    const auto put = [&](gp_Pnt2d& q) { q.SetCoord(q.X() * twice + du, q.Y() * twice + dv); };
    for (Item& i : p.items) {
      for (gp_Pnt2d& q : i.points) put(q);
      for (auto& h : i.holes)
        for (gp_Pnt2d& q : h) put(q);
      put(i.centre), put(i.labelAnchor);
      i.radius *= twice;
      view.items.push_back(std::move(i));
    }
    for (draw::DimensionMark& m : p.dims) {
      put(m.a), put(m.b);
      m.offset *= twice;
      view.dimensions.push_back(std::move(m));
    }
    const double foot = p.z0 * twice + dv - (p.dims.empty() ? 45 : 130);
    if (edge) foot0 = foot;
    words(from + nameWidth * scale, foot, p.name, 3.5);
    Item ring;
    ring.kind = Item::Kind::Polyline, ring.pen = Pen::Text, ring.closed = true, ring.width = 0.25, ring.dash = 1;
    ring.points = box(p.u0, p.z0, p.u1, p.z1);
    // Lane plainelev1: it stops at the words it would run through (the slope's 10, the height of the 桁), as the other lines do.
    std::vector<std::array<double, 4>> said;
    for (const Item& i : view.items) {
      if (i.kind != Item::Kind::Text || i.text.empty() || i.points.empty() || i.angle != 0) continue;
      const double wide = wordsWidth(i.text, i.height) * scale, half = i.height * scale * 0.5;
      const double left = i.points[0].X() - (i.hAlign == 1 ? wide / 2 : i.hAlign == 2 ? wide : 0);
      const double middle = i.points[0].Y() + (i.vAlign == 0 ? half : 0);
      said.push_back({left - 6, middle - half - 6, left + wide + 6, middle + half + 6});
    }
    bool whole = true;
    std::vector<Item> lines;
    for (std::size_t k = 0; k < ring.points.size(); ++k) {
      const gp_Pnt2d a = ring.points[k], b = ring.points[(k + 1) % ring.points.size()];
      const bool level = std::abs(a.Y() - b.Y()) < 1e-6;
      const double lo = level ? std::min(a.X(), b.X()) : std::min(a.Y(), b.Y()), hi = level ? std::max(a.X(), b.X()) : std::max(a.Y(), b.Y());
      const double fixed = level ? a.Y() : a.X();
      std::vector<std::pair<double, double>> gaps;
      for (const auto& w : said)
        if (fixed > w[level ? 1 : 0] && fixed < w[level ? 3 : 2] && w[level ? 2 : 3] > lo && w[level ? 0 : 1] < hi) gaps.push_back({w[level ? 0 : 1], w[level ? 2 : 3]});
      std::sort(gaps.begin(), gaps.end());
      whole = whole && gaps.empty();
      gaps.push_back({hi, hi});
      double from = lo;
      for (const auto& [g0, g1] : gaps) {
        if (g0 > from + 1) {
          Item piece = ring;
          piece.closed = false;
          piece.points = level ? std::vector<gp_Pnt2d>{{from, fixed}, {g0, fixed}} : std::vector<gp_Pnt2d>{{fixed, from}, {fixed, g0}};
          lines.push_back(std::move(piece));
        }
        from = std::max(from, g1);
      }
    }
    if (whole) view.items.push_back(std::move(ring));
    else view.items.insert(view.items.end(), lines.begin(), lines.end());
    words(p.u0 + 6, edge ? p.z0 - 24 : p.z1 + 24, std::string(p.name).substr(0, 5), 3.0);  // 「A 部」
  }
  words(d.gutterOut, low - 170, "全体　1:10", 3.5);
  view.hatchPatterns = patterns;
  view.secondScale = large;
  std::vector<std::string>& standard = out.standard;
  if (s.verge) {
    standard = {"けらば水切り", "登り淀", "破風板と下地"};
  } else {
    standard = {"軒先水切り", "広小舞"};
    if (!s.fascia) standard.push_back("鼻隠しと下地");
    if (!s.gutterWidth) standard.push_back("軒樋");
    standard.push_back("受金具");
  }
  if (d.level) standard.insert(standard.end(), {"軒天の下地", "軒裏換気材", "見切縁"});
  if (d.blocked) standard.push_back("面戸板");
  standard.push_back("透湿防水シート");
  if (s.insulation > 0) standard.push_back("防湿フィルム");
  double a0 = 1e300, b0 = 1e300, a1 = -1e300, b1 = -1e300;
  for (const Item& i : view.items)
    for (const gp_Pnt2d& q : i.points) a0 = std::min(a0, q.X()), b0 = std::min(b0, q.Y()), a1 = std::max(a1, q.X()), b1 = std::max(b1, q.Y());
  view.minU = a0, view.minV = b0, view.maxU = a1, view.maxV = b1;
  view.spec.kind = draw::ViewKind::Section;
  view.spec.paperScale = scale;
  return out;
}
}  // namespace sbr::doc::detail
