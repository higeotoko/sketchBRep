// docs/lanes/energy1.md (A3-2 段1): the envelope's input table. See EnvelopeInputs.h.
#include "sbr/doc/EnvelopeInputs.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include <BRepGProp_Face.hxx>
#include <BRepTools.hxx>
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
#include "sbr/geom/Measure.h"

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
std::pair<double, double> facesArea(const TopoDS_Shape& shape, bool up, double limit) {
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

const char* kAreaNote =
    "面積：壁は壁芯の長さ×平均の高さ（外側の面の面積÷長さ。妻壁の三角も形のまま）から開口を引いた物、床は床の上の面、天井は天井の下の面、屋根は外壁の線"
    "（屋根の外形）の内側を勾配なりに、開口は幅×高さ。m² で 100 分の 1 未満を四捨五入（建研 第三章第二節 付録A）。付録A 表1 "
    "の高さの基準（床断熱は床、天井断熱は天井の高さ、基礎断熱は土間床上端か地盤面、屋根断熱は軒高）と形の高さが違う時は、図で"
    "確かめます。";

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
  std::string t = p.material + " " + fixed(p.thickness, 0) + " mm";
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

EnvelopeInputs envelopeInputs(const Document& document) {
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
  const auto outwards = outwardDirections(document, queries);
  std::map<ObjectId, std::optional<gp_Dir>> outwardOf;
  std::vector<std::pair<gp_Pnt, gp_Pnt>> envelopeLines;  // the envelope walls' centre lines (for earth floors)
  for (std::size_t i = 0; i < walls.size(); ++i) {
    WallFound& w = walls[i];
    const Object& o = *w.object;
    const bool plain = attr(o, "wall_type").empty() && attr(o, "insulation").empty() && text(envelopeJson(o), "adjacent").empty();
    if (plain && !outwards[i]) continue;
    outwardOf[o.id] = outwards[i];
    double length = 0.0;
    for (const auto& [a, b] : w.lines) {
      length += gp_Pnt(a.X(), a.Y(), 0).Distance(gp_Pnt(b.X(), b.Y(), 0));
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
    if (!outwards[i]) p.missing.push_back("外側（両側とも開いている／囲まれている）");
    double openingArea = 0.0;
    for (const OpeningRow& r : openings.rows)
      if (r.host == o.id) openingArea += r.width * r.height;
    // The height: the outer face's area (with its openings put back) over its length along the wall, so a gable wall
    // fitted up to the roof counts its triangle as it is; the box's height when the outer face is not found.
    double height = w.top - w.bottom;
    if (outwards[i]) {
      const gp_Dir out1 = *outwards[i];
      const gp_Vec along(-out1.Y(), out1.X(), 0.0);
      double faceArea = 0.0, lo = 1e18, hi = -1e18;
      for (TopExp_Explorer e(document.worldShape(o), TopAbs_FACE); e.More(); e.Next()) {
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
        }
      }
      if (faceArea > 0 && hi - lo > 1.0) height = (faceArea + openingArea) / (hi - lo);
    }
    p.areaM2 = round2((length * height - openingArea) / 1e6);
    p.areaBasis = "壁芯 " + fixed(length, 0) + " × 平均の高さ " + fixed(height, 0) + "（外側の面から）− 開口 " +
                  fixed(openingArea / 1e6, 2) + " m²";
    out.parts.push_back(p);
    // its openings
    for (const OpeningRow& r : openings.rows) {
      if (r.host != o.id) continue;
      EnvelopePart q;
      // A door is a hinged leaf (開き戸); a sliding sash down to the floor (掃き出し窓) is a window (大部分が透明材料).
      q.part = r.kind == "door" && r.fitting.find("開き") != std::string::npos ? "door" : "window";
      q.id = o.id;
      q.openingId = r.openingId;
      q.index = r.index;
      q.name = r.mark + (r.fitting.empty() ? std::string() : " " + r.fitting);
      q.level = r.level.empty() ? p.level : r.level;
      q.direction = p.direction;
      q.adjacent = p.adjacent;
      q.adjacentGiven = p.adjacentGiven;
      q.areaM2 = round2(r.width * r.height / 1e6);
      q.areaBasis = "幅 " + fixed(r.width, 0) + " × 高さ " + fixed(r.height, 0);
      q.uValue = r.uValue;
      q.solarGain = r.solarGain;
      q.glassSolarGain = r.glassSolarGain;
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
  // the overhangs over the windows
  {
    std::map<std::pair<ObjectId, std::string>, OverhangCheck> shades;
    for (OverhangCheck& c : overhangChecks(document, true)) shades[{c.host, c.openingId}] = std::move(c);
    for (EnvelopePart& p : out.parts) {
      if (p.part != "window") continue;
      const auto it = shades.find({p.id, p.openingId});
      if (it == shades.end()) continue;
      const OverhangCheck& c = it->second;
      p.shade = c.verdict;
      if (c.verdict == "meets" || c.verdict == "short" || c.verdict == "partial") {
        for (const OpeningRow& r : openings.rows)
          if (r.host == p.id && r.openingId == p.openingId) {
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
    if (!(given == "yes" || (given.empty() && guess))) continue;
    Earth e;
    EnvelopePart& p = e.part;
    p.part = "earth_floor";
    p.id = r.id;
    p.name = r.name;
    p.level = row.level;
    p.direction = "bottom";
    p.adjacent = "outside";
    p.earthGiven = given == "yes";
    p.areaM2 = round2(r.centreArea / 1e6);
    p.areaBasis = "室の壁芯の面積";
    // the perimeter along envelope walls (sampled)
    double perimeter = 0.0;
    for (std::size_t k = 0; k < r.centre.size(); ++k) {
      const gp_Pnt& a = r.centre[k];
      const gp_Pnt& b = r.centre[(k + 1) % r.centre.size()];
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
      perimeter += len * on / kSamples;
    }
    p.perimeterM = std::round(perimeter) / 1000.0;
    const double top = elevation + row.floorOffset.value_or(0.0);
    if (groundZ) p.heightOverGround = std::round(top - *groundZ);
    else p.missing.push_back("地盤面（敷地の地盤、または GL の階）");
    p.earthTopGiven = row.floorOffset.has_value();
    if (!row.floorOffset) p.missing.push_back("土間の高さ（室のプロパティの「床の高さ（FL から）」）");
    if (p.perimeterM <= 0.0) p.missing.push_back("外周（外壁に接する辺が見つからない）");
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
    if (given.empty() && !lowest) continue;  // an upper floor: inside the envelope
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
      if (er.at.X() >= x0 && er.at.X() <= x1 && er.at.Y() >= y0 && er.at.Y() <= y1) earthArea += er.part.areaM2 * 1e6;
    }
    p.areaM2 = round2(std::max(0.0, area - earthArea) / 1e6);
    p.areaBasis = "床の上の面" + (earthArea > 0 ? " − 土間床等 " + fixed(earthArea / 1e6, 2) + " m²" : std::string());
    out.parts.push_back(p);
  }
  // No floor made with the floor tool (a timber frame's boards only): the lowest storey's rooms give the rows, so the
  // area and direction show, and the row says to make the floor (its insulation goes on a floor).
  if (std::none_of(out.parts.begin(), out.parts.end(), [](const EnvelopePart& p) { return p.part == "floor"; }))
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
  for (Earth& e : earths) out.parts.push_back(std::move(e.part));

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
    p.areaM2 = round2(facesArea(document.worldShape(o), false, 0.99).first / 1e6);
    p.areaBasis = "天井の下の面";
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
    const auto [slope, plan] = facesArea(document.worldShape(o), true, 1e-6);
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
  for (EnvelopeMissing& m : notMade) out.missing.push_back(std::move(m));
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
      "土間床等：1 階の玄関・浴室を推します。外周は外皮の壁の芯に沿う長さ、高さの差は土間床上端（FL＋室の床の高さ）− 地盤面"
      "（第三節 §6.2）。",
      "計算（UA・ηAC・一次エネ）はしていません。Web プログラムに入れる値の一覧で、どこにも送りません"
      "（根拠 docs/research/energy_performance_route.md、2026-12-02 に読んだ版）。"};
  return out;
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
    }
    std::string missing;
    for (const std::string& m : p.missing) missing += (missing.empty() ? "" : "・") + m;
    t.rows.push_back({envelopePartLabel(p.part), p.name, p.level, envelopeDirectionLabel(p.direction), adj, xml, fixed(p.areaM2, 2),
                      insulationCell(p), method, perf, p.part == "earth_floor" ? earth : shade, missing});
  }
  // totals per part kind
  std::map<std::string, double> totals;
  for (const EnvelopePart& p : in.parts) totals[p.part] += p.areaM2;
  std::string sums;
  for (const char* part : {"roof", "ceiling", "wall", "window", "door", "floor", "earth_floor"})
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
    for (const char* part : {"roof", "ceiling", "wall", "window", "door", "floor", "earth_floor"})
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
    } else {
      j["method"] = p.method;
      j["method_given"] = p.methodGiven;
      j["insulation"] = insulationCell(p);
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
                                     {"method", &e.method}, {"frame", &e.frame}, {"earth_floor", &e.earthFloor}})
      if (i.contains(key)) {
        if (!i.at(key).is_string()) return R::failure(std::string("'") + key + "' is a string");
        *field = i.at(key).get<std::string>();
      }
    if (!e.adjacent && !e.method && !e.frame && !e.earthFloor)
      return R::failure("item " + e.id + ": give adjacent, method, frame or earth_floor");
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
  const std::string part = envelopePartKindOf(*o);
  if (!part.empty()) {
    in.adjacentGuess = adjacentGuessFor(part);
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
