// Lane nobori3 (docs/406 その 22, docs/lanes/nobori3.md): the 登り梁 (role sloped_beam, lane nobori1) in the drawings.
// Read from what the frame wrote on each 登り梁 (the read-back sloped_beams): low_end_top / high_end_top (the tops at its
// two plumb-cut ends), pitch_sun (寸), low_end / high_end (what it rests on). Nothing here for a frame without 登り梁: the
// 和小屋 drawings stay as they were.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <Bnd_Box.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include <nlohmann/json.hpp>

#include "PlainFraming.h"  // lane plainframe1
#include "DrawingInternal.h"
#include "sbr/ConstructionQuantity.h"
#include "sbr/FrameLine.h"
#include "sbr/doc/ShadowRegulation.h"  // lane nobori6: eaveBeamTopZ
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"

namespace sbr::draw::detail {
namespace {

std::string attribute(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

std::optional<gp_Pnt> pointOf(const std::string& text) {
  double x = 0, y = 0, z = 0;
  if (std::sscanf(text.c_str(), "%lf,%lf,%lf", &x, &y, &z) != 3) return std::nullopt;
  return gp_Pnt(x, y, z);
}

std::string grouped(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.0f", std::abs(v));
  std::string d = buf;
  for (int i = static_cast<int>(d.size()) - 3; i > 0; i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return (v < -0.5 ? "-" : "") + d;
}

Item lineItem(Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b, const std::string& legend = std::string()) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  i.legend = legend;
  return i;
}

struct Beam {
  const doc::Object* part = nullptr;
  gp_Pnt low, high;  // the tops at the two ends
  double pitch = 0;  // 寸
  std::string lowEnd, highEnd;
  bool arms = false;  // lane refbuild5: stopped at the 桁's inner face, the eave on 腕木
  gp_Vec2d fall;  // in plan, from the high end to the low end (unit)
};

// The 登り梁 the view drew.
// (lane refbuild5: `role` eave_arm reads the 軒の腕木, told in the same words)
std::vector<Beam> beamsDrawn(const doc::Document& document, const std::set<doc::ObjectId>& drawn, const char* role = "sloped_beam") {
  std::vector<Beam> out;
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "kind") != role || !drawn.count(o.id)) continue;
    const auto low = pointOf(attribute(o, "low_end_top")), high = pointOf(attribute(o, "high_end_top"));
    if (!low || !high) continue;
    gp_Vec2d fall(low->X() - high->X(), low->Y() - high->Y());
    if (fall.Magnitude() < 1.0) continue;
    fall.Normalize();
    Beam b;
    b.part = &o;
    b.low = *low;
    b.high = *high;
    try {
      b.pitch = std::stod(attribute(o, "pitch_sun"));
    } catch (...) {
      b.pitch = 0;
    }
    b.lowEnd = attribute(o, "low_end");
    b.arms = attribute(o, "eave_joint") == "arms";
    b.highEnd = attribute(o, "high_end");
    b.fall = fall;
    out.push_back(b);
  }
  return out;
}

// Lane nobori6 (例題N C8): a height as the level marks of the sheets write it, from their one ±0 (levelDatumZ: the site
// plan's datum, or the GL as chosen): "+6165", "±0". Before, "2FL+2,665" beside level marks from the datum ("+6300").
std::string heightWords(const doc::Document& document, double z, bool framing) {  // lane plainframe1: framing: from the design GL
  const double v = z - (framing ? framingDatumZ(document) : levelDatumZ(document));
  if (std::abs(v) < 0.5) return "±0";
  char buf[32];
  std::snprintf(buf, sizeof buf, "%+.0f", v);
  return buf;
}

std::string pitchWords(double sun) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "勾配 %g/10", std::round(sun * 100) / 100);
  return buf;
}

struct Projector {
  gp_Trsf toLocal;
  explicit Projector(const gp_Ax3& frame) { toLocal.SetTransformation(frame); }
  gp_Pnt local(const gp_Pnt& p) const { return p.Transformed(toLocal); }
  gp_Pnt2d uv(const gp_Pnt& p) const {
    const gp_Pnt l = local(p);
    return gp_Pnt2d(l.X(), l.Y());
  }
};

