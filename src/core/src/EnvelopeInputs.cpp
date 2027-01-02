// docs/lanes/energy1.md (A3-2 段1): the envelope's input table. See EnvelopeInputs.h.
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/OpenAir.h"  // lane drawreview7b
#include "KeptArguments.h"  // lane fuzz1
#include "sbr/doc/EarthFloor.h"  // docs/lanes/doma.md
#include "sbr/doc/LoweredFloor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <set>

#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <gp_Pln.hxx>
#include <BRepGProp.hxx>
#include <BRepGProp_Face.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepTools.hxx>
#include <GProp_GProps.hxx>
#include <TopoDS_Face.hxx>
#include <BRep_Tool.hxx>
#include <TopoDS_Vertex.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <nlohmann/json.hpp>

#include "sbr/WallTypes.h"
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofLayers.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/geom/Measure.h"

#include "ThicknessText.h"  // lane tablefix

namespace sbr::doc {
namespace {

using nlohmann::json;

constexpr const char* kKey = "envelope";

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

json envelopeJson(const Object& o) {
  json j = json::parse(attr(o, kKey), nullptr, false);
  return j.is_object() ? j : json::object();
}

std::string text(const json& j, const char* key) {
  const auto it = j.find(key);
  return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

std::string fixed(double v, int decimals) {
  char t[48];
  std::snprintf(t, sizeof t, "%.*f", decimals, v);
  return t;
}

double round2(double v) { return std::round(v * 100.0) / 100.0; }

std::string levelNameOf(const Document& document, const std::string& id) {
  for (const FloorLevel& l : document.settings().levels)
    if (l.id == id) return l.name;
  return {};
}

// The level a height stands on: the highest at or below z (+ 1 mm).
std::string levelAt(const Document& document, double z) {
  const FloorLevel* best = nullptr;
  for (const FloorLevel& l : document.settings().levels)
    if (l.elevation <= z + 1.0 && (!best || l.elevation > best->elevation)) best = &l;
  return best ? best->name : std::string();
}

bool interiorWallType(const std::string& type) {
  if (type.empty()) return false;
  const auto preset = construction::wallType(type);
  return preset && !preset->exterior;
}

// Faces of a world shape whose normal's z is above `minZ` (up) or below `maxZ`: their area and their plan area.
std::pair<double, double> facesArea(const TopoDS_Shape& shape, bool up, double limit,
                                    const std::function<bool(const TopoDS_Face&)>& without = {}) {
  double area = 0.0, plan = 0.0;
  for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    double u0, u1, v0, v1;
    BRepTools::UVBounds(face, u0, u1, v0, v1);
    BRepGProp_Face props(face);
    gp_Pnt at;
    gp_Vec normal;
    props.Normal((u0 + u1) / 2, (v0 + v1) / 2, at, normal);
    if (normal.Magnitude() < 1e-12) continue;
    const double nz = normal.Z() / normal.Magnitude();
    if (up ? nz <= limit : nz >= -limit) continue;
    if (without && without(face)) continue;
    const double a = geom::area(face);
    area += a;
    plan += a * std::abs(nz);
  }
  return {area, plan};
}

double polygonArea(const std::vector<gp_Pnt>& points) {
  double twice = 0.0;
  for (std::size_t i = 0; i < points.size(); ++i) {
    const gp_Pnt& a = points[i];
    const gp_Pnt& b = points[(i + 1) % points.size()];
    twice += a.X() * b.Y() - b.X() * a.Y();
  }
  return std::abs(twice) / 2.0;
}

// The plan direction (x, y) against 真北 in 8 directions (付録C).
std::string directionOf(double x, double y, double northAngle) {
  static const char* names[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  double bearing = std::atan2(x, y) * 180.0 / 3.14159265358979323846 - northAngle;  // clockwise from north
  bearing = std::fmod(std::fmod(bearing, 360.0) + 360.0, 360.0);
  return names[static_cast<int>(std::floor((bearing + 22.5) / 45.0)) % 8];
}

// From a plan point to a wall's centre line, the line taken `extend` past both ends (walls' lines stop short of the
// corners they butt into).
double distanceToSegment(double px, double py, const gp_Pnt& a, const gp_Pnt& b, double extend = 0.0) {
  const double dx = b.X() - a.X(), dy = b.Y() - a.Y();
  const double len = std::hypot(dx, dy);
  if (len <= 0) return std::hypot(px - a.X(), py - a.Y());
  const double s = std::clamp(((px - a.X()) * dx + (py - a.Y()) * dy) / len, -extend, len + extend);
  return std::hypot(px - (a.X() + s * dx / len), py - (a.Y() + s * dy / len));
}

// Lane handcheck1 (第二節 付録A A.1.1: 壁心間): the end of an envelope wall on the rooms' 壁芯 corner next to it. A wall's own
// line is the middle of its built thickness (the finish outside is thicker than the board inside) and runs past the corner.
gp_Pnt onRoomCorner(const gp_Pnt& end, const std::vector<RoomInfo>& rooms) {
  gp_Pnt best = end;
  double nearest = 120.0;
  for (const RoomInfo& r : rooms)
    for (const gp_Pnt& c : r.centre) {
      const double d = std::hypot(c.X() - end.X(), c.Y() - end.Y());
      if (d < nearest) nearest = d, best = gp_Pnt(c.X(), c.Y(), end.Z());
    }
  return best;
}
// A wall's lines are the pieces between its openings: the pieces of one straight run as one line, end to end.
using WallLine = std::pair<gp_Pnt, gp_Pnt>;
std::vector<WallLine> straightRuns(const std::vector<WallLine>& pieces) {
  std::vector<WallLine> runs;
  for (const WallLine& piece : pieces) {
    bool joined = false;
    for (WallLine& run : runs) {
      const double dx = run.second.X() - run.first.X(), dy = run.second.Y() - run.first.Y(), length = std::hypot(dx, dy);
      if (length < 1.0) continue;
      const auto off = [&](const gp_Pnt& p) { return std::abs((p.X() - run.first.X()) * -dy + (p.Y() - run.first.Y()) * dx) / length; };
      if (off(piece.first) > 20.0 || off(piece.second) > 20.0) continue;
      const gp_Pnt start = run.first;
      const auto along = [&](const gp_Pnt& p) { return ((p.X() - start.X()) * dx + (p.Y() - start.Y()) * dy) / length; };
      for (const gp_Pnt& p : {piece.first, piece.second})
        if (along(p) < along(run.first)) run.first = p;
        else if (along(p) > along(run.second)) run.second = p;
      joined = true;
      break;
    }
    if (!joined) runs.push_back(piece);
  }
  return runs;
}
// The run moved sideways onto the rooms' 壁芯 (the middle of the built thickness lies off it).
WallLine onRoomLine(const gp_Pnt& a, const gp_Pnt& b, const std::vector<RoomInfo>& rooms) {
  const double dx = b.X() - a.X(), dy = b.Y() - a.Y(), length = std::hypot(dx, dy);
  if (length < 1.0) return {a, b};
  const auto aside = [&](const gp_Pnt& p) {
    const gp_Pnt q = onRoomCorner(p, rooms);
    return std::pair(q.Distance(p) > 1e-9, ((q.X() - p.X()) * -dy + (q.Y() - p.Y()) * dx) / length);
  };
  const auto first = aside(a), second = aside(b);
  const double by = first.first ? first.second : second.second;
  const gp_Vec move(-dy / length * by, dx / length * by, 0.0);
  return {a.Translated(move), b.Translated(move)};
}

// Lane handcheck1: an insulated ceiling's underside edges, where the walls along them stop (付録A 表1 天井高さレベル).
struct CeilingEdge {
  gp_Pnt a, b;
  std::string name;
};
void ceilingEdges(const TopoDS_Shape& shape, const std::string& name, std::vector<CeilingEdge>& out) {
  for (TopExp_Explorer f(shape, TopAbs_FACE); f.More(); f.Next()) {
    const TopoDS_Face face = TopoDS::Face(f.Current());
    double u0, u1, v0, v1;
    BRepTools::UVBounds(face, u0, u1, v0, v1);
    BRepGProp_Face props(face);
    gp_Pnt at;
    gp_Vec normal;
    props.Normal((u0 + u1) / 2, (v0 + v1) / 2, at, normal);
    if (normal.Magnitude() < 1e-12 || normal.Z() / normal.Magnitude() > -0.3) continue;
    for (TopExp_Explorer e(face, TopAbs_EDGE); e.More(); e.Next()) {
      const TopoDS_Edge edge = TopoDS::Edge(e.Current());
      if (BRep_Tool::Degenerated(edge)) continue;
      const BRepAdaptor_Curve curve(edge);
      out.push_back({curve.Value(curve.FirstParameter()), curve.Value(curve.LastParameter()), name});
    }
  }
}

// A wall cut down to the insulated ceilings along it: over each ceiling's own stretch of the wall only (a wall that runs
// past a 下屋 keeps its whole storey under the upper floor). `a`, `b`: the wall's line; the names of the ceilings met.
TopoDS_Shape upToCeilings(const TopoDS_Shape& wall, const gp_Pnt& a, const gp_Pnt& b, double bottom, double top,
                          const std::vector<CeilingEdge>& edges, std::set<std::string>& met, bool& whole) {
  const double dx = b.X() - a.X(), dy = b.Y() - a.Y(), length = std::hypot(dx, dy);
  whole = false;
  if (length < 1.0) return wall;
  const double ux = dx / length, uy = dy / length;
  struct Stretch {
    double s0, s1, z0, z1;
    std::string name;
  };
  std::vector<Stretch> found;
  const auto along = [&](const gp_Pnt& p) { return (p.X() - a.X()) * ux + (p.Y() - a.Y()) * uy; };
  const auto off = [&](const gp_Pnt& p) { return std::abs((p.X() - a.X()) * -uy + (p.Y() - a.Y()) * ux); };
  for (const CeilingEdge& e : edges) {
    if (off(e.a) > 300.0 || off(e.b) > 300.0) continue;
    Stretch s{along(e.a), along(e.b), e.a.Z(), e.b.Z(), e.name};
    if (s.s0 > s.s1) std::swap(s.s0, s.s1), std::swap(s.z0, s.z1);
    if (std::min(s.s1, length) - std::max(s.s0, 0.0) < 100.0) continue;
    if (std::min(s.z0, s.z1) <= bottom + 300.0 || std::min(s.z0, s.z1) >= top - 1.0) continue;
    found.push_back(s);
  }
  // Of two over one another (a wall two storeys high), the upper one's.
  std::vector<Stretch> kept;
  for (const Stretch& s : found)
    if (std::none_of(found.begin(), found.end(), [&](const Stretch& o) {
          return o.z0 + o.z1 > s.z0 + s.z1 + 600.0 && std::min(o.s1, s.s1) - std::max(o.s0, s.s0) > (s.s1 - s.s0) / 2;
        }))
      kept.push_back(s);
  if (kept.empty()) return wall;
  // A ceiling stops at the walls' faces: out to the wall's end beside it, or to the middle of the partition beside it.
  TopoDS_Shape cut = wall;
  double covered = 0.0;
  for (Stretch s : kept) {
    const double slope = (s.z1 - s.z0) / (s.s1 - s.s0);
    const double to0 = s.s0 < 300.0 ? -1000.0 : s.s0 - 65.0, to1 = s.s1 > length - 300.0 ? length + 1000.0 : s.s1 + 65.0;
    covered += std::min(to1, length) - std::max(to0, 0.0);
    const auto at = [&](double along1, double z) { return gp_Pnt(a.X() + ux * along1 + uy * 1000.0, a.Y() + uy * along1 - ux * 1000.0, z); };
    const double low0 = s.z0 + slope * (to0 - s.s0), low1 = s.z1 + slope * (to1 - s.s1), high = std::max({top, low0, low1}) + 1000.0;
    BRepBuilderAPI_MakePolygon ring(at(to0, low0), at(to1, low1), at(to1, high), at(to0, high), true);
    if (!ring.IsDone()) continue;
    BRepBuilderAPI_MakeFace face(ring.Wire(), true);
    if (!face.IsDone()) continue;
    const TopoDS_Shape over = BRepPrimAPI_MakePrism(face.Face(), gp_Vec(-uy * 2000.0, ux * 2000.0, 0.0)).Shape();
    KeptArguments<BRepAlgoAPI_Cut> made(cut, over);
    if (!made.IsDone() || made.Shape().IsNull()) continue;
    cut = made.Shape();
    met.insert(s.name);
  }
  whole = covered > length - 100.0;
  return cut;
}

// The upright section of a wall along its line: its area, length and foot (a top that leans with the roof is at the 壁芯's
// own height there, 軒高, not the outer face's).
struct WallSection {
  double area = 0.0, lo = 1e18, hi = -1e18, foot = 1e18;
};
std::optional<WallSection> sectionAlong(const TopoDS_Shape& wall, const gp_Pnt& a, const gp_Pnt& b) {
  const gp_Vec along(b.X() - a.X(), b.Y() - a.Y(), 0.0);
  if (along.Magnitude() < 1.0) return std::nullopt;
  const gp_Vec unit = along.Normalized();
  const gp_Pln plane(a, gp_Dir(-unit.Y(), unit.X(), 0.0));
  KeptArguments<BRepAlgoAPI_Common> common(wall, BRepBuilderAPI_MakeFace(plane, -1e6, 1e6, -1e6, 1e6).Shape());
  if (!common.IsDone() || common.Shape().IsNull()) return std::nullopt;
  WallSection out;
  for (TopExp_Explorer f(common.Shape(), TopAbs_FACE); f.More(); f.Next()) {
    out.area += geom::area(TopoDS::Face(f.Current()));
    for (TopExp_Explorer v(f.Current(), TopAbs_VERTEX); v.More(); v.Next()) {
      const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
      const double s = gp_Vec(a, p).Dot(unit);
      out.lo = std::min(out.lo, s), out.hi = std::max(out.hi, s), out.foot = std::min(out.foot, p.Z());
    }
  }
  if (out.area <= 0 || out.hi - out.lo <= 1.0) return std::nullopt;
  return out;
}

const char* kAreaNote =
    "面積：壁は壁芯の長さ×平均の高さ（壁の心の断面の面積÷長さ。妻壁の三角も形のまま）から開口を引いた物、床は床の上の面、天井は室の壁芯まで、屋根は外壁の線"
    "（屋根の外形）の内側を勾配なりに、開口は幅×高さ。m² で 100 分の 1 未満を四捨五入（建研 第三章第二節 付録A）。付録A 表1 "
    "の高さの基準：1 階の壁の下端は床レベル（床断熱）か基礎天端（基礎断熱。その下は基礎壁の行）、天井断熱の天井の上の壁"
    "（妻壁の三角など）は入れない。屋根断熱は形のまま（軒高・屋根まで）。";

std::string adjacentGuessFor(const std::string& part) {
  if (part == "floor") return "close";     // 外気に通じる床裏 (床断熱の 1 階の床)
  if (part == "ceiling") return "open";    // 小屋裏 (外気に通じる空間と読む。Web の選択肢で確かめる)
  return "outside";
}

std::string methodGuessFor(const std::string& part, const std::string& placement, const std::string& position) {
  if (placement == "outside" || position == "beam_top") return "outside";
  if (placement == "inside") return "other";
  if (placement == "fill" || placement.empty()) {
    if (part == "wall") return "pillar";
    if (part == "ceiling") return "beam";
    if (part == "roof") return "rafter";
  }
  return {};  // floors: the 工法 is the person's (5 rows)
}

void readInsulation(const Object& o, EnvelopePart& p) {
  const json j = json::parse(attr(o, "insulation"), nullptr, false);
  if (!j.is_object()) return;
  p.material = j.value("material", std::string());
  p.thickness = j.value("thickness_mm", 0.0);
  p.conductivity = j.value("conductivity", 0.0);
  p.resistance = j.value("resistance", 0.0);
  p.placement = j.value("placement", std::string());
  p.position = j.value("position", std::string());
}

std::string insulationCell(const EnvelopePart& p) {
  if (p.material.empty()) return {};
  std::string t = p.material + " " + thicknessText(p.thickness) + " mm";
  if (p.conductivity > 0) t += "　λ " + fixed(p.conductivity, 3);
  const double r = p.resistance > 0 ? p.resistance : p.conductivity > 0 ? p.thickness / 1000.0 / p.conductivity : 0.0;
  if (r > 0) t += "　R " + fixed(r, 2);
  if (p.placement == "fill") t += "　充填";
  else if (p.placement == "outside") t += "　外張り";
  else if (p.placement == "inside") t += "　内張り";
  if (p.position == "beam_top") t += "（桁上）";
  return t;
}

void fillPartInputs(EnvelopePart& p, const Object& o) {
  const json e = envelopeJson(o);
  const std::string adjacent = text(e, "adjacent"), method = text(e, "method");
  p.adjacentGiven = !adjacent.empty();
  p.adjacent = p.adjacentGiven ? adjacent : adjacentGuessFor(p.part);
  readInsulation(o, p);
  p.methodGiven = !method.empty();
  p.method = p.methodGiven ? method : methodGuessFor(p.part, p.placement, p.position);
  if (p.material.empty()) p.missing.push_back("断熱の仕様");
  if (p.method.empty()) p.missing.push_back("工法・断熱の位置");
}

// --- docs/lanes/energy3.md ---

// The foundation's stems (their top, width from the foundation's inputs, insulation, the scope given) and slabs.
EnvelopeFoundation foundationOf(const Document& document, std::vector<const Object*>& slabs) {
  EnvelopeFoundation f;
  for (const Object& o : document.objects()) {
    if (o.shape.IsNull()) continue;
    const std::string kind = attr(o, "kind");
    if (kind == "foundation_slab") {
      slabs.push_back(&o);
      continue;
    }
    if (kind != "foundation_stem") continue;
    const Bnd_Box b = document.worldBounds(o);
    if (b.IsVoid()) continue;
    const bool insulated = !attr(o, "insulation").empty();
    if (!f.any || (insulated && !f.insulated)) f.stem = o.id;
    f.stemTop = f.any ? std::max(f.stemTop, b.CornerMax().Z()) : b.CornerMax().Z();
    f.any = true;
    f.insulated |= insulated;
    const std::string scope = text(envelopeJson(o), "foundation");
    if (!scope.empty()) {
      f.scope = scope;
      f.scopeGiven = true;
    }
    if (f.stemWidth <= 0)
      if (const Object* root = document.find(attr(o, "foundation_owner"))) {
        const json m = json::parse(attr(*root, "foundation_plan"), nullptr, false);
        if (m.is_object() && m.contains("inputs") && m.at("inputs").is_object())
          f.stemWidth = m.at("inputs").value("stem_width", 0.0);
      }
  }
  return f;
}

// 基礎断熱 (whole) when the stems carry insulation and no lowest floor does; else 床断熱 with earth floors (earth).
std::string foundationScopeGuess(const Document& document, bool stemsInsulated) {
  if (!stemsInsulated) return "earth";
  std::optional<double> lowestWall;
  for (const Object& o : document.objects())
    if (attr(o, "kind") == "wall" && !o.shape.IsNull()) {
      const Bnd_Box b = document.worldBounds(o);
      if (!b.IsVoid()) lowestWall = std::min(lowestWall.value_or(1e18), b.CornerMin().Z());
    }
  for (const Object& o : document.objects())
    if (attr(o, "kind") == "slab" && !o.shape.IsNull() && !attr(o, "insulation").empty()) {
      const Bnd_Box b = document.worldBounds(o);
      if (!b.IsVoid() && lowestWall && b.CornerMax().Z() <= *lowestWall + 600.0) return "earth";
    }
  return "whole";
}

// The top of a mat foundation's slab under a point (its upward face there), when there is one.
std::optional<double> slabTopAt(const Document& document, const std::vector<const Object*>& slabs, double x, double y) {
  std::optional<double> top;
  for (const Object* s : slabs)
    for (TopExp_Explorer e(document.worldShape(*s), TopAbs_FACE); e.More(); e.Next()) {
      const TopoDS_Face face = TopoDS::Face(e.Current());
      BRepAdaptor_Surface surface(face);
      if (surface.GetType() != GeomAbs_Plane) continue;
      gp_Dir n = surface.Plane().Axis().Direction();
      if (face.Orientation() == TopAbs_REVERSED) n.Reverse();
      if (n.Z() < 0.99) continue;
      const double z = surface.Plane().Location().Z();
      BRepClass_FaceClassifier inside(face, gp_Pnt(x, y, z), 1.0);
      if (inside.State() == TopAbs_IN || inside.State() == TopAbs_ON) top = std::max(top.value_or(-1e18), z);
    }
  return top;
}

// A plan polygon as a face at z 0 (nothing when it cannot be made).
TopoDS_Shape planFace(const std::vector<gp_Pnt>& points) {
  BRepBuilderAPI_MakePolygon polygon;
  std::optional<gp_Pnt> last;
  int n = 0;
  for (const gp_Pnt& p : points) {
    const gp_Pnt q(p.X(), p.Y(), 0.0);
    if (last && last->Distance(q) < 1.0) continue;
    polygon.Add(q);
    last = q;
    ++n;
  }
  if (n < 3) return {};
  polygon.Close();
  if (!polygon.IsDone()) return {};
  BRepBuilderAPI_MakeFace face(polygon.Wire(), true);
  return face.IsDone() ? face.Shape() : TopoDS_Shape();
}

double shapeArea(const TopoDS_Shape& s) {
  if (s.IsNull()) return 0.0;
  GProp_GProps props;
  BRepGProp::SurfaceProperties(s, props);
  return std::abs(props.Mass());
}

}  // namespace

const std::vector<EnvelopeChoice>& envelopeAdjacentChoices() {
  static const std::vector<EnvelopeChoice> c = {
      {"outside", "外気", "Outside"},
      {"open", "外気に通じる空間（小屋裏など）", "Open"},
      {"close", "外気に通じていない空間・外気に通じる床裏", "Close"},
      {"separator", "住戸・住戸と同様の熱的環境の空間・外気に通じていない床裏", "Separator"},
      {"separator_zero", "住戸（温度差係数を 0 とする要件を満たす）", "SeparatorZero"},
      {"none", "外皮でない（表から外す）", ""}};
  return c;
}

std::vector<EnvelopeChoice> envelopeMethodChoices(const std::string& part) {
  std::vector<EnvelopeChoice> c;
  if (part == "wall") c = {{"pillar", "柱・間柱間に断熱", ""}};
  else if (part == "floor")
    c = {{"floor_beam_joist", "床梁工法・根太間断熱", ""},
         {"sleeper_joist", "束立大引工法・根太間断熱", ""},
         {"sleeper_between", "束立大引工法・大引間断熱", ""},
         {"rigid", "剛床工法", ""},
         {"flush_joist", "床梁土台同面工法・根太間断熱", ""}};
  else if (part == "ceiling") c = {{"beam", "桁・梁間に断熱", ""}};
  else if (part == "roof") c = {{"rafter", "たるき間に断熱", ""}};
  else return c;
  c.push_back({"outside", "外張断熱", ""});
  c.push_back({"other", "その他（詳細計算など）", ""});
  return c;
}

const std::vector<EnvelopeChoice>& envelopeFrameChoices() {
  static const std::vector<EnvelopeChoice> c = {{"wood_resin", "木製・樹脂製", ""},
                                                {"composite", "木又は樹脂と金属の複合", ""},
                                                {"metal", "金属製・その他", ""}};
  return c;
}

std::string envelopeChoiceLabel(const std::vector<EnvelopeChoice>& choices, const std::string& code) {
  for (const auto& c : choices)
    if (code == c.code) return c.label;
  return code;
}

std::string envelopePartLabel(const std::string& part) {
  if (part == "roof") return "屋根";
  if (part == "ceiling") return "天井";
  if (part == "wall") return "外壁";
  if (part == "floor") return "床";
  if (part == "door") return "ドア";
  if (part == "window") return "窓";
  if (part == "earth_floor") return "土間床等";
  if (part == "foundation_wall") return "基礎壁";  // docs/lanes/energy3.md
  return part;
}

std::string envelopeDirectionLabel(const std::string& d) {
  static const std::map<std::string, std::string> names = {{"N", "北"}, {"NE", "北東"}, {"E", "東"}, {"SE", "南東"},
                                                           {"S", "南"}, {"SW", "南西"}, {"W", "西"}, {"NW", "北西"},
                                                           {"top", "上面"}, {"bottom", "下面"}};
  const auto it = names.find(d);
  return it == names.end() ? std::string("未入力") : it->second;
}

double virtualOccupants(double a) {
  if (a < 30.0) return 1.0;
  if (a < 120.0) return a / 30.0;
  return 4.0;
}

std::string envelopePartKindOf(const Object& o) {
  const std::string kind = attr(o, "kind");
  if (kind == "wall") return "wall";
  if (kind == "slab") return "floor";
  if (kind == "ceiling") return "ceiling";
  if (kind == "roof") return "roof";
  return {};
}

std::string envelopeFrameOf(const Document& document, const ObjectId& wall, const std::string& openingId) {
  const Object* o = document.find(wall);
  if (!o) return {};
  const json e = envelopeJson(*o);
  const auto frames = e.find("frames");
  if (frames == e.end() || !frames->is_object()) return {};
  return text(*frames, openingId.c_str());
}

static EnvelopeInputs envelopeInputsMade(const Document& document) {
  EnvelopeInputs out;
  if (const auto& site = document.settings().siteBoundary)
    if (const Object* outline = document.find(site->outline)) out.region = attr(*outline, "energy_region");
  if (const auto& north = document.settings().siteNorth) {
    out.northGiven = true;
    out.northAngle = north->angle;
    out.northSource = north->source;
  }
  const OpeningSchedule openings = openingSchedule(document);
  const auto rooms = Modeler::roomsIn(document);
  const RoomSchedule schedule = roomSchedule(document);

  // The lowest floor: walls' bottoms.
  std::optional<double> lowestWall;
  for (const Object& o : document.objects())
    if (attr(o, "kind") == "wall" && !o.shape.IsNull()) {
      const Bnd_Box b = document.worldBounds(o);
      if (!b.IsVoid()) lowestWall = std::min(lowestWall.value_or(1e18), b.CornerMin().Z());
    }

  // docs/lanes/energy3.md: the foundation (基礎断熱 or 床断熱), the lowest floor level and the insulated ceilings, for the
  // levels of 第二節 付録A 表1 (床断熱 床レベル, 基礎断熱 土間床上端・地盤面, 天井断熱 天井高さ, 屋根断熱 軒高).
  std::vector<const Object*> foundationSlabs;
  EnvelopeFoundation& foundation = out.foundation;
  foundation = foundationOf(document, foundationSlabs);
  if (foundation.scope != "whole" && foundation.scope != "earth") foundation.scopeGiven = false;
  if (!foundation.scopeGiven) foundation.scope = foundationScopeGuess(document, foundation.insulated);
  const bool wholeFoundation = foundation.any && foundation.scope == "whole";
  std::optional<double> lowestFL;
  for (const RoomInfo& r : rooms)
    for (const FloorLevel& l : document.settings().levels)
      if (l.id == r.level) lowestFL = std::min(lowestFL.value_or(1e18), l.elevation);
  std::vector<CeilingEdge> insulatedCeilings;  // 天井断熱 (not 桁上断熱: its level is the 桁, the walls' tops)
  struct InsulatedCeiling {  // lanes handcheck2, codereview20: every one, with the 桁's top of a 桁上断熱
    const Object* object;
    std::vector<CeilingEdge> edges;
    std::optional<double> beamTop;
  };
  std::vector<InsulatedCeiling> ceilingsOwn;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "ceiling" || o.shape.IsNull() || attr(o, "insulation").empty()) continue;
    if (text(envelopeJson(o), "adjacent") == "none") continue;
    const json ins = json::parse(attr(o, "insulation"), nullptr, false);
    InsulatedCeiling own{&o, {}, std::nullopt};
    ceilingEdges(document.worldShape(o), o.name, own.edges);
    if (ins.is_object() && ins.value("position", std::string()) == "beam_top") {
      const auto layer = ceilingInsulationLayer(document, o);
      if (!layer) continue;
      own.beamTop = layer->bottom;
    } else {
      insulatedCeilings.insert(insulatedCeilings.end(), own.edges.begin(), own.edges.end());
    }
    ceilingsOwn.push_back(std::move(own));
  }

