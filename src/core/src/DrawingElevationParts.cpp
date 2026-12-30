// Lane elevparts1 (docs/lanes/elevparts1.md): what stands on the outer walls, on the construction set's (実施図) elevations: the
// ventilation's outlets, the water heater, the air conditioner's outdoor unit, the meters, the 竪樋, the outlets and the lights
// outside. Each where its input puts it: at its own size when that is given (an outlet's diameter; a 竪樋 is a body of the
// model), else a sign with a letter, not its size. Named beside it on the wall; where there is no room, on a leader off the
// building with the finishes (View::BracingMark::material: no leader crosses another nor a word), those of one name once. What has no known place on a wall is told in a note.
#include "DrawingInternal.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>

#include "MarkPlacing.h"
#include "WorkMarks.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/ExteriorDevices.h"  // lane exterior3
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/VentOutlets.h"

namespace sbr::draw::detail {
namespace {
// How far from a wall's outer face a thing still belongs to it (mm): the drawing's own guide, no rule's value.
constexpr double kOnFace = 60.0;      // inside the face: put on it, a little into the finish
constexpr double kByWall = 600.0;     // a meter, a light, an outlet
constexpr double kStanding = 1000.0;  // what stands on the ground beside it
constexpr double kVentReach = 250.0;  // a fan's or a vent's own place from the wall's inner face (as SheetAgreement.cpp's holes)
constexpr double kHoodReach = 900.0;

struct Face {
  std::string wall;
  gp_Dir n;          // out of the house
  gp_Vec along;
  double out = -1e300, in = 1e300, s0 = 1e300, s1 = -1e300, z0 = 1e300, z1 = -1e300;
  double off(const gp_Pnt& p) const { return p.X() * n.X() + p.Y() * n.Y() - out; }
  gp_Pnt on(const gp_Pnt& p) const { return p.Translated(gp_Vec(n) * -off(p)); }
};
std::vector<Face> outerFaces(const doc::Document& document) {
  std::vector<Face> all;
  for (const doc::Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall" || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const auto n = doc::Modeler::exteriorWallNormal(document, o);
    if (!n) continue;
    Face f;
    f.wall = o.id, f.n = *n, f.along = gp_Vec(-n->Y(), n->X(), 0);
    for (TopExp_Explorer v(document.worldShape(o), TopAbs_VERTEX); v.More(); v.Next()) {
      const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
      const double d = p.X() * n->X() + p.Y() * n->Y(), s = p.X() * f.along.X() + p.Y() * f.along.Y();
      f.out = std::max(f.out, d), f.in = std::min(f.in, d), f.s0 = std::min(f.s0, s), f.s1 = std::max(f.s1, s);
      f.z0 = std::min(f.z0, p.Z()), f.z1 = std::max(f.z1, p.Z());
    }
    if (f.s0 <= f.s1) all.push_back(f);
  }
  return all;
}
// Whether `p` is along the wall and at its height; `under`: how far under its foot (the plinth, the ground) still is.
bool beside(const Face& f, const gp_Pnt& p, double past, double under) {
  const double s = p.X() * f.along.X() + p.Y() * f.along.Y();
  return s > f.s0 - past && s < f.s1 + past && p.Z() > f.z0 - under && p.Z() < f.z1 + 1.0;
}

struct Part {
  gp_Pnt at;
  gp_Dir n;
  std::string wall;
  std::string name, letter;
  std::string rest{};    // its diameter, what it is, after the name
  std::string height{};  // from the FL, as it is written; "": none told
  bool standing = false;  // on the ground: its sign stands on it
  std::optional<double> diameter;
  std::vector<gp_Pnt> edge{};  // a body of the model: points of its outline, no sign drawn
};
struct Untold {
  std::string words;
  std::optional<gp_Dir> way;  // told on the elevation it would be on; none: on the south's
};

std::optional<double> diameterIn(const std::string& words) {  // 「100φ」「φ150」
  for (std::size_t at = words.find("φ"); at != std::string::npos; at = words.find("φ", at + 2)) {
    std::size_t from = at, to = at + 2;
    while (from > 0 && std::isdigit(static_cast<unsigned char>(words[from - 1]))) --from;
    while (to < words.size() && std::isdigit(static_cast<unsigned char>(words[to]))) ++to;
    const std::string digits = from < at ? words.substr(from, at - from) : words.substr(at + 2, to - at - 2);
    if (!digits.empty() && digits.size() < 5)
      if (const double d = std::stod(digits); d > 0) return d;
  }
  return std::nullopt;
}
std::size_t letters(const std::string& s) {
  return static_cast<std::size_t>(std::count_if(s.begin(), s.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; }));
}
// The words before their 「（…）」, when they are short enough for a leader; else nothing (the tables have them).
std::string brief(const std::string& words, std::size_t most) {
  std::string s = words.substr(0, words.find("（"));
  while (!s.empty() && s.back() == ' ') s.pop_back();
  return letters(s) <= most ? s : std::string();
}
std::string attr(const doc::Document& document, const std::string& id, const char* key) {
  const doc::Object* o = document.find(id);
  if (!o) return {};
  const auto it = o->attributes.find(key);
  return it == o->attributes.end() ? std::string() : it->second;
}

struct Kind {
  const char *name, *letter;
  bool standing;  // on the ground beside the wall: no height told
};
const std::map<std::string, Kind>& wallKinds() {
  static const std::map<std::string, Kind> kinds = {
      {"water_heater", {"給湯器", "湯", true}},       {"ac_outdoor", {"エアコンの室外機", "外", true}},
      {"power_meter", {"電力量計", "電", false}},     {"gas_meter", {"ガスメーター", "ガ", false}},
      {"water_meter", {"水道メーター", "水", true}},  {"service_point", {"受電点", "受", false}},
      {"outdoor_tap", {"屋外水栓", "栓", false}},     {"outlet", {"外部コンセント", "コ", false}},
      {"wall_light", {"外部の灯り", "灯", false}},    {"intercom_door", {"インターホン子機", "イ", false}},
      {"security_camera", {"防犯カメラ", "カ", false}},  // lane codereview15
      {"nameplate", {"表札", "札", false}},           {"mailbox", {"ポスト", "ポ", false}}};  // lane exterior3
  return kinds;
}

void ventParts(const doc::Document& document, const std::vector<Face>& faces, const std::vector<doc::PipeRun>& runs, std::vector<Part>& out,
               std::vector<Untold>& untold) {
  std::map<std::string, doc::VentOutlet> outlets;
  for (doc::VentOutlet& v : doc::ventOutlets(document)) outlets[v.id] = v;
  for (const doc::Modeler::DeviceInfo& d : doc::Modeler::devicesIn(document)) {
    if (!doc::opensOutside(d.kind) || !document.isVisible(d.id)) continue;
    const doc::VentOutlet& v = outlets[d.id];
    const std::string what = d.kind == "supply_vent" ? "給気口" : d.kind == "range_hood" ? "レンジフードの排気口" : "排気口";
    const std::string who = what + (v.room.empty() ? "" : "（" + v.room + "）");
    std::optional<double> diameter = diameterIn(v.duct);
    const Face* face = nullptr;
    gp_Pnt at = d.position;
    std::optional<gp_Dir> way = d.airflow;
    if (way && d.kind == "supply_vent") way->Reverse();
    const auto joined = std::find_if(runs.begin(), runs.end(), [&](const doc::PipeRun& r) {
      return r.system == "duct" && r.points.size() >= 2 && (r.from == d.id || r.to == d.id);
    });
    if (joined != runs.end()) {  // a duct drawn: where it comes out
      const auto& p = joined->points;
      const bool start = joined->from == d.id;
      const gp_Pnt end = start ? p.back() : p.front(), before = start ? p[p.size() - 2] : p[1];
      double nearest = 1e300;
      for (const Face& f : faces) {
        const double off = f.off(end);
        if (!beside(f, end, 1.0, 0.0) || off < f.in - f.out - kVentReach || off > kVentReach || gp_Vec(before, end).Dot(gp_Vec(f.n)) < 1.0) continue;
        if (std::abs(off) < nearest) nearest = std::abs(off), face = &f;
      }
      at = end;
      if (!diameter) diameter = diameterIn(joined->size);
      if (!face) {
        untold.push_back({who + "：引いたダクトの端が外壁に届いていない", way});
        continue;
      }
    } else if (way) {
      double nearest = 1e300;
      const double reach = d.kind == "range_hood" ? kHoodReach : kVentReach;
      for (const Face& f : faces) {
        const double off = f.off(at);
        if (gp_Vec(f.n).Dot(gp_Vec(*way)) < 0.7 || !beside(f, at, 1.0, 0.0) || off < f.in - f.out - reach || off > reach) continue;
        if (std::abs(off) < nearest) nearest = std::abs(off), face = &f;
      }
      if (!face) {
        untold.push_back({who + "：近くに外壁が無く、ダクトも引いていない", way});
        continue;
      }
    } else {
      continue;
    }
    if (!diameter) diameter = diameterIn(d.note);
    Part part{face->on(at), face->n, face->wall, what, d.kind == "supply_vent" ? "給" : "排", {}, {}, false, diameter, {}};
    part.rest = diameter ? "φ" + placing::thousands(*diameter) : std::string("（径 未入力）");
    part.height = doc::heightInStorey(document, at.Z());
    out.push_back(std::move(part));
  }
}

void wallParts(const doc::Document& document, const std::vector<Face>& faces, std::vector<Part>& out, std::vector<Untold>& untold) {
  std::map<std::string, doc::LightDevice> lights;
  for (const doc::LightDevice& l : doc::lightDevicesIn(document)) lights[l.id] = l;
  std::optional<double> ground;
  for (const doc::FloorLevel& l : document.settings().levels)
    if (doc::isGroundLevelName(l.name)) ground = l.elevation;
  std::optional<doc::LightModel> rooms;
  for (const doc::Modeler::DeviceInfo& d : doc::Modeler::devicesIn(document)) {
    const auto kind = wallKinds().find(d.kind);
    if (kind == wallKinds().end() || !document.isVisible(d.id)) continue;
    const auto light = lights.find(d.id);
    const auto front = light == lights.end() ? std::nullopt : light->second.front;
    const bool hung = light != lights.end() && !kind->second.standing;
    const Face* face = nullptr;
    double nearest = 1e300;
    for (const Face& f : faces) {
      const double off = f.off(d.position);
      if (!beside(f, d.position, 100.0, 1500.0) || off < -kOnFace || off > (kind->second.standing ? kStanding : kByWall)) continue;
      if (hung && front && gp_Vec(*front).Dot(gp_Vec(f.n)) < 0.5) continue;
      const double cost = std::abs(off) + (d.position.Z() < f.z0 ? 1.0 : 0.0);
      if (cost < nearest) nearest = cost, face = &f;
    }
    if (!face) {
      if (hung || doc::isSiteDeviceKind(d.kind)) continue;  // of a room; lane exterior3: at the gate
      if (!rooms) rooms = doc::lightModel(document);
      if (!rooms->roomAt(d.position)) untold.push_back({std::string(kind->second.name) + "：外壁のそばに無い（位置は設備図・外構図）", std::nullopt});
      continue;
    }
    Part part{face->on(d.position), face->n, face->wall, kind->second.name, kind->second.letter, {}, {}, kind->second.standing, std::nullopt, {}};
    if (light != lights.end()) {
      if (d.kind == "outlet") part.rest = std::to_string(light->second.count) + "口";
      if (light->second.weatherproof) part.rest += (part.rest.empty() ? "" : " ") + std::string("防雨形");
      if (const std::string product = brief(light->second.product, 12); !product.empty()) part.rest += (part.rest.empty() ? "" : " ") + product;
    }
    if (!kind->second.standing && !(ground && std::abs(d.position.Z() - *ground) < 1.0))
      part.height = doc::heightInStorey(document, d.position.Z()) + (light != lights.end() && light->second.guide ? "（目安）" : "");
    out.push_back(std::move(part));
  }
}

void pipeParts(const doc::Document& document, const std::vector<Face>& faces, const gp_Dir& viewer, std::vector<Part>& out) {
  for (const doc::PlacedRoofPart& p : doc::roofParts(document)) {
    if (p.spec.kind != "downspout" || !p.lost.empty()) continue;
    const doc::Object* o = document.find(p.id);
    const Bnd_Box b = o ? document.worldBounds(*o) : Bnd_Box();
    if (b.IsVoid()) continue;
    const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax(), middle((lo.XYZ() + hi.XYZ()) / 2);
    for (const Face& f : faces) {
      if (gp_Vec(f.n).Dot(gp_Vec(viewer)) < 0.7 || !beside(f, middle, 300.0, 1500.0) || f.off(middle) < -kOnFace || f.off(middle) > kStanding) continue;
      Part part{middle, f.n, p.id, "竪樋", "", {}, {}, false, std::nullopt, {}};
      const auto n = [](double v) { return placing::thousands(v); };
      if (p.spec.width > 0) part.name += p.spec.shape == "square" ? " " + n(p.spec.width) + "×" + n(p.spec.height > 0 ? p.spec.height : p.spec.width) : " φ" + n(p.spec.width);
      const gp_Vec half = gp_Vec(f.along) * (std::max(p.spec.width, 1.0) / 2);
      for (const double t : {0.5, 0.35, 0.65, 0.2, 0.8})
        for (const double side : {-1.0, 1.0}) part.edge.push_back(gp_Pnt(middle.X(), middle.Y(), lo.Z() + (hi.Z() - lo.Z()) * t).Translated(half * side));
      out.push_back(std::move(part));
      break;
    }
  }
  // One the site's drainage has and no roof has: its place on the ground alone is known.
  double ground = 0.0;
  for (const doc::FloorLevel& l : document.settings().levels)
    if (doc::isGroundLevelName(l.name)) ground = l.elevation;
  for (const doc::DrainagePoint& p : doc::siteDrainageOf(document).points) {
    if (p.kind != "downspout" || !p.part.empty()) continue;
    const gp_Pnt at(p.at[0], p.at[1], ground);
    for (const Face& f : faces) {
      if (gp_Vec(f.n).Dot(gp_Vec(viewer)) < 0.7 || !beside(f, at, 300.0, 1500.0) || f.off(at) < -kOnFace || f.off(at) > kStanding) continue;
      const std::string size = doc::downspoutSize(document, p);  // lane drawfix2: as the 仕上表 has it
      out.push_back({at, f.n, f.wall, size.empty() ? std::string("竪樋（太さ・上の端 未入力）") : "竪樋 " + size + "（上の端 未入力）", "樋", {}, {}, true, std::nullopt, {}});
      break;
    }
  }
}
}  // namespace