void arrowHead(const gp_Pnt2d& tip, const gp_Pnt2d& from, double sp, const std::string& legend, std::vector<Item>& out) {
  gp_Vec2d back(tip, from);
  if (back.Magnitude() < 1e-6) return;
  back.Normalize();
  const gp_Vec2d side(-back.Y(), back.X());
  for (const double s : {1.0, -1.0})
    out.push_back(lineItem(Pen::Visible, tip, tip.Translated(back * (2.2 * sp) + side * (s * 0.8 * sp)), legend));
}

// A mark once: the same words at the same point (the two slopes' 登り梁 meet at one ridge point) are written once.
void markOnce(View& view, const gp_Pnt2d& at, const std::string& text) {
  for (const auto& b : view.bracingMarks)
    if (b.text == text && b.at.Distance(at) < 5.0) return;
  view.bracingMarks.push_back({at, text, 2.5});
}

constexpr const char* kFallLegend = "登り梁の流れの向き（矢の先が軒の側）";
constexpr const char* kRidgeLegend = "棟ライン";

// The framing plan: per row of 登り梁 on one roof plane (the same fall, the same eave line and height) an arrow down its
// fall between its middle two, its pitch beside the arrow and the tops at the two ends of its middle one; the ridge
// line where they meet a 棟木 (both slopes of a 切妻 on one line).
void planMarks(const doc::Document& document, const ViewSpec& spec, const std::vector<Beam>& beams, const std::set<doc::ObjectId>& drawn,
               View& view) {
  const Projector proj(spec.frame);
  const double sp = spec.paperScale > 0 ? spec.paperScale : 50.0;  // a framing plan not given one is laid out at 1:50
  std::map<std::tuple<long, long, long, long>, std::vector<const Beam*>> rows;
  for (const Beam& b : beams) {
    const double along = b.low.X() * b.fall.X() + b.low.Y() * b.fall.Y();
    rows[{std::lround(b.fall.X() * 50), std::lround(b.fall.Y() * 50), std::lround(along / 100), std::lround(b.low.Z() / 20)}]
        .push_back(&b);
  }
  for (auto& [key, row] : rows) {
    const gp_Vec2d fall = row.front()->fall, across(-fall.Y(), fall.X());
    const auto offset = [&](const Beam* b) { return b->low.X() * across.X() + b->low.Y() * across.Y(); };
    std::sort(row.begin(), row.end(), [&](const Beam* a, const Beam* b) { return offset(a) < offset(b); });
    const std::size_t m = row.size() / 2;
    const Beam& mid = *row[m];
    // between the middle two (on no line of the frame), or beside a lone one
    const double shift = row.size() >= 2 ? (offset(row[m - 1]) - offset(row[m])) / 2 : 4.0 * sp;
    const gp_Vec2d aside = across * shift;
    const gp_Pnt2d high(mid.high.X() + aside.X(), mid.high.Y() + aside.Y()), low(mid.low.X() + aside.X(), mid.low.Y() + aside.Y());
    const double run = high.Distance(low);
    const double half = std::min(run * 0.25, 10.0 * sp);
    const gp_Pnt2d centre((high.XY() + low.XY()) / 2);
    const gp_Pnt2d from = centre.Translated(-fall * half), to = centre.Translated(fall * half);
    const gp_Pnt2d a = proj.uv(gp_Pnt(from.X(), from.Y(), mid.low.Z())), b = proj.uv(gp_Pnt(to.X(), to.Y(), mid.low.Z()));
    view.items.push_back(lineItem(Pen::Visible, a, b, kFallLegend));
    arrowHead(b, a, sp, kFallLegend, view.items);
    view.symbols.insert("sloped_beam");  // the legend's rows of the arrow and the ridge line
    if (mid.pitch > 0) view.bracingMarks.push_back({gp_Pnt2d((a.XY() + b.XY()) / 2), pitchWords(mid.pitch), 2.5});
    markOnce(view, proj.uv(mid.low), "天端 " + heightWords(document, mid.low.Z(), true));
    markOnce(view, proj.uv(mid.high), "天端 " + heightWords(document, mid.high.Z(), true));
  }
  // the ridge lines: along each 棟木 drawn that a 登り梁 ends at (a 寄棟's short 棟木 has one 登り梁 a side: the line from
  // the 棟木 itself, not from their ends), as long as the 棟木 and a little beyond
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "kind") != "ridge" || !drawn.count(o.id)) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    const bool alongX = x1 - x0 >= y1 - y0;
    const bool carries = std::any_of(beams.begin(), beams.end(), [&](const Beam& b) {
      return b.highEnd == "ridge" && b.high.X() >= x0 - 300 && b.high.X() <= x1 + 300 && b.high.Y() >= y0 - 300 &&
             b.high.Y() <= y1 + 300;
    });
    if (!carries) continue;
    const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, reach = 4.0 * sp;
    const gp_Pnt2d a = proj.uv(alongX ? gp_Pnt(x0 - reach, cy, z1) : gp_Pnt(cx, y0 - reach, z1));
    const gp_Pnt2d e = proj.uv(alongX ? gp_Pnt(x1 + reach, cy, z1) : gp_Pnt(cx, y1 + reach, z1));
    // Lane drawfix (handson-pre 16): not the grid's red dash-dot (it read as a 通り芯): a black 二点鎖線 in the seen lines'
    // pen, its legend row drawn the same (DrawingSheet.cpp takes the item's dashes).
    Item ridge = lineItem(Pen::Visible, a, e, kRidgeLegend);
    ridge.dash = 1;
    view.items.push_back(std::move(ridge));
    view.bracingMarks.push_back({e, "棟ライン", 2.5});
  }
}