  // --- walls ---
  struct WallFound {
    const Object* object;
    EnvelopePart part;
    std::vector<std::pair<gp_Pnt, gp_Pnt>> lines;
    double bottom = 0, top = 0;
  };
  std::vector<WallFound> walls;
  std::map<long long, std::vector<Modeler::WallLine>> linesAt;
  std::vector<OutwardQuery> queries;
  std::vector<EnvelopeMissing> notMade;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "wall" || o.shape.IsNull()) continue;
    const json e = envelopeJson(o);
    const std::string given = text(e, "adjacent");
    if (given == "none") continue;
    const std::string type = attr(o, "wall_type");
    if (given.empty() && interiorWallType(type)) continue;  // a partition (docs/350)
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    const double bottom = box.CornerMin().Z(), top = box.CornerMax().Z();
    const double mid = (bottom + top) / 2;
    const long long key = std::llround(mid);
    if (!linesAt.count(key)) linesAt[key] = Modeler::wallLines(document, mid);
    WallFound w{&o, {}, {}, bottom, top};
    for (const auto& l : linesAt[key])
      if (l.wall == o.id) w.lines.emplace_back(l.a, l.b);
    w.part.part = "wall";
    w.part.id = o.id;
    w.part.name = attr(o, "wall_type_name").empty() ? o.name : attr(o, "wall_type_name");
    w.part.level = levelAt(document, bottom + 1.0);
    if (w.lines.empty()) {
      // Not made by the wall tool (or reshaped): no centre line to measure.
      if (!type.empty() || !attr(o, "insulation").empty() || !given.empty())
        notMade.push_back({o.id, w.part.name, "壁芯の線が取れない壁（壁ツールで作り直すか、面積を図で）"});
      continue;
    }
    // Plain walls (no build-up, no insulation, no input) count only when one side is clear (an outer wall).
    walls.push_back(std::move(w));
    const auto& longest = *std::max_element(walls.back().lines.begin(), walls.back().lines.end(), [](const auto& a, const auto& b) {
      return a.first.Distance(a.second) < b.first.Distance(b.second);
    });
    const gp_Vec along(longest.first, longest.second);
    OutwardQuery q;
    q.wall = o.id;
    q.at = gp_Pnt((longest.first.X() + longest.second.X()) / 2, (longest.first.Y() + longest.second.Y()) / 2, mid);
    q.normal = along.Magnitude() > 1e-9 ? gp_Dir(-along.Y(), along.X(), 0.0) : gp_Dir(1, 0, 0);
    q.heights = {mid, bottom + 50.0, top - 50.0};
    queries.push_back(q);
  }
  std::vector<bool> undecided;  // lane drawreview7b
  const auto outwards = outwardDirections(document, queries, &undecided);
  std::map<ObjectId, std::optional<gp_Dir>> outwardOf;
  std::vector<std::pair<gp_Pnt, gp_Pnt>> envelopeLines;  // the envelope walls' centre lines (for earth floors)
  std::map<ObjectId, TopoDS_Shape> measuredOf;  // lanes handcheck2, codereview20: the walls with a row, as far as it goes
  for (std::size_t i = 0; i < walls.size(); ++i) {
    WallFound& w = walls[i];
    const Object& o = *w.object;
    const bool plain = attr(o, "wall_type").empty() && attr(o, "insulation").empty() && text(envelopeJson(o), "adjacent").empty();
    if (plain && !outwards[i]) {
      if (undecided[i]) notMade.push_back({o.id, w.part.name, kUndecidedSide});
      continue;
    }
    outwardOf[o.id] = outwards[i];
    double length = 0.0;
    for (const auto& [a, b] : w.lines) {
      const gp_Pnt a1 = onRoomCorner(a, rooms), b1 = onRoomCorner(b, rooms);
      length += std::hypot(b1.X() - a1.X(), b1.Y() - a1.Y());
      envelopeLines.emplace_back(a, b);
    }
    EnvelopePart& p = w.part;
    fillPartInputs(p, o);
    {  // docs/lanes/energy2b.md: a 通気層 in the build-up (表面熱伝達抵抗 表3.1)
      const json layers = json::parse(attr(o, "wall_layers"), nullptr, false);
      if (layers.is_array())
        for (const json& l : layers)
          if (l.is_object() && l.value("name", std::string()).find("通気") != std::string::npos) p.ventilated = true;
    }
    if (outwards[i] && out.northGiven) p.direction = directionOf(outwards[i]->X(), outwards[i]->Y(), out.northAngle);
    if (!outwards[i]) p.missing.push_back(undecided[i] ? std::string(kUndecidedSide) : std::string("外側（両側とも開いている／囲まれている）"));
    double openingArea = 0.0;
    for (const OpeningRow& r : openings.rows)
      if (r.host == o.id) openingArea += r.shape().area();
    // The height: the outer face's area (with its openings put back) over its length along the wall, so a gable wall
    // fitted up to the roof counts its triangle as it is; the box's height when the outer face is not found.
    double height = w.top - w.bottom;
    std::string heightWords;
    measuredOf[o.id] = document.worldShape(o);
    if (outwards[i]) {
      const gp_Dir out1 = *outwards[i];
      const gp_Vec along(-out1.Y(), out1.X(), 0.0);
      // docs/lanes/energy3.md (第二節 付録A 表1): 天井断熱 takes the wall up to the insulated ceiling over it (the gable
      // above is the 小屋裏's), the rest keeps its shape (屋根断熱: up to the roof).
      TopoDS_Shape measured = document.worldShape(o);
      const std::vector<WallLine> runs = straightRuns({w.lines.begin(), w.lines.end()});
      const auto& line = *std::max_element(runs.begin(), runs.end(), [](const auto& a, const auto& b) {
        return a.first.Distance(a.second) < b.first.Distance(b.second);
      });
      // Lane partshape1: a wall with its skirt past the sill from its foot (the skirt's own faces, the 水切り's among them, lie
      // one over the other); the base the table asks for is made up below.
      if (o.attributes.count("sill_skirt"))
        if (const auto foot = Modeler::wallFootZ(document, o); foot && *foot > w.bottom + 1.0 && *foot < w.top - 1.0) {
          double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
          for (const auto& [a, b] : w.lines) {
            x0 = std::min({x0, a.X(), b.X()}), y0 = std::min({y0, a.Y(), b.Y()});
            x1 = std::max({x1, a.X(), b.X()}), y1 = std::max({y1, a.Y(), b.Y()});
          }
          KeptArguments<BRepAlgoAPI_Common> common(measured, BRepPrimAPI_MakeBox(gp_Pnt(x0 - 2000, y0 - 2000, *foot),
                                                                   gp_Pnt(x1 + 2000, y1 + 2000, w.top + 1000)).Shape());
          if (common.IsDone() && !common.Shape().IsNull()) measured = common.Shape();
        }
      std::set<std::string> ceilings;
      bool whole = false;
      for (const auto& [a, b] : runs) measured = upToCeilings(measured, a, b, w.bottom, w.top, insulatedCeilings, ceilings, whole);
      if (!ceilings.empty()) {
        std::string names;
        for (const std::string& n : ceilings) names += (names.empty() ? "" : "・") + n;
        heightWords = whole ? "上端は天井 " + names + " の高さ（天井断熱）" : "天井 " + names + " に沿う所の上端はその天井の高さ（天井断熱）";
      }
      measuredOf[o.id] = measured;
      double faceArea = 0.0, lo = 1e18, hi = -1e18, zlo = 1e18;
      for (TopExp_Explorer e(measured, TopAbs_FACE); e.More(); e.Next()) {
        const TopoDS_Face face = TopoDS::Face(e.Current());
        double u0, u1, v0, v1;
        BRepTools::UVBounds(face, u0, u1, v0, v1);
        BRepGProp_Face props(face);
        gp_Pnt at;
        gp_Vec normal;
        props.Normal((u0 + u1) / 2, (v0 + v1) / 2, at, normal);
        if (normal.Magnitude() < 1e-12 || normal.Normalized().Dot(gp_Vec(out1)) < 0.99) continue;
        faceArea += geom::area(face);
        for (TopExp_Explorer v(face, TopAbs_VERTEX); v.More(); v.Next()) {
          const gp_Pnt q = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
          const double s = gp_Vec(q.X(), q.Y(), 0.0).Dot(along);
          lo = std::min(lo, s);
          hi = std::max(hi, s);
          zlo = std::min(zlo, q.Z());
        }
      }
      // Lane handcheck1: at the wall's own line (屋根断熱: up to the 軒高 there); the outer face where no section is made.
      const auto centre = onRoomLine(line.first, line.second, rooms);
      if (const auto section = sectionAlong(measured, centre.first, centre.second))
        faceArea = section->area, lo = section->lo, hi = section->hi, zlo = section->foot;
      if (faceArea > 0 && hi - lo > 1.0) height = (faceArea + openingArea) / (hi - lo);
      // docs/lanes/energy3.md (付録A 表1): the lowest storey's walls start at the floor level (床断熱), or at the
      // foundation's top (基礎断熱: below it is the 基礎壁's own row, measured from the earth floor's top or the ground).
      const bool lowestStorey = lowestWall && w.bottom <= *lowestWall + 300.0;
      std::optional<double> base;
      std::string baseWords;
      if (lowestStorey && wholeFoundation) {
        base = foundation.stemTop;
        baseWords = "下端は基礎天端（基礎断熱。その下は基礎壁の行）";
      } else if (lowestStorey && lowestFL) {
        base = *lowestFL;
        baseWords = "下端は床レベル（床断熱）";
      }
      if (faceArea > 0 && hi - lo > 1.0 && base && zlo < 1e17 && std::abs(zlo - *base) > 1.0) {
        height += zlo - *base;
        heightWords += std::string(heightWords.empty() ? "" : "、") + baseWords;
      }
    }
    p.heightBasis = heightWords;
    p.areaM2 = round2((length * height - openingArea) / 1e6);
    p.areaBasis = "壁芯 " + fixed(length, 0) + " × 平均の高さ " + fixed(height, 0) + "（壁の心の断面から" +
                  (heightWords.empty() ? std::string() : "。" + heightWords) + "）− 開口 " + fixed(openingArea / 1e6, 2) + " m²";
    out.parts.push_back(p);
    // its openings
    for (const OpeningRow& r : openings.rows) {
      if (r.host != o.id) continue;
      EnvelopePart q;
      // A door is a hinged leaf (開き戸); a sliding sash down to the floor (掃き出し窓) is a window (大部分が透明材料).
      q.part = energyDoor(r) ? "door" : "window";
      q.id = o.id;
      q.openingId = r.openingId;
      q.index = r.index;
      q.name = r.mark + (r.fitting.empty() ? std::string() : " " + r.fitting);
      q.level = r.level.empty() ? p.level : r.level;
      q.direction = p.direction;
      q.adjacent = p.adjacent;
      q.adjacentGiven = p.adjacentGiven;
      q.areaM2 = round2(r.shape().area() / 1e6);
      q.areaBasis = "幅 " + fixed(r.width, 0) + " × 高さ " + fixed(r.height, 0);
      if (r.shape().raked()) q.areaBasis = "幅 " + fixed(r.width, 0) + " × 高さ（" + r.shape().heightWords() + "）の平均";  // lane slopewin1
      q.uValue = r.uValue;
      q.solarGain = r.solarGain;
      q.glassSolarGain = r.glassSolarGain;
      q.performanceStale = r.performanceStale;
      q.glass = r.glass;
      q.shading = r.shading;
      q.frame = envelopeFrameOf(document, o.id, r.openingId);
      if (!outwards[i]) q.missing.push_back("外側");
      if (q.uValue < 0) q.missing.push_back("熱貫流率 U");
      if (q.part == "window" && q.solarGain < 0) {
        if (q.glassSolarGain < 0) q.missing.push_back("日射熱取得率 η（またはガラスの η と枠の種類）");
        else if (q.frame.empty()) q.missing.push_back("枠の種類（ガラスの η から ηd を出すため）");
      }
      out.parts.push_back(q);
    }
  }
  // Lane handcheck2 (第二節 付録A: every part between the heated rooms and an 外気に通じる空間): the main house's wall over a
  // 下屋's insulated ceiling, from that ceiling to the upper floor, faces the 下屋's 小屋裏. Under the ceiling it is a partition;
  // over the upper floor it is the upper storey's own wall. None where the 下屋's roof is insulated (no insulated ceiling).
  // Lane codereview20: and, on one storey, the step between two rooms whose ceilings are at different heights.
  {
    const auto inRoom = [](const RoomInfo& r, const gp_Pnt& p) {
      bool in = false;
      for (std::size_t i = 0, j = r.centre.size() - 1; r.centre.size() >= 3 && i < r.centre.size(); j = i++) {
        const gp_Pnt &a = r.centre[i], &b = r.centre[j];
        if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
      }
      return in;
    };
    const auto elevationOf = [&](const RoomInfo& r) -> std::optional<double> {
      for (const FloorLevel& l : document.settings().levels)
        if (l.id == r.level) return l.elevation;
      return std::nullopt;
    };
    const auto roomAt = [&](const gp_Pnt& p, double elevation) -> const RoomInfo* {  // the house's room there, on that level
      for (std::size_t i = 0; i < rooms.size() && i < schedule.rows.size(); ++i)
        if (const auto e = elevationOf(rooms[i]); e && schedule.rows[i].counted && std::abs(*e - elevation) < 1.0 && inRoom(rooms[i], p)) return &rooms[i];
      return nullptr;
    };
    // Lane codereview20: the heated space's top on one side of a line: an insulated ceiling of the room there (its underside;
    // 桁上断熱: the 桁's top), else the upper storey, else the insulated roof's underside (屋根断熱).
    const auto ceilingZ = [&](const RoomInfo& r, const gp_Pnt& p, double ux, double uy, std::string* name) -> std::optional<double> {
      std::optional<double> z;
      for (const InsulatedCeiling& c : ceilingsOwn) {
        if (attr(*c.object, "room") != r.id) continue;
        for (const CeilingEdge& e : c.edges) {
          const double s0 = (e.a.X() - p.X()) * ux + (e.a.Y() - p.Y()) * uy, s1 = (e.b.X() - p.X()) * ux + (e.b.Y() - p.Y()) * uy;
          const auto off = [&](const gp_Pnt& q) { return std::abs((q.X() - p.X()) * -uy + (q.Y() - p.Y()) * ux); };
          if (off(e.a) > 300.0 || off(e.b) > 300.0 || std::abs(s1 - s0) < 100.0 || 0.0 < std::min(s0, s1) - 300.0 || 0.0 > std::max(s0, s1) + 300.0) continue;
          const double at = c.beamTop ? *c.beamTop : e.a.Z() + (e.b.Z() - e.a.Z()) * (0.0 - s0) / (s1 - s0);
          if (z && *z <= at) continue;  // of two boards at one place, the lower
          z = at;
          if (name) *name = c.object->name;
        }
      }
      return z;
    };
    const auto insulatedCeilingIn = [&](const RoomInfo& r) {
      return std::any_of(ceilingsOwn.begin(), ceilingsOwn.end(), [&](const InsulatedCeiling& c) { return attr(*c.object, "room") == r.id; });
    };
    std::vector<std::pair<Bnd_Box, TopoDS_Shape>> warmRoofs;  // 屋根断熱
    for (const Object& o : document.objects())
      if (attr(o, "kind") == "roof" && !o.shape.IsNull() && !attr(o, "insulation").empty() && text(envelopeJson(o), "adjacent") != "none")
        warmRoofs.emplace_back(document.worldBounds(o), document.worldShape(o));
    const auto roofZ = [&](const gp_Pnt& p, double over) -> std::optional<double> {
      std::optional<double> z;
      for (const auto& [box, shape] : warmRoofs) {
        if (box.IsVoid() || p.X() < box.CornerMin().X() || p.X() > box.CornerMax().X() || p.Y() < box.CornerMin().Y() || p.Y() > box.CornerMax().Y()) continue;
        IntCurvesFace_ShapeIntersector cut;
        cut.Load(shape, 1e-6);
        cut.Perform(gp_Lin(gp_Pnt(p.X(), p.Y(), over), gp_Dir(0, 0, 1)), 0.0, 1e5);
        for (int i = 1; cut.IsDone() && i <= cut.NbPnt(); ++i) z = std::min(z.value_or(1e18), cut.Pnt(i).Z());
      }
      return z;
    };
    // The walls with insulation of their own which are no row (partitions): over a low ceiling that is the wall's.
    std::vector<WallFound> partitions;
    for (const Object& o : document.objects()) {
      if (attr(o, "kind") != "wall" || o.shape.IsNull() || attr(o, "insulation").empty() || outwardOf.count(o.id)) continue;
      const Bnd_Box box = document.worldBounds(o);
      if (box.IsVoid()) continue;
      WallFound w{&o, {}, {}, box.CornerMin().Z(), box.CornerMax().Z()};
      for (const auto& l : Modeler::wallLines(document, (w.bottom + w.top) / 2))
        if (l.wall == o.id) w.lines.emplace_back(l.a, l.b);
      w.part.name = attr(o, "wall_type_name").empty() ? o.name : attr(o, "wall_type_name");
      partitions.push_back(std::move(w));
    }
    struct Over {
      const WallFound* wall = nullptr;
      bool step = false, own = false;  // over the same storey's lower ceiling; the insulation is the wall's own there
      std::string ceiling, level, direction;
      double length = 0.0, area = 0.0;
    };
    std::vector<Over> overs;
    for (const RoomInfo& r : rooms) {
      const auto floor = elevationOf(r);
      if (!insulatedCeilingIn(r) || !floor || r.centre.size() < 3) continue;
      std::optional<double> upper;  // the level of the rooms next above
      for (const RoomInfo& u : rooms)
        if (const auto e = elevationOf(u); e && *e > *floor + 1000.0) upper = std::min(upper.value_or(1e18), *e);
      for (std::size_t k = 0; k < r.centre.size(); ++k) {
        const gp_Pnt &a = r.centre[k], &b = r.centre[(k + 1) % r.centre.size()];
        const double dx = b.X() - a.X(), dy = b.Y() - a.Y(), length = std::hypot(dx, dy);
        if (length < 1.0) continue;
        const double ux = dx / length, uy = dy / length;
        std::vector<double> at = {0.0, length};  // what lies on either side can change only at a room's corner
        for (const RoomInfo& other : rooms)
          for (const gp_Pnt& c : other.centre)
            if (const double s = (c.X() - a.X()) * ux + (c.Y() - a.Y()) * uy; s > 1.0 && s < length - 1.0) at.push_back(s);
        std::sort(at.begin(), at.end());
        for (std::size_t i = 0; i + 1 < at.size(); ++i) {
          const double s = (at[i] + at[i + 1]) / 2, piece = at[i + 1] - at[i];
          if (piece < 1.0) continue;
          const auto on = [&](double t) { return gp_Pnt(a.X() + ux * t, a.Y() + uy * t, 0.0); };
          const gp_Pnt mid = on(s);
          gp_Pnt here(mid.X() - uy * 300.0, mid.Y() + ux * 300.0, 0.0), there(mid.X() + uy * 300.0, mid.Y() - ux * 300.0, 0.0);
          if (!inRoom(r, here)) std::swap(here, there);
          // The low ceiling here with no storey over it; the higher heated space there.
          const RoomInfo* beside = roomAt(there, *floor);
          if (!inRoom(r, here) || (upper && roomAt(here, *upper)) || !beside || beside->id == r.id) continue;
          std::string ceiling;
          const auto low = ceilingZ(r, mid, ux, uy, &ceiling);
          if (!low) continue;
          const auto along = [&](const WallFound& w) {
            return std::any_of(w.lines.begin(), w.lines.end(), [&](const auto& l) { return distanceToSegment(mid.X(), mid.Y(), l.first, l.second, 150.0) < 200.0; });
          };
          // A wall already counted there over the ceiling (given by the person, or an outer wall up to the higher ceiling): not twice.
          const auto counted = [&](const WallFound& w) {
            const auto shape = measuredOf.find(w.object->id);
            if (shape == measuredOf.end() || w.bottom > *low - 1.0 || w.top < *low + 1.0 || !along(w)) return false;
            for (const auto& l : w.lines) {
              const double lx = l.second.X() - l.first.X(), ly = l.second.Y() - l.first.Y(), n = std::hypot(lx, ly);
              if (n < 1.0) continue;
              const double t = std::clamp(((mid.X() - l.first.X()) * lx + (mid.Y() - l.first.Y()) * ly) / n, 1.0, std::max(1.0, n - 1.0));
              const gp_Pnt q(l.first.X() + lx / n * t, l.first.Y() + ly / n * t, *low + 5.0);
              for (TopExp_Explorer solid(shape->second, TopAbs_SOLID); solid.More(); solid.Next())
                if (BRepClass3d_SolidClassifier(solid.Current(), q, 1e-3).State() == TopAbs_IN) return true;
            }
            return false;
          };
          if (std::any_of(walls.begin(), walls.end(), counted)) continue;
          const bool storey = upper && roomAt(there, *upper) && !insulatedCeilingIn(*beside);
          // The wall standing over the line (the upper storey's): the same wall going down to the ceiling, with its insulation.
          const WallFound* wall = nullptr;
          for (const WallFound& w : walls)
            if (outwardOf.count(w.object->id) && along(w) && (storey ? std::abs(w.bottom - *upper) < 600.0 : w.bottom > *low - 1.0) && (!wall || w.bottom < wall->bottom)) wall = &w;
          // Its height over the piece: both sides may slope.
          const auto high = [&](double t) {
            const gp_Pnt p = on(t);
            std::optional<double> top;
            if (storey) top = wall ? wall->bottom : *upper;
            else if (insulatedCeilingIn(*beside)) top = ceilingZ(*beside, p, ux, uy, nullptr);
            else top = roofZ(p, *low - 1.0);
            const auto z = ceilingZ(r, p, ux, uy, nullptr);
            if (!storey && top && wall) top = std::min(*top, wall->bottom);
            return top && z ? *top - *z : 0.0;
          };
          double area = 0.0;
          constexpr int kParts = 16;
          for (int j = 0; j < kParts; ++j) {
            const double t0 = at[i] + piece * j / kParts, h0 = high(t0), h1 = high(t0 + piece / kParts);
            area += piece / kParts * (h0 >= 0 && h1 >= 0 ? (h0 + h1) / 2 : h0 > 0 || h1 > 0 ? std::pow(std::max(h0, h1), 2) / (2 * (std::abs(h0) + std::abs(h1))) : 0.0);
          }
          if (area < piece * 10.0) continue;  // (a board's thickness is no step)
          bool own = false;
          const auto partition = std::find_if(partitions.begin(), partitions.end(), [&](const WallFound& w) { return w.bottom < *low && w.top > *low - 300.0 && along(w); });
          if (partition != partitions.end()) wall = &*partition, own = true;
          if (!wall && !storey) {  // no insulation said there: the outer walls' of that storey (the longest), and said so
            double longest = 0.0;
            for (const WallFound& w : walls) {
              double l = 0.0;
              for (const auto& line : w.lines) l += line.first.Distance(line.second);
              if (outwardOf.count(w.object->id) && outwardOf.at(w.object->id) && !attr(*w.object, "insulation").empty() && w.bottom < *low && w.top > *floor + 300.0 && l > longest + 1.0) wall = &w, longest = l;
            }
          }
          const std::string direction = out.northGiven ? directionOf(here.X() - there.X(), here.Y() - there.Y(), out.northAngle) : std::string();
          auto row = std::find_if(overs.begin(), overs.end(), [&](const Over& o) { return o.wall == wall && o.step == !storey && o.ceiling == ceiling && o.direction == direction; });
          if (row == overs.end()) row = overs.insert(overs.end(), {wall, !storey, own, ceiling, levelAt(document, *floor + 1.0), direction});
          row->length += piece, row->area += area;
        }
      }
    }
    for (const Over& o : overs) {
      EnvelopePart p;
      p.part = "wall";
      if (o.wall) {
        fillPartInputs(p, *o.wall->object);
        p.id = o.wall->object->id;
        p.missing.erase(std::remove(p.missing.begin(), p.missing.end(), "外側"), p.missing.end());
      } else {
        p.missing.push_back(o.step ? "断熱の仕様（外壁か、下の間仕切りの壁に）" : "断熱の仕様（上の階の外壁が見つからない）");
      }
      p.name = (o.wall ? o.wall->part.name : std::string("壁")) + (o.step ? "（天井の段差、低い方の小屋裏側）" : "（下屋の小屋裏側）");
      p.level = o.level;
      p.direction = o.direction;
      p.adjacent = "open";
      p.adjacentGiven = p.overLeanTo = true;  // read from the shape: the low ceiling's 小屋裏
      p.areaM2 = round2(o.area / 1e6);
      p.areaBasis = "壁芯 " + fixed(o.length, 0) + " × 高さ " + fixed(o.area / o.length, 0) + "（天井 " + o.ceiling +
                    (o.step ? " から隣の高い方の天井・屋根まで" : " から上の階の床まで") +
                    (o.own ? "。断熱はその壁の物）" : o.step ? "。断熱は外壁と同じとして）" : "。断熱は上の階の外壁と同じとして）");
      out.parts.push_back(std::move(p));
    }
  }
  // the overhangs over the windows
  {
    std::map<std::pair<ObjectId, std::string>, OverhangCheck> shades;
    for (OverhangCheck& c : overhangChecks(document, true)) shades[{c.host, c.openingId}] = std::move(c);
    for (EnvelopePart& p : out.parts) {
      if (p.part != "window") continue;
      const auto it = shades.find({p.id, p.openingId});
      if (it == shades.end()) continue;
      const OverhangCheck& c = it->second;
      p.shade = c.verdict == "short" && c.covered < c.points ? "partial" : c.verdict;  // lane lawsafe1 E2: over part of the width
      if (c.verdict == "meets" || c.verdict == "short" || c.verdict == "partial") {
        for (const OpeningRow& r : openings.rows)
          if (r.host == p.id && r.openingId == p.openingId) {
            if (r.shape().raked()) {  // lane slopewin1: 付録B's y1・y2 are a level window's: not worked out (図で確認)
              p.shade = "unknown";
              break;
            }
            p.y2 = r.height;
            p.y1 = std::max(0.0, c.height - r.height);
            p.z = c.depth;
          }
      }
    }
  }

  // --- floors (the lowest floor's slabs), earth floors ---
  struct Earth {
    EnvelopePart part;
    gp_Pnt at;
    std::optional<double> top;               // the earth floor's top (world mm)
    std::map<std::string, double> byDirection;  // its perimeter along the envelope walls, by the outward direction (mm)
    // docs/lanes/energy3.md: the rest of its perimeter (samples off the envelope walls: a point just outside, its length),
    // facing the space under a floor unless another earth floor is there.
    std::vector<std::pair<gp_Pnt, double>> inner;
    std::vector<gp_Pnt> outline;
  };
  std::vector<Earth> earths;
  std::optional<double> groundZ;
  {
    const GroundLevelStudy ground = groundLevelStudy(document);
    if (ground.levelZ) groundZ = ground.levelZ;
    else if (ground.glZ) groundZ = ground.glZ;
    else  // no ground measured: the level named GL, as the designer drew it
      for (const FloorLevel& l : document.settings().levels)
        if (l.name == "GL") groundZ = l.elevation;
  }
  double lowestLevel = 1e18;
  for (const RoomInfo& r : rooms)
    if (!r.level.empty())
      for (const FloorLevel& l : document.settings().levels)
        if (l.id == r.level) lowestLevel = std::min(lowestLevel, l.elevation);
  for (std::size_t i = 0; i < rooms.size() && i < schedule.rows.size(); ++i) {
    const RoomInfo& r = rooms[i];
    const RoomRow& row = schedule.rows[i];
    if (!row.counted) continue;
    const Object* marker = document.find(r.id);
    if (!marker) continue;
    double elevation = 0.0;
    bool lowest = false;
    for (const FloorLevel& l : document.settings().levels)
      if (l.id == r.level) {
        elevation = l.elevation;
        lowest = std::abs(l.elevation - lowestLevel) < 1.0;
      }
    const std::string given = text(envelopeJson(*marker), "earth_floor");
    const bool guess = lowest && (row.kind == "entrance" || row.kind == "bath");
    // docs/lanes/energy3.md: 基礎断熱 (the whole house): every room of the lowest floor stands on the earth floor.
    // Lane doma: a room made an earth floor as a shape (make_earth_floor) is one; a part of the room made one gives the
    // row its own outline, area and top (the rest of the room stands on the floor).
    const auto shaped = earthFloorOf(document, *marker);
    if (!(given == "yes" || (given.empty() && guess) || (lowest && wholeFoundation) || shaped)) continue;
    const bool partOnly = shaped && !shaped->whole && !wholeFoundation;
    const std::vector<gp_Pnt>& outline = partOnly ? shaped->outline : r.centre;
    Earth e;
    EnvelopePart& p = e.part;
    p.part = "earth_floor";
    p.id = r.id;
    p.name = r.name;
    p.level = row.level;
    p.direction = "bottom";
    p.adjacent = "outside";
    p.earthGiven = given == "yes" || shaped.has_value();
    p.areaM2 = round2(r.centreArea / 1e6);
    p.areaBasis = "室の壁芯の面積";
    if (partOnly) {
      double twice = 0.0;
      for (std::size_t k = 0; k < outline.size(); ++k)
        twice += outline[k].X() * outline[(k + 1) % outline.size()].Y() - outline[(k + 1) % outline.size()].X() * outline[k].Y();
      p.name = r.name + "（土間）";
      p.areaM2 = round2(std::abs(twice) / 2 / 1e6);
      p.areaBasis = "土間の範囲の面積（室の一部）";
    }
    // the perimeter along envelope walls (sampled), by the edges' outward directions (docs/lanes/energy3.md)
    double signedArea = 0.0;
    for (std::size_t k = 0; k < outline.size(); ++k) {
      const gp_Pnt& a = outline[k];
      const gp_Pnt& b = outline[(k + 1) % outline.size()];
      signedArea += a.X() * b.Y() - b.X() * a.Y();
    }
    double perimeter = 0.0;
    for (std::size_t k = 0; k < outline.size(); ++k) {
      const gp_Pnt& a = outline[k];
      const gp_Pnt& b = outline[(k + 1) % outline.size()];
      const double len = std::hypot(b.X() - a.X(), b.Y() - a.Y());
      if (len < 1.0) continue;
      int on = 0;
      constexpr int kSamples = 20;
      for (int s = 0; s < kSamples; ++s) {
        const double t = (s + 0.5) / kSamples;
        const double x = a.X() + t * (b.X() - a.X()), y = a.Y() + t * (b.Y() - a.Y());
        for (const auto& [la, lb] : envelopeLines)
          if (std::min(la.Z(), lb.Z()) < r.at.Z() + 3000 && std::max(la.Z(), lb.Z()) > r.at.Z() - 3000 &&
              distanceToSegment(x, y, la, lb, 300.0) < 100.0) {
            ++on;
            break;
          }
      }
      const double along = len * on / kSamples;
      perimeter += along;
      const double side = signedArea >= 0 ? 1.0 : -1.0;  // counter-clockwise: the outside is on the right
      const double nx = side * (b.Y() - a.Y()), ny = -side * (b.X() - a.X());
      if (along > 0) e.byDirection[out.northGiven ? directionOf(nx, ny, out.northAngle) : std::string()] += along;
      if (on < kSamples) {  // the samples off the envelope walls, each with its share of the edge
        const double unit = std::hypot(nx, ny);
        for (int s = 0; s < kSamples; ++s) {
          const double t = (s + 0.5) / kSamples;
          const double x = a.X() + t * (b.X() - a.X()), y = a.Y() + t * (b.Y() - a.Y());
          bool onWall = false;
          for (const auto& [la, lb] : envelopeLines)
            if (std::min(la.Z(), lb.Z()) < r.at.Z() + 3000 && std::max(la.Z(), lb.Z()) > r.at.Z() - 3000 &&
                distanceToSegment(x, y, la, lb, 300.0) < 100.0) {
              onWall = true;
              break;
            }
          if (!onWall) e.inner.emplace_back(gp_Pnt(x + nx / unit * 300.0, y + ny / unit * 300.0, 0.0), len / kSamples);
        }
      }
    }
    e.outline = outline;
    p.perimeterM = std::round(perimeter) / 1000.0;
    // The earth floor's top: the room's 床の高さ given, or the mat foundation's slab top under it (第三節 §6.2.1:
    // 土間床等のコンクリートが打設されている場合はその上端).
    if (partOnly) {
      e.top = elevation + shaped->floorOffset;
      p.earthTopBasis = "土間の床の高さ（FL" + std::string(shaped->floorOffset >= 0 ? "＋" : "−") + fixed(std::abs(shaped->floorOffset), 0) + "）";
    } else if (row.floorOffset) {
      e.top = elevation + *row.floorOffset;
      p.earthTopBasis = "室の床の高さ（FL" + std::string(*row.floorOffset >= 0 ? "＋" : "−") + fixed(std::abs(*row.floorOffset), 0) + "）";
    } else if (const auto slabTop = slabTopAt(document, foundationSlabs, r.at.X(), r.at.Y())) {
      e.top = *slabTop;
      p.earthTopBasis = "べた基礎の耐圧盤の上端（形から。土間コンクリートが上にあれば室の床の高さを入れる）";
    }
    // not known: the FL's, as a hint (energy1); the row still says the top is missing
    if (groundZ) p.heightOverGround = std::round(e.top.value_or(elevation) - *groundZ);
    if (!groundZ) p.missing.push_back("地盤面（敷地の地盤、または GL の階）");
    p.earthTopGiven = e.top.has_value();
    if (!e.top) p.missing.push_back("土間の高さ（室のプロパティの「床の高さ（FL から）」。べた基礎なら耐圧盤の上端を形から取ります）");
    if (p.perimeterM <= 0.0 && !wholeFoundation) p.missing.push_back("外周（外壁に接する辺が見つからない）");
    e.at = r.at;
    earths.push_back(std::move(e));
  }
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "slab" || o.shape.IsNull()) continue;
    const json e = envelopeJson(o);
    const std::string given = text(e, "adjacent");
    if (given == "none") continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    const bool lowest = lowestWall && box.CornerMax().Z() <= *lowestWall + 600.0;
    if (given.empty() && !lowest) continue;  // an upper floor: inside the envelope (or over the outside: below)
    if (given.empty() && wholeFoundation) continue;  // docs/lanes/energy3.md: 基礎断熱, the floor is inside
    EnvelopePart p;
    p.part = "floor";
    p.id = o.id;
    p.name = attr(o, "type_name").empty() ? o.name : attr(o, "type_name");
    p.level = levelAt(document, box.CornerMax().Z() + 1.0);
    p.direction = "bottom";
    fillPartInputs(p, o);
    double area = facesArea(document.worldShape(o), true, 0.99).first;
    double earthArea = 0.0;
    for (const Earth& er : earths) {
      double x0, y0, z0, x1, y1, z1;
      box.Get(x0, y0, z0, x1, y1, z1);
      // Lane doma: a floor opened for the earth floor (make_earth_floor) no longer lies over it: nothing to take off.
      bool opened = false;
      if (const auto* cut = std::get_if<BooleanFeature>(&o.recipe.base))
        for (const BooleanOperand& op : cut->operands) opened |= op.id == "doma:" + er.part.id;
      if (opened) continue;
      if (!lowest) continue;  // lane handcheck1: an upper floor has no earth floor in it
      if (er.at.X() >= x0 && er.at.X() <= x1 && er.at.Y() >= y0 && er.at.Y() <= y1) earthArea += er.part.areaM2 * 1e6;
    }
    if (const std::string lowRoom = attr(o, "lowered_floor_room"); !lowRoom.empty())
      // Lane refbuild3: a lowered floor: out to the walls' lines (its board stops at the stems), and the upright sides round it.
      for (const LoweredFloorShape& low : loweredFloorsIn(document)) {
        if (low.room != lowRoom) continue;
        double twice = 0, round = 0;
        for (std::size_t i = 0; i < low.outline.size(); ++i) {
          const gp_Pnt &a = low.outline[i], &b = low.outline[(i + 1) % low.outline.size()];
          twice += a.X() * b.Y() - b.X() * a.Y();
          round += a.Distance(b);
        }
        area = std::abs(twice) / 2 + round * low.drop;
      }
    p.areaM2 = round2(std::max(0.0, area - earthArea) / 1e6);
    p.areaBasis = std::string(attr(o, "lowered_floor_room").empty() ? "床の上の面" : "下げた床の壁芯の面積＋段差の立上り（立上りにも床と同じ断熱を入れる前提。要確認）") + (earthArea > 0 ? " − 土間床等 " + fixed(earthArea / 1e6, 2) + " m²" : std::string());
    out.parts.push_back(p);
  }
  // No floor made with the floor tool (a timber frame's boards only): the lowest storey's rooms give the rows, so the
  // area and direction show, and the row says to make the floor (its insulation goes on a floor). 基礎断熱: no floor rows.
  if (!wholeFoundation &&
      std::none_of(out.parts.begin(), out.parts.end(), [](const EnvelopePart& p) { return p.part == "floor"; }))
    for (std::size_t i = 0; i < rooms.size() && i < schedule.rows.size(); ++i) {
      const RoomInfo& r = rooms[i];
      const RoomRow& row = schedule.rows[i];
      if (!row.counted) continue;
      bool lowest = false;
      for (const FloorLevel& l : document.settings().levels)
        if (l.id == r.level) lowest = std::abs(l.elevation - lowestLevel) < 1.0;
      if (!lowest || std::any_of(earths.begin(), earths.end(), [&](const Earth& e) { return e.part.id == r.id; })) continue;
      EnvelopePart p;
      p.part = "floor";
      p.id = r.id;
      p.name = r.name + "の床";
      p.level = row.level;
      p.direction = "bottom";
      p.adjacent = adjacentGuessFor("floor");
      p.areaM2 = round2(r.centreArea / 1e6);
      p.areaBasis = "室の壁芯の面積（床ツールの床が無いので室から）";
      p.fromRoom = true;
      p.missing.push_back("床ツールの床が無い（1 階の床を作って断熱を入れる）");
      out.parts.push_back(p);
    }

  // docs/lanes/energy3.md: an upper floor over the outside air (跳ね出し・ピロティ): the part of an upper room not over a
  // room of a lower floor (壁芯), 0.5 m² or more. Its insulation and 工法 are a floor's (made with the floor tool) there.
  {
    struct LevelRooms {
      double elevation;
      std::vector<std::size_t> rooms;
    };
    std::map<long long, LevelRooms> byLevel;
    for (std::size_t i = 0; i < rooms.size() && i < schedule.rows.size(); ++i) {
      if (!schedule.rows[i].counted || rooms[i].centre.size() < 3) continue;
      for (const FloorLevel& l : document.settings().levels)
        if (l.id == rooms[i].level) {
          LevelRooms& at = byLevel[std::llround(l.elevation)];
          at.elevation = l.elevation;
          at.rooms.push_back(i);
        }
    }
    TopoDS_Shape below;  // the rooms of the floors below, united
    for (const auto& [key, level] : byLevel) {
      if (!below.IsNull())
        for (const std::size_t i : level.rooms) {
          const RoomInfo& r = rooms[i];
          const TopoDS_Shape face = planFace(r.centre);
          if (face.IsNull()) continue;
          KeptArguments<BRepAlgoAPI_Cut> cut(face, below);
          if (!cut.IsDone()) continue;
          const double area = shapeArea(cut.Shape());
          if (area < 0.5e6) continue;
          GProp_GProps props;
          BRepGProp::SurfaceProperties(cut.Shape(), props);
          const gp_Pnt c = props.CentreOfMass();
          // a floor made with the floor tool there (its top near the level)
          const Object* slab = nullptr;
          for (const Object& o : document.objects()) {
            if (attr(o, "kind") != "slab" || o.shape.IsNull()) continue;
            const Bnd_Box b = document.worldBounds(o);
            if (b.IsVoid() || std::abs(b.CornerMax().Z() - level.elevation) > 600.0) continue;
            double x0, y0, z0, x1, y1, z1;
            b.Get(x0, y0, z0, x1, y1, z1);
            if (c.X() >= x0 && c.X() <= x1 && c.Y() >= y0 && c.Y() <= y1) slab = &o;
          }
          // Given: already a row of its own. Lane handcheck1: 「外気」 given to an upper floor is said of the part over the
          // outside (this one), not of the whole floor the slab makes: its row is the parts'.
          if (slab && !text(envelopeJson(*slab), "adjacent").empty()) {
            if (text(envelopeJson(*slab), "adjacent") != "outside") continue;
            out.parts.erase(std::remove_if(out.parts.begin(), out.parts.end(),
                                           [&](const EnvelopePart& q) { return q.part == "floor" && q.id == slab->id && q.areaBasis == "床の上の面"; }),
                            out.parts.end());
          }
          EnvelopePart p;
          p.part = "floor";
          p.name = r.name + "の床（下が外気）";
          p.level = schedule.rows[i].level;
          p.direction = "bottom";
          if (slab) {
            p.id = slab->id;
            fillPartInputs(p, *slab);
            if (!p.adjacentGiven) p.adjacent = "outside";
          } else {
            p.id = r.id;
            p.adjacent = "outside";
            p.fromRoom = true;
            p.missing.push_back("床ツールの床が無い（下が外気の床を床ツールで作って断熱を入れる）");
          }
          p.areaM2 = round2(area / 1e6);
          p.areaBasis = "室の壁芯の面積のうち下の階に室が無い部分（下が外気）";
          out.parts.push_back(p);
        }
      for (const std::size_t i : level.rooms) {
        const TopoDS_Shape face = planFace(rooms[i].centre);
        if (face.IsNull()) continue;
        if (below.IsNull()) {
          below = face;
          continue;
        }
        KeptArguments<BRepAlgoAPI_Fuse> fuse(below, face);
        if (fuse.IsDone()) below = fuse.Shape();
      }
    }
  }

  // docs/lanes/energy3.md (第三節 §6.2): the 基礎壁 of each earth floor, by direction: the stem above the earth floor's top
  // or the ground, whichever is higher, along the earth floor's perimeter, to the foundation's top; one row per direction
  // and height. Its U is a 鉄筋コンクリート造等's part (§5.1.2): the concrete (the stem's width, λ 1.6) and the stem's
  // insulation when it has one.
  {
    struct Run {
      double length = 0.0;
      std::vector<std::string> names;
      std::string level;
      std::vector<std::string> missing;
    };
    std::map<std::pair<std::string, long long>, Run> runs;  // (direction, height) -> run
    for (const Earth& e : earths) {
      if (!e.top) continue;  // the earth floor's top is not known: its row says so
      if (!foundation.any) continue;  // no foundation made yet: none (the calculation's cautions say so)
      std::vector<std::string> missing;
      double height = 0.0;
      if (!groundZ) missing.push_back("地盤面（敷地の地盤、または GL の階）");
      else height = foundation.stemTop - std::max(*e.top, *groundZ);
      if (missing.empty() && height < 1.0) continue;  // the stem is not above the earth floor's top and the ground
      for (const auto& [direction, length] : e.byDirection) {
        Run& run = runs[{direction, std::llround(height)}];
        run.length += length;
        run.names.push_back(e.part.name);
        run.level = e.part.level;
        run.missing = missing;
      }
    }
    for (const auto& [key, run] : runs) {
      EnvelopePart p;
      p.part = "foundation_wall";
      p.id = foundation.any ? foundation.stem : ObjectId();
      std::string names;
      for (const std::string& n : run.names)
        if (names.find(n) == std::string::npos) names += (names.empty() ? "" : "・") + n;
      p.name = "基礎の立上り（" + names + "）";
      p.level = run.level;
      p.direction = key.first;
      p.adjacent = "outside";
      p.lengthM = std::round(run.length) / 1000.0;
      p.heightMm = static_cast<double>(key.second);
      p.concreteMm = foundation.stemWidth;
      p.missing = run.missing;
      if (const Object* stem = foundation.any ? document.find(foundation.stem) : nullptr) readInsulation(*stem, p);
      if (foundation.any && foundation.stemWidth <= 0) p.missing.push_back("立上りの幅（基礎の入力）");
      p.areaM2 = round2(run.length * p.heightMm / 1e6);
      p.areaBasis = "基礎の心 " + fixed(run.length, 0) + " × 高さ " + fixed(p.heightMm, 0) +
                    "（基礎天端 − 土間床上端と地盤面の高い方）";
      out.parts.push_back(p);
    }
  }
  // docs/lanes/energy3.md (research-energy2 §10-1, 外皮の入力シート Ver.3.11.0 の記入例 ⑦基礎): an earth floor of a 床断熱
  // house also borders the space under the floor along its inner sides (外気に通じる床裏, H 0.7): its own row, area 0,
  // the same Ψ by the height difference (第三節 §6.2.1; A.3 the 外周部's length along the foundation's centre).
  std::vector<EnvelopePart> innerRows;
  if (!wholeFoundation)
    for (const Earth& e : earths) {
      double length = 0.0;
      for (const auto& [point, share] : e.inner) {
        bool earthThere = false;
        for (const Earth& other : earths)
          if (&other != &e && other.outline.size() >= 3) {
            bool in = false;  // point in the other's outline (even-odd)
            for (std::size_t i = 0, j = other.outline.size() - 1; i < other.outline.size(); j = i++) {
              const gp_Pnt& pi = other.outline[i];
              const gp_Pnt& pj = other.outline[j];
              if ((pi.Y() > point.Y()) != (pj.Y() > point.Y()) &&
                  point.X() < (pj.X() - pi.X()) * (point.Y() - pi.Y()) / (pj.Y() - pi.Y()) + pi.X())
                in = !in;
            }
            earthThere |= in;
          }
        if (!earthThere) length += share;
      }
      if (length < 1.0) continue;
      EnvelopePart p = e.part;
      p.name = e.part.name + "（床裏側）";
      p.adjacent = "close";
      p.areaM2 = 0.0;
      p.areaBasis = "面積は外気側の行に（この行は外周だけ）";
      p.perimeterM = std::round(length) / 1000.0;
      p.missing.erase(std::remove_if(p.missing.begin(), p.missing.end(),
                                     [](const std::string& m) { return m.rfind("外周", 0) == 0; }),
                      p.missing.end());
      innerRows.push_back(std::move(p));
    }
  for (Earth& e : earths) out.parts.push_back(std::move(e.part));
  for (EnvelopePart& p : innerRows) out.parts.push_back(std::move(p));

  // --- ceilings and roofs ---
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "ceiling" || o.shape.IsNull()) continue;
    const std::string given = text(envelopeJson(o), "adjacent");
    if (given == "none") continue;
    if (given.empty() && attr(o, "insulation").empty()) continue;  // a ceiling without insulation: not said to be the envelope
    EnvelopePart p;
    p.part = "ceiling";
    p.id = o.id;
    p.name = o.name;
    const Bnd_Box box = document.worldBounds(o);
    p.level = box.IsVoid() ? std::string() : levelAt(document, box.CornerMin().Z());
    p.direction = "top";
    fillPartInputs(p, o);
    double area = facesArea(document.worldShape(o), false, 0.99).first;
    p.areaBasis = "天井の下の面";
    // Lane handcheck1 (第二節 付録A A.1.1: 壁心間): the board stops at the walls' faces; the room's 壁芯 over its 内法.
    for (const RoomInfo& r : rooms)
      if (r.id == attr(o, "room") && r.innerKnown && r.innerArea > 0 && r.centreArea > r.innerArea) {
        area *= r.centreArea / r.innerArea;
        p.areaBasis = "天井の下の面を室の壁芯まで（内法 " + fixed(r.innerArea / 1e6, 2) + " → 壁芯 " + fixed(r.centreArea / 1e6, 2) + " m²）";
      }
    p.areaM2 = round2(area / 1e6);
    out.parts.push_back(p);
  }
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "roof" || o.shape.IsNull()) continue;
    const std::string given = text(envelopeJson(o), "adjacent");
    if (given == "none") continue;
    // A roof over a ceiling with insulation (天井断熱・桁上断熱): the envelope is the ceiling (docs/lanes/rooflayers.md).
    if (given.empty() && attr(o, "insulation").empty() && !insulatedCeilingsUnder(document, o).empty()) continue;
    EnvelopePart p;
    p.part = "roof";
    p.id = o.id;
    p.name = attr(o, "type_name").empty() ? o.name : attr(o, "type_name");
    const Bnd_Box box = document.worldBounds(o);
    p.level = box.IsVoid() ? std::string() : levelAt(document, box.CornerMin().Z());
    p.direction = "top";
    fillPartInputs(p, o);
    for (std::string& m : p.missing)
      if (m == "断熱の仕様") m = "断熱の仕様（屋根か、下の天井に）";
    if (const construction::RoofType* type = roofTypeOf(o))  // docs/lanes/energy2b.md: a 通気層 (表3.1)
      for (const auto& l : type->layers)
        if (l.name.find("通気") != std::string::npos) p.ventilated = true;
    const auto [slope, plan] = facesArea(document.worldShape(o), true, 1e-6, [&](const TopoDS_Face& face) {
      return roofOpeningSide(o, face, document.worldTransform(o));  // docs/lanes/roofparts1.md
    });
    const auto spec = Modeler::roofSpecIn(document, o.id);
    if (spec && spec->outline.size() >= 3 && plan > 0) {
      p.areaM2 = round2(polygonArea(spec->outline) * slope / plan / 1e6);
      p.areaBasis = "屋根の外形（外壁の線）の内側 " + fixed(polygonArea(spec->outline) / 1e6, 2) + " m² を勾配なりに";
    } else {
      p.areaM2 = round2(slope / 1e6);
      p.areaBasis = "屋根の上の面（軒・けらばの出を含む。外壁の線の内側は図で）";
    }
    out.parts.push_back(p);
  }

  // Lane lawsafe1 E1: a roof left out for an insulated ceiling under it: the rooms there with none over them are still the envelope.
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "roof" || o.shape.IsNull() || !text(envelopeJson(o), "adjacent").empty() || !attr(o, "insulation").empty()) continue;
    if (insulatedCeilingsUnder(document, o).empty()) continue;  // its own row, above
    const auto spec = Modeler::roofSpecIn(document, o.id);
    const Bnd_Box roofBox = document.worldBounds(o);
    if (roofBox.IsVoid()) continue;
    const auto within = [](const std::vector<gp_Pnt>& ring, const gp_Pnt& p) {
      bool in = false;
      for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++)
        if ((ring[i].Y() > p.Y()) != (ring[j].Y() > p.Y()) &&
            p.X() < (ring[j].X() - ring[i].X()) * (p.Y() - ring[i].Y()) / (ring[j].Y() - ring[i].Y()) + ring[i].X()) in = !in;
      return in;
    };
    const auto boxOver = [](const Bnd_Box& b, const gp_Pnt& p) {
      return p.X() >= b.CornerMin().X() && p.X() <= b.CornerMax().X() && p.Y() >= b.CornerMin().Y() && p.Y() <= b.CornerMax().Y();
    };
    for (std::size_t i = 0; i < rooms.size() && i < schedule.rows.size(); ++i) {
      const RoomInfo& r = rooms[i];
      if (!schedule.rows[i].counted || r.centre.size() < 3 || roofBox.CornerMax().Z() < r.at.Z()) continue;
      if (spec && spec->outline.size() >= 3 ? !within(spec->outline, r.at) : !boxOver(roofBox, r.at)) continue;
      bool under = false;  // a room of a higher floor over it
      for (const RoomInfo& u : rooms) under = under || (u.closed && u.centre.size() >= 3 && u.at.Z() > r.at.Z() + 1000.0 && within(u.centre, r.at));
      if (under) continue;
      bool covered = false;
      const Object* board = nullptr;
      for (const Object& c : document.objects()) {
        if (attr(c, "kind") != "ceiling" || c.shape.IsNull()) continue;
        const Bnd_Box b = document.worldBounds(c);
        if (b.IsVoid() || b.CornerMax().Z() < r.at.Z() || !boxOver(b, r.at)) continue;
        // insulated, or given in the envelope's inputs (none: said not to be of it; else a row of its own)
        covered = covered || !ceilingInsulationPosition(c).empty() || !text(envelopeJson(c), "adjacent").empty();
        if (attr(c, "room") == r.id) board = &c;
      }
      const ObjectId id = board ? board->id : r.id;
      if (covered || std::any_of(out.parts.begin(), out.parts.end(), [&](const EnvelopePart& p) { return p.part == "ceiling" && p.id == id; })) continue;
      EnvelopePart p;
      p.part = "ceiling";
      p.id = id;
      p.name = r.name + "の天井";
      p.level = schedule.rows[i].level;
      p.direction = "top";
      p.adjacent = adjacentGuessFor("ceiling");
      p.areaM2 = round2(r.centreArea / 1e6);
      p.areaBasis = "室の壁芯の面積（同じ屋根の下のほかの天井には断熱がある）";
      p.fromRoom = board == nullptr;  // no ceiling there yet: made first
      p.missing.push_back(board ? "断熱の仕様" : "天井（作って断熱を入れる）");
      out.parts.push_back(std::move(p));
    }
  }

  // --- floor areas (第二章第一節 付録A・C) ---
  for (const RoomRow& r : schedule.rows) {
    if (!r.counted) continue;
    FloorAreaRoom f;
    f.id = r.id;
    f.name = r.name;
    f.level = r.level;
    f.kind = r.kind;
    if (const RoomKind* k = findRoomKind(r.kind)) f.kindLabel = k->label;
    f.group = r.kind.empty() ? std::string()
              : (r.kind == "kitchen" || r.kind == "living") ? "main"
              : (r.kind == "bedroom" || r.kind == "other_habitable") ? "other"
                                                                       : "non";
    f.areaM2 = round2(r.centreArea / 1e6);
    (f.group == "main" ? out.floors.mainM2 : f.group == "other" ? out.floors.otherM2 : f.group == "non" ? out.floors.nonM2
                                                                                                   : out.floors.unclassifiedM2) += f.areaM2;
    out.floors.rooms.push_back(std::move(f));
  }
  out.floors.totalM2 = round2(out.floors.mainM2 + out.floors.otherM2 + out.floors.nonM2 + out.floors.unclassifiedM2);
  out.floors.mainM2 = round2(out.floors.mainM2);
  out.floors.otherM2 = round2(out.floors.otherM2);
  out.floors.nonM2 = round2(out.floors.nonM2);
  out.floors.unclassifiedM2 = round2(out.floors.unclassifiedM2);
  out.floors.occupants = virtualOccupants(out.floors.totalM2);

  // --- what is missing ---
  for (const EnvelopePart& p : out.parts)
    for (const std::string& m : p.missing)
      out.missing.push_back({p.id, envelopePartLabel(p.part) + " " + p.name, m});
  for (const EnvelopeMissing& m : notMade) out.leftOut.push_back(m.name + "：" + m.what);  // lane lawsafe1 E3
  for (EnvelopeMissing& m : notMade) out.missing.push_back(std::move(m));
  for (const PlacedRoofPart& p : roofParts(document))  // docs/lanes/roofparts1.md: not worked out as an opening: said, not passed over
    if (p.spec.kind == "skylight" && p.lost.empty()) {
      out.missing.push_back({p.id, p.name, "トップライトの熱と日射（外皮の計算は、まだトップライトの所も屋根として数えている）"});
      out.leftOut.push_back(p.name + "：トップライトの U・η を入れる欄がまだ無い（国の Web プログラムで窓の行を足して計算する）");
    }
  // Lane lawsafe1 E4: a house has a top and a bottom: UA without one of them is no UA (one said not to be of the envelope counts).
  if (!out.parts.empty()) {
    const auto known = [&](std::initializer_list<const char*> partNames, std::initializer_list<const char*> kinds) {
      for (const EnvelopePart& p : out.parts)
        for (const char* n : partNames)
          if (p.part == n) return true;
      for (const Object& o : document.objects())
        for (const char* k : kinds)
          if (attr(o, "kind") == k && text(envelopeJson(o), "adjacent") == "none") return true;
      return false;
    };
    if (!known({"roof", "ceiling"}, {"roof", "ceiling"})) out.leftOut.push_back("屋根・天井がまだ無い（屋根か天井を作って断熱を入れる）");
    if (!known({"floor", "earth_floor"}, {"slab"})) out.leftOut.push_back("床がまだ無い（床か室を作って断熱を入れる）");
  }
  for (const FloorAreaRoom& f : out.floors.rooms)
    if (f.group.empty()) out.missing.push_back({f.id, "室 " + f.name, "室の種類（主たる居室・その他の居室・非居室の区分）"});
  if (!out.northGiven) out.missing.push_back({{}, "敷地", "北（方位を出すため。AI の set_site_north）"});
  if (out.region.empty()) out.missing.push_back({{}, "敷地", "地域の区分（AI の set_energy_route）"});

  out.notes = {
      kAreaNote,
      "方位：外へ向く面の向きを真北から 8 方位（±22.5 度）。屋根・天井は上面、床・土間床等は下面（建研 第三章第二節 付録C）。"
      "敷地の北が真北か磁北かは資料で確かめます。",
      "隣接空間：温度差係数の区分（同 付録B 表1）。XML は外皮の XML 仕様書 Ver.3.11.0 の Adjacent の値。天井の上の小屋裏を"
      "どの欄にするかは Web プログラムの選択肢で確かめます。",
      "工法・断熱の位置：面積比率法の構法（第三章第三節 表3）。ひさし：y1 日よけの下端〜開口の上端、y2 開口の高さ、z 外壁の面"
      "からの出（mm、窓の幅のいちばん足りない点。第四節 付録B.4）。",
      "土間床等：1 階の玄関・浴室を推します（基礎断熱の家は 1 階の室すべて）。外周は外皮の壁の芯に沿う長さ、高さの差は土間床"
      "上端（FL＋室の床の高さ。入れていなければべた基礎の耐圧盤の上端）− 地盤面（第三節 §6.2）。基礎壁は土間床上端と地盤面の"
      "高い方から基礎天端までの立上り（同 §6.2）。下が外気の 2 階の床は、下の階に室の無い部分。",
      "計算（UA・ηAC・一次エネ）はしていません。Web プログラムに入れる値の一覧で、どこにも送りません"
      "（2026-12-02 に読んだ版）。"};
  return out;
}

