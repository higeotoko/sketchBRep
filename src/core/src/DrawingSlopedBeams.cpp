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

#include "DrawingInternal.h"
#include "sbr/ConstructionQuantity.h"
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
  gp_Vec2d fall;  // in plan, from the high end to the low end (unit)
};

// The 登り梁 the view drew.
std::vector<Beam> beamsDrawn(const doc::Document& document, const std::set<doc::ObjectId>& drawn) {
  std::vector<Beam> out;
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "kind") != "sloped_beam" || !drawn.count(o.id)) continue;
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
    b.highEnd = attribute(o, "high_end");
    b.fall = fall;
    out.push_back(b);
  }
  return out;
}

// "1FL+2,968": a height from the floor level under it (the highest level named …FL at or below it; else the highest
// level at or below it; else the model's ±0).
std::string heightWords(const doc::Document& document, double z) {
  const doc::FloorLevel* floor = nullptr;
  const doc::FloorLevel* any = nullptr;
  for (const doc::FloorLevel& l : document.settings().levels) {
    if (l.elevation > z + 0.5) continue;
    if (!any || l.elevation > any->elevation) any = &l;
    if (l.name.find("FL") != std::string::npos && (!floor || l.elevation > floor->elevation)) floor = &l;
  }
  const doc::FloorLevel* base = floor ? floor : any;
  if (!base) return "±0+" + grouped(z);
  // a frame's levels are named with the frame ("木造架構 1 1FL"): the level's own word, as the drawings write it
  std::string name = base->name;
  if (const auto space = name.rfind(' '); space != std::string::npos && name.find("FL", space) != std::string::npos)
    name = name.substr(space + 1);
  return name + "+" + grouped(z - base->elevation);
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
    markOnce(view, proj.uv(mid.low), "天端 " + heightWords(document, mid.low.Z()));
    markOnce(view, proj.uv(mid.high), "天端 " + heightWords(document, mid.high.Z()));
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
    view.items.push_back(lineItem(Pen::Grid, a, e, kRidgeLegend));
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
  for (const Beam& b : beams) {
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
    if (attribute(o, "kind") == "eave_beam") plates.push_back(document.worldBounds(o));
  for (const auto& [key, found] : nearest) {
    const Beam& b = *found.second;
    markOnce(view, proj.uv(b.low), "天端 " + heightWords(document, b.low.Z()));
    markOnce(view, proj.uv(b.high), "天端 " + heightWords(document, b.high.Z()));
    if (b.pitch > 0) view.bracingMarks.push_back({proj.uv(gp_Pnt((b.low.XYZ() + b.high.XYZ()) / 2)), pitchWords(b.pitch), 2.5});
    if (b.lowEnd != "eave") continue;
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
    // a level of the model at its top (the frame's 桁天端) is marked by the view's level marks already
    if (std::any_of(document.settings().levels.begin(), document.settings().levels.end(),
                    [&](const doc::FloorLevel& l) { return std::abs(l.elevation - z1) < 1.0; }))
      continue;
    view.bracingMarks.push_back({at, std::string(name) + "天端 " + heightWords(document, z1), 2.5});
  }
}

}  // namespace

void addSlopedBeamMarks(const doc::Document& document, const ViewSpec& spec, const std::set<doc::ObjectId>& drawn, View& view) {
  const std::vector<Beam> beams = beamsDrawn(document, drawn);
  if (beams.empty()) return;
  if (spec.kind == ViewKind::Plan && spec.framingPreset == "roof") planMarks(document, spec, beams, drawn, view);
  else if (spec.kind == ViewKind::Section) sideMarks(document, spec, beams, drawn, view);
}

// The roof plane's members: on the 登り梁's sheet when the 小屋伏図 is split.
const std::vector<std::string>& roofPlaneRoles() {
  static const std::vector<std::string> roles = {"sloped_beam", "ridge", "purlin", "hip_rafter", "valley_rafter", "rafter"};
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
                      low ? heightWords(document, low->Z()) : std::string(), high ? heightWords(document, high->Z()) : std::string(),
                      std::string(endName(attribute(*one, "low_end"))) + "・" + endName(attribute(*one, "high_end"))});
  }
  if (t.rows.empty()) return t;
  t.notes = {"材長は部材の芯の長さ（端部の切りの前）。天端は両端の鉛直切りでの上端の高さ（屋根の下面）。符号は伏図の符号・拾い出しと同じ。",
             "支え・仕口・定尺の照合は架構チェック（check_frame）の受け持ちです。"};
  return t;
}

std::vector<ViewSpec> roofFramingSheets(const doc::Document& document, const ViewSpec& roof) {
  if (roof.framingPreset != "roof" || doc::drawingChoices(document).roofFramingSheets != "split") return {roof};
  bool any = false;
  for (const doc::Object& o : document.objects())
    if (attribute(o, "kind") == "sloped_beam" && document.isVisible(o.id)) any = true;
  if (!any) return {roof};
  ViewSpec plates = roof, beams = roof;
  plates.title = roof.title + "（桁の高さ）";
  plates.roles = roofPlaneRoles();
  plates.withoutRoles = true;
  beams.title = roof.title + "（登り梁）";
  beams.roles = roofPlaneRoles();
  beams.withoutRoles = false;
  return {plates, beams};
}

}  // namespace sbr::draw::detail