// A 軸組図 / section / 矩計: each row of 登り梁 seen along its length (its fall along the view's width) on the near side of
// the view (cut, or the nearest one beyond the cut within the view's depth): the tops at its two ends, its pitch, and
// the overhang (持ち出し) from the 桁's middle to its eave end; and the tops of the 桁・棟木・母屋 cut across by the view.
void sideMarks(const doc::Document& document, const ViewSpec& spec, const std::vector<Beam>& beams, const std::set<doc::ObjectId>& drawn,
               View& view) {
  const Projector proj(spec.frame);
  const double sp = spec.paperScale > 0 ? spec.paperScale : 50.0;
  const gp_Dir x = spec.frame.XDirection();
  const double reach = spec.sectionDepth > 0 ? spec.sectionDepth + 1.0 : 1000.0;
  // per side of the roof seen: the nearest
  std::map<std::tuple<int, long, long>, std::pair<double, const Beam*>> nearest;
  const std::vector<Beam> eaveArms = beamsDrawn(document, drawn, "eave_arm");  // lane refbuild5
  std::vector<const Beam*> all;
  for (const Beam& b : beams) all.push_back(&b);
  for (const Beam& b : eaveArms) all.push_back(&b);
  const auto isArm = [](const Beam& b) { return attribute(*b.part, "kind") == "eave_arm"; };
  for (const Beam* one : all) {
    const Beam& b = *one;
    const double alongX = b.fall.X() * x.X() + b.fall.Y() * x.Y();
    if (std::abs(alongX) < 0.95) continue;
    const gp_Pnt mid((b.low.XYZ() + b.high.XYZ()) / 2);
    const double depth = -proj.local(mid).Z();
    if (depth < -200.0 || depth > reach) continue;
    const auto key = std::make_tuple(alongX > 0 ? 1 : -1, std::lround(b.low.Z() / 20),
                                     std::lround((b.low.X() * x.X() + b.low.Y() * x.Y()) / 100));
    const auto it = nearest.find(key);
    if (it == nearest.end() || std::abs(depth) < it->second.first) nearest[key] = {std::abs(depth), &b};
  }
  if (nearest.empty()) return;
  // the 桁 (eave_beam) the frame made: their plan boxes, to find where a 登り梁 rests on one
  std::vector<Bnd_Box> plates;
  for (const doc::Object& o : document.objects())
    if (attribute(o, "kind") == "eave_beam") plates.push_back(construction::lineBounds(document, o));  // lane outerdefault1: the overhang is from the grid line
  // Lane nobori6 (例題N C8): the tops on the sheet's one ladder of heights (the level marks, a named rung each: 西ノ島町
  // S-19's 棟桁天端・水下桁天端), where the view has its levels; else written by them from the same ±0.
  const double datum = framingPlan(spec) || frameElevation(spec) ? framingDatumZ(document) : levelDatumZ(document);
  const auto rung = [&](const gp_Pnt& p, const std::string& name) {
    if (spec.levels) {
      LevelMark m;
      m.v = proj.uv(p).Y();
      m.name = name;
      m.elevation = p.Z() - datum;
      for (const LevelMark& l : view.levels)
        if (std::abs(l.v - m.v) < 0.5 && l.name == m.name) return;
      view.levels.push_back(m);
    } else {
      markOnce(view, proj.uv(p), name + " " + heightWords(document, p.Z(), framingPlan(spec) || frameElevation(spec)));
    }
  };
  for (const auto& [key, found] : nearest) {
    const Beam& b = *found.second;
    const bool arm = isArm(b);
    rung(b.low, arm ? "腕木天端（軒先）" : b.lowEnd == "eave" ? (b.arms ? "登り梁天端（桁の内側）" : "登り梁天端（軒先）") : "登り梁天端（下端）");
    if (!arm) rung(b.high, b.highEnd == "ridge" ? "登り梁天端（棟）" : "登り梁天端（上端）");
    if (b.pitch > 0 && !arm) view.bracingMarks.push_back({proj.uv(gp_Pnt((b.low.XYZ() + b.high.XYZ()) / 2)), pitchWords(b.pitch), 2.5});
    if (b.lowEnd != "eave" && !arm) continue;
    // the 桁 under it: the first plate box its plan line passes through from the eave end
    const double run = gp_Pnt2d(b.low.X(), b.low.Y()).Distance(gp_Pnt2d(b.high.X(), b.high.Y()));
    std::optional<double> enter, leave;
    for (double t = 0; t <= run && !leave; t += 5.0) {
      const double px = b.low.X() - b.fall.X() * t, py = b.low.Y() - b.fall.Y() * t;
      bool in = false;
      for (const Bnd_Box& box : plates) {
        if (box.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        box.Get(x0, y0, z0, x1, y1, z1);
        // a 桁 it rests on runs across it (the gable's 桁 under a 登り梁 on the gable's line runs along it)
        if (std::abs((x1 - x0) * b.fall.X() + (y1 - y0) * b.fall.Y()) > std::abs((x1 - x0) * b.fall.Y() - (y1 - y0) * b.fall.X()))
          continue;
        if (px >= x0 && px <= x1 && py >= y0 && py <= y1 && z1 <= b.high.Z() && z1 >= b.low.Z() - 1500.0) in = true;
      }
      if (in && !enter) enter = t;
      if (!in && enter) leave = t;
    }
    if (!enter || !leave) continue;
    const double centre = (*enter + *leave - 5.0) / 2;
    if (centre < 50.0) continue;
    const gp_Pnt over(b.low.X() - b.fall.X() * centre, b.low.Y() - b.fall.Y() * centre, b.low.Z());
    view.dimensions.push_back({proj.uv(b.low), proj.uv(over), gp_Vec2d(0, 6.0 * sp), "持ち出し " + grouped(std::round(centre / 5) * 5)});
  }
  // the 桁・棟木・母屋 cut across (their length towards the viewer) on the near side: their tops
  static const std::pair<const char*, const char*> kSupports[] = {{"eave_beam", "桁"}, {"ridge", "棟木"}, {"purlin", "母屋"}};
  std::set<std::pair<long, long>> written;
  for (const doc::Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    const char* name = nullptr;
    for (const auto& [k, n] : kSupports)
      if (kind == k) name = n;
    if (!name || !drawn.count(o.id)) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    const double alongX = std::abs((x1 - x0) * x.X() + (y1 - y0) * x.Y());
    const double across = std::abs((x1 - x0) * x.Y() - (y1 - y0) * x.X());
    if (across < 2 * alongX) continue;  // not cut across by the view
    const gp_Pnt top((x0 + x1) / 2, (y0 + y1) / 2, z1);
    const gp_Pnt l0 = proj.local(gp_Pnt(x0, y0, z1)), l1 = proj.local(gp_Pnt(x1, y1, z1));
    if (std::max(l0.Z(), l1.Z()) < -reach || std::min(l0.Z(), l1.Z()) > 200.0) continue;  // not within the view's depth
    const gp_Pnt2d at = proj.uv(top);
    if (!written.insert({std::lround(at.X() / 10), std::lround(at.Y() / 10)}).second) continue;
    // a level of the model at its top (the frame's 桁天端) is a rung already (one name a height)
    if (std::any_of(document.settings().levels.begin(), document.settings().levels.end(),
                    [&](const doc::FloorLevel& l) { return std::abs(l.elevation - z1) < 1.0; }))
      continue;
    rung(top, std::string(name) + "天端");
  }
}

}  // namespace