// Lane perf4: read for every plan with an earth floor and for the envelope's own tables (Document::kept).
EnvelopeInputs envelopeInputs(const Document& document) {
  return document.keptButDevices<EnvelopeInputs>("envelope_inputs", [&] { return envelopeInputsMade(document); });
}

namespace {
// The table's short words for the adjacent spaces (the full ones in the notes, the choices and the tooltips).
std::string shortAdjacent(const std::string& code) {
  if (code == "outside") return "外気";
  if (code == "open") return "外気に通じる空間";
  if (code == "close") return "外気に通じない空間・通じる床裏";
  if (code == "separator") return "住戸・同様の空間";
  if (code == "separator_zero") return "住戸（係数 0）";
  return code;
}
}  // namespace

draw::Table envelopeInputTable(const Document& document) {
  const EnvelopeInputs in = envelopeInputs(document);
  draw::Table t;
  t.title = "外皮の入力表";
  t.headers = {"部位", "名前", "階", "方位", "隣接空間", "XML", "面積 m²", "断熱の仕様", "工法・断熱の位置", "開口の性能",
               "ひさし y1・y2・z／土間床等 外周・高さの差", "未入力"};
  const auto& adjacent = envelopeAdjacentChoices();
  for (const EnvelopePart& p : in.parts) {
    std::string adj = shortAdjacent(p.adjacent), xml;
    for (const auto& c : adjacent)
      if (p.adjacent == c.code) xml = c.xml;
    if (!p.adjacentGiven && p.part != "earth_floor") adj += "＊";
    std::string method = p.method.empty() ? std::string() : envelopeChoiceLabel(envelopeMethodChoices(p.part), p.method);
    if (p.part == "foundation_wall") method = "鉄筋コンクリート（立上り " + fixed(p.concreteMm, 0) + " mm）";
    if (!method.empty() && !p.methodGiven) method += "＊";
    std::string perf;
    if (p.part == "door" || p.part == "window") {
      if (p.uValue >= 0) perf += "U " + fixed(p.uValue, 2);
      if (p.solarGain >= 0) perf += std::string(perf.empty() ? "" : "　") + "η " + fixed(p.solarGain, 2);
      if (p.glassSolarGain >= 0) perf += std::string(perf.empty() ? "" : "　") + "ガラスη " + fixed(p.glassSolarGain, 2);
      if (!p.frame.empty()) perf += std::string(perf.empty() ? "" : "　") + "枠 " + envelopeChoiceLabel(envelopeFrameChoices(), p.frame);
      if (!p.shading.empty())
        perf += std::string(perf.empty() ? "" : "　") + "付属部材 " +
                (p.shading == "shoji" ? "和障子" : p.shading == "blind" ? "外付けブラインド" : "その他");
    }
    std::string shade;
    if (p.part == "window") {
      if (p.z >= 0) shade = fixed(p.y1, 0) + "・" + fixed(p.y2, 0) + "・" + fixed(p.z, 0) + (p.shade == "partial" ? "（幅の一部）" : "");
      else if (p.shade == "none") shade = "なし";
      else if (p.shade == "unknown") shade = "図で確認";
    }
    std::string earth;
    if (p.part == "earth_floor") {
      earth = fixed(p.perimeterM, 2) + " m";
      if (p.heightOverGround)
        earth += "・" + std::string(*p.heightOverGround >= 0 ? "地盤面より " + fixed(*p.heightOverGround, 0) + " mm 高い"
                                                             : "地盤面より " + fixed(-*p.heightOverGround, 0) + " mm 低い");
    } else if (p.part == "foundation_wall") {  // docs/lanes/energy3.md
      earth = "長さ " + fixed(p.lengthM, 2) + " m・高さ " + fixed(p.heightMm, 0) + " mm";
    }
    std::string missing;
    for (const std::string& m : p.missing) missing += (missing.empty() ? "" : "・") + m;
    t.rows.push_back({envelopePartLabel(p.part), p.name, p.level, envelopeDirectionLabel(p.direction), adj, xml, fixed(p.areaM2, 2),
                      insulationCell(p), method, perf, p.part == "earth_floor" || p.part == "foundation_wall" ? earth : shade, missing});
  }
  // totals per part kind
  std::map<std::string, double> totals;
  for (const EnvelopePart& p : in.parts) totals[p.part] += p.areaM2;
  std::string sums;
  for (const char* part : {"roof", "ceiling", "wall", "window", "door", "floor", "earth_floor", "foundation_wall"})
    if (totals.count(part)) sums += (sums.empty() ? "" : "・") + envelopePartLabel(part) + " " + fixed(round2(totals[part]), 2);
  t.notes = in.notes;
  if (!sums.empty()) t.notes.insert(t.notes.begin(), "面積の計（m²）：" + sums);
  t.notes.insert(t.notes.begin(), "＊は入力の無い所を形・断熱から推した値（部位のプロパティ、表の「この行を入れる…」、AI の set_envelope_inputs で変えます）。"
                                  "R は入れた値か厚さ÷λ。");
  if (!in.northGiven) t.notes.insert(t.notes.begin(), "敷地の北が入っていないので、方位は未入力です（AI の set_site_north）。");
  if (!in.region.empty()) t.notes.insert(t.notes.begin(), "地域の区分：" + in.region + " 地域（入れた値）。");
  return t;
}