void addElevationParts(const doc::Document& document, const ViewSpec& spec, View& view, const gp_Pnt2d& lo, const gp_Pnt2d& hi,
                       const std::function<bool(double, double)>& onOpening) {
  const gp_Dir viewer = spec.frame.Direction();
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Pnt l = p.Transformed(toLocal);
    return gp_Pnt2d(l.X(), l.Y());
  };
  const double sp = spec.paperScale > 0 ? spec.paperScale : 100.0;
  const std::vector<Face> faces = outerFaces(document);
  if (faces.empty()) return;
  std::vector<Part> parts;
  std::vector<Untold> untold;
  ventParts(document, faces, doc::pipeRunsIn(document), parts, untold);
  wallParts(document, faces, parts, untold);
  pipeParts(document, faces, viewer, parts);

  // The openings' marks are under (over) their openings, not yet laid out: the signs keep off them.
  std::vector<Item> kept;
  for (const View::BracingMark& m : view.bracingMarks)
    if (m.opening) kept.push_back(placing::word(Pen::Text, m.at, m.text, m.height));
  // The lines the elevation draws after these: the levels, the ground, the daylight's distances.
  std::vector<Item> later;
  const double zero = uv(gp_Pnt(spec.frame.Location().X(), spec.frame.Location().Y(), 0.0)).Y();
  std::optional<GroundProfile> ground;
  double level = 0.0;  // the GL
  const auto offOpenings = [&](const placing::Box2& b) {
    for (const double fx : {0.0, 0.25, 0.5, 0.75, 1.0})
      for (const double fy : {0.0, 0.5, 1.0})
        if (onOpening(b.x0 + (b.x1 - b.x0) * fx, b.y0 + (b.y1 - b.y0) * fy - zero)) return false;
    return true;
  };
  for (const doc::FloorLevel& l : document.settings().levels) {
    const bool earth = doc::isGroundLevelName(l.name);
    if (earth && !ground && l.name.find("平均") == std::string::npos) level = l.elevation, ground = groundProfile(document, spec, l.elevation, 0.0, lo.X(), hi.X());
    if (earth || doc::isFloorLevelName(l.name)) later.push_back(placing::segment(Pen::Visible, {lo.X(), zero + l.elevation}, {hi.X(), zero + l.elevation}));
  }
  if (ground)
    for (std::size_t i = 0; i + 1 < ground->line.size(); ++i)
      later.push_back(placing::segment(Pen::Visible, {ground->line[i].X(), zero + ground->line[i].Y()}, {ground->line[i + 1].X(), zero + ground->line[i + 1].Y()}));
  for (const auto& e : habitableDaylight(document))
    if (gp_Vec(e.outward).Dot(gp_Vec(viewer)) >= 0.7) later.push_back(placing::segment(Pen::Visible, uv(e.centre), {uv(e.centre).X(), uv(e.top).Y()}));
  struct Named {
    int count = 0;
    std::vector<std::string> heights;  // each once
    std::vector<gp_Pnt2d> tips;
  };
  std::map<std::string, Named> names;
  std::vector<placing::Box2> signs;
  bool signed_ = false, sized = false;
  constexpr double kHalf = 2.0;  // paper mm: a sign's half
  const double high = std::max(2.5, view.markTextHeight);
  // Its name by it on the wall, in two lines, where there is room: only what has none goes on a leader off the building, so that
  // the finishes' leaders keep their places.
  const auto namedBeside = [&](const Part& p, const placing::Box2& b) {
    std::vector<std::string> lines{p.name};
    if (const std::string second = p.rest + (p.rest.empty() || p.height.empty() ? "" : " ") + p.height; !second.empty()) lines.push_back(second);
    double wide = 0;
    for (const std::string& l : lines) wide = std::max(wide, placing::wordWidth(l, high) * sp);
    const double pitch = high * 1.35 * sp, tall = pitch * static_cast<double>(lines.size() - 1) + high * sp, gap = 0.8 * sp;
    const double cx = (b.x0 + b.x1) / 2, cy = (b.y0 + b.y1) / 2;
    std::vector<gp_Pnt2d> places;
    for (const double up : {0.0, 1.5, -1.5, 3.0, -3.0, 4.5, -4.5})
      for (const double side : {1.0, -1.0}) places.push_back({side > 0 ? b.x1 + gap + wide / 2 : b.x0 - gap - wide / 2, cy + up * sp});
    for (const double along : {0.0, 0.3, -0.3})
      for (const double side : {1.0, -1.0}) places.push_back({cx + along * wide, side > 0 ? b.y1 + gap + tall / 2 : b.y0 - gap - tall / 2});
    for (const gp_Pnt2d& at : places) {
      placing::Box2 box;
      box.add({at.X() - wide / 2, at.Y() - tall / 2}), box.add({at.X() + wide / 2, at.Y() + tall / 2});
      if (box.x0 < lo.X() || box.x1 > hi.X() || box.y1 > hi.Y() || (p.standing && box.y0 < b.y0 - 1.0)) continue;
      const placing::Box2 wider = box.grown(0.4 * sp);
      if (std::any_of(signs.begin(), signs.end(), [&](const placing::Box2& o) { return o.meets(wider); }) || !offOpenings(box)) continue;
      std::vector<Item> words;
      for (std::size_t k = 0; k < lines.size(); ++k)
        words.push_back(placing::word(Pen::Text, {at.X(), at.Y() + pitch * ((static_cast<double>(lines.size()) - 1) / 2 - static_cast<double>(k))}, lines[k], high));
      if (!std::all_of(words.begin(), words.end(), [&](const Item& w) { return textIsClear(w, kept, sp, 0.8) && textIsClear(w, view.items, sp, 0.3) && textIsClear(w, later, sp, 0.3); })) continue;
      signs.push_back(box);
      view.items.insert(view.items.end(), words.begin(), words.end());
      return true;
    }
    return false;
  };
  for (const Part& p : parts) {
    if (gp_Vec(p.n).Dot(gp_Vec(viewer)) < 0.7) continue;
    if (!p.edge.empty()) {
      std::vector<gp_Pnt2d> tips;
      for (const gp_Pnt& e : p.edge)
        if (seenFromViewer(document, e.Translated(gp_Vec(viewer) * 100.0), viewer, p.wall, 1e7)) tips.push_back(uv(e));
      if (tips.empty()) continue;
      Named& n = names[p.name];
      ++n.count;
      n.tips.insert(n.tips.end(), tips.begin(), tips.end());
      continue;
    }
    if (!seenFromViewer(document, p.at, viewer, p.wall, 1e7)) continue;
    gp_Pnt2d c = uv(p.at);
    if (p.standing && !ground) c.SetY(c.Y() + kHalf * sp);
    const auto onLeader = [&](const std::vector<gp_Pnt2d>& tips) {
      Named& n = names[p.name + (p.rest.empty() ? "" : " ") + p.rest];
      ++n.count;
      if (!p.height.empty() && std::find(n.heights.begin(), n.heights.end(), p.height) == n.heights.end()) n.heights.push_back(p.height);
      n.tips.insert(n.tips.end(), tips.begin(), tips.end());
    };
    if (p.diameter) {
      Item ring;
      ring.kind = Item::Kind::Arc;
      ring.pen = Pen::Visible;
      ring.centre = c, ring.radius = *p.diameter / 2, ring.sweep = 2 * M_PI;
      view.items.push_back(ring);
      sized = true;
      placing::Box2 b;
      b.add(c);
      signs.push_back(b.grown(ring.radius));
      if (namedBeside(p, signs.back())) continue;
      std::vector<gp_Pnt2d> tips;
      for (const auto& [x, y] : {std::pair{-1.0, 0.0}, std::pair{1.0, 0.0}, std::pair{0.0, 1.0}, std::pair{0.0, -1.0}})
        tips.push_back(c.Translated(gp_Vec2d(x, y) * ring.radius));
      onLeader(tips);
      continue;
    }
    signed_ = true;
    // None in the ground: it stands on it (on the GL's line when that is just over the ground: it ran through the letter).
    const auto standsAt = [&](double u) {
      const double g = ground->at(u);
      return zero + (level > g && level - g < 1.5 * sp ? level : g) + kHalf * sp;
    };
    if (ground) c.SetY(std::max(c.Y(), standsAt(c.X())));
    // On its place; beside another sign, an opening's mark or drawn lines, stepped off it with a short line back.
    const auto boxAt = [&](const gp_Pnt2d& q) {
      placing::Box2 b;
      b.add(q);
      return b.grown(kHalf * sp);
    };
    const auto free = [&](const gp_Pnt2d& q, bool lines, bool off) {
      const placing::Box2 b = boxAt(q).grown(0.3 * sp);
      if (std::any_of(signs.begin(), signs.end(), [&](const placing::Box2& o) { return o.meets(b); }) || (off && !offOpenings(b))) return false;
      const Item word = placing::word(Pen::Text, q, p.letter, 2.5);
      return textIsClear(word, kept, sp, 1.0) && (!lines || (textIsClear(word, view.items, sp, 0.1) && textIsClear(word, later, sp, 0.1)));
    };
    gp_Pnt2d at = c;
    bool found = false;
    for (const auto& [lines, off] : {std::pair{true, true}, std::pair{false, true}, std::pair{false, false}})
      for (int ring = 0; ring <= (lines ? 3 : 6) && !found; ++ring)
        for (int k = 0; k < (ring == 0 ? 1 : 8) && !found; ++k) {
          const double a = M_PI / 4 * k;
          const gp_Pnt2d q = c.Translated(gp_Vec2d(std::cos(a), std::sin(a)) * (ring * 4.6 * sp));
          if (q.Y() > std::min(c.Y(), ground ? standsAt(q.X()) : c.Y()) - 1.0 && free(q, lines, off)) at = q, found = true;
        }
    const placing::Box2 b = boxAt(at);
    signs.push_back(b);
    Item box;
    box.kind = Item::Kind::Polyline;
    box.pen = Pen::Visible;
    box.closed = true;
    box.points = {{b.x0, b.y0}, {b.x1, b.y0}, {b.x1, b.y1}, {b.x0, b.y1}};
    view.items.push_back(box);
    view.items.push_back(placing::word(Pen::Text, at, p.letter, 2.5));
    if (at.Distance(c) > 1.0) {
      const gp_Vec2d d(at, c);
      const double reach = kHalf * sp / std::max(std::abs(d.X()), std::abs(d.Y()));
      view.items.push_back(placing::segment(Pen::Visible, at.Translated(d * reach), c));
      Item dot;
      dot.kind = Item::Kind::Arc;
      dot.pen = Pen::Visible;
      dot.centre = c, dot.radius = 0.5 * sp, dot.sweep = 2 * M_PI;
      view.items.push_back(dot);
    }
    if (namedBeside(p, b)) continue;
    const double y = (b.y0 + b.y1) / 2, x = (b.x0 + b.x1) / 2;
    onLeader({gp_Pnt2d(b.x0, y), gp_Pnt2d(b.x1, y), gp_Pnt2d(x, b.y1), gp_Pnt2d(x, b.y0)});
  }
  for (auto& [name, n] : names) {
    if (n.tips.empty()) continue;
    if (name.rfind("竪樋", 0) == 0)  // the roof's parts' own word for it (addRoofPartElevationMarks)
      view.bracingMarks.erase(std::remove_if(view.bracingMarks.begin(), view.bracingMarks.end(), [](const View::BracingMark& m) { return m.text == "竪樋"; }),
                              view.bracingMarks.end());
    std::string words = name;
    std::sort(n.heights.begin(), n.heights.end());
    for (std::size_t i = 0; i < n.heights.size(); ++i) words += (i ? "・" : " ") + n.heights[i];
    View::BracingMark mark{n.tips.front(), words + (n.count > 1 ? "（" + std::to_string(n.count) + " か所）" : ""), view.markTextHeight};
    mark.seenAt.assign(n.tips.begin() + 1, n.tips.end());
    mark.material = true;
    mark.lo = lo, mark.hi = hi;
    view.bracingMarks.push_back(std::move(mark));
  }
  if (signed_ || sized)
    view.calculationNotes.push_back(std::string("外壁に付く物は、入力した位置に描いています。") + (sized ? "丸は換気の穴の径（フードの大きさではない）。" : "") +
                                    (signed_ ? "四角の中に字の物は大きさが未入力で、記号の大きさは実寸ではありません。" : ""));
  std::string missing;
  for (const Untold& u : untold)
    if (u.way ? gp_Vec(*u.way).Dot(gp_Vec(viewer)) > 0.7 : viewer.Y() < -0.7) missing += (missing.empty() ? "" : "／") + u.words;
  if (!missing.empty()) view.calculationNotes.push_back("外壁での位置が分からず描いていない物：" + missing + "。");
}
}  // namespace sbr::draw::detail