namespace {
// The frame's 登り梁 roofs' keys ("roof/fit/<roof>/"; "" for a 登り梁 not in a fitted roof).
std::set<std::string> slopedBeamRoofs(const doc::Document& document) {
  std::set<std::string> roofs;
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "kind") != "sloped_beam" || !document.isVisible(o.id)) continue;
    const std::string key = attribute(o, "frame_key");
    const std::string head = "roof/fit/";
    if (key.rfind(head, 0) == 0 && key.find('/', head.size()) != std::string::npos)
      roofs.insert(key.substr(0, key.find('/', head.size()) + 1));
    else
      roofs.insert(std::string());
  }
  return roofs;
}
bool inRoofs(const std::string& key, const std::set<std::string>& roofs) {
  return roofs.count(std::string()) || std::any_of(roofs.begin(), roofs.end(), [&](const std::string& r) { return key.rfind(r, 0) == 0; });
}

// Lane nobori6 (例題N C11): the 小屋伏図's line of its heights (西ノ島町 S-17・S-18 write one under the drawing): the 桁's
// top, the 登り梁's tops at the eaves and the ridge, the 棟木's and 母屋's tops, from the sheets' one ±0.
void roofHeightsLine(const doc::Document& document, const std::set<std::string>& roofs, View& view) {
  std::optional<double> armEnd;  // lane refbuild5
  bool arms = false;
  std::optional<double> plate = doc::eaveBeamTopZ(document), eaveEnd, ridgeEnd, ridge, purlin;
  for (const doc::Object& o : document.objects()) {
    if (!document.isVisible(o.id)) continue;
    const std::string kind = attribute(o, "kind");
    if (kind == "sloped_beam") {
      const auto low = pointOf(attribute(o, "low_end_top")), high = pointOf(attribute(o, "high_end_top"));
      if (low && attribute(o, "low_end") == "eave") eaveEnd = eaveEnd ? std::min(*eaveEnd, low->Z()) : low->Z();
      if (high) ridgeEnd = ridgeEnd ? std::max(*ridgeEnd, high->Z()) : high->Z();
      arms = arms || attribute(o, "eave_joint") == "arms";
    } else if (kind == "eave_arm") {
      if (const auto low = pointOf(attribute(o, "low_end_top"))) armEnd = armEnd ? std::min(*armEnd, low->Z()) : low->Z();
    } else if ((kind == "ridge" || kind == "purlin") && inRoofs(attribute(o, "frame_key"), roofs)) {
      const Bnd_Box b = document.worldBounds(o);
      if (b.IsVoid()) continue;
      std::optional<double>& at = kind == "ridge" ? ridge : purlin;
      at = at ? std::max(*at, b.CornerMax().Z()) : b.CornerMax().Z();
    }
  }
  std::string line;
  const auto add = [&](const char* name, const std::optional<double>& z) {
    if (z) line += (line.empty() ? "" : "・") + std::string(name) + " " + heightWords(document, *z, true);
  };
  add("桁天端", plate);
  add("腕木天端（軒先）", armEnd);
  add(arms ? "登り梁天端（桁の内側）" : "登り梁天端（軒先）", eaveEnd);
  add("登り梁天端（棟）", ridgeEnd);
  add("棟木天端", ridge);
  add("母屋天端", purlin);
  if (!line.empty()) view.calculationNotes.push_back("高さ（立面・断面・軸組図の高さの印と同じ ±0 から）：" + line);
}