draw::Table floorAreaClassTable(const Document& document) {
  const FloorAreaClasses f = envelopeInputs(document).floors;
  draw::Table t;
  t.title = "床面積の区分（一次エネルギー消費量）";
  t.headers = {"区分", "室名", "階", "室の種類", "面積 m²"};
  const auto label = [](const std::string& g) {
    return g == "main" ? std::string("主たる居室") : g == "other" ? std::string("その他の居室") : g == "non" ? std::string("非居室")
                                                                                                           : std::string("未入力（室の種類）");
  };
  for (const char* g : {"main", "other", "non", ""})
    for (const FloorAreaRoom& r : f.rooms)
      if (r.group == g) t.rows.push_back({label(g), r.name, r.level, r.kindLabel, fixed(r.areaM2, 2)});
  if (f.rooms.empty()) return t;
  t.rows.push_back({"主たる居室 計", "", "", "", fixed(f.mainM2, 2)});
  t.rows.push_back({"その他の居室 計", "", "", "", fixed(f.otherM2, 2)});
  t.rows.push_back({"非居室 計", "", "", "", fixed(f.nonM2, 2)});
  if (f.unclassifiedM2 > 0) t.rows.push_back({"未入力 計", "", "", "", fixed(f.unclassifiedM2, 2)});
  t.rows.push_back({"合計", "", "", "", fixed(f.totalM2, 2)});
  t.rows.push_back({"仮想居住人数", "", "", "", fixed(f.occupants, 2) + " 人"});
  t.notes = {"区分は室の種類から：主たる居室＝居間・食堂・台所、その他の居室＝寝室・個室・その他の居室、非居室＝浴室・洗面所・"
             "便所・玄関・廊下・収納・その他の室（建研 第二章第一節 付録A）。主たる居室と一続きの空間は主たる居室に入れます。",
             "面積は室の壁芯の面積。一次エネの床面積を壁芯で取るか内法で取るかは付録A に書いていないので、申請先で確かめます。"
             "天井高 4.2 m 以上の吹抜け等の仮想床、断熱構造の物置・車庫、延べ面積に入らない小屋裏収納の扱いは入れていません。",
             "仮想居住人数：合計 A が 30 m² 未満 1 人、30〜120 m² は A÷30、120 m² 以上 4 人（同 付録C）。"};
  return t;
}