// Lane refbuild5: how the 軒の腕木 are set out (their mark and section are on the plan; these are the lengths from the 桁芯).
void eaveArmsLine(const doc::Document& document, const ViewSpec& spec, View& view) {
  std::map<std::tuple<std::string, std::string, std::string>, int> sets;  // out, back, fastening -> count
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "kind") != "eave_arm" || !document.isVisible(o.id)) continue;
    if (!spec.roofZone.empty() && (attribute(o, "roof_zone") == "lower") != (spec.roofZone == "lower")) continue;
    ++sets[{attribute(o, "overhang_mm"), attribute(o, "back_mm"), attribute(o, "arm_hardware")}];
  }
  if (sets.empty()) return;
  std::string line, hardware;
  int left = 0, shown = 0;
  for (const auto& [key, n] : sets) {
    const auto& [out, back, product] = key;
    if (hardware.empty()) hardware = product;
    if (++shown > 4) {
      left += n;
      continue;
    }
    double a = 0, b = 0;
    std::sscanf(out.c_str(), "%lf", &a), std::sscanf(back.c_str(), "%lf", &b);
    line += (line.empty() ? "" : "・") + std::string("外へ ") + grouped(a) + "／内へ " + grouped(b) + "（" + std::to_string(n) + " 本）";
  }
  if (left) line += "・ほか " + std::to_string(left) + " 本";
  view.calculationNotes.push_back("軒の腕木（桁芯から、水平に）：" + line + "。登り梁の側面に添え、桁に載せる。桁・登り梁への留め付け：" +
                                  (hardware.empty() ? std::string("未入力") : hardware) + "。強さ・吹き上げは未評価（要確認）。");
}

// Lane nobori6 (例題N C11): the columns under the 小屋伏図 (those up to the 桁 of the roof's storey): a crossed square, a
// 通し柱 in its ring (the plans' symbols, the legend's 管柱・通し柱), and the 棟持ち柱 (a column raised over the 桁 to the
// 棟木・母屋) named.
void columnsUnder(const doc::Document& document, const ViewSpec& spec, View& view) {
  const auto plate = doc::eaveBeamTopZ(document);
  if (!plate) return;
  const Projector proj(spec.frame);
  for (const doc::Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if ((kind != "column" && kind != "through_column") || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    if (z1 < *plate - 600.0) continue;  // a column of a storey below the roof's
    const gp_Pnt2d c00 = proj.uv(gp_Pnt(x0, y0, z1)), c11 = proj.uv(gp_Pnt(x1, y1, z1)), c01 = proj.uv(gp_Pnt(x0, y1, z1)),
                   c10 = proj.uv(gp_Pnt(x1, y0, z1));
    // Lane structdraw (S3 日本住宅・木材技術センター「確認申請図書の作成例（構造図）」の凡例): the columns of the storey
    // below the plan a cross; a through column's in its large ring.
    // Lane drawfix 2026-12-20 (S3 p.4 小屋伏図の凡例): a through column too ends under the 桁: its × in its ring, no □
    for (const auto& [p, q] : {std::pair{c00, c11}, std::pair{c01, c10}}) view.items.push_back(lineItem(Pen::Visible, p, q));
    view.symbols.insert("lower_column");
    if (kind == "through_column") {
      const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
      throughRing(view, proj.uv(gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, z1)), throughRingRadius(document, paper), paper);  // lane symscale
      view.symbols.insert("frame_through_below");
    }
    if (z1 > *plate + 50.0) markOnce(view, proj.uv(gp_Pnt((x0 + x1) / 2, (y0 + y1) / 2, z1)), "棟持ち柱");
  }
}
}  // namespace