std::vector<ObjectId> envelopeTableTargets(const Document& document, int which) {
  const EnvelopeInputs in = envelopeInputs(document);
  std::vector<ObjectId> out;
  if (which == 17)
    for (const EnvelopePart& p : in.parts) out.push_back(p.id);
  else if (which == 18)
    for (const char* g : {"main", "other", "non", ""})
      for (const FloorAreaRoom& r : in.floors.rooms)
        if (r.group == g) out.push_back(r.id);
  return out;
}

std::string envelopeRoute(const Document& document) {
  if (const auto& site = document.settings().siteBoundary)
    if (const Object* outline = document.find(site->outline)) return attr(*outline, "energy_route");
  return {};
}

std::vector<PermitCheck> envelopeInputChecks(const Document& document) {
  std::vector<PermitCheck> out;
  if (envelopeRoute(document) == "spec") return out;  // 仕様基準: the web programs' inputs are not needed
  const EnvelopeInputs in = envelopeInputs(document);
  if (in.parts.empty() && in.floors.rooms.empty()) return out;
  {
    std::map<std::string, int> count;
    for (const EnvelopePart& p : in.parts) ++count[p.part];
    std::string details;
    for (const char* part : {"roof", "ceiling", "wall", "window", "door", "floor", "earth_floor", "foundation_wall"})
      if (count[part]) details += (details.empty() ? "" : "・") + envelopePartLabel(part) + " " + std::to_string(count[part]);
    details = "部位：" + (details.empty() ? std::string("なし") : details);
    std::vector<ObjectId> targets;
    int n = 0;
    for (const EnvelopeMissing& m : in.missing) {
      if (m.what.rfind("室の種類", 0) == 0) continue;  // the floor areas' row
      ++n;
      if (n <= 12) details += "\n未入力：" + m.name + "：" + m.what;
      if (!m.id.empty() && std::find(targets.begin(), targets.end(), m.id) == targets.end()) targets.push_back(m.id);
    }
    if (n > 12) details += "\nほか " + std::to_string(n - 12) + " 件（表の「未入力」の列）";
    details += "\n表は「表…」の「外皮の入力」（AI の envelope_inputs）。入力は部位のプロパティの「外皮」（AI の set_envelope_inputs）。"
               "計算（UA・ηAC）はしていません。";
    out.push_back({"外皮の入力表", n == 0 ? "入力済み" : "未入力", details, targets, n > 0});
  }
  if (!in.floors.rooms.empty()) {
    std::vector<ObjectId> targets;
    for (const FloorAreaRoom& r : in.floors.rooms)
      if (r.group.empty()) targets.push_back(r.id);
    std::string details = "主たる居室 " + fixed(in.floors.mainM2, 2) + " m²・その他の居室 " + fixed(in.floors.otherM2, 2) +
                          " m²・非居室 " + fixed(in.floors.nonM2, 2) + " m²・合計 " + fixed(in.floors.totalM2, 2) +
                          " m²\n仮想居住人数 " + fixed(in.floors.occupants, 2) + " 人";
    if (!targets.empty())
      details += "\n未入力：室の種類の決まらない室 " + std::to_string(targets.size()) + "（室のプロパティの「室の種類」）";
    out.push_back({"床面積の区分（一次エネ）", targets.empty() ? "入力済み" : "未入力", details, targets, !targets.empty()});
  }
  return out;
}