void addSlopedBeamMarks(const doc::Document& document, const ViewSpec& spec, const std::set<doc::ObjectId>& drawn, View& view) {
  if (spec.kind == ViewKind::Plan && spec.framingPreset == "roof") {
    const std::set<std::string> roofs = slopedBeamRoofs(document);
    if (roofs.empty()) return;  // a 和小屋 frame: as before
    // Lane drawpolish2 (例題N の下屋伏図): nor for a zone (a 下屋) with no 登り梁 in it: its sheet had the heights of the
    // house's 登り梁, its 棟持ち柱 and every column of the first storey, over an empty grid.
    if (!spec.roofZone.empty() && std::none_of(document.objects().begin(), document.objects().end(), [&](const doc::Object& o) {
          return attribute(o, "kind") == "sloped_beam" && (attribute(o, "roof_zone") == "lower") == (spec.roofZone == "lower");
        }))
      return;
    view.symbols.insert("sloped_beam");  // the framing plan's legend
    roofHeightsLine(document, roofs, view);
    if (spec.roles.empty() || !spec.withoutRoles) eaveArmsLine(document, spec, view);  // the one sheet, or the 登り梁's
    if (spec.roles.empty() || spec.withoutRoles) columnsUnder(document, spec, view);  // the one sheet, or the 桁の高さ's
    const std::vector<Beam> beams = beamsDrawn(document, drawn);
    if (!beams.empty()) planMarks(document, spec, beams, drawn, view);
  } else if (spec.kind == ViewKind::Section) {
    const std::vector<Beam> beams = beamsDrawn(document, drawn);
    if (!beams.empty()) sideMarks(document, spec, beams, drawn, view);
  }
}

// The roof plane's members: on the 登り梁's sheet when the 小屋伏図 is split.
const std::vector<std::string>& roofPlaneRoles() {
  // lane nobori6 (例題N C10): and the 転び止め between the 登り梁 (on the 棟木's top as well as the 桁's)
  static const std::vector<std::string> roles = {"sloped_beam", "eave_arm", "verge_arm", "fascia", "roof_sheathing", "ridge", "purlin", "hip_rafter", "valley_rafter", "rafter", "blocking"};
  return roles;
}

// The 登り梁's table beside the 小屋伏図 (the 登り梁's sheet when split): per mark of the take-off made on the same
// conditions as the drawing's marks (its tags, visible only), the section, the count, the length of one (材長, along
// it), its pitch, the tops at its two ends and what they rest on.
Table slopedBeamTable(const doc::Document& document, const ViewSpec& spec) {
  Table t;
  if (spec.framingPreset != "roof" || (!spec.roles.empty() && spec.withoutRoles)) return t;
  const auto made = construction::takeOff(
      document, nlohmann::json{{"tags", spec.tags}, {"within", spec.within}, {"visible_only", !spec.includeHidden}}.dump());
  if (!made) return t;
  const auto report = nlohmann::json::parse(*made, nullptr, false);
  if (!report.is_object() || !report.contains("rows")) return t;
  t.title = "登り梁の表";
  t.headers = {"符号", "断面 (mm)", "本数", "材長 (mm)", "勾配", "天端（下端の側）", "天端（上端の側）", "受け（下端・上端）"};
  t.keyColumns = 1;
  for (const auto& row : report.at("rows")) {
    if (row.value("role", std::string()) != "sloped_beam" || !row.contains("ids") || row.at("ids").empty()) continue;
    const doc::Object* one = document.find(row.at("ids").front().get<std::string>());
    if (!one) continue;
    const auto low = pointOf(attribute(*one, "low_end_top")), high = pointOf(attribute(*one, "high_end_top"));
    std::string pitch;
    try {
      pitch = pitchWords(std::stod(attribute(*one, "pitch_sun"))).substr(std::string("勾配 ").size());
    } catch (...) {
    }
    const auto endName = [](const std::string& end) {
      return end == "eave" ? "桁" : end == "ridge" ? "棟木" : end == "hip" ? "隅木" : end == "valley" ? "谷木"
             : end == "wall" ? "上の階の壁" : end == "purlin" ? "母屋" : end.empty() ? "―" : "屋根の端";
    };
    const nlohmann::json length = row.value("length_mm", nlohmann::json());
    t.rows.push_back({row.value("mark", std::string()), row.value("section", std::string()), std::to_string(row.value("count", 0)),
                      length.is_number() ? grouped(length.get<double>()) : std::string("未評価"), pitch,
                      low ? heightWords(document, low->Z(), true) : std::string(), high ? heightWords(document, high->Z(), true) : std::string(),
                      std::string(endName(attribute(*one, "low_end"))) + "・" + endName(attribute(*one, "high_end"))});
  }
  if (t.rows.empty()) return t;
  t.notes = {"材長は部材の芯の長さ（端部の切りの前）。天端は両端の鉛直切りでの上端の高さ（屋根の下面）。符号は伏図の符号・拾い出しと同じ。",
             "支え・仕口・定尺の照合は架構チェックの受け持ちです。"};
  // Lane auditfix1 (審査 A-12; 令第47条第1項): how the ends are joined.
  for (const doc::SlopedBeamJoint& j : doc::slopedBeamJoints(document))
    t.notes.push_back("端部の接合（" + j.place + "、" + std::to_string(j.count) + " か所）：" + j.form + "。緊結の方法 " +
                      (j.hardware.empty() ? std::string("未入力") : j.hardware));
  return t;
}