std::string envelopeInputsJson(const Document& document) {
  const EnvelopeInputs in = envelopeInputs(document);
  json parts = json::array();
  for (const EnvelopePart& p : in.parts) {
    json j{{"part", p.part}, {"label", envelopePartLabel(p.part)}, {"id", p.id}, {"name", p.name}, {"level", p.level},
           {"direction", p.direction}, {"direction_label", envelopeDirectionLabel(p.direction)}, {"adjacent", p.adjacent},
           {"adjacent_given", p.adjacentGiven}, {"area_m2", p.areaM2}, {"area_basis", p.areaBasis}, {"missing", p.missing}};
    if (!p.openingId.empty()) {
      j["opening_id"] = p.openingId;
      j["index"] = p.index;
      j["u_value"] = p.uValue >= 0 ? json(p.uValue) : json(nullptr);
      j["solar_gain"] = p.solarGain >= 0 ? json(p.solarGain) : json(nullptr);
      j["glass_solar_gain"] = p.glassSolarGain >= 0 ? json(p.glassSolarGain) : json(nullptr);
      j["frame"] = p.frame;
      j["shading"] = p.shading;
      if (p.part == "window") {
        j["overhang"] = p.shade;
        if (p.z >= 0) j["y1_mm"] = p.y1, j["y2_mm"] = p.y2, j["z_mm"] = p.z;
      }
    } else if (p.part == "earth_floor") {
      j["perimeter_m"] = p.perimeterM;
      j["height_over_ground_mm"] = p.heightOverGround ? json(*p.heightOverGround) : json(nullptr);
      j["earth_floor_given"] = p.earthGiven;
      j["earth_top_basis"] = p.earthTopBasis;  // docs/lanes/energy3.md
    } else if (p.part == "foundation_wall") {  // docs/lanes/energy3.md
      j["length_m"] = p.lengthM;
      j["height_mm"] = p.heightMm;
      j["concrete_mm"] = p.concreteMm;
      j["insulation"] = insulationCell(p);
    } else {
      j["method"] = p.method;
      j["method_given"] = p.methodGiven;
      j["insulation"] = insulationCell(p);
      if (!p.heightBasis.empty()) j["height_basis"] = p.heightBasis;
    }
    parts.push_back(std::move(j));
  }
  json rooms = json::array();
  for (const FloorAreaRoom& r : in.floors.rooms)
    rooms.push_back({{"id", r.id}, {"name", r.name}, {"level", r.level}, {"kind", r.kind}, {"group", r.group}, {"area_m2", r.areaM2}});
  json missing = json::array();
  for (const EnvelopeMissing& m : in.missing) missing.push_back({{"id", m.id}, {"name", m.name}, {"what", m.what}});
  const auto choices = [](const std::vector<EnvelopeChoice>& c) {
    json a = json::array();
    for (const auto& x : c) a.push_back({{"code", x.code}, {"label", x.label}});
    return a;
  };
  json methods = json::object();
  for (const char* part : {"wall", "floor", "ceiling", "roof"}) methods[part] = choices(envelopeMethodChoices(part));
  return json{{"region", in.region},
              {"north", in.northGiven ? json{{"angle", in.northAngle}, {"source", in.northSource}} : json(nullptr)},
              {"parts", parts},
              {"foundation", in.foundation.any ? json{{"stem", in.foundation.stem}, {"scope", in.foundation.scope},
                                                      {"scope_given", in.foundation.scopeGiven},
                                                      {"stem_top_z", in.foundation.stemTop},
                                                      {"stem_width_mm", in.foundation.stemWidth},
                                                      {"insulated", in.foundation.insulated}}
                                                : json(nullptr)},
              {"floor_areas",
               {{"main_m2", in.floors.mainM2}, {"other_m2", in.floors.otherM2}, {"non_m2", in.floors.nonM2},
                {"unclassified_m2", in.floors.unclassifiedM2}, {"total_m2", in.floors.totalM2},
                {"occupants", in.floors.occupants}, {"rooms", rooms}}},
              {"missing", missing},
              {"choices", {{"adjacent", choices(envelopeAdjacentChoices())}, {"method", methods}, {"frame", choices(envelopeFrameChoices())}}},
              {"notes", in.notes}}
      .dump();
}

Result<std::vector<EnvelopeEdit>> envelopeEditsFromJson(const std::string& itemsJson) {
  using R = Result<std::vector<EnvelopeEdit>>;
  const json items = json::parse(itemsJson, nullptr, false);
  if (!items.is_array() || items.empty()) return R::failure("'items' must be a list of {id, ...}");
  std::vector<EnvelopeEdit> out;
  for (const json& i : items) {
    if (!i.is_object() || !i.contains("id") || !i.at("id").is_string()) return R::failure("every item needs 'id'");
    EnvelopeEdit e;
    e.id = i.at("id").get<std::string>();
    if (i.contains("index")) {
      if (!i.at("index").is_number_integer() || i.at("index").get<long long>() < 1) return R::failure("'index' is 1 or more");
      e.index = static_cast<std::size_t>(i.at("index").get<long long>());
    }
    for (const auto& [key, field] : {std::pair<const char*, std::optional<std::string>*>{"adjacent", &e.adjacent},
                                     {"method", &e.method}, {"frame", &e.frame}, {"earth_floor", &e.earthFloor},
                                     {"foundation", &e.foundation}})
      if (i.contains(key)) {
        if (!i.at(key).is_string()) return R::failure(std::string("'") + key + "' is a string");
        *field = i.at(key).get<std::string>();
      }
    if (!e.adjacent && !e.method && !e.frame && !e.earthFloor && !e.foundation)
      return R::failure("item " + e.id + ": give adjacent, method, frame, earth_floor or foundation");
    out.push_back(std::move(e));
  }
  return out;
}