// Lane roofframe (D-21, docs/453 §4.2): the 小屋伏図 of a frame with a 下屋 (its members told roof_zone "lower") is two
// sheets: the 小屋伏図 (the roof over the top storey) and the 下屋伏図 - they lay over one another on one sheet (例題E・G・N),
// the 下屋's 垂木 running under the upper roof's eaves. Each is split again for 登り梁 when chosen (splitForSlopedBeams).
static std::vector<ViewSpec> splitForSlopedBeams(const doc::Document& document, const ViewSpec& roof);
std::vector<ViewSpec> roofFramingSheets(const doc::Document& document, const ViewSpec& roof) {
  if (roof.framingPreset != "roof") return foundationSheets(document, roof);  // lane plainframe1: the foundation's two
  bool lower = false;
  for (const doc::Object& o : document.objects())
    if (const auto z = o.attributes.find("roof_zone"); z != o.attributes.end() && z->second == "lower" && o.attributes.count("frame_key") &&
                                                       (roof.includeHidden || document.isVisible(o.id))) {
      lower = true;
      break;
    }
  if (!lower) return splitForSlopedBeams(document, roof);
  ViewSpec top = roof, low = roof;
  top.roofZone = "main";
  low.roofZone = "lower";
  low.title = "下屋伏図";
  std::vector<ViewSpec> out = splitForSlopedBeams(document, top);
  for (const ViewSpec& v : splitForSlopedBeams(document, low)) out.push_back(v);
  return out;
}

static std::vector<ViewSpec> splitForSlopedBeams(const doc::Document& document, const ViewSpec& roof) {
  if (roof.framingPreset != "roof" || doc::drawingChoices(document).roofFramingSheets != "split") return {roof};
  if (!roof.roofZone.empty()) {  // lane roofframe: only a zone that has 登り梁
    bool any = false;
    for (const doc::Object& o : document.objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || k->second != "sloped_beam") continue;
      const auto z = o.attributes.find("roof_zone");
      if ((z != o.attributes.end() && z->second == "lower") == (roof.roofZone == "lower")) {
        any = true;
        break;
      }
    }
    if (!any) return {roof};
  }
  // Lane nobori6 (例題N C9): by the roof (区域) the 登り梁 are in, not by role alone: the roofs of 登り梁 ("roof/fit/<roof>/"),
  // a 和小屋 下屋's 垂木・母屋 left on the 桁の高さ's sheet.
  const std::set<std::string> roofs = slopedBeamRoofs(document);
  if (roofs.empty()) return {roof};
  std::vector<std::string> keys;
  if (!roofs.count(std::string())) keys.assign(roofs.begin(), roofs.end());
  ViewSpec plates = roof, beams = roof;
  plates.title = roof.title + "（桁の高さ）";
  plates.roles = roofPlaneRoles();
  plates.withoutRoles = true;
  plates.rolesInKeys = keys;
  beams.title = roof.title + "（登り梁）";
  beams.roles = roofPlaneRoles();
  beams.withoutRoles = false;
  beams.rolesInKeys = keys;
  return {plates, beams};
}

}  // namespace sbr::draw::detail