Status setEnvelopeInputs(Modeler& modeler, const std::vector<EnvelopeEdit>& edits) {
  const Document& document = modeler.document();
  std::map<ObjectId, json> next;
  std::vector<ObjectId> order;
  const OpeningSchedule openings = openingSchedule(document);
  for (const EnvelopeEdit& e : edits) {
    const Object* o = document.find(e.id);
    if (!o) return Status::failure("見つかりません: " + e.id);
    if (o->locked) return Status::failure("ロックされています: " + e.id);
    if (!next.count(e.id)) {
      next[e.id] = envelopeJson(*o);
      order.push_back(e.id);
    }
    json& j = next[e.id];
    const std::string kind = attr(*o, "kind");
    const std::string part = envelopePartKindOf(*o);
    const auto set = [&](const char* key, const std::string& value) {
      if (value.empty()) j.erase(key);
      else j[key] = value;
    };
    if (e.adjacent || e.method) {
      if (part.empty()) return Status::failure("隣接空間・工法は壁・床・天井・屋根に入れます: " + e.id);
      if (e.adjacent) {
        bool known = e.adjacent->empty();
        for (const auto& c : envelopeAdjacentChoices()) known |= *e.adjacent == c.code;
        if (!known) return Status::failure("隣接空間の値が違います: " + *e.adjacent);
        set("adjacent", *e.adjacent);
      }
      if (e.method) {
        bool known = e.method->empty();
        for (const auto& c : envelopeMethodChoices(part)) known |= *e.method == c.code;
        if (!known) return Status::failure("この部位の工法の値ではありません: " + *e.method);
        set("method", *e.method);
      }
    }
    if (e.frame) {
      if (kind != "wall" || e.index == 0) return Status::failure("枠の種類は、壁の id と開口の index（1 から）で入れます");
      const OpeningRow* row = nullptr;
      for (const OpeningRow& r : openings.rows)
        if (r.host == e.id && r.index == e.index) row = &r;
      if (!row) return Status::failure("その壁に開口 " + std::to_string(e.index) + " がありません");
      bool known = e.frame->empty();
      for (const auto& c : envelopeFrameChoices()) known |= *e.frame == c.code;
      if (!known) return Status::failure("枠の種類の値が違います: " + *e.frame);
      json frames = j.contains("frames") && j.at("frames").is_object() ? j.at("frames") : json::object();
      if (e.frame->empty()) frames.erase(row->openingId);
      else frames[row->openingId] = *e.frame;
      if (frames.empty()) j.erase("frames");
      else j["frames"] = frames;
    }
    if (e.earthFloor) {
      if (kind != "room") return Status::failure("土間床等は室に入れます: " + e.id);
      if (!e.earthFloor->empty() && *e.earthFloor != "yes" && *e.earthFloor != "no")
        return Status::failure("土間床等は yes・no・\"\"（推しに戻す）");
      set("earth_floor", *e.earthFloor);
    }
    if (e.foundation) {  // docs/lanes/energy3.md
      if (kind != "foundation_stem") return Status::failure("基礎断熱の範囲は基礎の立上りに入れます: " + e.id);
      if (!e.foundation->empty() && *e.foundation != "whole" && *e.foundation != "earth")
        return Status::failure("基礎断熱の範囲は whole（家全体）・earth（土間床等の所だけ）・\"\"（推しに戻す）");
      set("foundation", *e.foundation);
    }
  }
  std::vector<std::pair<ObjectId, std::string>> values;
  for (const ObjectId& id : order) values.emplace_back(id, next[id].empty() ? std::string() : next[id].dump());
  return modeler.setAttributeValues(kKey, values);
}

EnvelopeObjectInput envelopeObjectInput(const Document& document, const ObjectId& id) {
  EnvelopeObjectInput in;
  const Object* o = document.find(id);
  if (!o) return in;
  const json e = envelopeJson(*o);
  in.adjacent = text(e, "adjacent");
  in.method = text(e, "method");
  in.earthFloor = text(e, "earth_floor");
  in.foundation = text(e, "foundation");
  if (attr(*o, "kind") == "foundation_stem") {  // docs/lanes/energy3.md
    std::vector<const Object*> slabs;
    in.foundationGuess = foundationScopeGuess(document, foundationOf(document, slabs).insulated);
  }
  const std::string part = envelopePartKindOf(*o);
  if (!part.empty()) {
    in.adjacentGuess = adjacentGuessFor(part);
    if (part == "floor") {  // docs/lanes/energy3.md: an upper floor in the table is over the outside air
      std::optional<double> lowestWall;
      for (const Object& w : document.objects())
        if (attr(w, "kind") == "wall" && !w.shape.IsNull()) {
          const Bnd_Box b = document.worldBounds(w);
          if (!b.IsVoid()) lowestWall = std::min(lowestWall.value_or(1e18), b.CornerMin().Z());
        }
      const Bnd_Box b = document.worldBounds(*o);
      if (!b.IsVoid() && lowestWall && b.CornerMax().Z() > *lowestWall + 600.0) in.adjacentGuess = "outside";
    }
    EnvelopePart p;
    readInsulation(*o, p);
    in.methodGuess = methodGuessFor(part, p.placement, p.position);
  }
  if (attr(*o, "kind") == "room") {
    const RoomSchedule schedule = roomSchedule(document);
    const auto rooms = Modeler::roomsIn(document);
    double lowest = 1e18, mine = 1e18;
    for (const RoomInfo& r : rooms)
      for (const FloorLevel& l : document.settings().levels)
        if (l.id == r.level) {
          lowest = std::min(lowest, l.elevation);
          if (r.id == id) mine = l.elevation;
        }
    for (const RoomRow& r : schedule.rows)
      if (r.id == id) in.earthGuess = std::abs(mine - lowest) < 1.0 && (r.kind == "entrance" || r.kind == "bath");
  }
  return in;
}

}  // namespace sbr::doc
