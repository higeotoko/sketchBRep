#include "sbr/ConstructionFrame.h"

#include <algorithm>

#include <BRepBndLib.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <Bnd_Box.hxx>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <deque>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>

#include "FrameSameParts.h"  // lane sameid1
#include "ToldBeside.h"  // lane fuzz1
#include "sbr/Codec.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/ConstructionRoofParts.h"  // lane roofparts1
#include "sbr/KernelError.h"
#include "sbr/doc/ColumnCheck.h"  // lane jointdraw2: the anchor bolts' rods
#include "sbr/doc/BayWindow.h"  // lane posts (D-16): the bay windows' 持ち出し材
#include "sbr/doc/Fixtures.h"  // lane floorfound (D-24): the unit baths
#include "sbr/doc/LoweredFloor.h"  // lane outerdefault1
#include "sbr/doc/Modeler.h"
#include "sbr/PanelWalls.h"  // lane wallrates2: 別表第四
#include "sbr/doc/FoundationRebar.h"  // lane sheetfix1: foundationPassageRows
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/RoughOpening.h"  // lane roughopen1
#include "sbr/doc/Schedules.h"  // lane wallrates3: floorLevelStorey
#include "sbr/doc/SheetParts.h"  // lane houses7: voidRooms
#include "sbr/doc/SelectionTools.h"  // lane sameid1: savedSelections
#include "sbr/doc/SiteFit.h"  // lane examplefix2: kJointFromPostMm
#include "sbr/geom/Measure.h"

namespace sbr::construction {
std::string frameInputPartName(const std::string& key);  // lane sameid1: FrameMemberNotes.cpp (its header names another frameRootOf)
}
namespace sbr::construction {
using namespace doc;
std::optional<Object> frameMemberObject(const Document& document, const Object& instance, bool as_it_stands) {
  const auto* ref = std::get_if<ComponentInstance>(&instance.recipe.base);
  if (!ref || ref->mirrored || !ref->stretches.empty()) return std::nullopt;
  const auto* stored = document.findDefinition(ref->definitionId);
  if (!stored || stored->objects.size() != 1 ||
      !std::holds_alternative<LinearMember>(stored->objects[0].recipe.base))
    return std::nullopt;
  const auto own = applyOverrides(*stored, ref->overrides, document.regenContext());
  if (!own) return std::nullopt;
  Object o = instance;
  o.transform = instance.transform * own->objects[0].transform;
  o.recipe = own->objects[0].recipe;
  const auto anchor = instance.attributes.find("member_anchor_up");
  if (anchor != instance.attributes.end()) {
    auto& member = std::get<LinearMember>(o.recipe.base);
    member.anchor.up = anchor->second == "1" ? 1 : anchor->second == "-1" ? -1 : 0;
    const gp_Vec offset = gp_Vec(member.up) * (member.anchor.up * member.section.depth / 2);
    member.start.Translate(offset);
    member.end.Translate(offset);
  }
  if (const auto side = instance.attributes.find("member_anchor_side"); side != instance.attributes.end() && !as_it_stands) {  // lane outerface1
    auto& member = std::get<LinearMember>(o.recipe.base);
    double across = 0, up = 0;
    std::sscanf(side->second.c_str(), "%lf,%lf", &across, &up);
    if (const auto frame = geom::memberFrame(member.start, member.end, member.up, member.roll)) {
      const gp_Vec back = gp_Vec(frame->XDirection()) * -across + gp_Vec(frame->YDirection()) * -up;
      member.start.Translate(back);
      member.end.Translate(back);
    }
  }
  o.recipe.modifiers.insert(o.recipe.modifiers.end(), instance.recipe.modifiers.begin(),
                            instance.recipe.modifiers.end());
  return o;
}

// A picked opening is on a wall FACE. Only a wall made by the wall tool
// provides a known reference line; do not infer one from an arbitrary B-rep.
std::optional<gp_Ax1> wallReferenceLine(const Object& host, const Document& document) {
  const auto kind = host.attributes.find("kind");
  if (kind == host.attributes.end() || kind->second != "wall") return std::nullopt;
  const Recipe* recipe = &host.recipe;
  gp_Trsf placement = document.worldTransform(host);
  for (int depth = 0; depth < 64; ++depth) {
    const auto* cut = std::get_if<BooleanFeature>(&recipe->base);
    if (!cut) break;
    // A cut (openings, the roof's trim, a corner's trim), or the wall's rectangle with pieces joined to it (a
    // mitred corner's fill, the skirt past the sill of lane sillwall: operands "corner-fill…"): the wall as drawn
    // is the first operand. (A wall with fills was not read as a wall here.)
    bool fills = cut->kind == BooleanKind::Union && cut->operands.size() >= 2;
    for (std::size_t i = 1; fills && i < cut->operands.size(); ++i) fills = cut->operands[i].id.rfind("corner-fill", 0) == 0;
    if (!recipe->modifiers.empty() || (cut->kind != BooleanKind::Subtract && !fills) || cut->operands.empty() ||
        !cut->operands.front().recipe)
      return std::nullopt;
    placement = placement * cut->operands.front().placement;
    recipe = cut->operands.front().recipe.get();
  }
  const auto* rect = std::get_if<RectangleProfile>(&recipe->base);
  if (!rect || recipe->modifiers.size() != 1 ||
      !std::holds_alternative<ExtrudeOp>(recipe->modifiers.front()))
    return std::nullopt;
  const auto line = host.attributes.find("wall_line");
  const std::string ref = line == host.attributes.end() ? "center" : line->second;
  if (ref != "center" && ref != "left" && ref != "right" && ref != "offset") return std::nullopt;
  double offset = ref == "right" ? 0 : ref == "left" ? rect->height : rect->height / 2;
  if (ref == "offset") {
    const auto at = host.attributes.find("wall_line_offset");
    if (at == host.attributes.end()) return std::nullopt;
    try {
      offset = std::stod(at->second);
    } catch (...) {
      return std::nullopt;
    }
  }
  const auto origin = rect->plane.toWorld(0, offset).Transformed(placement);
  const auto direction = gp_Dir(rect->plane.xDir).Transformed(placement);
  if (std::abs(direction.Z()) > 1e-6) return std::nullopt;
  return gp_Ax1(origin, direction);
}

namespace {
using json = nlohmann::json;
void rounded(json& j) {
  if (j.is_number_float()) {
    const double x = j.get<double>();
    if (std::isfinite(x) && std::abs(x) < 1e12) j = std::llround(x * 1e6);
  } else if (j.is_array() || j.is_object())
    for (auto& value : j) rounded(value);
}
}  // namespace
std::string frameFingerprint(const doc::Object& o) {
  json j = json::parse(doc::objectStateJson(o));
  rounded(j);
  return codec::sha256Hex(j.dump());
}
std::string frameDefinitionFingerprint(const doc::ComponentDefinition& d) {
  std::string s = d.id + "/" + d.name;
  for (const auto& o : d.objects) s += frameFingerprint(o);
  return codec::sha256Hex(s);
}

Status moveFrameInstance(doc::Object& o, const doc::Document& document, const gp_Trsf& world,
                         const gp_Vec& ds, const gp_Vec& de) {
  auto* instance = std::get_if<doc::ComponentInstance>(&o.recipe.base);
  if (!instance) return Status::failure("Not a shared frame part");
  const auto* stored = document.findDefinition(instance->definitionId);
  if (!stored) return Status::failure("Frame part definition is missing");
  const gp_Trsf parent = world * o.transform.Inverted();
  if ((ds - de).Magnitude() < 1e-9) {
    gp_Trsf shift;
    shift.SetTranslation(ds);
    o.transform = parent.Inverted() * shift * world;
    return Status::success();
  }
  if (instance->mirrored || !instance->stretches.empty() || stored->objects.size() != 1 ||
      !o.recipe.modifiers.empty())
    return Status::failure("Edited frame part cannot follow unequal endpoint moves");
  auto own = doc::applyOverrides(*stored, instance->overrides, document.regenContext());
  if (!own) return Status::failure(own.error());
  const auto* member = std::get_if<doc::LinearMember>(&own->objects[0].recipe.base);
  if (!member) return Status::failure("Only a member can follow two different levels");
  const gp_Trsf part = world * own->objects[0].transform;
  const gp_Pnt from = member->start.Transformed(part).Translated(ds);
  const gp_Pnt to = member->end.Transformed(part).Translated(de);
  auto frame = geom::memberFrame(from, to, gp::DY().Transformed(part), 0.0);
  if (!frame) return Status::failure(frame.error());
  // Generated parts have their axis on local +Z with their foot at zero.
  if (member->start.Distance(gp::Origin()) > 1e-6 || std::abs(member->end.X()) > 1e-6 ||
      std::abs(member->end.Y()) > 1e-6)
    return Status::failure("The frame part's design axis was edited");
  gp_Trsf placement;
  placement.SetDisplacement(gp_Ax3(), *frame);
  o.transform = parent.Inverted() * placement;
  auto& overrides = instance->overrides;
  overrides.erase(std::remove_if(overrides.begin(), overrides.end(),
                                 [&](const doc::ParameterOverride& p) {
                                   return p.object == own->objects[0].id && p.key == "length";
                                 }),
                  overrides.end());
  const auto* original = std::get_if<doc::LinearMember>(&stored->objects[0].recipe.base);
  if (!original) return Status::failure("Frame member definition was changed");
  if (std::abs(from.Distance(to) - original->start.Distance(original->end)) > 1e-6)
    overrides.push_back({stored->objects[0].id, "length", from.Distance(to)});
  return doc::rebuild(o, document.regenContext());
}

namespace {
// The generated frame's group holding `id` (itself, or the nearest such parent), else null.
const doc::Object* frameRootOf(const doc::Document& document, const doc::ObjectId& id) {
  for (const doc::Object* o = document.find(id); o; o = o->parent.empty() ? nullptr : document.find(o->parent))
    if (const auto* g = std::get_if<doc::GroupNode>(&o->recipe.base); g && !g->constructionFrame.empty()) return o;
  return nullptr;
}
}  // namespace

std::optional<double> framePacking(const doc::Document& document, const doc::ObjectId& id) {
  const doc::Object* root = frameRootOf(document, id);
  if (!root) return std::nullopt;
  try {
    const json manifest = json::parse(std::get<doc::GroupNode>(root->recipe.base).constructionFrame);
    const std::string level = manifest.at("levels").value("foundation_top", std::string());
    const auto& levels = document.settings().levels;
    const auto found = std::find_if(levels.begin(), levels.end(), [&](const doc::FloorLevel& l) { return l.id == level; });
    if (found == levels.end()) return std::nullopt;
    double lowest = 1e300;
    for (const auto& child : document.subtree(root->id)) {
      const doc::Object* o = document.find(child);
      if (!o || o->attributes.count("display_only")) continue;
      const auto kind = o->attributes.find("kind");
      if (kind == o->attributes.end() || kind->second != "sill") continue;
      const auto bounds = geom::exactBounds(document.worldShape(*o));
      if (!bounds.IsVoid()) lowest = std::min(lowest, bounds.CornerMin().Z());
    }
    if (lowest > 1e299) return std::nullopt;
    return std::round((lowest - found->elevation) * 1e6) / 1e6;
  } catch (const std::exception&) {
    return std::nullopt;
  }
}

std::vector<FoundationRiseIssue> foundationRiseIssues(const doc::Document& document) {
  std::vector<FoundationRiseIssue> out;
  const auto elevation = [&](const std::string& id) -> std::optional<doc::FloorLevel> {
    for (const auto& l : document.settings().levels)
      if (l.id == id) return l;
    return std::nullopt;
  };
  for (const auto& o : document.objects()) {
    const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base);
    if (!g || g->constructionFrame.empty()) continue;
    const json manifest = json::parse(g->constructionFrame, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("levels") || !manifest.at("levels").is_object()) continue;
    const json& bound = manifest.at("levels");
    const auto idOf = [&](const char* key) { return bound.contains(key) && bound.at(key).is_string() ? bound.at(key).get<std::string>() : std::string(); };
    const auto top = elevation(idOf("foundation_top")), gl = elevation(idOf("gl")), first = elevation(idOf("first_fl"));
    if (!top || !gl) continue;
    const double rise = top->elevation - gl->elevation;
    if (rise >= kFoundationRiseMm - 1e-6) continue;
    out.push_back({o.id, o.name, first ? first->name : std::string(), rise, kFoundationRiseMm - rise, first ? first->elevation : 0.0});
  }
  return out;
}

std::vector<WallWithoutFrame> wallsWithoutFrame(const doc::Document& document) {
  struct Range {
    const doc::Object* root;
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  };
  std::vector<Range> frames;
  for (const auto& o : document.objects()) {
    const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base);
    if (g && !g->constructionFrame.empty()) frames.push_back({&o});
  }
  std::vector<WallWithoutFrame> out;
  if (frames.empty()) return out;
  const auto bounds = [&](const doc::Object& o) {
    double x0, y0, z0, x1, y1, z1;
    document.worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
    return std::array<double, 6>{x0, y0, z0, x1, y1, z1};
  };
  for (const auto& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || (kind->second != "column" && kind->second != "sill" && kind->second != "stud")) continue;
    const doc::Object* root = frameRootOf(document, o.id);
    if (!root) continue;
    for (auto& f : frames)
      if (f.root == root) {
        const auto b = bounds(o);
        f.x0 = std::min(f.x0, b[0]), f.y0 = std::min(f.y0, b[1]), f.x1 = std::max(f.x1, b[3]), f.y1 = std::max(f.y1, b[4]);
      }
  }
  constexpr double kTol = 500.0;  // how far a wall may reach past the members and still count as inside (a half bay)
  for (const auto& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall") continue;
    if (!wallReferenceLine(o, document)) continue;  // shaped by hand: not read into a frame either
    const auto b = bounds(o);
    if (b[5] - b[2] < 1500) continue;  // a parapet or a low wall is not a storey's wall
    double best = 1e300;
    const Range* nearest = nullptr;
    for (const auto& f : frames) {
      if (f.x0 > f.x1) continue;
      const double beyond = std::max({f.x0 - b[0], f.y0 - b[1], b[3] - f.x1, b[4] - f.y1, 0.0});
      if (beyond < best) best = beyond, nearest = &f;
    }
    if (!nearest || best <= kTol) continue;
    out.push_back({o.id, o.name, nearest->root->id, nearest->root->name, best});
  }
  return out;
}

std::string foundationRiseText(const FoundationRiseIssue& i) {
  // Lane ruleedge1: 299.6 is not written 300, nor what it lacks 0.
  const int digits = i.shortfall < 0.5 ? 1 : 0;
  const auto n = [&](double v) {
    char t[48];
    std::snprintf(t, sizeof t, "%.*f", digits, v);
    return std::string(t);
  };
  std::string text = "基礎の立上りの地上部分の高さが足りません：「" + i.frame + "」の基礎天端は GL+" + n(i.rise) + " mm で、告示の 300 mm に " +
                     n(i.shortfall) + " mm 足りません（平成12年建設省告示第1347号 第一 第3項三号「立上り部分の高さは地上部分で三十センチメートル以上」、"
                     "布基礎は第4項一号。国土交通省の告示本文、2026-12-20 確認）。";
  if (!i.firstFlName.empty())
    text += "案：1FL「" + i.firstFlName + "」を " + n(i.shortfall) + " mm 上げて " + n(i.firstFl + i.shortfall) +
            " mm にし、基礎天端を GL+300 にして架構を作り直します（レベルの編集か、AI は set_levels。壁・床・室は 1FL に付いて動きます）。"
            "地盤面（GL）が実際の地面の高さかも確かめます。";
  else
    text += "案：1FL を " + n(i.shortfall) + " mm 上げ、基礎天端を GL+300 にして架構を作り直します。地盤面（GL）が実際の地面の高さかも確かめます。";
  return text;
}

std::optional<std::vector<doc::FloorLevel>> levelsForPacking(const doc::Document& document, const doc::ObjectId& id,
                                                             double packing, json& moved) {
  moved = json::array();
  const doc::Object* root = frameRootOf(document, id);
  const auto now = framePacking(document, id);
  if (!root || !now || std::abs(*now - packing) < 0.5) return std::nullopt;
  const json manifest = json::parse(std::get<doc::GroupNode>(root->recipe.base).constructionFrame);
  const json bindings = manifest.value("levels", json::object());
  const std::string sill = bindings.value("sill_top", std::string());
  std::vector<doc::FloorLevel> levels = document.settings().levels;
  const auto sillLevel = std::find_if(levels.begin(), levels.end(), [&](const doc::FloorLevel& l) { return l.id == sill; });
  if (sillLevel == levels.end()) return std::nullopt;
  const double from = sillLevel->elevation, delta = packing - *now;
  // Lane wallrates3 (code review 2026-12-20, 12): only the frame's own levels (named "<frame> 土台天端" ...) move. A frame
  // standing on the model's 1FL (persona1a F-10: its first_fl the model's level) keeps it and all over it (walls, rooms
  // and openings stand on them): the 基礎天端 goes down by the difference instead. Before, the model's 1FL and 2FL moved.
  const std::string prefix = root->name + " ";
  const auto ownLevel = [&](const std::string& id) {
    const auto it = std::find_if(levels.begin(), levels.end(), [&](const doc::FloorLevel& l) { return l.id == id; });
    return it != levels.end() && it->name.rfind(prefix, 0) == 0;
  };
  if (const std::string first = bindings.value("first_fl", std::string()); !first.empty() && !ownLevel(first)) {
    const std::string base = bindings.value("foundation_top", std::string());
    if (!ownLevel(base)) return std::nullopt;
    for (auto& l : levels)
      if (l.id == base) {
        if (const std::string gl = bindings.value("gl", std::string()); !gl.empty())
          for (const auto& g : document.settings().levels)
            if (g.id == gl && l.elevation - delta < g.elevation - 1e-6)
              throw std::runtime_error("基礎パッキンを " + std::to_string(std::lround(packing)) +
                                       " mm にすると、基礎天端が GL より下になります（架構はモデルの 1FL に乗っているので、1FL は動かさず基礎天端を下げます）");
        moved.push_back({{"id", l.id}, {"name", l.name}, {"from", l.elevation}, {"to", l.elevation - delta}});
        l.elevation -= delta;
      }
    return levels;
  }
  std::set<std::string> own;
  for (const auto& [key, value] : bindings.items())
    if (value.is_string() && key != "gl" && key != "foundation_top" && ownLevel(value.get<std::string>())) own.insert(value.get<std::string>());
  for (auto& l : levels)
    if (own.count(l.id) && l.elevation >= from - 1e-6) {
      moved.push_back({{"id", l.id}, {"name", l.name}, {"from", l.elevation}, {"to", l.elevation + delta}});
      l.elevation += delta;
    }
  return levels;
}

std::pair<doc::ObjectId, std::vector<std::string>> frameMemberKeys(const doc::Document& document,
                                                                  const std::vector<doc::ObjectId>& ids) {
  doc::ObjectId frame;
  std::vector<std::string> keys;
  for (const auto& id : ids) {
    const doc::Object* o = document.find(id);
    if (!o) throw std::runtime_error("Object not found: " + id);
    const auto key = o->attributes.find("frame_key");
    const doc::Object* root = frameRootOf(document, id);
    if (key == o->attributes.end() || !root || o->attributes.count("display_only") ||
        !std::holds_alternative<doc::ComponentInstance>(o->recipe.base))
      throw std::runtime_error("「" + o->name + "」は木造架構で作った部材ではありません（部材の断面は change_member / 部材の断面を変更 で）");
    if (frame.empty()) frame = root->id;
    if (frame != root->id) throw std::runtime_error("ひとつの架構の部材を選びます（架構が 2 つ混ざっています）");
    keys.push_back(key->second);
  }
  if (keys.empty()) throw std::runtime_error("架構の部材を選びます");
  return {frame, keys};
}
}  // namespace sbr::construction

namespace sbr::doc {
namespace {
using json = nlohmann::json;
void need(bool test, const std::string& why) {
  if (!test) throw std::runtime_error(why);
}
double num(const json& j, const char* key, double fallback) {
  if (!j.contains(key)) return fallback;
  need(j.at(key).is_number(), std::string(key) + " must be a number");
  const double value = j.at(key).get<double>();
  need(std::isfinite(value), std::string(key) + " must be finite");
  return value;
}
int integer(const json& j, const char* key, int fallback, int minimum, int maximum) {
  const double v = num(j, key, fallback);
  need(v == std::floor(v) && v >= minimum && v <= maximum, std::string(key) + " is outside the recipe range");
  return static_cast<int>(v);
}
gp_Pnt point3(const json& j) {
  need(j.is_array() && j.size() == 3, "origin needs [x,y,z]");
  for (const auto& n : j) need(n.is_number() && std::isfinite(n.get<double>()), "origin must be finite");
  return gp_Pnt(j[0].get<double>(), j[1].get<double>(), j[2].get<double>());
}
std::string keyNumber(double n) {
  std::ostringstream s;
  s.precision(14);
  s << std::round(n * 1e6) / 1e6;
  return s.str();
}
struct Rect {
  int x0, x1, y0, y1;
  bool contains(int x, int y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
  bool boundary(int x, int y) const { return contains(x, y) && (x == x0 || x == x1 || y == y0 || y == y1); }
};
// A level still in use: an object's grid pin stands on it, or a generated frame binds it.
// Levels left by a deleted frame are in use by nothing and may be taken over.
bool levelInUse(const Document& d, const std::string& id) {
  for (const auto& o : d.objects()) {
    if (o.gridPin && (o.gridPin->startLevel == id || o.gridPin->endLevel == id)) return true;
    const auto* group = std::get_if<GroupNode>(&o.recipe.base);
    if (group && !group->constructionFrame.empty()) {
      const json manifest = json::parse(group->constructionFrame, nullptr, false);
      if (manifest.is_object() && manifest.contains("levels"))
        for (const auto& [key, bound] : manifest.at("levels").items())
          if (bound.is_string() && bound.get<std::string>() == id) return true;
    }
  }
  for (const auto& def : d.definitions())
    for (const auto& o : def.objects)
      if (o.gridPin && (o.gridPin->startLevel == id || o.gridPin->endLevel == id)) return true;
  return false;
}
Rect rectangle(const json& j, int nx, int ny) {
  need(j.is_object() && j.contains("x") && j.contains("y"),
       "range needs x:[first,last], y:[first,last] grid indices");
  auto range = [](const json& a, int last) {
    need(a.is_array() && a.size() == 2 && a[0].is_number_integer() && a[1].is_number_integer(),
         "range needs two integer indices");
    const int first = a[0].get<int>(), end = a[1].get<int>();
    need(first >= 0 && end <= last && first < end, "grid range is outside the frame");
    return std::pair<int, int>(first, end);
  };
  const auto x = range(j.at("x"), nx), y = range(j.at("y"), ny);
  return {x.first, x.second, y.first, y.second};
}
// Lane lshape (C2-5): a storey's plan as grid cells (cell (i, j) = the bay between grid lines i..i+1 and j..j+1).
// A rectangle (rect) is every cell of its box, so the frame of a rectangle is made by the same code as before; an
// L (or any orthogonal plan of whole bays, one piece, no hole) lists its cells. Grid points and bays are read from
// the cells around them: a point is on the outline when some but not all of its four cells are in; a bay is inside
// (2), on the outline (1) or outside (0) by how many of its two cells are in.
struct Region {
  int x0 = 0, x1 = 0, y0 = 0, y1 = 0;  // the bounding box, grid indices
  bool rect = true;
  std::set<std::pair<int, int>> cells;  // when !rect
  static Region of(const Rect& r) { return {r.x0, r.x1, r.y0, r.y1, true, {}}; }
  Rect box() const { return {x0, x1, y0, y1}; }
  bool cell(int i, int j) const {
    if (i < x0 || i >= x1 || j < y0 || j >= y1) return false;
    return rect || cells.count({i, j}) > 0;
  }
  int around(int i, int j) const { return cell(i - 1, j - 1) + cell(i, j - 1) + cell(i - 1, j) + cell(i, j); }
  bool contains(int i, int j) const { return around(i, j) > 0; }
  bool boundary(int i, int j) const {
    const int n = around(i, j);
    return n > 0 && n < 4;
  }
  // A corner of the outline: convex (one cell in, 出隅) or concave (three in, 入隅).
  bool convexCorner(int i, int j) const { return around(i, j) == 1; }
  bool concaveCorner(int i, int j) const { return around(i, j) == 3; }
  int bayX(int i, int j) const { return cell(i, j - 1) + cell(i, j); }  // (i, j)-(i+1, j)
  int bayY(int i, int j) const { return cell(i - 1, j) + cell(i, j); }  // (i, j)-(i, j+1)
  bool covers(const Rect& r) const {
    for (int i = r.x0; i < r.x1; ++i)
      for (int j = r.y0; j < r.y1; ++j)
        if (!cell(i, j)) return false;
    return true;
  }
  // The outline's straight sides, corner to corner: along X by line then start, then along Y the same way (for a
  // rectangle: y0, y1, x0, x1, the order the frame always used).
  struct Side {
    bool alongX;
    int line, from, to;
  };
  std::vector<Side> sides() const {
    std::vector<Side> out;
    for (int j = y0; j <= y1; ++j)
      for (int i = x0; i < x1;) {
        if (bayX(i, j) != 1) { ++i; continue; }
        const int start = i;
        while (i < x1 && bayX(i, j) == 1) ++i;
        out.push_back({true, j, start, i});
      }
    for (int i = x0; i <= x1; ++i)
      for (int j = y0; j < y1;) {
        if (bayY(i, j) != 1) { ++j; continue; }
        const int start = j;
        while (j < y1 && bayY(i, j) == 1) ++j;
        out.push_back({false, i, start, j});
      }
    return out;
  }
  // The largest rectangle of whole cells (the second floor's default over an L); the first one found wins a tie
  // (lowest x0, then y0, then the wider).
  Rect largest() const {
    Rect best{x0, x0 + 1, y0, y0 + 1};
    long bestArea = 0;
    for (int a = x0; a < x1; ++a)
      for (int c = y0; c < y1; ++c)
        for (int b = a + 1; b <= x1; ++b)
          for (int d = c + 1; d <= y1; ++d) {
            const long area = static_cast<long>(b - a) * (d - c);
            if (area > bestArea && covers({a, b, c, d})) {
              bestArea = area;
              best = {a, b, c, d};
            }
          }
    return best;
  }
};
// inputs.first_floor (lane lshape): the first storey's plan in grid indices, one of
// - {x:[i0,i1], y:[j0,j1]}: a rectangle (as second_floor);
// - {outline:[[i,j],...]}: an orthogonal polygon through grid points (an L: six points), either way round;
// - {rectangles:[{x:[..],y:[..]},...]}: a union of rectangles.
// The plan must be one piece of whole bays with no hole (but a 中庭's, `court`), and no two cells may touch at a corner only (the outline
// would cross itself there). A plan that fills its box is a rectangle (the frame of a rectangle, as before).
// `court`: the plan was read from the walls (from_walls), so a hole in it is a 中庭; in a plan given by hand it is refused.
Region planRegion(const json& j, int nx, int ny, const std::string& what, bool court) {
  need(j.is_object(), what + " needs {x,y}, {outline:[[i,j],...]} or {rectangles:[{x,y},...]}");
  Region r;
  r.rect = false;
  if (j.contains("outline")) {
    const json& points = j.at("outline");
    need(points.is_array() && points.size() >= 4 && points.size() <= 200,
         what + ".outline needs 4 to 200 grid points [i, j]");
    std::vector<std::pair<int, int>> p;
    for (const auto& q : points) {
      need(q.is_array() && q.size() == 2 && q[0].is_number_integer() && q[1].is_number_integer(),
           what + ".outline needs grid index pairs [i, j]");
      const int i = q[0], k = q[1];
      need(i >= 0 && i <= nx && k >= 0 && k <= ny, what + ".outline is outside the grid");
      p.emplace_back(i, k);
    }
    if (p.front() == p.back()) p.pop_back();
    need(p.size() >= 4, what + ".outline needs at least 4 corners");
    long perimeter = 0;
    for (std::size_t n = 0; n < p.size(); ++n) {
      const auto a = p[n], b = p[(n + 1) % p.size()];
      need((a.first == b.first) != (a.second == b.second),
           what + ".outline sides must run along a grid line (X or Y) between different points");
      perimeter += std::abs(b.first - a.first) + std::abs(b.second - a.second);
    }
    for (int i = 0; i < nx; ++i)
      for (int k = 0; k < ny; ++k) {
        // The cell's centre inside the polygon (even-odd, a ray toward +X crossing the sides along Y).
        const double cx = i + .5, cy = k + .5;
        bool in = false;
        for (std::size_t n = 0; n < p.size(); ++n) {
          const auto a = p[n], b = p[(n + 1) % p.size()];
          if (a.first != b.first || a.first < cx) continue;
          if ((a.second < cy) != (b.second < cy)) in = !in;
        }
        if (in) r.cells.emplace(i, k);
      }
    // The outline is the plan's own: as long as the cells' outline (a side that crosses or retraces itself is not).
    long bays = 0;
    r.x0 = 0, r.x1 = nx, r.y0 = 0, r.y1 = ny;
    for (int i = 0; i <= nx; ++i)
      for (int k = 0; k <= ny; ++k) bays += (i < nx && r.bayX(i, k) == 1) + (k < ny && r.bayY(i, k) == 1);
    need(bays == perimeter, what + ".outline crosses or retraces itself");
  } else if (j.contains("rectangles")) {
    const json& list = j.at("rectangles");
    need(list.is_array() && !list.empty() && list.size() <= 100, what + ".rectangles needs 1 to 100 rectangles");
    for (const auto& e : list) {
      const Rect q = rectangle(e, nx, ny);
      for (int i = q.x0; i < q.x1; ++i)
        for (int k = q.y0; k < q.y1; ++k) r.cells.emplace(i, k);
    }
  } else {
    return Region::of(rectangle(j, nx, ny));
  }
  need(!r.cells.empty(), what + " has no bay inside it");
  r.x0 = r.x1 = r.cells.begin()->first;
  r.y0 = r.y1 = r.cells.begin()->second;
  for (const auto& [i, k] : r.cells) {
    r.x0 = std::min(r.x0, i), r.x1 = std::max(r.x1, i + 1);
    r.y0 = std::min(r.y0, k), r.y1 = std::max(r.y1, k + 1);
  }
  if (static_cast<long>(r.cells.size()) == static_cast<long>(r.x1 - r.x0) * (r.y1 - r.y0)) {
    r.rect = true;
    r.cells.clear();
    return r;
  }
  // One piece (cells joined by sides), no corner-only touch. Lane drawreview7: a hole in it (rectangles round one) is a 中庭: its
  // sides are the outline's too.
  std::set<std::pair<int, int>> seen{*r.cells.begin()};
  std::vector<std::pair<int, int>> stack{*r.cells.begin()};
  const int step[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  while (!stack.empty()) {
    const auto [i, k] = stack.back();
    stack.pop_back();
    for (const auto& s : step)
      if (r.cell(i + s[0], k + s[1]) && seen.emplace(i + s[0], k + s[1]).second) stack.emplace_back(i + s[0], k + s[1]);
  }
  need(seen.size() == r.cells.size(), what + " must be one piece (its bays joined side by side)");
  std::set<std::pair<int, int>> outside;
  for (int i = r.x0 - 1; i <= r.x1; ++i)
    for (int k = r.y0 - 1; k <= r.y1; ++k)
      if (i < r.x0 || i >= r.x1 || k < r.y0 || k >= r.y1) {
        outside.emplace(i, k);
        stack.emplace_back(i, k);
      }
  while (!stack.empty()) {
    const auto [i, k] = stack.back();
    stack.pop_back();
    for (const auto& s : step) {
      const int u = i + s[0], v = k + s[1];
      if (u < r.x0 - 1 || u > r.x1 || v < r.y0 - 1 || v > r.y1 || r.cell(u, v)) continue;
      if (outside.emplace(u, v).second) stack.emplace_back(u, v);
    }
  }
  need(court || static_cast<long>(outside.size() + r.cells.size()) ==
                    static_cast<long>(r.x1 - r.x0 + 2) * (r.y1 - r.y0 + 2),
       what + " must not have a hole (a courtyard is read from the walls only: from_walls)");
  for (int i = r.x0; i <= r.x1; ++i)
    for (int k = r.y0; k <= r.y1; ++k)
      need(!(r.around(i, k) == 2 && r.cell(i - 1, k - 1) == r.cell(i, k)),
           what + "'s bays must not touch at a corner only (grid point " + std::to_string(i) + "," +
               std::to_string(k) + ")");
  return r;
}
Region firstFloor(const json& j, int nx, int ny, bool court) { return planRegion(j, nx, ny, "first_floor", court); }
// Lane bugfix1: the version of the defaults a frame is made with (manifest defaults_version; none: 1, before the defaults
// of the lanes merged in the week of 2026-12-14 changed), and those changes: the input, its name, the layout before (the
// value that gives it) and the default now (JSON text).
constexpr int kFrameDefaultsVersion = 3;
struct FrameDefaultChange {
  const char *key, *name, *before, *now;
  int since = 2;  // lane wallrates3: the defaults version that changed it (a frame of that version or later was made with it)
};
const std::vector<FrameDefaultChange>& frameDefaultChanges() {
  static const std::vector<FrameDefaultChange> changes = {
      {"through_columns", "通し柱（外周の全部 → 隅と要の所）", "\"perimeter\"", "\"key\""},
      {"floor_beams", "2階の床梁（格子 → 大梁・小梁）", "\"grid\"", "\"main_and_secondary\""},
      {"girder_spacing", "1階の大引・床束（@1,820 → @910）", "\"two_modules\"", "\"module\""},
      {"floor_buildup", "床の積み上げ（入力のまま → 標準の積み上げ）", "\"as_given\"", "\"standard\""},
      {"bath_floors", "浴室の床組（抜かない → 自動で抜く）", "false", "\"auto\""},
      {"roof_braces", "小屋ばり組の火打梁（無し → 隅に入れる）", "false", "true"},
      {"head_ties", "登り梁の下の頭つなぎ（無し → 入れる）", "false", "true"},
      {"overhang_members", "バルコニー・出窓の跳ね出し梁（無し → 自動）", "\"off\"", "\"auto\""},
      // lane wallrates3 (code review 2026-12-20, 10): persona1a (K-03) made the sills under the braces the default
      {"sills_under_braces", "筋かいの下の土台（入れない → 入れる）", "false", "true", 3},
  };
  return changes;
}
struct Piece {
  std::string key, role, layer, stage, catalog, hardware, startLevel, endLevel;
  gp_Pnt from, to;
  geom::Section section;
  int anchorUp = 0;
  // Lane outerface1: how far its middle stands from the line from-to in plan (a 横架材 across itself; a column either way).
  double shiftX = 0, shiftY = 0;
  bool shifted() const { return std::abs(shiftX) > 1e-9 || std::abs(shiftY) > 1e-9; }
  // A1-15: rafters of one slope side by side (乱に配置): a rafter's first joint avoids the place of the
  // one before it in the same series.
  std::string stagger;
  double roll = 0;  // radians about the member axis (studs on Y walls turn a quarter)
  std::map<std::string, std::string> attributes;
  // Lane frameinputs (抜-2): the depth the plan gave it before inputs.member_sections chose its own section (0 = not
  // overridden). The posts under it follow its new underside (followMemberSections()).
  double plannedDepth = 0;
  // Lane nobori1: parts cut away (a 登り梁's 水平切り over its supports, 鉛直切り at its ends), in the member's own
  // (along, up) plane from its axis line (geom::MemberCut). Part of its shared definition.
  std::vector<geom::MemberCut> cuts;
  // Lane outerface1: which 横架材 a cut is the seat over, the member's direction in plan, and how the cut goes in the member's own plane
  // for a millimetre of its run: a 桁 set to the columns' faces takes its seats with it.
  struct Seat {
    std::size_t cut;
    std::string on;
    double dx, dy;
    std::array<double, 2> per;
  };
  std::vector<Seat> seats;
  // Lane nobori1: points told on the part (its attributes, "x,y,z" in world mm): a 登り梁's ends' tops.
  std::map<std::string, gp_Pnt> marks;
};
struct Opening {
  gp_Pnt center;
  gp_Dir along;
  double width, bottom, top;
  int storey;
  std::string host;
  std::size_t index;
  // Lane slopewin1: how much lower than `top` the top edge is at the ends (against `along`, and along it).
  double dropStart = 0, dropEnd = 0;
  bool raked() const { return dropStart > 1e-6 || dropEnd > 1e-6; }
  double slope() const { return raked() && width > 0 ? (dropStart - dropEnd) / width : 0; }  // rise per mm along `along`
  // The top edge over a plan point, its line run on past the ends.
  double topAt(const gp_Pnt& p) const {
    const double s = (p.X() - center.X()) * along.X() + (p.Y() - center.Y()) * along.Y();
    return raked() ? top - dropStart + slope() * (s + width / 2) : top;
  }
  // The depth of a timber lying along the top edge, measured plumb.
  double plumb(double depth) const { return raked() ? depth * std::sqrt(1 + slope() * slope()) : depth; }
  // Lane roughopen1: width, bottom and top are the hole of the frame (粗い開口: the sash's or the door's own frame and the gap
  // round it, doc::roughOpening); these are the opening itself (内のり), for what is about the opening and not its timbers.
  double inner = 0, innerBottom = 0, innerTop = 0;
  doc::RoughOpening rough;
  void roughen(const doc::RoughOpening& r) {
    inner = width, innerBottom = bottom, innerTop = top, rough = r;
    if (!r.any()) return;
    if (raked()) {  // its line run on past the ends, as much higher
      const double m = slope(), start = top - dropStart - m * r.aside() + r.above(), end = top - dropEnd + m * r.aside() + r.above();
      top = std::max(start, end), dropStart = top - start, dropEnd = top - end;
    } else {
      top += r.above();
    }
    bottom -= r.below(), width += 2 * r.aside();
  }
  void lower(double by) { top -= by; }  // (the ends' drops are measured from it)
};

// Plans geometry from the guide's effective tables. All dimensions are in
// the grid's coordinates; level heights are world Z. The same plan is used
// by preview, GUI application and the headless command.
struct Plan {
  const Modeler& modeler;
  json inputs, data, defaults;
  std::string patch, name, gridId;
  gp_Trsf gridWorld;
  GridSpec grid;
  std::vector<Piece> pieces;
  std::vector<FloorLevel> levels;
  std::map<std::string, std::string> levelIds;
  std::map<std::string, double> heights;
  bool levelsFromModel = false;  // lane persona1a (F-10): the frame stands on the model's GL / 1FL / 2FL
  json warnings = json::array(), spacing = json::array();
  std::vector<Opening> openings;
  // Lane examplefix1: the doors and windows of the model's other walls (not in opening_hosts: not framed here). Only the
  // columns added under a beam (beamSupport) look at them: none stands in a door.
  std::vector<Opening> otherOpenings;
  std::set<std::string> keys;
  int nx = 0, ny = 0, storeys = 2;
  double module = 910, finish = 0, stock = 4000, pitch = .4, over = 600, gableOver = 450;
  // First floor, joist system: subfloor board on the joists (mm, 0 = none). Joistless floors
  // already have their 24 mm board.
  double board1 = 0;
  std::string floorBuildup = "standard";  // lane floorfound (D-26); the default since lane ownerans1 (2026-12-16)
  // Lane ownerans1: where the build-up's layers came from (inputs / floor_type / standard / as_given), how the levels
  // took it (first_fl_from_layers / foundation_follows_first_fl / levels_held) and what did not fit (mm).
  std::string buildupSource = "as_given", buildupLevels = "first_fl_from_layers", buildupType;
  double buildupShortfall = 0, buildupWanted = 0;
  json buildupNotes = json::array();
  bool axisX = true;
  bool regenerating = false;
  std::string roof;
  // The first storey's plan (lane lshape: a rectangle, or an L from inputs.first_floor) and the second storey's
  // (lane upperfree: a rectangle, an L or any plan of whole bays as the first storey's, inputs.second_floor; its bays
  // may reach out past the first storey's outline: an overhang, 跳ね出し).
  Region full;
  Region upper;
  // Lane upperfree: the second storey's bays outside the first storey's plan (the overhang), and whether a grid point
  // of the second storey's plan stands over no part of the first storey (no first-storey column can be under it).
  bool overhang() const { return storeys == 2 && overhangCells() > 0; }
  int overhangCells() const {
    int n = 0;
    for (int i = upper.x0; i < upper.x1; ++i)
      for (int j = upper.y0; j < upper.y1; ++j) n += upper.cell(i, j) && !full.cell(i, j);
    return n;
  }
  // The second storey's corners (出隅 and 入隅), by X then Y (a rectangle's four in the order the frame always used).
  std::vector<std::pair<int, int>> upperCorners() const {
    std::vector<std::pair<int, int>> out;
    for (int i = upper.x0; i <= upper.x1; ++i)
      for (int j = upper.y0; j <= upper.y1; ++j)
        if (upper.convexCorner(i, j) || upper.concaveCorner(i, j)) out.emplace_back(i, j);
    return out;
  }
  // Lane upperfree: a point of the second storey's outline where its side runs on straight out past the first storey's
  // outline (the root of an overhang's side): the 胴差 runs on over the column there as a cantilever (跳ね出し), so the
  // column is a pair of 管柱, not a through column the 胴差 would frame into.
  bool overhangRoot(int i, int j) const {
    if (storeys != 2 || !upper.boundary(i, j) || upper.convexCorner(i, j) || upper.concaveCorner(i, j) || !full.boundary(i, j))
      return false;
    for (int a : {i - 1, i})
      for (int b : {j - 1, j})
        if (upper.cell(a, b) && !full.cell(a, b)) return true;
    return false;
  }
  // Interior sill bays (i,j)-(k,l), one grid bay each, normalised with (i,j) < (k,l).
  std::set<std::array<int, 4>> innerSills;
  std::set<std::array<int, 4>> earthEdges;  // lane houses3: of them, the 土間's edges that no wall's sill lies on
  // Keys of the hand-edited pieces kept on regeneration (generateFrame sets them before build()).
  std::set<std::string> keptKeys;
  // The kinds (roles) of those kept pieces, by key: a kept first-storey column column/i/j/1 keeps its point a
  // through column or a 管柱 as it was (lane through-columns).
  std::function<void()> gridKnown;  // lane sameid1: called once the lines are known, before anything reads the inputs by them
  std::map<std::string, std::string> keptKinds;
  // Lane framefix2: where the parts at the floor openings that were edited or deleted by hand were planned (generateFrame). A new
  // part that runs on past one is cut at its ends: that piece is the hand's, the rest is made. width: a floor board's.
  struct Hand {
    std::string role, stage, key;
    gp_Pnt a, b;
    double width = 0;
  };
  std::vector<Hand> hands;
  std::set<std::string> handsCutAt;
  // Lane lowerfix2: a part of a floor let down ("<the part it is cut from>/low/<mm>", "floor/low/...", "floor/low2/...").
  static bool lowKey(const std::string& key) { return key.find("/low/") != std::string::npos || key.find("/low2/") != std::string::npos; }
  static std::string openingBase(const std::string& key) { return lowKey(key) ? key : key.substr(0, key.find("/opening/")); }
  // The ends of those that lie on a-b, within it (0 to 1, in order).
  std::vector<std::pair<double, std::string>> handEnds(const std::string& role, const std::string& stage, const std::string& key, const gp_Pnt& a, const gp_Pnt& b) const {
    std::vector<std::pair<double, std::string>> out;
    const double dx = b.X() - a.X(), dy = b.Y() - a.Y(), length = std::hypot(dx, dy), slack = 5;
    if (length < 50) return out;
    for (const Hand& h : hands) {
      if (h.role != role || h.stage != stage || h.width > 0 || (std::abs(h.a.Z() - a.Z()) > 1 && openingBase(h.key) != key)) continue;
      const auto along = [&](const gp_Pnt& p) { return ((p.X() - a.X()) * dx + (p.Y() - a.Y()) * dy) / length; };
      const auto aside = [&](const gp_Pnt& p) { return std::abs((p.Y() - a.Y()) * dx - (p.X() - a.X()) * dy) / length; };
      if (aside(h.a) > 1 || aside(h.b) > 1) continue;
      const double s0 = std::min(along(h.a), along(h.b)), s1 = std::max(along(h.a), along(h.b));
      if (std::min(s1, length) - std::max(s0, 0.0) <= slack) continue;
      for (const double s : {s0, s1})
        if (s > slack && s < length - slack) out.emplace_back(s / length, h.key);
    }
    std::sort(out.begin(), out.end());
    return out;
  }
  // Lane through-columns: the grid points of the through columns (通し柱), decided by inputs.through_columns.
  std::set<std::pair<int, int>> throughPoints;
  // Lane frameinputs (抜-1): the 基礎パッキン under the sills (inputs.sill_packing, else the preset).
  double packing = 20;
  // Lane frameinputs (抜-2): the member_sections keys used by this plan, and what followed them.
  std::set<std::string> usedMemberSections;
  json memberSectionNotes = json::array();

  Plan(const Modeler& m, const json& args, std::string frameName, bool replacing = false)
      : modeler(m),
        inputs(args.value("inputs", json::object())),
        name(std::move(frameName)),
        regenerating(replacing) {
    need(inputs.is_object(), "inputs must be an object");
    const auto& patches = m.document().settings().constructionOverrides;
    const auto it = patches.find("timber");
    patch = it == patches.end() ? "{}" : it->second;
    data = json::parse(construction::guideData("timber", patch));
    defaults = data.at("recipes").at("entries").at("post_beam_2storey").at("defaults");
    levels = m.levels();
  }
  double preset(const char* id) const {
    return data.at("presets").at("entries").at(id).at("value").get<double>();
  }
  geom::Section section(const std::string& role) const {
    std::string id = data.at("roles").at("entries").at(role).at("default_section");
    if (inputs.contains("sections") && inputs.at("sections").contains(role))
      id = inputs.at("sections").at(role).get<std::string>();
    geom::Section selected = construction::section(id, patch);
    const bool beam =
        role == "rim_beam" || role == "floor_beam" || role == "eave_beam" || role == "roof_beam";
    const auto overrides = data.value("overrides", json::object());
    const bool explicitInput = inputs.value("sections", json::object()).contains(role);
    const bool explicitRole =
        overrides.value("roles", json::object()).value("entries", json::object()).contains(role);
    const bool explicitSize =
        overrides.value("sections", json::object()).value("entries", json::object()).contains(id);
    if (beam && !explicitInput && !explicitRole && !explicitSize) {
      const double width = section(storeys == 2 ? "through_column" : "column").width;
      const std::string matching = "TIMBER-" + keyNumber(width) + "x" + keyNumber(selected.depth);
      if (data.at("sections").at("entries").contains(matching))
        selected = construction::section(matching, patch);
      else {
        selected.width = width;
        selected.catalog.clear();
        selected.label.clear();
      }
    }
    return selected;
  }
  // Lane frameinputs (抜-2, docs/lanes/frameinputs.md): a piece's own section, chosen by its frame key in
  // inputs.member_sections ({"<frame_key>": "TIMBER-105x210"}). Kept in the frame's inputs, so a regeneration makes
  // the piece again with it (a hand edit made with change_member is kept only as a foreign piece). Sills and sheets
  // keep their role's section (the levels and the floors stand on them).
  std::optional<geom::Section> memberSection(const std::string& role, const std::string& key) {
    const json chosen = inputs.value("member_sections", json::object());
    if (!chosen.is_object() || !chosen.contains(key) || chosen.at(key).is_null()) return std::nullopt;
    need(chosen.at(key).is_string(), "member_sections." + key + " must be a section id such as TIMBER-105x210");
    need(role != "roof_sheathing" && role != "fascia" && role != "verge_arm",  // lane roofparts1
         "member_sections: " + role + " takes its size from inputs.roof_parts");
    need(role != "sill" && role != "floor_sheathing" && role != "floor_post",
         "member_sections: " + role + " keeps its role's section (use sections." + role + ")");
    usedMemberSections.insert(key);
    return construction::section(chosen.at(key).get<std::string>(), patch);
  }
  // After every piece is planned: a post standing under a beam whose own section changed its underside now stands up
  // to the new underside (the lowest one over it), so a shallower 小屋梁 leaves no gap and a deeper one no overlap.
  // Lane guidefix1 (docs/lanes/guide2.md 不具合 7): the first storey's columns are planned under the 床梁's depth. With the
  // 胴差 of another depth (sections.floor_beam or rim_beam given alone), those on the outline stopped short of the 胴差
  // (its braces with them: BRC-01), or ran into it. Each such column goes to the lowest underside of the second floor's
  // beams that are really over it: a deeper floor beam ending on it still bears on it.
  void followRimSection() {
    if (storeys != 2) return;
    const double planned = section("floor_beam").depth;
    if (std::abs(section("rim_beam").depth - planned) < 1e-6) return;
    const double top = supportTop("second_fl"), old = top - planned;
    int moved = 0;
    for (auto& c : pieces) {
      if (!c.hardware.empty() || (c.role != "column" && c.role != "stud") || c.stage != "1階軸組") continue;
      if (std::abs(c.from.X() - c.to.X()) > 1e-6 || std::abs(c.from.Y() - c.to.Y()) > 1e-6) continue;
      gp_Pnt& head = c.to.Z() >= c.from.Z() ? c.to : c.from;
      if (std::abs(head.Z() - old) > 0.5) continue;
      double underside = 1e300;
      for (const auto& b : pieces) {
        if (!b.hardware.empty() || b.stage != "2階床組" || (b.role != "floor_beam" && b.role != "rim_beam")) continue;
        if (std::abs(b.from.Z() - b.to.Z()) > 1e-6 || std::abs(b.from.Z() - top) > 0.5) continue;
        const gp_Vec axis(gp_Pnt(b.from.X(), b.from.Y(), 0), gp_Pnt(b.to.X(), b.to.Y(), 0));
        const gp_Vec to(gp_Pnt(b.from.X(), b.from.Y(), 0), gp_Pnt(head.X(), head.Y(), 0));
        const double length = axis.Magnitude();
        if (length < 1) continue;
        const double t = to.Dot(axis) / length;
        if (t < -1e-3 || t > length + 1e-3 || std::abs(to.Crossed(axis).Z()) / length > b.section.width / 2 + 1e-3) continue;
        underside = std::min(underside, b.from.Z() - b.section.depth);
      }
      if (underside > 1e299 || std::abs(underside - head.Z()) < 1e-6) continue;
      head.SetZ(underside);
      // The head's fitting: of the grid's columns "column/i/j/head" (the column "column/i/j/1"), else of the column's own key.
      Piece* plate = pieceByKey(c.key + "/head");
      if (!plate && c.key.size() > 2 && c.key.compare(c.key.size() - 2, 2, "/1") == 0) plate = pieceByKey(c.key.substr(0, c.key.size() - 2) + "/head");
      if (plate) {
        plate->from.SetZ(underside);
        plate->to.SetZ(underside);
      }
      ++moved;
    }
    if (moved)
      warnings.push_back("胴差と床梁の成が違うので、1 階の柱・間柱 " + std::to_string(moved) + " 本の頭を、上に載る梁の下端に合わせました。");
  }
  void followMemberSections() {
    // The json kept in a local: a range-for over items() of the temporary value() returns would read it after it is
    // gone (the CI's Linux build crashed there; lane frameinputs).
    const json asked = inputs.value("member_sections", json::object());
    for (const auto& [key, unused] : asked.items())
      if (!usedMemberSections.count(key))
        warnings.push_back("member_sections の " + key + " はこの架構にありません（通り芯・範囲を変えた時は選び直します）");
    static const std::set<std::string> posts{"column", "through_column", "stud", "roof_post"};
    auto flatBeam = [](const Piece& b) {
      return b.hardware.empty() && b.anchorUp == 1 && std::abs(b.roll) < 1e-9 && std::abs(b.from.Z() - b.to.Z()) < 1e-6 &&
             gp_Pnt(b.from.X(), b.from.Y(), 0).Distance(gp_Pnt(b.to.X(), b.to.Y(), 0)) > 1;
    };
    bool any = false;
    for (const auto& b : pieces) any |= b.plannedDepth > 0 && flatBeam(b);
    if (!any) return;
    for (auto& c : pieces) {
      if (!c.hardware.empty() || !posts.count(c.role)) continue;
      if (std::abs(c.from.X() - c.to.X()) > 1e-6 || std::abs(c.from.Y() - c.to.Y()) > 1e-6) continue;
      gp_Pnt& top = c.to.Z() >= c.from.Z() ? c.to : c.from;
      const double bottom = std::min(c.from.Z(), c.to.Z());
      double underside = 1e300;
      std::string by;
      bool followed = false;
      for (const auto& b : pieces) {
        if (!flatBeam(b)) continue;
        const double before = b.from.Z() - (b.plannedDepth > 0 ? b.plannedDepth : b.section.depth);
        if (std::abs(before - top.Z()) > 0.5) continue;
        const gp_Vec axis(gp_Pnt(b.from.X(), b.from.Y(), 0), gp_Pnt(b.to.X(), b.to.Y(), 0));
        const gp_Vec to(gp_Pnt(b.from.X(), b.from.Y(), 0), gp_Pnt(top.X(), top.Y(), 0));
        const double length = axis.Magnitude(), t = to.Dot(axis) / length;
        if (t < -1e-3 || t > length + 1e-3) continue;
        if (std::abs(to.Crossed(axis).Z()) / length > b.section.width / 2 + 1e-3) continue;
        const double now = b.from.Z() - b.section.depth;
        if (now < underside) { underside = now; by = b.key; }
        followed |= b.plannedDepth > 0;
      }
      if (!followed || std::abs(underside - top.Z()) < 1e-6) continue;
      need(underside > bottom + 1, "member_sections: " + by + " is too deep for the post under it (" + c.key + ")");
      memberSectionNotes.push_back({{"post", c.key}, {"under", by}, {"top_before", top.Z()}, {"top", underside}});
      top.SetZ(underside);
    }
  }
  // Lane examplefix6 (例題H X5・Y1、X8・Y1): a 跳ね出し梁 turns on the column under it at the outer wall. With the 胴差 (cut there
  // at the cantilever) deeper than it, the column was cut at the 胴差's underside and stopped short of the beam it holds up:
  // it goes on to the cantilever's underside, and the 胴差's ends are let into its sides (胴差し, as at a through column).
  // Left as it is where another beam running on over the column lies on its head: that one carries the cantilever.
  struct SeatedHead {
    double ends;  // the underside of the beams ending on its sides
    gp_Vec along;  // the cantilever's way in plan
  };
  std::map<std::string, SeatedHead> seatedHeads;  // by the column's key
  void seatCantilevers() {
    constexpr double kOn = 70.0, kFar = 150.0;  // as the check of a column short of its beam (SiteFitFraming.cpp)
    const auto level = [](const Piece& b) {
      return b.hardware.empty() && b.stage == "2階床組" && (b.role == "floor_beam" || b.role == "rim_beam") && b.anchorUp == 1 && std::abs(b.from.Z() - b.to.Z()) < 1e-6;
    };
    const auto cantilever = [](const Piece& b) {
      const auto o = b.attributes.find("overhang");
      return (o != b.attributes.end() && o->second == "cantilever") || b.attributes.count("cantilever_run");
    };
    for (Piece& c : pieces) {
      if (!c.hardware.empty() || c.role != "column" || c.stage != "1階軸組") continue;
      if (std::abs(c.from.X() - c.to.X()) > 1e-6 || std::abs(c.from.Y() - c.to.Y()) > 1e-6) continue;
      gp_Pnt& head = c.to.Z() >= c.from.Z() ? c.to : c.from;
      const Piece* seat = nullptr;
      bool carried = false;
      for (const Piece& b : pieces) {
        if (!level(b)) continue;
        gp_Vec axis(b.from, b.to);
        const double length = axis.Magnitude();
        if (length < 1) continue;
        axis.Normalize();
        const gp_Vec to(gp_Pnt(b.from.X(), b.from.Y(), 0), gp_Pnt(head.X(), head.Y(), 0));
        const double t = to.Dot(axis), up = b.from.Z() - b.section.depth - head.Z();
        if (t < kOn || t > length - kOn || to.Crossed(axis).Magnitude() > b.section.width / 2 + 1e-3) continue;  // (one running on over it)
        if (std::abs(up) < 0.5) carried = true;
        if (cantilever(b) && up > 0.5 && up <= kFar && (!seat || up < seat->from.Z() - seat->section.depth - head.Z())) seat = &b;
      }
      if (!seat || carried) continue;
      const double underside = seat->from.Z() - seat->section.depth;
      seatedHeads[c.key] = {head.Z(), gp_Vec(seat->from, seat->to).Normalized()};
      head.SetZ(underside);
      headPlate(c, underside);
    }
    if (!seatedHeads.empty())
      warnings.push_back("跳ね出し梁を受ける 1 階の柱 " + std::to_string(seatedHeads.size()) +
                         " 本の頭を、跳ね出し梁の下端まで延ばしました（成の深い胴差の端は、柱の横に差します）。");
  }
  double supportTop(const std::string& ref) const {
    if (ref != "second_fl") return height(ref);
    const auto mode = inputs.value(
        "second_floor_system",
        data.at("presets").at("entries").at("second_floor_system").at("value").get<std::string>());
    const double subfloor = mode == "joistless" ? sheathingThickness() : section("joist").depth;
    return height(ref) - finish - subfloor;
  }
  // Lane gridframe (docs/lanes/gridframe.md, 例題H の抜け 9): the floor board's thickness (根太レスの床下地合板) is the
  // section chosen for the role (inputs.sections.floor_sheathing, e.g. PLYWOOD-24), else the role's default (28).
  // The floor levels, the beams under the board, the sheets and the holes all take this one value (they took the
  // role's default before, so a 24 mm board left 1FL 4 mm high and the take-off said 28).
  double sheathingThickness() const {
    std::string id = data.at("roles").at("entries").at("floor_sheathing").at("default_section");
    if (inputs.contains("sections") && inputs.at("sections").is_object() && inputs.at("sections").contains("floor_sheathing"))
      id = inputs.at("sections").at("floor_sheathing").get<std::string>();
    const auto& entries = data.at("sections").at("entries");
    need(entries.contains(id) && entries.at(id).contains("thickness"),
         "sections.floor_sheathing must be a sheet section (PLYWOOD-24, PLYWOOD-28): " + id);
    return entries.at(id).at("thickness").get<double>();
  }
  // A1-15: roles that are one piece between two horizontal members (柱・間柱・束) or a sheet get no joint
  // mark however long they are (roles.json "jointless"; docs/lanes/frame-joints.md). A longer one is a
  // long piece (take_off counts it so), not a splice.
  bool spliced(const std::string& role) const {
    const auto& entries = data.at("roles").at("entries");
    return !entries.contains(role) || !entries.at(role).value("jointless", false);
  }
  // A1-15: roles whose joints are placed from their supports (roles.json "joint_at": support /
  // past_support) get them from supportJoints() once every member is planned, not at each stock length.
  bool jointOnSupport(const std::string& role) const { return jointMode(role) != "stock"; }
  // Lane nobori2 (docs/406 その 22, nobori1 の聞く事 4): a role's own stock length (roles.json "stock_length", the
  // 登り梁's one 6 m piece) over the frame's; a member no longer than it gets no joint mark.
  double stockOf(const std::string& role) const {
    const auto& entries = data.at("roles").at("entries");
    return entries.contains(role) && entries.at(role).contains("stock_length") ? entries.at(role).at("stock_length").get<double>()
                                                                                 : stock;
  }
  // Lane housefix1 (houses2 §6 の 12): a joint is put as far as one stock length reaches, and what is left at the end was
  // whatever is left (例題J の土台 298 mm). A timber cut by a joint is not left shorter than one bay (the module, taken
  // between 600 and 1000 mm: a usual working length, not a law's value) when the same number of pieces can be had otherwise.
  double shortestPiece() const { return std::clamp(module, 600.0, 1000.0); }
  bool shortPiece(double from, double to, const std::vector<double>& joints) const {
    double start = from;
    for (const double j : joints) {
      if (j - start < shortestPiece() - 1e-6) return true;
      start = j;
    }
    return !joints.empty() && to - start < shortestPiece() - 1e-6;
  }
  // The joints among `places` that cut [from, to] into `count` pieces, none over `stock`, the shortest of them as long as it
  // can be (of equal ones, the first joint the farthest); empty when there are none. `notFirst`: a place the first joint may
  // not be at (the rafter beside it has its there: 乱に配置).
  static std::vector<double> evenJoints(double from, double to, std::vector<double> places, double stock, std::size_t count,
                                        std::optional<double> notFirst = std::nullopt) {
    std::vector<double> none;
    if (count < 2) return none;
    places.erase(std::remove_if(places.begin(), places.end(), [&](double p) { return p <= from + 1e-6 || p >= to - 1e-6; }), places.end());
    std::sort(places.begin(), places.end());
    const std::size_t n = places.size();
    // best[k][i]: the shortest piece when [places[i], to] is cut into k + 1 pieces; next[k][i]: the joint after places[i]
    std::vector<std::vector<double>> best(count, std::vector<double>(n, -1));
    std::vector<std::vector<std::size_t>> next(count, std::vector<std::size_t>(n, 0));
    for (std::size_t i = 0; i < n; ++i)
      if (to - places[i] <= stock + 1e-6) best[0][i] = to - places[i];
    for (std::size_t k = 1; k + 1 < count; ++k)
      for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = n; j-- > i + 1;) {
          const double piece = places[j] - places[i];
          if (piece > stock + 1e-6 || best[k - 1][j] < 0) continue;
          if (const double least = std::min(piece, best[k - 1][j]); least > best[k][i] + 1e-6) best[k][i] = least, next[k][i] = j;
        }
    double found = -1;
    std::size_t first = 0;
    for (std::size_t i = n; i-- > 0;) {
      const double piece = places[i] - from;
      if (piece > stock + 1e-6 || best[count - 2][i] < 0 || (notFirst && std::abs(places[i] - *notFirst) <= 1)) continue;
      if (const double least = std::min(piece, best[count - 2][i]); least > found + 1e-6) found = least, first = i;
    }
    if (found < 0) return none;
    std::vector<double> out{places[first]};
    for (std::size_t k = count - 2, i = first; k > 0; --k) i = next[k][i], out.push_back(places[i]);
    return out;
  }
  // Joints at each stock length (a role with no supports to go by): the last one back, so that what is left is not short.
  std::vector<double> stockJoints(double length) const {
    std::vector<double> out;
    for (double at = stock; at < length - 1e-6; at += stock) out.push_back(at);
    if (!out.empty() && length - out.back() < shortestPiece() - 1e-6 && stock > 2 * shortestPiece()) out.back() = length - shortestPiece();
    return out;
  }
  double height(const std::string& key) const { return heights.at(key); }
  // Lane frameinputs (抜-1, 例題I 抜-1): the 基礎パッキン under the sills, inputs.sill_packing (mm; the preset's 20 when
  // not given). The foundation plan made from this frame takes the same gap by default (framePacking()).
  double sillPacking() {
    packing = num(inputs, "sill_packing", preset("sill_packing"));
    need(packing >= 0 && packing <= 100, "sill_packing must be 0 to 100 mm (the 基礎パッキン under the sills)");
    return packing;
  }
  std::string level(const std::string& key) const { return levelIds.at(key); }
  gp_Pnt world(const gp_Pnt& local) const {
    gp_Pnt at(local.X(), local.Y(), 0);
    at.Transform(gridWorld);
    at.SetZ(local.Z());
    return at;
  }
  double x(int i) const { return grid.x.at(i).offset; }
  double y(int i) const { return grid.y.at(i).offset; }
  gp_Pnt at(int i, int j, double z) const { return gp_Pnt(x(i), y(j), z); }
  void add(Piece p) {
    need(pieces.size() < 20000,
         "Frame would exceed 20000 parts; reduce the input or generate smaller regions");
    need(keys.insert(p.key).second, "Duplicate recipe key: " + p.key);
    if (p.hardware.empty())
      need(p.from.Distance(p.to) > tolerance::kMinDimension, "Zero-length frame member: " + p.key);
    pieces.push_back(std::move(p));
  }
  void hardware(const std::string& type, const std::string& key, const gp_Pnt& at, const std::string& ref,
                const std::string& stage) {
    hardwareOn(type, key, at, level(ref), stage);
  }
  void hardwareOn(const std::string& type, const std::string& key, const gp_Pnt& at, const std::string& levelId,
                  const std::string& stage) {
    Piece p;
    p.key = key;
    p.hardware = type;
    p.role = type;
    p.stage = stage;
    p.layer = type == "joint" ? "継手" : "金物";
    p.from = p.to = at;
    p.startLevel = p.endLevel = levelId;
    p.attributes["selection_state"] = data.at("hardware").at("entries").at(type).at("selection");
    p.attributes["display_only"] = "true";
    add(std::move(p));
  }
  void member(const std::string& role, const std::string& key, const gp_Pnt& a, const gp_Pnt& b,
              const std::string& base, const std::string& top, const std::string& stage, int anchor = 1,
              std::optional<geom::Section> custom = std::nullopt, double roll = 0) {
    Piece p;
    p.role = role;
    p.key = key;
    p.from = a;
    p.to = b;
    p.startLevel = level(base);
    p.endLevel = level(top);
    p.stage = p.layer = stage;
    p.section = custom ? *custom : section(role);
    // Lane frameinputs (抜-2): the piece's own section (inputs.member_sections, by its frame key) over the role's.
    if (const auto own = memberSection(role, key)) {
      if (std::abs(own->depth - p.section.depth) > 1e-9 || std::abs(own->width - p.section.width) > 1e-9)
        p.plannedDepth = p.section.depth;
      p.section = *own;
      p.attributes["section_override"] = own->catalog;
    }
    p.anchorUp = anchor;
    p.roll = roll;
    p.catalog = p.section.catalog;
    add(p);
    if (role == "rim_beam" || role == "floor_beam" || role == "eave_beam" || role == "roof_beam" ||
        role == "horizontal_brace") {
      hardware("beam_end_plate", key + "/fitting/start", a, base, stage);
      hardware("beam_end_plate", key + "/fitting/end", b, top, stage);
    }
    if (spliced(role) && !jointOnSupport(role) && a.Distance(b) > stock + 1e-6) {
      const gp_Vec axis(a, b);
      for (const double length : stockJoints(a.Distance(b))) {
        hardware("joint", key + "/joint/" + keyNumber(length), a.Translated(axis * (length / a.Distance(b))),
                 base, stage);
      }
    }
  }
  void addLevel(const std::string& key, const std::string& label, double value) {
    const json spec = inputs.value("levels", json::object());
    if (spec.contains(key) && spec.at(key).is_string()) {
      const std::string wanted = spec.at(key);
      const auto found = std::find_if(levels.begin(), levels.end(), [&](const FloorLevel& l) {
        return l.id == wanted || l.name == wanted;
      });
      need(found != levels.end(), "Unknown level: " + wanted);
      levelIds[key] = found->id;
      heights[key] = found->elevation;
      return;
    }
    if (spec.contains(key)) value = num(spec, key.c_str(), value);
    need(std::isfinite(value), "Level height must be finite");
    std::string title = name + " " + label;
    const auto existing =
        std::find_if(levels.begin(), levels.end(), [&](const FloorLevel& l) { return l.name == title; });
    // A level of the same name left by a deleted frame (used by nothing): take it over, so
    // deleting a frame and making it again works. Its height follows; nothing stands on it.
    if (existing != levels.end() && !regenerating && !levelInUse(modeler.document(), existing->id)) {
      existing->elevation = value;
      levelIds[key] = existing->id;
      heights[key] = value;
      return;
    }
    if (existing != levels.end() && regenerating) {
      need(std::abs(existing->elevation - value) < 1e-6,
           "Use set_levels / レベル編集 to change existing heights before regenerating the frame");
      levelIds[key] = existing->id;
      heights[key] = existing->elevation;
      return;
    }
    need(std::none_of(levels.begin(), levels.end(), [&](const FloorLevel& l) { return l.name == title; }),
         "Level name already used: " + title);
    const std::string id = generateObjectId();
    levels.push_back({id, title, value});
    levelIds[key] = id;
    heights[key] = value;
  }
  std::vector<double> positions(double from, double to, int divisions, const std::string& type) {
    need(to > from, "Spacing range must be positive");
    std::vector<double> result{from};
    const json spec = inputs.value("spacing", json::object()).value(type, json::object());
    const std::string mode = spec.value("mode", std::string("equal_division"));
    need(mode == "equal_division" || mode == "fixed_pitch",
         "Spacing mode must be equal_division or fixed_pitch");
    const double wanted = mode == "fixed_pitch" ? num(spec, "pitch", module / divisions)
                                                : module / integer(spec, "divisions", divisions, 1, 12);
    need(wanted >= 10 && wanted <= 10000, "Spacing pitch must be 10 to 10000 mm");
    const int count = static_cast<int>(std::ceil((to - from) / wanted));
    need(count <= 2000, "Too many spacing intervals");
    const double step = mode == "equal_division" ? (to - from) / count : wanted;
    for (int i = 1; i < count; ++i) result.push_back(from + i * step);
    result.push_back(to);
    spacing.push_back({{"kind", type},
                       {"mode", mode},
                       {"requested_pitch", wanted},
                       {"pitch", step},
                       {"last_interval", result.back() - result[result.size() - 2]},
                       {"from", from},
                       {"to", to}});
    return result;
  }
  void prepareGrid() {
    module = num(inputs, "module", preset("module"));
    need(module >= 100 && module <= 10000, "module must be 100 to 10000 mm");
    if (inputs.contains("grid") && !inputs.at("grid").is_null()) {  // lane frame5: null = not given (from_walls, made again)
      gridId = inputs.at("grid").get<std::string>();
      const auto* g = modeler.gridSpec(gridId);
      need(g != nullptr, "inputs.grid is not a structural grid");
      grid = *g;
      const auto* object = modeler.document().find(gridId);
      gridWorld = modeler.document().worldTransform(*object);
      need(std::abs(gridWorld.Value(3, 1)) < 1e-8 && std::abs(gridWorld.Value(3, 2)) < 1e-8 &&
               std::abs(gridWorld.Value(3, 3) - 1) < 1e-8 && std::abs(gridWorld.ScaleFactor() - 1) < 1e-8,
           "The recipe needs a horizontal, unscaled grid");
    } else if (inputs.contains("axes") && !inputs.at("axes").is_null()) {
      // Lane wallframe (M-6, docs/lanes/wallframe.md): grid lines at given offsets from the origin (an uneven grid read
      // from the walls drawn): {x: [0, 910, 1820, 2275, ...], y: [...]}, each increasing, from 0. Named X1.., Y1...
      const json& axes = inputs.at("axes");
      need(axes.is_object() && axes.contains("x") && axes.contains("y"), "axes must be {x: [offsets], y: [offsets]}");
      const gp_Pnt origin = point3(inputs.value("origin", json::array({0, 0, 0})));
      gridWorld.SetTranslation(gp_Vec(origin.XYZ()));
      for (const char* family : {"x", "y"}) {
        const json& list = axes.at(family);
        need(list.is_array() && list.size() >= 2 && list.size() <= 41, "axes needs 2 to 41 offsets in each direction");
        auto& out = family[0] == 'x' ? grid.x : grid.y;
        double last = -1e300;
        for (std::size_t n = 0; n < list.size(); ++n) {
          need(list[n].is_number(), "axes offsets must be numbers (mm)");
          const double v = list[n].get<double>();
          need(v > last + 10, "axes offsets must increase by more than 10 mm");
          last = v;
          const std::string letter = family[0] == 'x' ? "X" : "Y";
          out.push_back({std::string(family) + std::to_string(n), letter + std::to_string(n + 1), v});
        }
      }
    } else {
      nx = integer(inputs, "x_bays", defaults.at("x_bays"), 1, 40);
      ny = integer(inputs, "y_bays", defaults.at("y_bays"), 1, 40);
      const gp_Pnt origin = point3(inputs.value("origin", json::array({0, 0, 0})));
      gridWorld.SetTranslation(gp_Vec(origin.XYZ()));
      for (int i = 0; i <= nx; ++i)
        grid.x.push_back({"x" + std::to_string(i), "X" + std::to_string(i + 1), i * module});
      for (int j = 0; j <= ny; ++j)
        grid.y.push_back({"y" + std::to_string(j), "Y" + std::to_string(j + 1), j * module});
    }
    auto order = [](auto& list) {
      std::sort(list.begin(), list.end(),
                [](const GridAxis& a, const GridAxis& b) { return a.offset < b.offset; });
    };
    order(grid.x);
    order(grid.y);
    nx = static_cast<int>(grid.x.size()) - 1;
    ny = static_cast<int>(grid.y.size()) - 1;
    need(nx >= 1 && ny >= 1 && nx <= 40 && ny <= 40, "Grid needs 1 to 40 bays in each direction");
    if (gridKnown) gridKnown();
    full = inputs.contains("first_floor") && !inputs.at("first_floor").is_null()
               ? firstFloor(inputs.at("first_floor"), nx, ny, inputs.contains("from_walls"))
               : Region::of({0, nx, 0, ny});
    storeys = integer(inputs, "storeys", defaults.at("storeys"), 1, 2);
    if (inputs.contains("second_floor") && !inputs.at("second_floor").is_null()) {
      // Lane upperfree: a rectangle, an outline or rectangles (as first_floor). Its bays may reach out past the first
      // storey's (an overhang, carried by the second floor's beams run on out over the first storey's wall), but it
      // stands on the first storey: some of its bays are over it.
      upper = planRegion(inputs.at("second_floor"), nx, ny, "second_floor", inputs.contains("from_walls"));
      bool over = false;
      for (int i = upper.x0; i < upper.x1 && !over; ++i)
        for (int j = upper.y0; j < upper.y1 && !over; ++j) over = upper.cell(i, j) && full.cell(i, j);
      need(storeys != 2 || over, "second_floor must stand on first_floor (some of its bays over it)");
    } else {
      upper = Region::of(full.rect ? full.box() : full.largest());
      if (storeys == 2 && !full.rect)
        warnings.push_back("2階の範囲（second_floor）が無いので、1階の中の一番大きい長方形 " + grid.x[upper.x0].name +
                           "〜" + grid.x[upper.x1].name + "・" + grid.y[upper.y0].name + "〜" +
                           grid.y[upper.y1].name + " を2階にしました。");
    }
    for (const char* key : {"first_floor_board", "finish_thickness", "floor_type", "floor_buildup"})  // lane ownerans1: null = not given
      if (inputs.contains(key) && inputs.at(key).is_null()) inputs.erase(key);
    finish = num(inputs, "finish_thickness", defaults.at("finish_thickness"));
    need(finish >= 0 && finish < 1000, "finish_thickness must be nonnegative and below 1000");
    stock = num(inputs, "stock_length", preset("stock_length"));
    need(stock >= 100, "stock_length must be at least 100 mm");
    roof = inputs.value("roof", defaults.at("roof").get<std::string>());
    need(roof == "gable" || roof == "shed", "roof must be gable or shed");
    const auto axis = inputs.value("ridge_axis", defaults.at("ridge_axis").get<std::string>());
    need(axis == "x" || axis == "y", "ridge_axis must be x or y");
    axisX = axis == "x";
    pitch = num(inputs, "roof_pitch", preset("roof_pitch")) / 10;
    if (inputs.contains("roof_angle")) {
      const double angle = num(inputs, "roof_angle", 0);
      need(angle > 0 && angle < 75, "roof_angle must be greater than 0 and below 75 degrees");
      pitch = std::tan(angle * std::acos(-1.0) / 180);
    }
    need(pitch > 0 && pitch < 4, "roof_pitch must be greater than 0 and below 40 sun");
    over = num(inputs, "eave_projection", preset("eave_projection"));
    gableOver = num(inputs, "gable_projection", preset("gable_projection"));
    need(over >= 0 && over <= 10000 && gableOver >= 0 && gableOver <= 10000,
         "Roof projections must be 0 to 10000 mm, measured from column axes");
    // Lane ownerans1 (D-26, the owner's answer 2026-12-16: 「通常の収まりとして上げるのが普通なら上げて」): the floor's
    // build-up on the 土台天端 is one rule for a joist floor (根太工法: 根太＋下地合板＋仕上げ) and a joistless one (根太レス:
    // the frame's thick board＋仕上げ). Its layers, in this order: the inputs (first_floor_board, finish_thickness), the
    // floor type named (inputs.floor_type: a registered floor type with layers, define_type docs/151: the layers over
    // the frame's own members), else the usual sizes (floor_buildup "standard", the default: a 12 mm 下地合板 on the
    // joists and a 12 mm finish; 住宅の仕様の慣行の目安, not a law value), or none ("as_given": 0 when not given).
    // The levels: GL → 基礎天端 → 土台天端 → 1FL is the order a house's section is set out in (the foundation's height
    // first: 告示1347号 第一 第3項三号 and 第4項一号, 立上りの地上部分 30 cm 以上), so the 1FL is the 土台天端 plus the
    // build-up (it rises with it). A 1FL the designer gave (inputs.levels.first_fl) stays where it is: the foundation
    // follows it down (基礎天端 = 1FL − build-up − 土台 − パッキン; its rise over GL told against the 30 cm), unless the
    // foundation's or the sill's height is given too. A frame made again stands on its levels (nothing moves): the
    // usual layers that no longer fit are left out, and what is short is told (move the levels with レベル編集).
    const auto floor1 = inputs.value(
        "first_floor_system",
        data.at("presets").at("entries").at("first_floor_system").at("value").get<std::string>());
    need(floor1 == "joist" || floor1 == "joistless", "first_floor_system must be joist or joistless");
    const double ply = sheathingThickness();
    const bool boardGiven = inputs.contains("first_floor_board"), finishGiven = inputs.contains("finish_thickness");
    board1 = num(inputs, "first_floor_board", 0);
    need(board1 >= 0 && board1 <= 50, "first_floor_board must be 0 to 50 mm (0 = no board on the joists)");
    floorBuildup = inputs.value("floor_buildup", std::string("standard"));
    need(floorBuildup == "as_given" || floorBuildup == "standard", "floor_buildup must be as_given or standard");
    double layerBoard = 0, layerFinish = 0;
    bool fromType = false;
    if (inputs.contains("floor_type") && !inputs.at("floor_type").is_null()) {
      need(inputs.at("floor_type").is_string(), "floor_type must be the name of a registered floor type (define_type)");
      buildupType = inputs.at("floor_type").get<std::string>();
      const auto types = modeler.elementTypes();
      const auto t = std::find_if(types.begin(), types.end(), [&](const auto& d) { return d.name == buildupType; });
      need(t != types.end() && t->part == "floor", "floor_type: no registered floor type of that name: " + buildupType);
      need(!t->layers.empty(), "floor_type: the floor type has no layers (define_type layers): " + buildupType);
      // The layers over the frame's members (top down, until a layer named as a frame member).
      static const char* const frameWords[] = {"根太", "大引", "梁", "土台", "束", "胴差", "桁"};
      std::vector<doc::Modeler::TypeLayer> over;
      for (const auto& l : t->layers) {
        bool member = false;
        for (const char* w : frameWords) member = member || l.name.find(w) != std::string::npos;
        if (member) break;
        over.push_back(l);
      }
      const auto boardName = [](const std::string& n) {
        return n.find("合板") != std::string::npos || n.find("下地") != std::string::npos || n.find("ボード") != std::string::npos;
      };
      if (!over.empty() && (over.size() >= 2 || boardName(over.back().name))) {
        const auto lowest = over.back();
        over.pop_back();
        if (floor1 == "joist") layerBoard = lowest.thickness;
        else if (std::abs(lowest.thickness - ply) > 0.5)
          buildupNotes.push_back("床の種類「" + buildupType + "」の " + lowest.name + " " + keyNumber(lowest.thickness) +
                                 " mm は、架構の根太レスの合板 " + keyNumber(ply) + " mm と違います。架構の合板の厚みで積みました");
      }
      for (const auto& l : over) layerFinish += l.thickness;
      need(layerBoard <= 50 && layerFinish < 1000, "floor_type: its layers over the frame are too thick: " + buildupType);
      fromType = true;
    }
    // what the layers would be (not yet the levels: a held 1FL may leave the usual ones out)
    double wantBoard = boardGiven ? board1 : fromType ? layerBoard : floorBuildup == "standard" ? 12 : 0;
    double wantFinish = finishGiven ? finish : fromType ? layerFinish : floorBuildup == "standard" ? 12 : finish;
    if (floor1 != "joist") wantBoard = 0;
    buildupSource = boardGiven && finishGiven ? "inputs"
                    : fromType               ? "floor_type"
                    : floorBuildup == "standard" ? "standard" : "as_given";
    const double structure = floor1 == "joist" ? section("joist").depth : ply;
    // Lane persona1a (F-10, ペルソナ点検 若手・平屋): a new frame on a model that already has its storeys' levels (named
    // exactly GL, 1FL, 2FL: レベル編集, the walls and rooms drawn on them) stands on them: its 1FL is the model's 1FL (the
    // foundation follows it down, as a 1FL given by the designer does), its GL the model's GL, a two-storey frame's 2FL the
    // model's 2FL. Before, the frame added levels of its own (「木造架構 1 1FL」 +624 beside the model's 1FL +500): the
    // storeys were counted twice (地上 2 階・延べ面積 2 倍・同じ平面図 2 枚). Only when the sill and the floor fit under the
    // model's 1FL over its GL; else the frame makes its own as before and says the two 1FL apart. Given levels win.
    if (!regenerating) {
      json given = inputs.value("levels", json::object());
      const auto named = [&](const char* title) -> const FloorLevel* {
        for (const auto& l : levels)
          if (l.name == title) return &l;
        return nullptr;
      };
      const FloorLevel* fl = named("1FL");
      const bool open = given.is_object() && !given.contains("first_fl") && !given.contains("foundation_top") &&
                        !given.contains("sill_top") && !inputs.contains("foundation_top");
      if (open && fl) {
        const FloorLevel* g = given.contains("gl") ? nullptr : named("GL");
        double glZ = g ? g->elevation : gridWorld.TranslationPart().Z();
        // lane wallrates3 (code review 2026-12-20, 16): a GL given (a height, or a level by id or name) is the GL it stands over
        if (given.contains("gl")) {
          const json& v = given.at("gl");
          if (v.is_number()) glZ = v.get<double>();
          else if (v.is_string())
            for (const auto& l : levels)
              if (l.id == v.get<std::string>() || l.name == v.get<std::string>()) glZ = l.elevation;
        }
        const double foot = fl->elevation - (structure + wantBoard + wantFinish) - section("sill").depth - sillPacking();
        if (foot >= glZ - 1e-6) {
          given["first_fl"] = fl->id;
          if (g) given["gl"] = g->id;
          if (const FloorLevel* f2 = storeys == 2 && !given.contains("second_fl") ? named("2FL") : nullptr;
              f2 && f2->elevation > fl->elevation + 1)
            given["second_fl"] = f2->id;
          inputs["levels"] = given;
          levelsFromModel = true;
          warnings.push_back("架構は、モデルの階のレベル（1FL +" + keyNumber(fl->elevation) + (given.contains("second_fl") ? "・2FL" : "") +
                             "）に合わせて組みました（基礎天端・土台天端をその下に合わせ、架構の 1FL を別に作りません）");
        } else {
          warnings.push_back("モデルの 1FL（+" + keyNumber(fl->elevation) + "）の下に、土台と床（" + keyNumber(structure + wantBoard + wantFinish) +
                             " mm と土台・パッキン）が GL の上で組めないので、架構は自分の 1FL を作りました。階として数える 1FL が 2 つになります。"
                             "ツール › 通り芯・レベル › レベルを編集 で 1FL を上げてから作り直します（AI では levels.first_fl でも渡せます）");
        }
      }
    }
    // the 1FL the designer gave (a number, or a level by id or name); a frame made again binds every level
    const json spec = inputs.value("levels", json::object());
    std::optional<double> heldFl;
    if (spec.contains("first_fl")) {
      if (spec.at("first_fl").is_string()) {
        const std::string wanted = spec.at("first_fl");
        for (const auto& l : levels)
          if (l.id == wanted || l.name == wanted) heldFl = l.elevation;
      } else {
        heldFl = num(spec, "first_fl", 0);
      }
    }
    addLevel("gl", "GL", gridWorld.TranslationPart().Z());
    const bool follows = heldFl && !spec.contains("foundation_top") && !spec.contains("sill_top") &&
                         !inputs.contains("foundation_top") && !regenerating;
    const double sillDepth = section("sill").depth, gap = sillPacking();
    double foundation = height("gl") + num(inputs, "foundation_top", preset("foundation_top"));
    if (follows) {
      foundation = *heldFl - (structure + wantBoard + wantFinish) - sillDepth - gap;
      buildupLevels = "foundation_follows_first_fl";
    }
    addLevel("foundation_top", "基礎天端", foundation);
    addLevel("sill_top", "土台天端", height("foundation_top") + gap + sillDepth);
    // Lane frameinputs (抜-1): made again on its levels, the frame's sills stay on the 土台天端 level, so the packing
    // is the gap the levels leave; one asked for that differs is told (moved with レベル編集 / set_levels).
    if (const double now = height("sill_top") - height("foundation_top") - sillDepth; std::abs(now - packing) > 0.5) {
      if (inputs.contains("sill_packing"))
        warnings.push_back("基礎パッキン " + keyNumber(packing) + " mm は、今のレベル（土台天端−基礎天端−土台せい＝" +
                           keyNumber(now) + " mm）と違います。土台はレベルの高さのままです。変えるには レベル編集 / set_levels で土台天端を動かします。");
      packing = now;
    }
    board1 = wantBoard;
    finish = wantFinish;
    buildupWanted = structure + wantBoard + wantFinish;
    if (heldFl && !follows) {
      buildupLevels = "levels_held";
      // the levels stay: the layers not given (the usual sizes, a floor type's) are left out when they do not fit
      const double room = *heldFl - height("sill_top");
      if (room + 0.5 < buildupWanted) {
        // Lane houses6b (C-1): layers all given by hand that do not fit are short all the same (the answer said 0 mm short
        // while the boards lay 4 mm in the sills, 109 clashes in check_frame).
        buildupShortfall = buildupWanted - room;
        if (!boardGiven) board1 = 0;
        if (!finishGiven) finish = num(inputs, "finish_thickness", defaults.at("finish_thickness"));
        if (floor1 != "joist") board1 = 0;
      }
    }
    if (buildupShortfall > 0.5)
      warnings.push_back("1 階の床の層（" + keyNumber(buildupWanted) + " mm）が、土台天端から 1FL までに " + keyNumber(buildupShortfall) +
                         " mm 入りません。床板が土台・大引に重なります。1FL を上げるか、基礎天端（foundation_top）を下げるか、層を薄くします");
    // Lane houses6b (C-1): first_floor_board is the board on the joists; a joistless floor's is the frame's own thick board.
    if (floor1 != "joist" && boardGiven && inputs.at("first_floor_board").is_number() && std::abs(inputs.at("first_floor_board").get<double>() - ply) > 0.5)
      warnings.push_back("first_floor_board（" + keyNumber(inputs.at("first_floor_board").get<double>()) + " mm）は根太の上の下地合板の厚みで、根太レスの 1 階の床には使いません。根太レスの合板は " +
                         keyNumber(ply) + " mm で組みました（変えるには sections.floor_sheathing に PLYWOOD-24 か PLYWOOD-28）");
    addLevel("first_fl", "1FL", height("sill_top") + structure + board1 + finish);
    if (storeys == 2)
      addLevel("second_fl", "2FL",
               height("first_fl") + num(inputs, "storey_height", preset("storey_height")));
    addLevel(
        "eave_top", "桁天端",
        height(storeys == 2 ? "second_fl" : "first_fl") + num(inputs, "eave_height", preset("eave_height")));
    need(height("gl") <= height("foundation_top") && height("foundation_top") < height("sill_top") &&
             height("sill_top") < height("eave_top"),
         "Foundation, sill and eave levels are not ordered");
    need(height("first_fl") >= height("sill_top") && height("first_fl") < height("eave_top"),
         "First floor level is outside the frame");
    if (storeys == 2)
      need(height("second_fl") > height("first_fl") && height("second_fl") < height("eave_top"),
           "Second floor level is outside the frame");
    if (finish == 0 && !inputs.value("levels", json::object()).contains("first_fl"))
      warnings.push_back("仕上げ厚は未決（0）。1FLは床組から算出した計画値です。");
    warnings.push_back(data.at("notice"));
  }
  void readOpenings() {
    std::set<std::string> hosts;
    for (const auto& host : inputs.value("opening_hosts", json::array())) {
      hosts.insert(host.get<std::string>());
      auto list = modeler.openings(host.get<std::string>());
      need(list.ok(), list.error());
      const auto* wall = modeler.document().find(host.get<std::string>());
      const auto reference = wall ? construction::wallReferenceLine(*wall, modeler.document()) : std::nullopt;
      if (!reference && !list->empty())
        warnings.push_back("開口参照壁の基準線は未評価です（手編集・任意形状）: " + host.get<std::string>());
      for (const auto& o : *list) {
        need(std::abs(o.normal.Z()) < 1e-6, "Only vertical wall openings can be framed");
        gp_Dir along = gp::DZ().Crossed(o.normal);
        gp_Pnt worldCenter = o.center;
        if (reference && std::abs(reference->Direction().Dot(o.normal)) < 1e-6) {
          const double offset = gp_Vec(reference->Location(), o.center).Dot(gp_Vec(o.normal));
          worldCenter.Translate(gp_Vec(o.normal) * -offset);
        }
        gp_Pnt center = worldCenter.Transformed(gridWorld.Inverted());
        gp_Dir direction = along.Transformed(gridWorld.Inverted());
        const int floor = storeys == 2 && o.bottom >= height("second_fl") - 1e-6 ? 2 : 1;
        openings.push_back({center, direction, o.along, o.bottom, o.bottom + o.height, floor,
                            host.get<std::string>(), o.index, o.dropLeft, o.dropRight});
        doc::RoughOpening rough = wall ? doc::roughOpening(modeler.document(), *wall, o) : doc::RoughOpening{};
        if (isDoor(openings.back())) rough.foot = 0;  // a door's lower frame lies on the floor
        openings.back().roughen(rough);
        if (wall && !rough.any() && !wall->attributes.count("wall_type")) untypedWalls.insert(hostLabel(host.get<std::string>()));
      }
    }
    for (const auto& wall : modeler.document().objects()) {
      const auto kind = wall.attributes.find("kind");
      if (kind == wall.attributes.end() || kind->second != "wall" || hosts.count(wall.id)) continue;
      const auto list = modeler.openings(wall.id);
      const auto reference = construction::wallReferenceLine(wall, modeler.document());
      if (!list.ok() || !reference) continue;
      for (const auto& o : *list) {
        if (std::abs(o.normal.Z()) > 1e-6 || std::abs(reference->Direction().Dot(o.normal)) > 1e-6) continue;
        gp_Pnt center = o.center;
        center.Translate(gp_Vec(o.normal) * -gp_Vec(reference->Location(), o.center).Dot(gp_Vec(o.normal)));
        otherOpenings.push_back({center.Transformed(gridWorld.Inverted()), gp::DZ().Crossed(o.normal).Transformed(gridWorld.Inverted()), o.along,
                                 o.bottom, o.bottom + o.height, storeys == 2 && o.bottom >= height("second_fl") - 1e-6 ? 2 : 1, wall.id, o.index});
        doc::RoughOpening rough = doc::roughOpening(modeler.document(), wall, o);
        if (isDoor(otherOpenings.back())) rough.foot = 0;
        otherOpenings.back().roughen(rough);
      }
    }
    if (!untypedWalls.empty()) {
      std::string list;
      for (const auto& w : untypedWalls) list += (list.empty() ? "" : "、") + w;
      warnings.push_back("壁の種類が無い壁（" + list + "）の窓・戸は、外壁の窓か室内の戸かが分からないので、まぐさ・窓台・脇の柱を開口の内のりに付けました。"
                         "壁の種類を決めて作り直すと、サッシの枠の外形とすき間の分だけ外に置きます。");
    }
  }
  std::set<std::string> untypedWalls;
  // Lane examplefix1 (例題H, 16 mm; F・G・K, 12 mm and 40 mm): the outline's studs of the second storey stand on the 胴差, as
  // the columns there and the interior walls' studs do. They stood at the finished floor (2FL) before: short of the
  // timber under them by the finish (and by the floor board beside an opening of the floor).
  double studFoot(int floor) const { return floor == 1 ? height("sill_top") : supportTop("second_fl"); }
  // roll: a stud on a Y-direction wall turns a quarter so its deep side stays across the wall.
  void stud(const gp_Pnt& location, int floor, const std::string& base, const std::string& top, double bottom,
            double ceiling, const std::string& key, double roll = 0) {
    std::vector<std::pair<double, double>> spans{{bottom, ceiling}};
    for (const auto& o : openings)
      if (o.storey == floor) {
        const gp_Vec d(o.center, location);
        const gp_Vec along(o.along);
        const double dot = d.Dot(along), cross = d.X() * along.Y() - d.Y() * along.X();
        if (std::abs(cross) > 1 || std::abs(dot) > o.width / 2 + 1e-6) continue;
        std::vector<std::pair<double, double>> next;
        for (const auto& s : spans) {
          if (s.first < o.bottom)
            next.emplace_back(s.first, std::min(s.second, o.bottom - section("window_sill").depth));
          if (const double over = o.topAt(location) + o.plumb(section("lintel").depth); s.second > over)  // lane slopewin1: under its place
            next.emplace_back(std::max(s.first, over), s.second);
        }
        spans = std::move(next);
      }
    int n = 0;
    for (const auto& s : spans)
      if (s.second - s.first > 1) {
        gp_Pnt a = location, b = location;
        a.SetZ(s.first);
        b.SetZ(s.second);
        member("stud", key + "/" + std::to_string(n++), a, b, base, top, floor == 1 ? "1階軸組" : "2階軸組",
               0, std::nullopt, roll);
      }
  }
  std::string pointName(int i, int j) const { return grid.x[i].name + grid.y[j].name; }
  // Lane through-columns: which columns of a 2-storey frame are through columns (通し柱), inputs.through_columns:
  // - "key" (the default since lane posts, D-15 of docs/453): the corners and the key points only (keyThroughPoints());
  // - "perimeter" (the default before lane posts; docs/52 §5 手順2): every column on the second floor's outline;
  // - "corners": the four corners of the second floor only;
  // - [[i, j], ...]: the designer's grid points, each on the second floor's outline (inside it the second-floor
  //   beams cross the point at the rim's height; a through column there is not generated).
  // A column on the second floor that is not one is a pair of 管柱 (column/i/j/1, /2), and the 胴差 goes on over
  // it (ring(): a run is cut only at a through column). 建築基準法施行令 第43条第5項 (e-Gov, read 2026-12-01):
  // 階数が二以上の建築物における隅柱又はこれに準ずる柱は通し柱; ただし書: unless the joint is reinforced to the
  // same strength as a through column. A corner of the second floor left out warns, the reinforcement and which
  // columns are "like a corner column" (準ずる柱) are not evaluated; the frame is still made (no structural rule
  // stops ordinary modelling). A kept hand-edited first-storey column keeps its point as it was.
  void throughColumns() {
    throughPoints.clear();
    const json spec = inputs.value("through_columns", json("key"));
    if (storeys != 2) return;
    if (spec.is_string() && spec.get<std::string>() == "key") {
      for (const auto& p : keyThroughPoints()) throughPoints.insert(p);
    } else if (spec.is_string() && spec.get<std::string>() == "perimeter") {
      for (int i = upper.x0; i <= upper.x1; ++i)
        for (int j = upper.y0; j <= upper.y1; ++j)
          // Lane gridframe: not where a secondary grid line crosses a side (no column of its own stands there).
          if (upper.boundary(i, j) && !onSecondaryCrossing(upper, i, j) &&
              !(upperOnly.count({i, j}) && !full.boundary(i, j) && !braceEnds[1].count({i, j})) &&
              // lane upperfree: none over no part of the first storey (an overhang's tip), nor at an overhang's root
              full.contains(i, j) && !overhangRoot(i, j))
            throughPoints.emplace(i, j);
    } else if (spec.is_string() && spec.get<std::string>() == "corners") {
      for (const auto& [i, j] : upperCorners())
        if (full.contains(i, j)) throughPoints.emplace(i, j);  // lane upperfree: an overhang's tip has none under it
    } else {
      need(spec.is_array(), "through_columns must be key, perimeter, corners or a list of [i, j] grid points");
      for (const auto& node : spec) {
        need(node.is_array() && node.size() == 2 && node[0].is_number_integer() && node[1].is_number_integer(),
             "through_columns needs grid index pairs [i, j]");
        const int i = node[0], j = node[1];
        need(upper.boundary(i, j), "A through column must be on the second floor's outline");
        throughPoints.emplace(i, j);
      }
    }
    // Lane gridframe: no through column between a brace's ends (verticals() leaves the column out in that storey).
    {
      std::string demoted;
      for (auto it = throughPoints.begin(); it != throughPoints.end();) {
        if (!braceInner[1].count(*it) && !braceInner[2].count(*it)) { ++it; continue; }
        need(spec.is_string(), "通し柱 " + pointName(it->first, it->second) +
                                   " は、筋かいの区画の途中にあります。筋かいをその柱で分けるか、通し柱から外します（AI は through_columns）");
        demoted += (demoted.empty() ? "" : "・") + pointName(it->first, it->second);
        it = throughPoints.erase(it);
      }
      if (!demoted.empty())
        warnings.push_back("筋かいの区画の途中の " + demoted + " は通し柱にせず、筋かいの無い階だけ管柱を立てました（胴差はそこを通します）。");
    }
    for (int i = upper.x0; i <= upper.x1; ++i)
      for (int j = upper.y0; j <= upper.y1; ++j) {
        const auto kept = keptKinds.find("column/" + std::to_string(i) + "/" + std::to_string(j) + "/1");
        if (kept == keptKinds.end() || (kept->second != "column" && kept->second != "through_column")) continue;
        const bool was = kept->second == "through_column";
        if (was == static_cast<bool>(throughPoints.count({i, j}))) continue;
        if (was)
          throughPoints.emplace(i, j);
        else
          throughPoints.erase({i, j});
        warnings.push_back("手で直した柱 " + kept->first + "（" + pointName(i, j) + "）を残したため、そこは" +
                           (was ? "通し柱" : "管柱") + "のままにしました（through_columns の指定と違います）。");
      }
    std::string missing, tips;
    for (const auto& [i, j] : upperCorners())
      if (!full.contains(i, j)) tips += (tips.empty() ? "" : "・") + pointName(i, j);
      else if (!throughPoints.count({i, j})) missing += (missing.empty() ? "" : "・") + pointName(i, j);
    if (!tips.empty())
      warnings.push_back("2階の隅 " + tips + " は 1 階の外（跳ね出しの先）で、下に 1 階の柱が無いので、2 階の柱（管柱）を跳ね出しの梁の上に立てました"
                         "（令第43条第5項の通し柱にはできません。同項ただし書きの補強・跳ね出しの梁の断面は要確認）。");
    if (!missing.empty())
      warnings.push_back("令第43条第5項：2階の隅柱 " + missing +
                         " が通し柱ではありません。同項ただし書き（接合部を通し柱と同等以上の耐力を有するように補強）"
                         "による場合の補強は未評価です。");
    if (spec.is_string() && spec.get<std::string>() == "key")
      warnings.push_back("通し柱は 2 階の隅（出隅・入隅）と、1 階の隅が 2 階の外周に来る所に絞りました（通し柱 " +
                         std::to_string(throughPoints.size()) +
                         " 本。慣行の目安・要確認）。ほかの 2 階の外周の柱は 1 階・2 階の管柱で、胴差がその上を通ります。"
                         "令第43条第5項の「隅柱に準ずる柱」に当たる柱がほかにあるかは未評価です。全部を通し柱にするには、通し柱を「外周」にします（AI では through_columns: perimeter）。");
    else if (!(spec.is_string() && spec.get<std::string>() == "perimeter"))
      warnings.push_back("令第43条第5項の「隅柱に準ずる柱」に当たる柱があるかは未評価です（通し柱の指定: " +
                         (spec.is_string() ? spec.get<std::string>() : std::string("一覧")) + "）。");
  }
  // Lane posts (D-15, docs/453 §4.2): the default through columns, the corners and the key points of the second floor's
  // outline, as a house's through columns are usually placed (慣行: the second storey's corners; not every outline column):
  // - every corner of the second floor's outline, 出隅 and 入隅 (令第43条第5項: 隅柱又はこれに準ずる柱), over the first
  //   storey (an overhang's tip has no column under it) and not at an overhang's root (the 胴差 runs on over it there);
  // - every corner of the first storey's outline (出隅・入隅) that lies on the second floor's outline: the first storey's
  //   wall turns there under the second storey's wall, the point the 胴差 of both directions meet (準ずる柱 as practice
  //   reads it; 慣行・要確認, the law names no such point).
  // Not: a point over a room of the first storey (no_first_storey_columns: no wall under it), a secondary line's
  // crossing of a straight side. A stairwell's corners are inside the second floor's plan, where the second-floor beams
  // cross at the rim's height: no through column is made there (the same as a given point inside, which is refused).
  std::set<std::pair<int, int>> keyThroughPoints() const {
    std::set<std::pair<int, int>> out;
    for (int i = upper.x0; i <= upper.x1; ++i)
      for (int j = upper.y0; j <= upper.y1; ++j) {
        if (!upper.boundary(i, j) || !full.contains(i, j) || overhangRoot(i, j) || onSecondaryCrossing(upper, i, j)) continue;
        if (upperOnly.count({i, j}) && !full.boundary(i, j) && !braceEnds[1].count({i, j})) continue;
        const bool corner2 = upper.convexCorner(i, j) || upper.concaveCorner(i, j);
        const bool corner1 = full.convexCorner(i, j) || full.concaveCorner(i, j);
        if (corner2 || corner1) out.emplace(i, j);
      }
    return out;
  }
  // Lane gridframe (docs/lanes/gridframe.md, 例題H の抜け 5): a braced bay longer than one grid bay, with no column in it.
  // - A brace (inputs.braces) from [i, j] to [u, v] over two grid bays or more (1,365 = 910 + 455, 1,820 = 910 + 910:
  //   熊本の作成例 0-10) is one bay between two columns: the columns that would stand at the grid points between its
  //   ends are not made in that storey; a stud (間柱, stud/<storey>/p/i/j) stands there instead. The frame put a column
  //   on every grid point of the outline before, so such a brace ran through columns and the N value found no brace
  //   at them.
  //   - A through column (通し柱) between a brace's ends is not one: with the default (perimeter) it is made a 管柱
  //     pair and its part in the braced storey left out, told; a point given by through_columns or columns there is
  //     refused (the two inputs say opposite things).
  //   - The other storey's column at that point stays (a second-storey 管柱 then stands on the 胴差 / floor beam over
  //     the brace: check_upper_column_beams tells what carries it).
  // - inputs.secondary_axes: {x: [name | index, ...], y: [...]}: grid lines that carry no column of their own (a 半間
  //   line drawn for one wall, 熊本の X3.5・Y10.5). Where such a line crosses a straight side of the outline, no
  //   column is made, unless a brace ends there or the point is given (columns, through_columns) or is a corner. The
  //   lines stay in the grid (walls, braces and openings can use them); the outline's studs are where they were.
  //   Nor do they carry a line of the floors or the roof frame of their own: the first floor's girders and floor
  //   posts, the second floor's beams and the roof beams (小屋梁) are laid out on the other lines (floors(),
  //   roofArea()); the floor's sheets and joists still follow every grid cell.
  // The brace's length is told when outside 900 - 2,000 mm (a designer's rule of thumb, not a legal value; not checked
  // against any notice).
  std::set<std::pair<int, int>> braceInner[3], braceEnds[3];  // by storey (1, 2)
  std::map<std::pair<int, int>, bool> braceInnerAlongX[3];
  std::set<int> secondaryX, secondaryY;
  json columnFreeBays = json::array(), secondaryNotes = json::array();
  // Lane wallframe (M-6): no_first_storey_columns: [[i, j], ...]: points of the second floor's outline over a room of
  // the first (no wall of the first storey there): the second storey's column stands on the floor beam (胴差・床梁)
  // there, with no first-storey column under it and no through column (a column in the room would stand where no wall
  // is). A brace's end in the first storey keeps its column.
  std::set<std::pair<int, int>> upperOnly;
  void readUpperOnly() {
    for (const auto& node : inputs.value("no_first_storey_columns", json::array())) {
      need(node.is_array() && node.size() == 2 && node[0].is_number_integer() && node[1].is_number_integer(),
           "no_first_storey_columns needs grid index pairs [i, j]");
      upperOnly.emplace(node[0].get<int>(), node[1].get<int>());
    }
  }
  void braceBays() {
    readUpperOnly();
    for (const auto& brace : inputs.value("braces", json::array())) {
      if (!brace.is_object() || !brace.contains("from") || !brace.contains("to")) continue;  // braces() says what is wrong
      const int floor = integer(brace, "storey", 1, 1, storeys);
      const json a = brace.at("from"), b = brace.at("to");
      if (!a.is_array() || !b.is_array() || a.size() != 2 || b.size() != 2 || !a[0].is_number_integer() ||
          !a[1].is_number_integer() || !b[0].is_number_integer() || !b[1].is_number_integer())
        continue;
      const int i = a[0], j = a[1], u = b[0], v = b[1];
      const Region& reach = floor == 2 ? upper : full;  // lane upperfree: a second-storey brace over an overhang
      if (!reach.contains(i, j) || !reach.contains(u, v) || (i != u && j != v) || (i == u && j == v)) continue;
      braceEnds[floor].insert({i, j});
      braceEnds[floor].insert({u, v});
      const bool alongX = j == v;
      const int lo = alongX ? std::min(i, u) : std::min(j, v), hi = alongX ? std::max(i, u) : std::max(j, v);
      const double length = alongX ? x(hi) - x(lo) : y(hi) - y(lo);
      json inner = json::array();
      for (int k = lo + 1; k < hi; ++k) {
        const std::pair<int, int> p = alongX ? std::make_pair(k, j) : std::make_pair(i, k);
        inner.push_back(pointName(p.first, p.second));
        const Region plan = floor == 1 ? full : upper;
        need(!plan.convexCorner(p.first, p.second) && !plan.concaveCorner(p.first, p.second),
             "筋かいの区画（" + pointName(i, j) + "〜" + pointName(u, v) + "）の途中に、外形の出隅・入隅 " +
                 pointName(p.first, p.second) + " があります。筋かいは隅の柱で分けます");
        braceInner[floor].insert(p);
        braceInnerAlongX[floor][p] = alongX;
      }
      if (hi - lo > 1)
        columnFreeBays.push_back({{"storey", floor}, {"from", pointName(i, j)}, {"to", pointName(u, v)},
                                  {"length_mm", std::llround(length)}, {"columns_left_out", json::array()},
                                  {"studs", json::array()}, {"inner", inner}});
      if (length < 900 - 1e-6 || length > 2000 + 1e-6)
        warnings.push_back("筋かい " + pointName(i, j) + "〜" + pointName(u, v) + "（" + std::to_string(floor) + "階）の柱間は " +
                           std::to_string(std::llround(length)) +
                           " mm です。筋かいは 900〜2,000 mm の柱間に入れるのが普通です（設計の目安。法令の数値ではなく、照合していません）。");
    }
    if (!inputs.contains("secondary_axes") || inputs.at("secondary_axes").is_null()) return;
    const json& spec = inputs.at("secondary_axes");
    need(spec.is_object(), "secondary_axes must be {x: [...], y: [...]} (grid line names or indices)");
    for (const auto& [family, list] : spec.items()) {
      need((family == "x" || family == "y") && list.is_array(), "secondary_axes must be {x: [...], y: [...]}");
      const auto& axes = family == "x" ? grid.x : grid.y;
      for (const auto& item : list) {
        int index = -1;
        if (item.is_number_integer()) index = item.get<int>();
        else if (item.is_string())
          for (std::size_t n = 0; n < axes.size(); ++n)
            if (axes[n].name == item.get<std::string>() || axes[n].id == item.get<std::string>()) index = static_cast<int>(n);
        need(index >= 0 && index < static_cast<int>(axes.size()),
             "secondary_axes: no such grid line (" + family + "): " + item.dump());
        (family == "x" ? secondaryX : secondaryY).insert(index);
      }
    }
  }
  // Whether the grid point is on a straight side of the region's outline crossed there by a secondary grid line (so
  // the frame puts no column of its own on it). A corner never is.
  bool onSecondaryCrossing(const Region& r, int i, int j) const {
    if (r.around(i, j) != 2) return false;
    const bool below = r.cell(i - 1, j - 1) && r.cell(i, j - 1), above = r.cell(i - 1, j) && r.cell(i, j);
    const bool left = r.cell(i - 1, j - 1) && r.cell(i - 1, j), right = r.cell(i, j - 1) && r.cell(i, j);
    if (below || above) return secondaryX.count(i) > 0;  // the side runs along X: crossed by the X line i
    if (left || right) return secondaryY.count(j) > 0;
    return false;  // two cells corner to corner
  }
  void verticals() {
    std::set<std::pair<int, int>> points, given;
    // Lane gridframe: a column asked for in one storey only - columns: [{at: [i, j], storey: 1 | 2}] (a brace's end on
    // an inner line of the second storey, over a room of the first) - beside [i, j] (every storey there, as before).
    // 1: the first storey, 2: the second, 3: both.
    std::map<std::pair<int, int>, int> asked;
    for (const auto& p : throughPoints) given.insert(p), asked[p] = 3;
    for (const auto& node : inputs.value("columns", json::array())) {
      const json& pair = node.is_object() && node.contains("at") ? node.at("at") : node;
      need(pair.is_array() && pair.size() == 2 && pair[0].is_number_integer() && pair[1].is_number_integer(),
           "columns needs grid index pairs");
      const int i = pair[0], j = pair[1];
      const bool above = storeys == 2 && upper.contains(i, j);
      need(full.contains(i, j) || above, "Column is outside the frame");
      int mask = full.contains(i, j) ? 3 : 2;  // lane upperfree: over an overhang, the second storey's only
      if (node.is_object()) {
        mask = integer(node, "storey", 0, 1, storeys);
        need(mask == 1 || (mask == 2 && above), "columns: storey 2 の柱 " + pointName(i, j) + " は 2 階の範囲の外です");
      }
      // Lane gridframe: between a brace's ends in every storey it would stand in, the two inputs say opposite things;
      // between a brace's ends in one storey only, its part in the other storey is made (a brace's end there).
      const bool first = (mask & 1) && !braceInner[1].count({i, j}), second = (mask & 2) && above && !braceInner[2].count({i, j});
      need(first || second,
           "柱 " + pointName(i, j) + " は、筋かいの区画の途中にあります。筋かいをその柱で分けるか、柱の指定から外します（AI は columns）");
      given.emplace(i, j);
      asked[{i, j}] |= mask;
    }
    for (int i = 0; i <= nx; ++i)
      for (int j = 0; j <= ny; ++j) {
        const bool outer = full.boundary(i, j), upperEdge = storeys == 2 && upper.boundary(i, j);
        if (!outer && !upperEdge) continue;
        // Lane gridframe: a secondary grid line's crossing of a straight side carries no column of its own.
        const bool own = (outer && !onSecondaryCrossing(full, i, j)) || (upperEdge && !onSecondaryCrossing(upper, i, j));
        if (own || braceEnds[1].count({i, j}) || braceEnds[2].count({i, j})) {
          points.emplace(i, j);
          // Lane wallframe (M-6): over a room of the first storey, the second storey's column only.
          int bits = !outer && upperOnly.count({i, j}) && !braceEnds[1].count({i, j}) && !given.count({i, j}) ? 2 : 3;
          // Lane upperfree: over no part of the first storey (an overhang), the second storey's column only, on the
          // beams run out there; on the first storey's outline under the second storey's floor (an overhang's
          // support line), the first storey's column only (the second storey's room is over it).
          if (!full.contains(i, j)) bits = 2;
          else if (outer && storeys == 2 && upper.around(i, j) == 4)
            bits = given.count({i, j}) ? (asked.count({i, j}) ? asked.at({i, j}) : 3) | 1 : 1 | (braceEnds[2].count({i, j}) ? 2 : 0);
          asked[{i, j}] = bits;
        }
        else if (given.count({i, j})) points.emplace(i, j);
        else secondaryNotes.push_back(pointName(i, j));
      }
    for (const auto& p : given) points.insert(p);
    // Lane framegen (G-4, docs/lanes/framerules.md §5.1): a brace's end has a column in the brace's storey, inside the
    // plan as on its outline (令45条3項: one end at a 柱と横架材の仕口; 平12建告1460号 第一号: the end's joint is made on
    // the 柱 and the 横架材). Before, only the outline's points had columns, so an interior brace stood on none.
    for (int floor = 1; floor <= storeys; ++floor)
      for (const auto& p : braceEnds[floor]) {
        if (braceInner[floor].count(p)) continue;  // another brace's inner point: told by braceBays() / verticals()
        if (floor == 2 && !upper.contains(p.first, p.second)) continue;
        const int bit = floor == 1 ? 1 : 2;
        if (!points.count(p)) {
          points.insert(p);
          asked[p] = bit;
          interiorBraceColumns.push_back({{"at", pointName(p.first, p.second)}, {"storey", floor}});
        } else if (asked.count(p)) {
          asked[p] |= bit;
        }
      }
    std::vector<std::tuple<int, int, int>> studsFor;  // storey, i, j: a stud where a column is left out
    for (const auto& [i, j] : points) {
      const bool upperColumn = storeys == 2 && upper.contains(i, j);
      const bool through = upperColumn && throughPoints.count({i, j});
      // Lane gridframe: between a brace's ends no column stands in that storey (a through column kept by hand stays).
      const bool no1 = !through && braceInner[1].count({i, j}) > 0;
      const bool no2 = !through && upperColumn && braceInner[2].count({i, j}) > 0;
      const int mask = asked.count({i, j}) ? asked.at({i, j}) : 3;  // which storeys it was asked for in
      const std::string key = "column/" + std::to_string(i) + "/" + std::to_string(j);
      const std::string end = storeys == 1 || through ? "eave_top" : "second_fl";
      // Lane houses2: outside the second storey the first storey's column stands under the lean-to's 桁 (eave_beam) or its
      // 小屋梁 (roof_beam), not under a second floor's beam: with the two depths apart it stopped short of the 桁.
      const double ceiling =
          (upperColumn && !through ? supportTop(end) : height(end)) -
          (storeys == 1 || through ? section("eave_beam").depth
           : upperColumn           ? section("floor_beam").depth
                                   : section(full.boundary(i, j) ? "eave_beam" : "roof_beam").depth);
      if (!(mask & 1)) {
        // asked for in the second storey only
      } else if (no1) {
        studsFor.emplace_back(1, i, j);
      } else {
        member(through ? "through_column" : "column", key + "/1", at(i, j, height("sill_top")),
               at(i, j, ceiling), "sill_top", end, "1階軸組", 0);
        hardware("column_connection", key + "/foot", at(i, j, height("sill_top")), "sill_top", "1階軸組");
        hardware("column_connection", key + "/head", at(i, j, ceiling), end, "1階軸組");
      }
      if (upperColumn && !through && !(mask & 2)) {
        // asked for in the first storey only
      } else if (upperColumn && !through && no2) {
        studsFor.emplace_back(2, i, j);
      } else if (upperColumn && !through) {
        member("column", key + "/2", at(i, j, supportTop("second_fl")),
               at(i, j, height("eave_top") - section("eave_beam").depth), "second_fl", "eave_top", "2階軸組",
               0);
        hardware("column_connection", key + "/2/foot", at(i, j, supportTop("second_fl")), "second_fl", "2階軸組");
        hardware("column_connection", key + "/2/head",
                 at(i, j, height("eave_top") - section("eave_beam").depth), "eave_top", "2階軸組");
      }
    }
    for (const auto& [floor, i, j] : studsFor) {
      const std::string base = floor == 1 ? "sill_top" : "second_fl",
                        top = floor == 1 && storeys == 2 ? "second_fl" : "eave_top";
      const double z = studFoot(floor),
                   h = floor == 1 && storeys == 2 && !upper.contains(i, j)  // under the lean-to, as its columns
                           ? height("second_fl") - section(full.boundary(i, j) ? "eave_beam" : "roof_beam").depth
                           : supportTop(top) - section(top == "second_fl" ? "floor_beam" : "eave_beam").depth;
      const std::string key = "stud/" + std::to_string(floor) + "/p/" + std::to_string(i) + "/" + std::to_string(j);
      stud(at(i, j, z), floor, base, top, z, h, key, braceInnerAlongX[floor].at({i, j}) ? 0.0 : M_PI / 2);
      for (auto& bay : columnFreeBays)
        if (bay.at("storey") == floor &&
            std::find(bay.at("inner").begin(), bay.at("inner").end(), json(pointName(i, j))) != bay.at("inner").end()) {
          bay["columns_left_out"].push_back(pointName(i, j));
          bay["studs"].push_back(key);
          break;
        }
    }
    for (auto& bay : columnFreeBays) bay.erase("inner");
    if (!columnFreeBays.empty()) {
      std::string bays;
      for (const auto& bay : columnFreeBays)
        bays += (bays.empty() ? "" : "、") + bay.at("from").get<std::string>() + "〜" + bay.at("to").get<std::string>() + "（" +
                std::to_string(bay.at("storey").get<int>()) + "階・" + std::to_string(bay.at("length_mm").get<long long>()) + "）";
      warnings.push_back("筋かいの長い区画 " + bays + " の途中には柱を立てず、間柱にしました（" + std::to_string(studsFor.size()) +
                         " か所）。その上の階の柱は胴差・床梁の上に立ちます（受ける梁の大きさは、申請図の工程 8「上の階の柱を受ける梁（参考）」で見ます。AI は check_upper_column_beams で見ます）。");
    }
    if (!secondaryNotes.empty())
      warnings.push_back("補助の通り芯（secondary_axes）が外周を横切る " + std::to_string(secondaryNotes.size()) +
                         " か所には、柱を自動で立てていません（筋かいの端・columns・通し柱の指定・隅は立てます）。");
    for (int floor = 1; floor <= storeys; ++floor) {
      const Region area = floor == 1 ? full : upper;
      const std::string base = floor == 1 ? "sill_top" : "second_fl",
                        top = floor == 1 && storeys == 2 ? "second_fl" : "eave_top";
      const double z = studFoot(floor),
                   h = supportTop(top) - section(top == "second_fl" ? "floor_beam" : "eave_beam").depth;
      // Lane houses2: a bay outside the second storey is under the lean-to's 桁, as its columns are.
      const double lean = floor == 1 && storeys == 2 ? height("second_fl") - section("eave_beam").depth : h;
      // One stud in the middle of each outline bay (lane lshape: the L's outline as the rectangle's).
      for (int i = area.x0; i < area.x1; ++i)
        for (int j = area.y0; j <= area.y1; ++j)
          if (area.bayX(i, j) == 1)
            stud(gp_Pnt((x(i) + x(i + 1)) / 2, y(j), z), floor, base, top, z, upper.bayX(i, j) || floor == 2 ? h : lean,
                 "stud/" + std::to_string(floor) + "/x/" + std::to_string(i) + "/" + std::to_string(j));
      for (int j = area.y0; j < area.y1; ++j)
        for (int i = area.x0; i <= area.x1; ++i)
          if (area.bayY(i, j) == 1)
            stud(gp_Pnt(x(i), (y(j) + y(j + 1)) / 2, z), floor, base, top, z, upper.bayY(i, j) || floor == 2 ? h : lean,
                 "stud/" + std::to_string(floor) + "/y/" + std::to_string(i) + "/" + std::to_string(j), M_PI / 2);
    }
    // The lintels and the window sills: openingFraming(), once the columns in openings are left out and the side
    // columns added (lane framegen).
  }
  json interiorBraceColumns = json::array();  // lane framegen (G-4): the columns stood at interior brace ends
  static std::string spanKey(const std::string& prefix, int i, int j, int k, int l) {
    return prefix + "/" + std::to_string(i) + "," + std::to_string(j) + "-" + std::to_string(k) + "," +
           std::to_string(l);
  }
  // A through column stands at (i, j) and goes past height z (a beam there frames into its side).
  bool throughColumnAt(int i, int j, double z) const {
    return throughPoints.count({i, j}) && z < height("eave_top") - section("eave_beam").depth - 1e-6;
  }
  // The members around a rectangle. One per grid bay, or (runs: lane rim-eave-runs, the 胴差・桁) one per side
  // from corner to corner, keyed by its two ends like a bay. A run goes on over the columns standing under it
  // (管柱: their head connection, column_connection, joins them) and is cut at each through column (通し柱) it
  // meets, as a 胴差 frames into the 通し柱's side (a beam through the column would collide with it, FrameChecks).
  // A run longer than the stock is joined past a column by supportJoints() (roles.json joint_at past_support).
  // 梁端の金物 (beam_end_plate): at the two ends of each piece (member()), so at the corners and on both sides of
  // a through column, as with the bay pieces; none where the run goes over a column.
  // A hand-edited bay piece of an older frame kept on regeneration (its key in keptKeys) cuts the run, which
  // goes on on both sides of it, so the new run does not overlap the kept piece.
  // Lane lshape: around a Region's outline (an L's six sides as a rectangle's four).
  void ring(const Rect& a, const std::string& role, const std::string& ref, double z,
            const std::string& stage, const std::string& prefix, bool bolts, bool runs = false) {
    ring(Region::of(a), role, ref, z, stage, prefix, bolts, runs);
  }
  // Lane frame-roof: `skip` (alongX, line, k) leaves out the bay k..k+1 of a run (a lean-to's side along the upper
  // storey's wall, where the 胴差 already runs).
  void ring(const Region& a, const std::string& role, const std::string& ref, double z,
            const std::string& stage, const std::string& prefix, bool bolts, bool runs = false,
            const std::function<bool(bool, int, int)>& skip = {}) {
    auto span = [&](int i, int j, int k, int l) {
      const std::string id = spanKey(prefix, i, j, k, l);
      member(role, id, at(i, j, z), at(k, l, z), ref, ref, stage);
      if (bolts) hardware("anchor_bolt", id + "/hardware", at(i, j, z), ref, stage);
    };
    if (!runs) {
      for (int i = a.x0; i < a.x1; ++i)
        for (int j = a.y0; j <= a.y1; ++j)
          if (a.bayX(i, j) == 1) span(i, j, i + 1, j);
      for (int j = a.y0; j < a.y1; ++j)
        for (int i = a.x0; i <= a.x1; ++i)
          if (a.bayY(i, j) == 1) span(i, j, i, j + 1);
      return;
    }
    auto side = [&](bool alongX, int line, int from, int to) {
      const auto point = [&](int k) { return alongX ? std::pair{k, line} : std::pair{line, k}; };
      const auto emit = [&](int a, int b) {
        if (b <= a) return;
        const auto [i, j] = point(a);
        const auto [u, v] = point(b);
        member(role, spanKey(prefix, i, j, u, v), at(i, j, z), at(u, v, z), ref, ref, stage);
      };
      int start = from;
      for (int k = from + 1; k <= to; ++k) {
        const auto [p, q] = point(k - 1);
        const auto [u, v] = point(k);
        if (keptKeys.count(spanKey(prefix, p, q, u, v)) || (skip && skip(alongX, line, k - 1))) {
          emit(start, k - 1);
          start = k;
        } else if (k == to || throughColumnAt(u, v, z)) {
          emit(start, k);
          start = k;
        }
      }
    };
    for (const auto& s : a.sides()) side(s.alongX, s.line, s.from, s.to);
  }

  // Lane examplefix1 (the 垂木 at the verge stood out 1,510 mm from the first 母屋 in, with no 桁 under them: 吹上げ 1.68 times): the
  // 桁 of a ring along a roof's eave line, a to b (as far as the roof goes, its verges included), runs out past the gable
  // wall to the verge, as the 母屋 and the 棟木 do. One timber with the wall's 桁, so it is held as a beam with an overhang;
  // its 羽子板ボルト stays at the wall's corner. Not into the plan itself nor into the upper storey, nor through a 通し柱.
  // Past 1,000 mm (what check_beams works an overhang out to) only to the end of another 桁 run out so to the same corner (例題H:
  // the roof goes on over a corner cut out of the plan), which holds it; with none, not made and told.
  static constexpr double kEaveOut = 1000.0;
  struct FarEave {
    std::string key, prefix;
    gp_Pnt from, to;
  };
  std::vector<FarEave> farEaves;
  void runEaveToVerge(const gp_Pnt& a, const gp_Pnt& b, const Region& area, const std::string& prefix, bool lower) {
    const double length = std::hypot(b.X() - a.X(), b.Y() - a.Y());
    if (length < 1) return;
    const double ux = (b.X() - a.X()) / length, uy = (b.Y() - a.Y()) / length;
    const auto along = [&](const gp_Pnt& p) { return (p.X() - a.X()) * ux + (p.Y() - a.Y()) * uy; };
    const auto off = [&](const gp_Pnt& p) { return std::abs((p.Y() - a.Y()) * ux - (p.X() - a.X()) * uy); };
    const auto inside = [&](const Region& r, double px, double py) {
      for (int i = r.x0; i < r.x1; ++i)
        for (int j = r.y0; j < r.y1; ++j)
          if (r.cell(i, j) && px > x(i) - 1 && px < x(i + 1) + 1 && py > y(j) - 1 && py < y(j + 1) + 1) return true;
      return false;
    };
    for (const bool start : {true, false}) {
      Piece* last = nullptr;
      double at = 0;
      for (Piece& p : pieces) {
        if (p.role != "eave_beam" || !p.hardware.empty() || p.key.rfind(prefix, 0) != 0 || off(p.from) > 1 || off(p.to) > 1) continue;
        const double end = start ? std::min(along(p.from), along(p.to)) : std::max(along(p.from), along(p.to));
        if (end < -1 || end > length + 1) continue;
        if (!last || (start ? end < at : end > at)) last = &p, at = end;
      }
      const double out = start ? at : length - at;
      if (!last || out < 1) continue;
      gp_Pnt& end = std::abs(along(last->from) - at) < 1 ? last->from : last->to;
      const double way = start ? -1 : 1, mx = end.X() + ux * way * std::min(out / 2, 100.0), my = end.Y() + uy * way * std::min(out / 2, 100.0);
      if (inside(area, mx, my) || (lower && inside(upper, mx, my))) continue;
      bool through = false;
      for (const auto& [i, j] : throughPoints)
        through = through || (std::hypot(x(i) - end.X(), y(j) - end.Y()) < 1 && throughColumnAt(i, j, end.Z()));
      if (through) continue;
      const gp_Pnt to(end.X() + ux * way * out, end.Y() + uy * way * out, end.Z());
      if (out > kEaveOut + 1) {
        farEaves.push_back({last->key, prefix, end, to});
        continue;
      }
      end = to;
      last->attributes["eave_to_verge"] = "true";
    }
  }
  // Lane frameends1 (docs/lanes/frameends1.md): inputs.verge_beams. "through": the 桁 that carries a 登り梁 roof's verge is the wall's
  // 桁 run on out as one timber, and no 桁・母屋・棟木 is joined in the bay next to its part past the wall. "split": a piece of its own
  // from the corner's column out, as before. Where the 桁 cannot run on, the piece of its own is made and told.
  std::string vergeBeamsHow() const {
    return inputs.contains("verge_beams") && inputs.at("verge_beams").is_string() ? inputs.at("verge_beams").get<std::string>() : std::string(construction::kVergeBeamsDefault);
  }
  // inputs.opening_beams. "one": over a door or window, the beam that takes up the floor beams crossing its wall is one timber in
  // the floor beams' own plane (they are hung on its sides). "under": a 受け梁 of its own under them, as before.
  std::string openingBeamsHow() const {
    return inputs.contains("opening_beams") && inputs.at("opening_beams").is_string() ? inputs.at("opening_beams").get<std::string>() : std::string(construction::kOpeningBeamsDefault);
  }
  int jointsAtRoots = 0;
  // The 桁 of the wall on the line from `wall` out to `tip`, run on to `tip`. Its key, or nothing and why.
  std::string eaveOutTo(const gp_Pnt& wall, const gp_Pnt& tip, const Region& area, const std::string& prefix, bool lower, std::string& why) {
    gp_Vec way(wall, tip);
    way.SetZ(0);
    if (way.Magnitude() < 1) return why = "出が無い", std::string();
    way.Normalize();
    const auto along = [&](const gp_Pnt& p) { return (p.X() - wall.X()) * way.X() + (p.Y() - wall.Y()) * way.Y(); };
    const auto off = [&](const gp_Pnt& p) { return std::abs((p.Y() - wall.Y()) * way.X() - (p.X() - wall.X()) * way.Y()); };
    Piece* last = nullptr;
    double at = 0;
    for (Piece& p : pieces) {
      if (p.role != "eave_beam" || !p.hardware.empty() || p.key.rfind(prefix, 0) != 0 || off(p.from) > 1 || off(p.to) > 1 || std::abs(p.from.Z() - wall.Z()) > 1) continue;
      const double end = std::max(along(p.from), along(p.to));
      if (end <= along(tip) + 1 && (!last || end > at)) last = &p, at = end;
    }
    if (!last) return why = "壁の桁が、同じ線・同じ高さにありません", std::string();
    if (keptKeys.count(last->key)) return why = "壁の桁が、手で直してあります", std::string();
    gp_Pnt& end = std::abs(along(last->from) - at) < 1 ? last->from : last->to;
    const double out = along(tip) - at, mx = end.X() + way.X() * std::min(out / 2, 100.0), my = end.Y() + way.Y() * std::min(out / 2, 100.0);
    const auto inside = [&](const Region& r) {
      for (int i = r.x0; i < r.x1; ++i)
        for (int j = r.y0; j < r.y1; ++j)
          if (r.cell(i, j) && mx > x(i) - 1 && mx < x(i + 1) + 1 && my > y(j) - 1 && my < y(j + 1) + 1) return true;
      return false;
    };
    if (out < 1) return last->key;
    if (at < -1 || inside(area) || (lower && inside(upper))) return why = "壁の桁が、けらばの壁まで届いていません", std::string();
    for (const auto& [i, j] : throughPoints)
      if (std::hypot(x(i) - end.X(), y(j) - end.Y()) < 1 && throughColumnAt(i, j, end.Z())) return why = "角の通し柱に当たります", std::string();
    end = gp_Pnt(end.X() + way.X() * out, end.Y() + way.Y() * out, end.Z());
    last->attributes["eave_to_verge"] = "true";
    if (out > kEaveOut + 1)
      warnings.push_back("要確認：桁 " + last->key + " は、けらばへ " + mm(out) + " 持ち出しています（1,000 mm を超える持ち出しは、梁の検討の外です）。断面か、受け方（柱・腕木）を決めます。");
    return last->key;
  }
  void farEavesToCorners() {
    for (const FarEave& far : farEaves) {
      const auto held = std::any_of(pieces.begin(), pieces.end(), [&](const Piece& p) {
        return p.role == "eave_beam" && p.hardware.empty() && p.key != far.key && p.attributes.count("eave_to_verge") &&
               (p.from.Distance(far.to) < 1 || p.to.Distance(far.to) < 1);
      });
      const auto own = std::find_if(pieces.begin(), pieces.end(), [&](const Piece& p) { return p.key == far.key && p.hardware.empty(); });
      if (held && own != pieces.end()) {
        (own->from.Distance(far.from) < 1 ? own->from : own->to) = far.to;
        own->attributes["eave_to_verge"] = "true";
      } else {
        warnings.push_back("屋根の軒が桁より先へ " + mm(far.from.Distance(far.to)) + " 続く所（桁の端 X " + mm(far.from.X()) + "・Y " + mm(far.from.Y()) +
                           "）は、桁を伸ばしていません（1,000 mm を超える持ち出し）。そこの垂木は軒の側に受けがありません。柱か桁を足します。");
      }
    }
    farEaves.clear();
  }

  // docs/362: the sills as runs along a grid line (the perimeter from corner to corner, an interior run as far as its
  // bays go on), cut at joints into pieces no longer than the stock (stock_length, the preset 4000 the other
  // members use: a usual market length, not a law value), each joint sill_joint_offset_mm (default 150) past a column, so no column stands on a
  // joint (it bears on one piece, docs/348). The anchor bolts as the MLIT manual 本編 p.122 (図3-41) sets them: on the
  // upper piece (上木) of each joint, 200 mm from it; 200 mm from both end columns of a first-storey bearing wall (its
  // braces); and no more than 2,700 mm apart; here also 200 mm from each end of a run, and never under a column.
  // The ends: a run ending on a sill that goes on (a T) stops at its face (突き付け); where two runs end together (an
  // L, the perimeter's corners) the one along X goes through to the outer face and the other stops at it; a free end
  // goes on half the sill's width, so the end column stands wholly on the sill, not on the grid line's half.
  struct SillRun {
    bool alongX;
    int line, a, b;
    std::string prefix;
  };
  // Lane floorfound (D-12, docs/453 §4.2): where an entrance door (玄関ドア: a door of the first storey in an outer wall, its
  // bottom at the floor level or lower; in an inner wall, its bottom under the FL) on a sill run opens onto an earth floor (土間, inputs.earth_floors: the earth floor's
  // side on that run's line, the door's middle within it), the sill is cut over the door's width (土台を切る), so no sill
  // runs under the 土間's threshold. The pieces either side end at the door's edges (the door posts stand on them,
  // attribute entrance_cut), each end held by an anchor bolt 200 mm in (from the middle of the door's column: fitBolts); the foundation made from these sills lowers its
  // stem there to the earth floor's top (ConstructionFoundation.cpp). Along the run's own coordinate (x along X, y
  // along Y), the door's [from, to].
  json entranceNotes = json::array();
  std::vector<std::pair<double, double>> entranceGaps(const SillRun& r) {
    std::vector<std::pair<double, double>> out;
    const auto earth = earthFloors();
    if (earth.empty()) return out;
    const double line = r.alongX ? y(r.line) : x(r.line);
    const double lo = r.alongX ? x(r.a) : y(r.a), hi = r.alongX ? x(r.b) : y(r.b);
    // an outer wall's door (a run on the outline), or an inner wall's door standing on the earth floor's level (its bottom
    // under the FL): an inner door at the FL (into a room off the 土間) keeps its sill (the raised floor's edge is on it)
    const bool outer = r.prefix.rfind("sill/inner/", 0) != 0;
    for (const Opening& o : openings) {
      if (o.storey != 1 || !isDoor(o)) continue;
      if (!outer && o.innerBottom > height("first_fl") - 50) continue;
      if (std::abs(r.alongX ? o.along.Y() : o.along.X()) > 1e-3) continue;  // not along this run
      const double across = r.alongX ? o.center.Y() : o.center.X(), at = r.alongX ? o.center.X() : o.center.Y();
      if (std::abs(across - line) > 200 || at < lo || at > hi) continue;
      for (const Rect& e : earth) {
        const bool onSide = r.alongX ? (e.y0 == r.line || e.y1 == r.line) : (e.x0 == r.line || e.x1 == r.line);
        const double e0 = r.alongX ? x(e.x0) : y(e.y0), e1 = r.alongX ? x(e.x1) : y(e.y1);
        if (!onSide || at < e0 - 1 || at > e1 + 1) continue;
        double g0 = at - o.width / 2, g1 = at + o.width / 2;
        // a column standing over the door's edge (a grid column the door's edge runs into: it stays as the door's side
        // column, G-6) keeps the sill under it: the cut stops at its face
        for (const Piece& c : pieces) {
          if (!c.hardware.empty() || (c.role != "column" && c.role != "through_column")) continue;
          if (std::abs((r.alongX ? c.from.Y() : c.from.X()) - line) > 1 || std::abs(c.from.Z() - height("sill_top")) > 1) continue;
          const double cc = r.alongX ? c.from.X() : c.from.Y(), h = c.section.width / 2;
          if (cc - h < g0 + 1 && cc + h > g0) g0 = cc + h;
          if (cc - h < g1 && cc + h > g1 - 1) g1 = cc - h;
        }
        if (g1 - g0 < 300) break;
        out.push_back({g0, g1});
        entranceNotes.push_back({{"run", r.prefix},
                                 {"host", o.host},
                                 {"opening", o.index},
                                 {"from", std::round(g0)},
                                 {"to", std::round(g1)},
                                 {"text", "玄関の戸（幅 " + keyNumber(std::round(o.width)) + "）の下で土台を切りました。基礎はそこで土間の高さまで下げます（基礎を作り直します）"}});
        break;
      }
    }
    return out;
  }
  void sillRuns(const std::vector<SillRun>& given) {
    // docs/370 (A1-14): where two sills cross (each passing through the other's grid point), the one along X runs
    // through and the one along Y is cut there and butts against it, as at a T: two sills passing through each
    // other overlapped, and the post on the crossing stood on both (its support "ambiguous", example F's X9/Y5).
    std::vector<SillRun> runs;
    for (const SillRun& r : given) {
      std::vector<int> cuts;
      if (!r.alongX)
        for (int k = r.a + 1; k < r.b; ++k)
          for (const SillRun& o : given)
            if (o.alongX && o.line == k && r.line > o.a && r.line < o.b) {
              cuts.push_back(k);
              break;
            }
      if (cuts.empty()) {
        runs.push_back(r);
        continue;
      }
      // The pieces keep the run's prefix with their own bays (an interior run's prefix ends in its bays).
      const std::string stem = r.prefix.rfind("sill/inner/", 0) == 0 ? r.prefix.substr(0, r.prefix.rfind('/') + 1)
                                                                     : r.prefix + "/";
      int start = r.a;
      cuts.push_back(r.b);
      for (const int k : cuts) {
        runs.push_back({r.alongX, r.line, start, k, stem + std::to_string(start) + "-" + std::to_string(k)});
        start = k;
      }
    }
    const double offset = num(inputs, "sill_joint_offset_mm", 150.0);
    need(offset >= 0 && offset <= 600, "sill_joint_offset_mm must be 0..600");
    std::set<std::tuple<bool, int, int>> braced;  // first-storey brace bays: along X?, line, first index
    for (const auto& brace : inputs.value("braces", json::array())) {
      if (integer(brace, "storey", 1, 1, storeys) != 1) continue;
      const json f = brace.at("from"), t = brace.at("to");
      const int i = f[0], j = f[1], u = t[0], v = t[1];
      const bool alongX = j == v;
      const int line = alongX ? j : i, lo = alongX ? std::min(i, u) : std::min(j, v), hi = alongX ? std::max(i, u) : std::max(j, v);
      for (int k = lo; k < hi; ++k) braced.insert({alongX, line, k});
    }
    const double z = height("sill_top"), half = section("sill").width / 2;
    // How far each end goes past its grid point: +half (through / free), -half (stops at the face of a sill there).
    const auto endBeyond = [&](const SillRun& r, int k) {
      const int i = r.alongX ? k : r.line, j = r.alongX ? r.line : k;
      bool passes = false, ends = false;
      for (const SillRun& o : runs) {
        if (o.alongX == r.alongX) continue;
        const int along = o.alongX ? i : j, across = o.alongX ? j : i;
        if (across != o.line || along < o.a || along > o.b) continue;
        if (along > o.a && along < o.b) passes = true;
        else ends = true;
      }
      if (passes) return -half;
      if (ends) return r.alongX ? half : -half;
      return half;
    };
    // Lane sheetfix1 (A-5): the 人通口 of the foundation plans in the model (a foundation follows its frame, so a frame made again
    // finds them), in the grid's plan: a bolt whose place no rule fixes keeps out of them.
    struct Opening { gp_Pnt at; gp_Dir along; double half; };
    std::vector<Opening> passages, noJoint;  // noJoint, lane examplefix2: where no sill is joined (and no joint's bolt stands)
    for (const auto& o : modeler.document().objects()) {
      const auto stored = o.attributes.find("foundation_plan");
      if (stored == o.attributes.end()) continue;
      const json manifest = json::parse(stored->second, nullptr, false);
      if (!manifest.is_object()) continue;
      const json rows = doc::foundationPassageRows(manifest);
      for (const auto& p : rows) {
        if (!p.is_object() || !p.contains("at") || !p.contains("along")) continue;
        const gp_Trsf toGrid = gridWorld.Inverted();
        passages.push_back({gp_Pnt(p["at"][0].get<double>(), p["at"][1].get<double>(), 0).Transformed(toGrid),
                            gp_Dir(p["along"][0].get<double>(), p["along"][1].get<double>(), 0).Transformed(toGrid), p.value("width", 600.0) / 2 + 50});
        // The place the foundation would have put it but for a sill's joint there (ConstructionFoundation.cpp autoPassages).
        Opening kept = passages.back();
        if (const json j = p.value("sill_joint", json()); j.is_object() && j.contains("passage") && j.at("passage").is_array() && j.at("passage").size() == 2)
          kept.at = gp_Pnt(j["passage"][0].get<double>(), j["passage"][1].get<double>(), 0).Transformed(toGrid);
        noJoint.push_back(kept);
      }
    }
    std::vector<std::string> shortSills;  // lane housefix1
    for (const SillRun& r : runs) {
      const auto pos = [&](int k) { return r.alongX ? x(k) : y(k); };
      const auto point = [&](double t) { return r.alongX ? gp_Pnt(t, y(r.line), z) : gp_Pnt(x(r.line), t, z); };
      std::vector<double> columns;
      for (int k = r.a; k <= r.b; ++k) columns.push_back(pos(k));
      const double first = columns.front(), last = columns.back();
      const double from = first - endBeyond(r, r.a), to = last + endBeyond(r, r.b);
      std::vector<double> joints;
      const auto gaps = entranceGaps(r);  // lane floorfound (D-12), below
      // Lane examplefix2: a joint at `at` (or its bolt, 200 on) in a 人通口, or where one is to go.
      const auto inPassage = [&](double at) {
        return std::any_of(noJoint.begin(), noJoint.end(), [&](const Opening& p) {
          if (std::abs(r.alongX ? p.along.X() : p.along.Y()) < 0.99 || std::abs(r.alongX ? p.at.Y() - y(r.line) : p.at.X() - x(r.line)) > 100) return false;
          const double c = r.alongX ? p.at.X() : p.at.Y(), bolt = at + 200 <= last ? at + 200 : at - 200;
          return std::abs(at - c) < p.half + 50 - 1e-6 || std::abs(bolt - c) < p.half - 1e-6;
        });
      };
      // The next best then: a bay with no brace first.
      const auto bracedBay = [&](std::size_t k) { return braced.count({r.alongX, r.line, r.a + static_cast<int>(k)}) > 0; };
      for (double start = from; to - start > stock + 1e-6;) {
        double joint = -1;
        for (std::size_t k = 1; k + 1 < columns.size(); ++k) {
          const double at = columns[k] + offset;
          if (columns[k] > start + 1e-6 && at - start <= stock + 1e-6 && at < columns[k + 1] - 1e-6) joint = std::max(joint, at);
        }
        if (joint >= 0 && inPassage(joint)) {
          double other = -1;
          for (const bool clearBay : {true, false})
            for (std::size_t k = 1; other < 0 && k + 1 < columns.size(); ++k) {
              const std::size_t n = columns.size() - 1 - k;  // the farthest first
              const double at = columns[n] + offset;
              if (columns[n] > start + 1e-6 && at - start <= stock + 1e-6 && at < columns[n + 1] - 1e-6 && !inPassage(at) &&
                  !(clearBay && bracedBay(n)) && at - start >= shortestPiece() - 1e-6)
                other = at;
            }
          if (other >= 0) joint = other;
        }
        if (joint < 0) joint = start + stock;  // a bay longer than the stock: the joint inside it
        joints.push_back(joint);
        start = joint;
      }
      // Lane housefix1 (houses2 §6 の 12): with a short piece left (例題J 298 mm at the run's end), the joints chosen again, each
      // part of the run between its ends and its entrance doors by itself, in the same number of pieces.
      {
        std::vector<std::pair<double, double>> parts{{from, to}};
        for (const auto& [g0, g1] : gaps)
          for (std::size_t k = 0; k < parts.size(); ++k) {
            const auto [a, b] = parts[k];
            if (g1 <= a || g0 >= b) continue;
            parts[k] = {a, std::max(a, g0)};
            parts.insert(parts.begin() + static_cast<std::ptrdiff_t>(k) + 1, {std::min(b, g1), b});
            break;
          }
        std::vector<double> places, chosen;
        bool again = false;
        for (std::size_t k = 0; k + 1 < columns.size(); ++k)
          if (columns[k] + offset < columns[k + 1] - 1e-6 && !inPassage(columns[k] + offset)) places.push_back(columns[k] + offset);
        for (const auto& [a, b] : parts) {
          std::vector<double> now;
          for (const double j : joints)
            if (j > a + 1e-6 && j < b - 1e-6) now.push_back(j);
          if (shortPiece(a, b, now)) {
            again = true;
            if (b - a <= stock + 1e-6) {
              now.clear();  // (between a door and the run's end: one timber)
            } else {
              std::vector<double> even;
              for (std::size_t count = static_cast<std::size_t>(std::ceil((b - a) / stock - 1e-9)); even.empty() && count <= now.size() + 1; ++count)
                even = evenJoints(a, b, places, stock, count);
              if (!even.empty()) now = std::move(even);
            }
            if (shortPiece(a, b, now)) shortSills.push_back(r.prefix);
          }
          chosen.insert(chosen.end(), now.begin(), now.end());
        }
        if (again) joints = std::move(chosen);  // (else as they were, a joint in a door's width too: the pieces keep their keys)
      }
      std::vector<double> cuts{from};
      cuts.insert(cuts.end(), joints.begin(), joints.end());
      cuts.push_back(to);
      // Lane floorfound (D-12): the sill is cut at an entrance door (玄関): the door's width, where it opens onto an earth floor.
      const auto inGap = [&](double t, double margin) {
        for (const auto& [g0, g1] : gaps)
          if (t > g0 - margin && t < g1 + margin) return true;
        return false;
      };
      for (std::size_t n = 0; n + 1 < cuts.size(); ++n) {
        std::vector<std::pair<double, double>> parts{{cuts[n], cuts[n + 1]}};
        for (const auto& [g0, g1] : gaps) {
          std::vector<std::pair<double, double>> left;
          for (const auto& [a, b] : parts) {
            if (g1 <= a || g0 >= b) { left.push_back({a, b}); continue; }
            if (g0 > a + 1) left.push_back({a, g0});
            if (g1 < b - 1) left.push_back({g1, b});
          }
          parts = std::move(left);
        }
        for (std::size_t k = 0; k < parts.size(); ++k) {
          const std::string key = r.prefix + "/" + std::to_string(n) + (k == 0 ? std::string() : "/entrance/" + std::to_string(k));
          const std::size_t made = pieces.size();
          member("sill", key, point(parts[k].first), point(parts[k].second), "sill_top", "sill_top", "基礎・土台");
          // Lane bugfix1 (review 4): a piece between two doors on one line is both a door's "start" and the next one's
          // "end"; entrance_cut keeps one word (read by plans made before), so the piece ending at a door also tells the
          // door's width after its end (entrance_gap_after, mm): the foundation takes each door's gap from it, not by
          // pairing pieces.
          for (const auto& [g0, g1] : gaps) {
            char width[32];
            std::snprintf(width, sizeof width, "%.1f", g1 - g0);
            if (std::abs(parts[k].second - g0) < 1) {
              pieces[made].attributes["entrance_cut"] = "end";
              pieces[made].attributes["entrance_gap_after"] = width;
            }
            if (std::abs(parts[k].first - g1) < 1) {
              pieces[made].attributes["entrance_cut"] = "start";
              pieces[made].attributes["entrance_gap_before"] = width;
            }
          }
        }
      }
      for (std::size_t n = 0; n < joints.size(); ++n)
        if (!inGap(joints[n], 0)) hardware("joint", r.prefix + "/joint/" + std::to_string(n), point(joints[n]), "sill_top", "基礎・土台");
      // The bolts.
      std::vector<double> bolts{first + 200, last - 200};
      for (const auto& [g0, g1] : gaps) bolts.push_back(g0 - 200), bolts.push_back(g1 + 200);  // the cut ends: 端部 (fitBolts)
      for (const double j : joints) bolts.push_back(j + 200 <= last ? j + 200 : j - 200);  // the later piece is the 上木
      for (int k = r.a; k < r.b; ++k)
        if (braced.count({r.alongX, r.line, k})) {
          bolts.push_back(pos(k) + 200);
          bolts.push_back(pos(k + 1) - 200);
        }
      const auto clearOfColumns = [&](double t, double lo, double hi) {
        for (const double c : columns)
          if (std::abs(t - c) < 120) {
            const double away = t < c ? c - 200 : c + 200;
            const double other = t < c ? c + 200 : c - 200;
            t = away > lo && away < hi ? away : other > lo && other < hi ? other : t;
          }
        return t;
      };
      const auto clearOfPassages = [&](double t, double lo, double hi) {
        for (const Opening& p : passages) {
          if (std::abs(r.alongX ? p.along.X() : p.along.Y()) < 0.99 || std::abs((r.alongX ? p.at.Y() - y(r.line) : p.at.X() - x(r.line))) > 100) continue;
          const double c = r.alongX ? p.at.X() : p.at.Y();
          if (std::abs(t - c) >= p.half - 1e-6) continue;
          double best = t, move = 1e300;
          for (const double side : {c - p.half, c + p.half}) {
            const double to = clearOfColumns(side, lo, hi);
            if (to <= lo + 100 || to >= hi - 100 || std::abs(to - c) < p.half - 1e-6) continue;
            // (the gaps either side stay within the 2,700 when they can: else the loop puts another bolt in)
            const double cost = std::abs(to - t) + (std::max(to - lo, hi - to) > 2700 ? 1e4 : 0);
            if (cost < move) move = cost, best = to;
          }
          return best;
        }
        return t;
      };
      std::sort(bolts.begin(), bolts.end());
      std::vector<double> kept;
      for (const double t : bolts)
        if (t >= first - 1e-6 && t <= last + 1e-6 && (kept.empty() || t - kept.back() > 100)) kept.push_back(t);
      std::vector<double> middles;
      for (bool more = true; more;) {
        more = false;
        for (std::size_t n = 0; n + 1 < kept.size(); ++n)
          if (kept[n + 1] - kept[n] > 2700 + 1e-6) {
            const double between = clearOfPassages(clearOfColumns((kept[n] + kept[n + 1]) / 2, kept[n], kept[n + 1]), kept[n], kept[n + 1]);
            middles.push_back(between);
            kept.insert(kept.begin() + static_cast<long>(n) + 1, between);
            more = true;
            break;
          }
      }
      kept.erase(std::remove_if(kept.begin(), kept.end(), [&](double t) { return inGap(t, 100); }), kept.end());
      for (std::size_t n = 0; n < kept.size(); ++n)
        hardware("anchor_bolt", r.prefix + "/bolt/" + std::to_string(n), point(kept[n]), "sill_top", "基礎・土台");
      // What fitBolts looks at again when every column stands.
      const auto is = [](double a, double b) { return std::abs(a - b) < 1e-6; };
      std::vector<std::pair<double, double>> closed;
      for (const Opening& p : passages)
        if (std::abs(r.alongX ? p.along.X() : p.along.Y()) >= 0.99 && std::abs(r.alongX ? p.at.Y() - y(r.line) : p.at.X() - x(r.line)) <= 100) {
          const double c = r.alongX ? p.at.X() : p.at.Y();
          closed.push_back({c - p.half, c + p.half});
        }
      for (const double j : joints) closed.push_back({j - 100, j + 100});
      for (std::size_t n = 0; n < kept.size(); ++n) {
        BoltPlace b{r.prefix + "/bolt/" + std::to_string(n), r.alongX, r.alongX ? y(r.line) : x(r.line), 0, 0, 0, 0, closed};
        for (const auto& [g0, g1] : gaps) {
          if (is(kept[n], g0 - 200)) b.way = -1, b.cut = g0;
          if (is(kept[n], g1 + 200)) b.way = 1, b.cut = g1;
        }
        if (!b.way && (n == 0 || n + 1 == kept.size() || std::none_of(middles.begin(), middles.end(), [&](double t) { return is(t, kept[n]); }))) continue;
        b.lo = n ? kept[n - 1] : from, b.hi = n + 1 < kept.size() ? kept[n + 1] : to;
        boltPlaces.push_back(std::move(b));
      }
    }
    if (!shortSills.empty())
      warnings.push_back("要確認：土台 " + std::to_string(shortSills.size()) + " 通りに、" + keyNumber(shortestPiece()) +
                         " mm より短い材が残ります（柱の位置と定尺 " + keyNumber(stock) + " mm の中で、ほかに継ぐ所がありません）。継ぐ位置か材の長さを決めます。");
  }
  // docs/406 その 30 (the owner: 200 mm from a column is from its middle on every sheet): the bolts at an entrance door's cut
  // ends and the ones put in between, once the door's and the windows' own columns stand (openingFraming, after the sills).
  // At a cut end: 200 from the middle of the column beside the door, and past the next column when that one stands there;
  // with no column at the cut it stays 200 from the cut. One in between that a column came to stand over goes 200 beside it.
  struct BoltPlace {
    std::string key;
    bool alongX;
    double line;
    int way;  // an entrance's cut end: the way the sill goes on from it; 0: one between two others
    double cut, lo, hi;
    std::vector<std::pair<double, double>> closed;  // the 人通口 on the line, and 100 either side of a joint
  };
  std::vector<BoltPlace> boltPlaces;
  void fitBolts() {
    const double z = height("sill_top");
    for (const BoltPlace& b : boltPlaces) {
      const auto bolt = std::find_if(pieces.begin(), pieces.end(), [&](const Piece& p) { return p.key == b.key; });
      if (bolt == pieces.end()) continue;
      std::vector<std::pair<double, double>> columns;  // middle, half
      for (const Piece& c : pieces) {
        if (!c.hardware.empty() || (c.role != "column" && c.role != "through_column")) continue;
        if (std::abs((b.alongX ? c.from.Y() : c.from.X()) - b.line) > 30 || std::abs(std::min(c.from.Z(), c.to.Z()) - z) > 1) continue;
        columns.push_back({b.alongX ? c.from.X() : c.from.Y(), c.section.width / 2});
      }
      const auto under = [&](double t) {
        return std::find_if(columns.begin(), columns.end(), [&](const auto& c) { return std::abs(c.first - t) < 120; });
      };
      const auto shut = [&](double t) {
        return std::any_of(b.closed.begin(), b.closed.end(), [&](const auto& p) { return t > p.first + 1e-6 && t < p.second - 1e-6; });
      };
      const double was = b.alongX ? bolt->from.X() : bolt->from.Y();
      double t = was;
      if (b.way) {
        double nearest = 100;
        for (const auto& [c, half] : columns)
          if (const double past = (c - b.cut) * b.way - half; past > -5 && past < nearest) nearest = past, t = c + b.way * 200;
        for (auto c = under(t); c != columns.end() && std::abs(t - was) < 600; c = under(t)) t = c->first + b.way * 200;
      } else if (const auto c = under(t); c != columns.end()) {
        for (const double to : {c->first + (t < c->first ? -200 : 200), c->first + (t < c->first ? 200 : -200)}) {
          if (under(to) != columns.end() || to < b.lo + 100 || to > b.hi - 100 || to - b.lo > 2700 || b.hi - to > 2700) continue;
          if (shut(to)) continue;
          t = to;
          break;
        }
      }
      if (std::abs(t - was) < 1e-6 || t < b.lo + 100 || t > b.hi - 100 || shut(t)) continue;  // (no room: as it was)
      const gp_Pnt at = b.alongX ? gp_Pnt(t, b.line, z) : gp_Pnt(b.line, t, z);
      bolt->from = bolt->to = at;
    }
  }
  // Interior sills: explicit grid runs, and (when asked) the runs under first-storey braces
  // on interior grid lines, so a bearing wall inside the house sits on a sill (and a
  // foundation can follow it). Each bay is one member, like the perimeter ring.
  // Lane doma (docs/428 P0'): inputs.earth_floors:[{x:[i0,i1],y:[j0,j1]}] (first storey, grid indices): an earth floor
  // (土間: a 玄関's). No floor framing inside it (girders, joists, boards, floor posts: cut like a floor opening, with
  // no boundary girder), and a sill on each of its sides inside the plan, so the foundation made from the sills has a
  // stem all round it (the stems hold the earth floor's concrete; the raised floor beside it rests on the sill).
  std::vector<Rect> earthFloors() const {
    std::vector<Rect> out;
    const auto requested = inputs.value("earth_floors", json::array());
    need(requested.is_array() && requested.size() <= 50, "earth_floors needs at most 50 rectangles");
    for (const auto& entry : requested) {
      const Rect rect = rectangle(entry, nx, ny);
      need(full.covers(rect), "An earth floor is outside the first storey");
      for (const Rect& other : out)
        need(std::max(rect.x0, other.x0) >= std::min(rect.x1, other.x1) ||
                 std::max(rect.y0, other.y0) >= std::min(rect.y1, other.y1),
             "Earth floors must not overlap");
      out.push_back(rect);
    }
    return out;
  }
  // Lane floorfound (D-24, docs/453 §4.2): the first storey's bathrooms (ユニットバス: it stands on its own legs on the
  // foundation's concrete, under the floor's level). No floor framing inside (girders, joists, boards, floor posts: cut
  // as an earth floor's, no boundary girder), and a sill on each of its sides inside the plan (the foundation's stems
  // stand round it, as a bathroom's foundation is made). inputs.bath_floors: absent or "auto" (the default): the rooms
  // of the first storey whose name or use says 浴室・ユニットバス・風呂・バスルーム, when their outline lies on the grid
  // (an outline off it is told, not used); a list [{x:[i0,i1], y:[j0,j1]}] (grid indices) as given; false or []: none.
  struct BathFloor {
    Rect area;
    std::string room, name;
  };
  mutable std::optional<std::vector<BathFloor>> bathCache;
  // Lane refbuild3 (docs/lanes/refbuild3.md): inputs.low_floors:[{x:[i0,i1], y:[j0,j1], room, drop, inset?, support_z?}] (first
  // storey, grid indices): a room whose timber floor is `drop` mm under the storey's. The storey's own floor framing is
  // cut there as for an earth floor, a sill on each side of the room, and inside it stands a floor of its own: 大引 on
  // 床束 (one at each end, by the stem: no joint to the sills), 根太レス board on them. `inset`: from the grid line to
  // that floor's edge (the stem's half width). `support_z`: the concrete under it, when the foundation is known: a floor
  // that would reach it is refused. One room may be several rectangles: no sill between them.
  struct LowFloor {
    Rect area;
    std::string room;
    double drop = 0, inset = 75;
    std::optional<double> support;
  };
  std::vector<LowFloor> lowFloors() const {
    std::vector<LowFloor> out;
    const auto requested = inputs.value("low_floors", json::array());
    need(requested.is_array() && requested.size() <= 50, "low_floors needs at most 50 rectangles");
    const auto meets = [](const Rect& a, const Rect& b) {
      return std::max(a.x0, b.x0) < std::min(a.x1, b.x1) && std::max(a.y0, b.y0) < std::min(a.y1, b.y1);
    };
    for (const auto& entry : requested) {
      if (entry.is_object() && integer(entry, "storey", 1, 1, 2) == 2) continue;  // lane upperfloor1: upperLowFloors()
      LowFloor f;
      f.area = rectangle(entry, nx, ny);
      need(entry.is_object() && entry.contains("drop") && entry.at("drop").is_number(), "low_floors needs a drop (mm)");
      f.room = entry.value("room", std::string());
      f.drop = entry.at("drop").get<double>();
      f.inset = num(entry, "inset", 75.0);
      need(f.drop > 0 && f.drop <= 1500, "low_floors: drop must be 0-1500 mm");
      need(f.inset >= 0 && f.inset <= 300, "low_floors: inset must be 0-300 mm");
      if (entry.contains("support_z") && entry.at("support_z").is_number()) f.support = entry.at("support_z").get<double>();
      need(full.covers(f.area), "A low floor is outside the first storey");
      for (const Rect& e : earthFloors()) need(!meets(f.area, e), "A low floor must not overlap an earth floor");
      for (const LowFloor& other : out) need(!meets(f.area, other.area), "Low floors must not overlap");
      out.push_back(std::move(f));
    }
    return out;
  }
  // Is the cell a part of that room's low floor?
  static bool lowCell(const std::vector<LowFloor>& all, const std::string& room, int i, int j) {
    return std::any_of(all.begin(), all.end(), [&](const LowFloor& f) {
      return f.room == room && i >= f.area.x0 && i < f.area.x1 && j >= f.area.y0 && j < f.area.y1;
    });
  }
  json lowNotes = json::array();
  // Lane upperfloor1 (docs/lanes/upperfloor1.md): low_floors with storey 2: {storey: 2, x, y, room, drop, method}. How the
  // floor of an upper room is let down is a person's choice (method), never taken by itself:
  //   "beams"  the floor beams inside the room are the ones the storey would have there, `drop` lower; the beams on the room's
  //            outline (the 胴差, and beams added where none ran) stay, and the lower ones frame into their sides;
  //   "hung"   no beam inside: joists between the beams of the outline, on 受け材 at those beams' sides;
  //   "layers" the beams stay as they are, what lies on them gets thinner (joists left out, or the finish alone).
  struct UpperLow {
    Rect area;
    std::string room, method;
    double drop = 0;
  };
  const std::vector<UpperLow>& upperLowFloors() const {
    if (upperLowCache) return *upperLowCache;
    std::vector<UpperLow> out;
    for (const auto& entry : inputs.value("low_floors", json::array())) {
      if (!entry.is_object() || integer(entry, "storey", 1, 1, 2) != 2) continue;
      need(storeys == 2, "この架構には 2 階がないので、2 階の床は下げられません");
      UpperLow f;
      f.area = rectangle(entry, nx, ny);
      need(entry.contains("drop") && entry.at("drop").is_number(), "low_floors needs a drop (mm)");
      f.room = entry.value("room", std::string());
      f.drop = entry.at("drop").get<double>();
      f.method = entry.value("method", std::string());
      need(f.method == "beams" || f.method == "hung" || f.method == "layers",
           "low_floors: 2 階の床は、下げ方（method: beams 梁を下げる / hung 梁の間に落とし込む / layers 床の層を薄くする）を人が選びます");
      need(f.drop > 0 && f.drop <= 1000, "2 階の床を下げる寸法は 1000 mm までです");
      need(upper.covers(f.area), "下げる床の範囲が、2 階の床の外に出ています");
      for (const auto& z : inputs.value("floor_zones", json::array())) {
        if (integer(z, "storey", 1, 1, 2) != 2) continue;
        const Rect r = rectangle(z, nx, ny);
        need(std::max(f.area.x0, r.x0) >= std::min(f.area.x1, r.x1) || std::max(f.area.y0, r.y0) >= std::min(f.area.y1, r.y1),
             "下げる床の範囲に、床の組み方を変えた区域（floor_zones）が重なっています。どちらか一方にします");
      }
      for (const UpperLow& other : out)
        need(std::max(f.area.x0, other.area.x0) >= std::min(f.area.x1, other.area.x1) ||
                 std::max(f.area.y0, other.area.y0) >= std::min(f.area.y1, other.area.y1),
             "Low floors must not overlap");
      out.push_back(std::move(f));
    }
    // Lane lowerfix1: a room made a 吹抜け since (every bay of it in the floor's openings) has no floor to let down: told, not
    // refused. Open in part, it is refused where the holes are read.
    json holes = inputs.value("floor_openings", json::array());
    if (!holes.is_array()) holes = json::array();
    const auto open = [&](int i, int j) {
      return std::any_of(holes.begin(), holes.end(), [&](const json& e) {
        if (!e.is_object() || integer(e, "storey", 2, 1, storeys) != 2) return false;
        const Rect r = rectangle(e, nx, ny);
        return i >= r.x0 && i < r.x1 && j >= r.y0 && j < r.y1;
      });
    };
    std::map<std::string, bool> gone;
    for (const UpperLow& f : out) {
      bool& all = gone.emplace(f.room, true).first->second;
      for (int i = f.area.x0; i < f.area.x1 && all; ++i)
        for (int j = f.area.y0; j < f.area.y1 && all; ++j) all = open(i, j);
    }
    for (const auto& [room, all] : gone)
      if (all) {
        const auto* marker = modeler.document().find(room);
        const auto* note = marker ? std::get_if<TextNote>(&marker->recipe.base) : nullptr;
        upperLowOpened.push_back("2 階の床を下げた室" + (note ? "「" + note->text + "」" : std::string()) +
                                 "は、床が全部開口（吹抜け）になったので、下げた床組は作っていません。「元の高さに戻す」（restore_floor）で、床の高さと天井高の入力も戻します。");
      }
    out.erase(std::remove_if(out.begin(), out.end(), [&](const UpperLow& f) { return gone.at(f.room); }), out.end());
    upperLowCache = std::move(out);
    return *upperLowCache;
  }
  mutable std::optional<std::vector<UpperLow>> upperLowCache;
  mutable std::vector<std::string> upperLowOpened;  // lane lowerfix1
  bool upperLowCell(const std::string& room, int i, int j) const {
    const auto& all = upperLowFloors();
    return std::any_of(all.begin(), all.end(), [&](const UpperLow& f) {
      return f.room == room && i >= f.area.x0 && i < f.area.x1 && j >= f.area.y0 && j < f.area.y1;
    });
  }
  std::vector<UpperLow> upperLowRooms() const {  // one entry a room (its first rectangle)
    std::vector<UpperLow> out;
    for (const UpperLow& f : upperLowFloors())
      if (std::none_of(out.begin(), out.end(), [&](const UpperLow& o) { return o.room == f.room; })) out.push_back(f);
    return out;
  }
  // The parts of a level member along X or Y (0..1 of its length) inside that room: on a grid line, where the room is on both
  // sides of it (never on the room's outline); between two lines, in the room's cells.
  std::vector<std::pair<double, double>> insideUpperLow(const Piece& p, const std::string& room) const {
    std::vector<std::pair<double, double>> out;
    const double dx = p.to.X() - p.from.X(), dy = p.to.Y() - p.from.Y();
    const bool alongX = std::abs(dy) < 1e-6 && std::abs(dx) > 1e-6, alongY = std::abs(dx) < 1e-6 && std::abs(dy) > 1e-6;
    if (!alongX && !alongY) return out;
    const double across = alongX ? p.from.Y() : p.from.X();
    const int n = alongX ? ny : nx, bays = alongX ? nx : ny;
    const auto at = [&](int k) { return alongX ? y(k) : x(k); };
    const auto cell = [&](int k, int c) { return alongX ? upperLowCell(room, k, c) : upperLowCell(room, c, k); };
    int line = -1, between = -1;
    for (int k = 0; k <= n; ++k)
      if (std::abs(at(k) - across) < 1e-6) line = k;
    for (int k = 0; k < n && line < 0; ++k)
      if (across > at(k) && across < at(k + 1)) between = k;
    if (line < 0 && between < 0) return out;
    for (int k = 0; k < bays; ++k) {
      if (!(line >= 0 ? cell(k, line - 1) && cell(k, line) : cell(k, between))) continue;
      double a = alongX ? (x(k) - p.from.X()) / dx : (y(k) - p.from.Y()) / dy;
      double b = alongX ? (x(k + 1) - p.from.X()) / dx : (y(k + 1) - p.from.Y()) / dy;
      if (a > b) std::swap(a, b);
      a = std::clamp(a, 0.0, 1.0), b = std::clamp(b, 0.0, 1.0);
      if (b - a > 1e-9) out.emplace_back(a, b);
    }
    std::sort(out.begin(), out.end());
    std::vector<std::pair<double, double>> joined;
    for (const auto& s : out)
      if (!joined.empty() && s.first <= joined.back().second + 1e-9) joined.back().second = std::max(joined.back().second, s.second);
      else joined.push_back(s);
    return joined;
  }
  // On every side of a plan point is the room (a post standing in it, not on its outline nor in an outer wall).
  bool amidUpperLow(const std::string& room, const gp_Pnt& p) const {
    for (const double dx : {-1.0, 1.0})
      for (const double dy : {-1.0, 1.0}) {
        bool in = false;
        for (const UpperLow& f : upperLowFloors())
          in |= f.room == room && p.X() + dx > x(f.area.x0) && p.X() + dx < x(f.area.x1) && p.Y() + dy > y(f.area.y0) && p.Y() + dy < y(f.area.y1);
        if (!in) return false;
      }
    return true;
  }
  // Does this member give way to the room's lower floor? (With "layers" the beams stay.)
  static bool givesWay(const UpperLow& f, const Piece& p) {
    if (p.stage != "2階床組" || !p.hardware.empty()) return false;
    return f.method != "layers" || p.role == "joist";  // (a joistless floor: beams and boards stay, the finish gets thinner)
  }
  struct LowCut {  // what was there, to be made again lower
    UpperLow room;
    Piece piece;
    double from, to;
  };
  std::vector<LowCut> lowCuts;
  // Lane outerdefault1: how much further in than half its width the inner face of the outline's timber (土台・胴差) is on grid line
  // `line`, in its bay k: none off the outlines, nor with the timbers on their lines.
  double outlineInset(const char* role, const std::vector<const Region*>& outlines, bool alongX, int line, int k) const {
    if (!outerBeamsAtFaces()) return 0;
    const double a = alongX ? x(k) : y(k), b = alongX ? x(k + 1) : y(k + 1);
    return std::abs(outOf(outlines, alongX, line, a, b)) == 1 ? section(role).width / 2 - outlineHalf() : 0;
  }
  double rimInset(bool alongX, int line, int k) const { return outlineInset("rim_beam", {&upper, &full}, alongX, line, k); }
  void upperLowFraming() {
    const auto rooms = upperLowRooms();
    if (rooms.empty()) return;
    const std::string stage = "2階床組", ref = "second_fl";
    const double ply = sheathingThickness(), beamZ = supportTop(ref), half = section("rim_beam").width / 2;
    const bool joistless = std::abs(height(ref) - finish - ply - beamZ) < 1e-6 &&
                           inputs.value("second_floor_system", data.at("presets").at("entries").at("second_floor_system").at("value").get<std::string>()) == "joistless";
    const auto isBeam = [&](const Piece& p) {
      return p.hardware.empty() && p.stage == stage && (p.role == "floor_beam" || p.role == "rim_beam") && std::abs(p.from.Z() - p.to.Z()) < 1e-6;
    };
    for (const UpperLow& f : rooms) {
      std::vector<Rect> areas;
      for (const UpperLow& o : upperLowFloors())
        if (o.room == f.room) areas.push_back(o.area);
      const std::string prefix = "floor/low2/" + std::to_string(f.area.x0) + "/" + std::to_string(f.area.y0);
      // The beams the lower floor stops at, where none runs on the room's outline yet.
      int added = 0;
      if (f.method != "layers")
        for (const bool alongX : {true, false})
          for (int line = 0; line <= (alongX ? ny : nx); ++line)
            for (int k = 0; k < (alongX ? nx : ny); ++k) {
              const auto in = [&](int c) { return alongX ? upperLowCell(f.room, k, c) : upperLowCell(f.room, c, k); };
              if (in(line - 1) == in(line)) continue;
              const gp_Pnt a = alongX ? at(k, line, beamZ) : at(line, k, beamZ), b = alongX ? at(k + 1, line, beamZ) : at(line, k + 1, beamZ);
              const gp_Pnt mid((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2, beamZ);
              if (std::any_of(pieces.begin(), pieces.end(), [&](const Piece& p) {
                    return isBeam(p) && std::abs(p.from.Z() - beamZ) < 1e-6 && (alongX ? std::abs(p.from.Y() - p.to.Y()) < 1e-6 : std::abs(p.from.X() - p.to.X()) < 1e-6) &&
                           onSegment(p, mid);
                  }))
                continue;
              int last = k + 1;  // as far as the outline runs on with no beam
              for (; last < (alongX ? nx : ny); ++last) {
                const auto next = [&](int c) { return alongX ? upperLowCell(f.room, last, c) : upperLowCell(f.room, c, last); };
                if (next(line - 1) == next(line)) break;
                const gp_Pnt m2 = alongX ? gp_Pnt((x(last) + x(last + 1)) / 2, y(line), beamZ) : gp_Pnt(x(line), (y(last) + y(last + 1)) / 2, beamZ);
                if (std::any_of(pieces.begin(), pieces.end(), [&](const Piece& p) {
                      return isBeam(p) && std::abs(p.from.Z() - beamZ) < 1e-6 && (alongX ? std::abs(p.from.Y() - p.to.Y()) < 1e-6 : std::abs(p.from.X() - p.to.X()) < 1e-6) &&
                             onSegment(p, m2);
                    }))
                  break;
              }
              member("floor_beam", prefix + "/edge/" + (alongX ? "x/" : "y/") + std::to_string(line) + "/" + std::to_string(k), a,
                     alongX ? at(last, line, beamZ) : at(line, last, beamZ), ref, ref, stage);
              ++added;
            }
      const std::size_t edges = pieces.size();
      const auto edgeBeam = [&](const gp_Pnt& p, bool alongX) -> const Piece* {  // across the lower member's end
        const Piece* best = nullptr;
        for (std::size_t n = 0; n < edges; ++n) {
          const Piece& b = pieces[n];
          if (!isBeam(b) || b.attributes.count("low_floor") || std::abs(b.from.Z() - beamZ) > 1e-6 || !onSegment(b, p)) continue;
          if ((std::abs(b.from.Y() - b.to.Y()) < 1e-6) != alongX) continue;
          if (!best || b.section.depth > best->section.depth) best = &b;
        }
        return best;
      };
      const double boardTop = height(ref) - finish - f.drop;
      double sheetTop = boardTop;
      json shallow = json::array();
      int beams = 0, joists = 0;
      double lowest = boardTop - ply;
      if (f.method == "beams") {
        std::set<std::string> told;
        for (const LowCut& cut : lowCuts) {
          if (cut.room.room != f.room || cut.piece.role == "floor_sheathing") continue;
          Piece low = cut.piece;
          const gp_Vec axis(cut.piece.from, cut.piece.to);
          const double length = axis.Magnitude();
          double from = cut.from, to = cut.to;
          if (low.role == "joist") {  // up to the beams' faces
            const bool alongX = std::abs(axis.Y()) < 1e-6;
            const auto reach = [&](double t) {
              const gp_Pnt p = cut.piece.from.Translated(axis * t);
              for (int line = 0; line <= (alongX ? nx : ny); ++line)
                for (int k = 0; k < (alongX ? ny : nx); ++k)
                  if (std::abs((alongX ? x(line) - p.X() : y(line) - p.Y())) < 1 && (alongX ? p.Y() >= y(k) - 1e-6 && p.Y() <= y(k + 1) + 1e-6 : p.X() >= x(k) - 1e-6 && p.X() <= x(k + 1) + 1e-6))
                    if (const double in = rimInset(!alongX, line, k); in != 0) return half + in;
              return half;
            };
            const double start = reach(from) / length, end = reach(to) / length;
            from += start, to -= end;
          }
          if ((to - from) * length <= 50) continue;
          low.from = cut.piece.from.Translated(axis * from + gp_Vec(0, 0, -f.drop));
          low.to = cut.piece.from.Translated(axis * to + gp_Vec(0, 0, -f.drop));
          low.key = cut.piece.key + "/low/" + std::to_string(static_cast<int>(std::llround(cut.from * length)));
          if (const auto own = memberSection(low.role, low.key)) {
            low.section = *own;
            low.catalog = own->catalog;
            low.attributes["section_override"] = own->catalog;
          }
          low.plannedDepth = 0;
          const Piece made = low;
          add(std::move(low));
          lowest = std::min(lowest, made.from.Z() - made.section.depth);
          if (made.role == "joist") {
            ++joists;
            continue;
          }
          ++beams;
          hardware("beam_end_plate", made.key + "/fitting/start", made.from, ref, stage);
          hardware("beam_end_plate", made.key + "/fitting/end", made.to, ref, stage);
          const bool along = std::abs(made.from.Y() - made.to.Y()) < 1e-6;
          for (const gp_Pnt& end : {made.from, made.to})
            if (const Piece* edge = edgeBeam(gp_Pnt(end.X(), end.Y(), beamZ), !along); edge && f.drop + made.section.depth > edge->section.depth + 0.5)
              if (told.insert(edge->key + ">" + made.key).second)
                shallow.push_back({{"edge", edge->key}, {"low", made.key}, {"have", edge->section.depth}, {"need", f.drop + made.section.depth}});
        }
      } else if (f.method == "hung") {
        need(areas.size() == 1, "梁の間に落とし込む形は、四角い室だけです。室を線で分けるか、「梁を下げる」を選びます");
        int mains = 0;
        for (const LowCut& cut : lowCuts) {
          const auto grade = cut.piece.attributes.find("floor_beam_grade");
          if (cut.room.room == f.room && cut.piece.role == "floor_beam" && (grade == cut.piece.attributes.end() || grade->second != "小梁")) ++mains;
        }
        const Rect& r = f.area;
        // The joists take the place of a larger beam only over a small room (two modules: how far the drawn ones may run).
        const double across = std::min(x(r.x1) - x(r.x0), y(r.y1) - y(r.y0));
        need(mains == 0 || across <= 2 * module + 1, "この室の中を大きい床梁が " + std::to_string(mains) + " 本通っています。その梁をやめて根太だけで掛けられるのは、短い側が " +
                                                         keyNumber(2 * module) + " mm までの室です。「梁を下げる」を選ぶか、範囲を線で分けて下げます");
        const bool alongX = x(r.x1) - x(r.x0) <= y(r.y1) - y(r.y0);  // the joists' way: the shorter
        const auto joist = construction::section("TIMBER-45x105", patch), ledger = construction::section("TIMBER-45x60", patch);
        const double joistTop = boardTop - ply, ledgerTop = joistTop - joist.depth;
        double depth = 1e300;
        for (const int line : alongX ? std::vector<int>{r.x0, r.x1} : std::vector<int>{r.y0, r.y1})
          for (int k = alongX ? r.y0 : r.x0; k < (alongX ? r.y1 : r.x1); ++k) {
            const gp_Pnt mid = alongX ? gp_Pnt(x(line), (y(k) + y(k + 1)) / 2, beamZ) : gp_Pnt((x(k) + x(k + 1)) / 2, y(line), beamZ);
            const Piece* edge = edgeBeam(mid, !alongX);
            need(edge != nullptr, "落とし込んだ根太を受ける梁が、室の周りにありません");
            depth = std::min(depth, edge->section.depth);
          }
        need(ledgerTop - ledger.depth > beamZ - depth - 0.5,
             "落とし込んだ根太（45×105）と受け材（45×60）が、周りの梁（成 " + keyNumber(depth) + "）の下に出ます。下げる寸法は " +
                 keyNumber(std::max(0.0, std::floor(depth - joist.depth - ledger.depth))) + " mm まで、または周りの梁の成を大きくします");
        const double west = x(r.x0) + half + rimInset(false, r.x0, r.y0), east = x(r.x1) - half - rimInset(false, r.x1, r.y0);
        const double south = y(r.y0) + half + rimInset(true, r.y0, r.x0), north = y(r.y1) - half - rimInset(true, r.y1, r.x0);
        const double a0 = alongX ? west : south, a1 = alongX ? east : north;
        const double b0 = (alongX ? south : west) + joist.width / 2, b1 = (alongX ? north : east) - joist.width / 2;
        const int parts = std::max(1, static_cast<int>(std::ceil((b1 - b0) / (module / 3) - 1e-6)));
        const auto place = [&](double along, double across, double z) { return alongX ? gp_Pnt(along, across, z) : gp_Pnt(across, along, z); };
        for (int k = 0; k <= parts; ++k, ++joists) {
          const double b = b0 + (b1 - b0) * k / parts;
          member("joist", prefix + "/joist/" + std::to_string(k), place(a0, b, joistTop), place(a1, b, joistTop), ref, ref, stage, 1, joist);
        }
        for (int side = 0; side < 2; ++side) {
          const double a = side ? a1 - ledger.width / 2 : a0 + ledger.width / 2;
          member("joist", prefix + "/ledger/" + std::to_string(side), place(a, b0 - joist.width / 2, ledgerTop), place(a, b1 + joist.width / 2, ledgerTop), ref, ref, stage, 1, ledger);
          pieces.back().attributes["low_floor_part"] = "ledger";
        }
        lowest = ledgerTop - ledger.depth;
      } else {
        const double depth = section("joist").depth;
        const double least = joistless ? 0 : depth - ply, most = least + finish;
        need(f.drop >= least - 0.5 && f.drop <= most + 0.5,
             joistless ? (finish < 10 ? std::string("この 2 階の床は、梁の上に厚物合板 ") + keyNumber(ply) + " mm だけなので、薄くできる層がありません。"
                                      : "この 2 階の床で薄くできるのは、仕上げの " + keyNumber(finish) + " mm までです。") + "「梁を下げる」か「梁の間に落とし込む」を選びます"
                       : "この 2 階の床で薄くできるのは、根太（" + keyNumber(depth) + "）を厚物合板（" + keyNumber(ply) + "）に替える " + keyNumber(least) + " mm から " +
                             keyNumber(most) + " mm までです。それより下げるには「梁を下げる」か「梁の間に落とし込む」を選びます");
        sheetTop = beamZ + ply;
        lowest = beamZ;  // the beams themselves are where they were
      }
      // The boards, cell by cell, up to the faces of the beams round the room ("layers": on them).
      if (f.method != "layers" || !joistless) {
        const double in = f.method == "layers" ? section("joist").width / 2 : half;
        std::vector<BoardSide> sides;  // lane subfloor1: between the lowered beams the boards ended at the rim's face
        for (const Rect& r : areas)
          for (int i = r.x0; i < r.x1; ++i)
            for (int j = r.y0; j < r.y1; ++j) {
              const auto edge = [&](bool inside, bool alongX, int line, int k) { return inside ? 0 : in + (f.method == "layers" ? 0 : rimInset(alongX, line, k)); };
              const double a = x(i) + edge(upperLowCell(f.room, i - 1, j), false, i, j), b = x(i + 1) - edge(upperLowCell(f.room, i + 1, j), false, i + 1, j),
                           c = y(j) + edge(upperLowCell(f.room, i, j - 1), true, j, i), d = y(j + 1) - edge(upperLowCell(f.room, i, j + 1), true, j + 1, i);
              if (b - a < 1 || d - c < 1) continue;
              if (f.method == "beams" && !joistless) continue;  // the joists carry the storey's own way of boarding
              geom::Section s;
              s.width = b - a;
              s.depth = ply;
              member("floor_sheathing", "floor/low2/ply/" + std::to_string(i) + "/" + std::to_string(j), gp_Pnt((a + b) / 2, c, sheetTop),
                     gp_Pnt((a + b) / 2, d, sheetTop), ref, ref, stage, 1, s);
              if (f.method != "beams") continue;
              if (!upperLowCell(f.room, i - 1, j)) sides.push_back({false, a, c, d, 1});
              if (!upperLowCell(f.room, i + 1, j)) sides.push_back({false, b, c, d, -1});
              if (!upperLowCell(f.room, i, j - 1)) sides.push_back({true, c, a, b, 1});
              if (!upperLowCell(f.room, i, j + 1)) sides.push_back({true, d, a, b, -1});
            }
        edgeLedgers(sides, sheetTop - ply, prefix, ref, stage);
      }
      for (std::size_t n = edges; n < pieces.size(); ++n) {
        pieces[n].attributes["low_floor"] = "true";
        if (!f.room.empty()) pieces[n].attributes["lowered_floor_room"] = f.room;
      }
      json rects = json::array();
      for (const Rect& r : areas) rects.push_back({{"x", {r.x0, r.x1}}, {"y", {r.y0, r.y1}}});
      lowNotes.push_back({{"storey", 2}, {"room", f.room}, {"method", f.method}, {"drop", f.drop}, {"areas", rects}, {"beams", beams}, {"joists", joists},
                          {"edge_beams_added", added}, {"lowest_z", lowest}, {"shallow_edges", shallow}});
      const std::string way = f.method == "beams"  ? "室の中の床梁 " + std::to_string(beams) + " 本を " + keyNumber(f.drop) + " mm 下げ、周りの梁の横に掛けました"
                              : f.method == "hung" ? "室の中の床梁をやめ、周りの梁の間に根太 " + std::to_string(joists) + " 本を受け材で落とし込みました（根太・受け材の断面は作図用。未照査）"
                                                   : std::string(joistless ? "梁と合板はそのままで、仕上げの厚さだけで下げる形です" : "梁はそのままで、根太をやめて厚物合板を梁に直に張りました");
      warnings.push_back("2 階の下げた床（FL−" + keyNumber(f.drop) + "）：" + way + "。" +
                         (added ? "室の外周で梁の無かった所に、梁を " + std::to_string(added) + " 本足しました（下の支えは未照査）。" : std::string()) +
                         "床の段差で水平構面が切れるので、床の固さは要確認です（未評価）。");
    }
  }
  // After every member is final: the posts over and under a lowered floor's beams go to them, and nothing of the storey's own
  // height may be left running through the room (a cantilever of a balcony).
  void followUpperLow() {
    const auto rooms = upperLowRooms();
    for (const auto& w : upperLowOpened) warnings.push_back(w);
    for (const UpperLow& f : rooms) {
      if (f.method == "layers") continue;
      for (const Piece& p : pieces) {
        if (!p.hardware.empty() || p.stage != "2階床組" || p.attributes.count("low_floor") || p.role == "floor_sheathing" || p.role == "joist" ||
            std::abs(p.from.Z() - p.to.Z()) > 1e-6 || p.from.Z() < supportTop("second_fl") - f.drop + 1)
          continue;
        need(insideUpperLow(p, f.room).empty(),
             "下げる室の中を、階の高さのままの梁（" + p.key + "）が通ります。バルコニー・跳ね出しを支える梁は下げられないので、その梁の無い範囲を線で分けるか、"
             "バルコニーを受け柱で支える形にしてから下げます");
      }
      // A lowered beam that comes partly over a 受け梁 under the outline's beam stops at its face (it cannot sit in both).
      for (Piece& p : pieces) {
        if (!p.hardware.empty() || p.role != "floor_beam" || !p.attributes.count("low_floor")) continue;
        const double top = p.from.Z(), bottom = top - p.section.depth;
        for (const bool start : {true, false}) {
          const gp_Pnt end = start ? p.from : p.to;
          gp_Vec in(end, start ? p.to : p.from);
          if (in.Magnitude() < 200) continue;
          in.Normalize();
          for (const Piece& s : pieces) {
            if (!s.hardware.empty() || !s.attributes.count("beam_support") || std::abs(s.from.Z() - s.to.Z()) > 1e-6 || !onSegment(s, end)) continue;
            const gp_Vec along(s.from, s.to);
            if (along.Magnitude() < 1 || std::abs(along.Normalized().Dot(in)) > 1e-3) continue;
            if (s.from.Z() <= bottom + 1 || s.from.Z() >= (top + bottom) / 2 || s.from.Z() - s.section.depth >= top) continue;
            const gp_Pnt face = end.Translated(in * (s.section.width / 2));
            (start ? p.from : p.to) = face;
            if (Piece* plate = pieceByKey(p.key + (start ? "/fitting/start" : "/fitting/end"))) {
              const gp_Vec by(end, face);
              plate->from.Translate(by), plate->to.Translate(by);
            }
            break;
          }
        }
      }
      int feet = 0, heads = 0, sides = 0, bare = 0;
      for (Piece& c : pieces) {
        if (!c.hardware.empty() || (c.stage != "1階軸組" && c.stage != "2階軸組")) continue;
        if (c.stage == "1階軸組" && lowBeamOverSide(f, c)) {
          ++sides;
          continue;
        }
        if (std::abs(c.from.X() - c.to.X()) > 1e-6 || std::abs(c.from.Y() - c.to.Y()) > 1e-6 || !amidUpperLow(f.room, c.from)) continue;
        double top = -1e300, underside = 1e300;
        for (const Piece& b : pieces) {
          if (!b.attributes.count("low_floor") || !b.hardware.empty() || b.stage != "2階床組" || b.role == "floor_sheathing" || !onSegment(b, c.from)) continue;
          top = std::max(top, b.from.Z());
          underside = std::min(underside, b.from.Z() - b.section.depth);
        }
        gp_Pnt &low = c.from.Z() <= c.to.Z() ? c.from : c.to, &high = c.from.Z() <= c.to.Z() ? c.to : c.from;
        if (c.stage == "2階軸組") {
          need(f.method != "hung" || c.role == "stud", "下げる室の中に 2 階の柱が立っています。梁の間に落とし込む形では受ける梁が無くなるので、「梁を下げる」を選びます");
          if (std::abs(low.Z() - supportTop("second_fl")) > 1 && std::abs(low.Z() - studFoot(2)) > 1) continue;
          low.SetZ(top > -1e299 ? top : low.Z() - f.drop);
          ++feet;
          if (Piece* plate = pieceByKey(c.key + "/foot")) plate->from.SetZ(low.Z()), plate->to.SetZ(low.Z());
        } else {
          // (a stud's is told, 納まらない所: a joist over it is not a beam)
          bare += f.method == "hung" && c.role != "stud" && underLowCut(f, c.from);
          if (underside > 1e299 || high.Z() <= underside + 1e-6 || underside < low.Z() + 100) continue;
          high.SetZ(underside);
          ++heads;
          headPlate(c, underside);
        }
      }
      need(bare == 0, "下げる室の下に 1 階の柱が立っています。梁の間に落とし込む形では、その上の梁をやめるので、柱 " + std::to_string(bare) +
                          " 本の頭に載る梁が無くなります。「梁を下げる」を選ぶか、壁の上を外して線で分けてから下げます");
      if (sides)
        warnings.push_back("下げた床の梁の端が載る、室の周りの 1 階の柱・間柱 " + std::to_string(sides) +
                           " 本の頭を、その梁の下端に合わせました（胴差と床梁の成が違う時と同じ決まり）。周りの梁はそこで下げた梁の横に掛かる形になるので、仕口と受け金物を決めます（要確認）。");
      if (feet || heads)
        warnings.push_back("下げた床の梁に合わせて、1 階の柱・間柱 " + std::to_string(heads) + " 本の頭と、2 階の柱・間柱 " + std::to_string(feet) + " 本の足を動かしました。");
    }
  }
  void headPlate(const Piece& c, double z) {
    Piece* plate = pieceByKey(c.key + "/head");
    if (!plate && c.key.size() > 2 && c.key.compare(c.key.size() - 2, 2, "/1") == 0) plate = pieceByKey(c.key.substr(0, c.key.size() - 2) + "/head");
    if (plate) plate->from.SetZ(z), plate->to.SetZ(z);
  }
  // Lane lowerfix1: was a beam taken out (a "hung" floor) over this plan point?
  bool underLowCut(const UpperLow& f, const gp_Pnt& p) const {
    return std::any_of(lowCuts.begin(), lowCuts.end(), [&](const LowCut& cut) {
      return cut.room.room == f.room && (cut.piece.role == "floor_beam" || cut.piece.role == "rim_beam") && onSegment(cut.piece, p);
    });
  }
  // Lane lowerfix1: a post of the first storey on the room's outline had its head at the storey's beams, and the end of a lowered
  // beam lay in it. The rule of every other post (followRimSection, followMemberSections): under the lowest beam over it. Only
  // while the two beams meet side by side: with the lowered beam all under the storey's, the post is what holds the storey's
  // beam up, and stays (納まらない所 tells it: upperFloorMisfits, lowered_floor_column).
  bool lowBeamOverSide(const UpperLow& f, Piece& c) {
    if ((c.role != "column" && c.role != "stud") || std::abs(c.from.X() - c.to.X()) > 1e-6 || std::abs(c.from.Y() - c.to.Y()) > 1e-6 || amidUpperLow(f.room, c.from))
      return false;
    gp_Pnt& head = c.to.Z() >= c.from.Z() ? c.to : c.from;
    const double foot = std::min(c.from.Z(), c.to.Z());
    double under = 1e300;
    for (const Piece& b : pieces) {
      const auto room = b.attributes.find("lowered_floor_room");
      if (!b.hardware.empty() || b.role != "floor_beam" || !b.attributes.count("low_floor") || room == b.attributes.end() || room->second != f.room) continue;
      const double dx = b.to.X() - b.from.X(), dy = b.to.Y() - b.from.Y(), length = std::hypot(dx, dy);
      if (length < 1) continue;
      const double wx = head.X() - b.from.X(), wy = head.Y() - b.from.Y(), along = (wx * dx + wy * dy) / length;
      if (along < -1 || along > length + 1 || std::abs(cross2(dx, dy, wx, wy)) / length > b.section.width / 2 + 1e-3) continue;
      if (b.from.Z() <= head.Z() + 1) return false;
      under = std::min(under, b.from.Z() - b.section.depth);
    }
    if (under > 1e299 || head.Z() <= under + 1e-6 || under < foot + 100) return false;
    head.SetZ(under);
    headPlate(c, under);
    return true;
  }
  void lowFraming() {
    upperLowFraming();  // lane upperfloor1
    const auto all = lowFloors();
    if (all.empty()) return;
    const std::string stage = "1階床組", ref = "first_fl";
    const double ply = sheathingThickness();
    const auto girder = section("floor_girder");
    const auto& entry = data.at("roles").at("entries").at("floor_post");
    const std::string postId = inputs.value("sections", json::object()).value("floor_post", entry.at("default_section").get<std::string>());
    for (std::size_t n = 0; n < all.size(); ++n) {
      const LowFloor& f = all[n];
      const Rect& r = f.area;
      const double boardTop = height(ref) - f.drop - finish, girderTop = boardTop - ply, bottom = girderTop - girder.depth;
      if (f.support)
        need(bottom > *f.support + 1.0,
             "下げた床の大引の下端が、下のコンクリートの上端より " + keyNumber(std::round(*f.support - bottom)) +
                 " mm 低くなります。床の下げ幅は " + keyNumber(std::floor(f.drop - (*f.support - bottom) - 1)) +
                 " mm より小さくするか、「基礎の底も掘り下げる」（lower_floor の dig）で耐圧盤・防湿コンクリートも下げます");
      const std::string key = "floor/low/" + std::to_string(r.x0) + "-" + std::to_string(r.x1) + "/" + std::to_string(r.y0) + "-" + std::to_string(r.y1);
      // A side that goes on into the same room's next rectangle has no stem: no inset there.
      const auto sideIn = [&](bool alongX, int line, int from, int to, int beyond) {
        for (int k = from; k < to; ++k)
          if (!(alongX ? lowCell(all, f.room, k, beyond) : lowCell(all, f.room, beyond, k))) return f.inset;
        (void)line;
        return 0.0;
      };
      const double x0 = x(r.x0) + sideIn(false, r.x0, r.y0, r.y1, r.x0 - 1), x1 = x(r.x1) - sideIn(false, r.x1, r.y0, r.y1, r.x1),
                   y0 = y(r.y0) + sideIn(true, r.y0, r.x0, r.x1, r.y0 - 1), y1 = y(r.y1) - sideIn(true, r.y1, r.x0, r.x1, r.y1);
      need(x1 - x0 > 300 && y1 - y0 > 300, "下げる床が小さすぎて、床組を作れません");
      const auto spread = [&](double a, double b, double pitch) {  // from a to b, no more than `pitch` apart
        std::vector<double> out;
        const int parts = std::max(1, static_cast<int>(std::ceil((b - a) / pitch - 1e-6)));
        for (int k = 0; k <= parts; ++k) out.push_back(a + (b - a) * k / parts);
        return out;
      };
      const auto own = [&](std::size_t from) {
        for (std::size_t k = from; k < pieces.size(); ++k) {
          pieces[k].attributes["low_floor"] = "true";
          if (!f.room.empty()) pieces[k].attributes["lowered_floor_room"] = f.room;
        }
      };
      const std::size_t first = pieces.size();
      int girders = 0, posts = 0;
      constexpr double kEnd = 60;  // an end post's middle from the girder's end (its plate clear of the stem; a size for drawing)
      for (const double gy : spread(y0 + girder.width / 2, y1 - girder.width / 2, module)) {
        const std::string gkey = key + "/girder/" + std::to_string(girders++);
        member("floor_girder", gkey, gp_Pnt(x0, gy, girderTop), gp_Pnt(x1, gy, girderTop), ref, ref, stage, 1, girder);
        for (const double px : spread(x0 + kEnd, x1 - kEnd, module)) {
          const std::string pkey = gkey + "/post/" + std::to_string(posts++);
          const double low = f.support.value_or(bottom - 100);
          if (postId == "STEEL-POST-UNSELECTED") hardware("floor_post", pkey, gp_Pnt(px, gy, (low + bottom) / 2), ref, stage);
          else member("floor_post", pkey, gp_Pnt(px, gy, low), gp_Pnt(px, gy, bottom), ref, ref, stage, 0, construction::section(postId, patch));
        }
      }
      for (int i = r.x0; i < r.x1; ++i)
        for (int j = r.y0; j < r.y1; ++j) {
          const double a = std::max(x(i), x0), b = std::min(x(i + 1), x1), c = std::max(y(j), y0), d = std::min(y(j + 1), y1);
          if (b - a < 1 || d - c < 1) continue;
          geom::Section s;
          s.width = b - a;
          s.depth = ply;
          member("floor_sheathing", key + "/ply/" + std::to_string(i) + "/" + std::to_string(j), gp_Pnt((a + b) / 2, c, boardTop),
                 gp_Pnt((a + b) / 2, d, boardTop), ref, ref, stage, 1, s);
        }
      edgeLedgers({{true, y0, x0, x1, 1}, {true, y1, x0, x1, -1}, {false, x0, y0, y1, 1}, {false, x1, y0, y1, -1}}, girderTop, key, ref, stage);  // lane subfloor1
      own(first);
      json note = {{"room", f.room}, {"x", {r.x0, r.x1}}, {"y", {r.y0, r.y1}}, {"drop", f.drop}, {"girders", girders}, {"posts", posts},
                   {"girder_bottom_z", bottom}, {"under_girder_mm", f.support ? json(std::round(bottom - *f.support)) : json()}};
      lowNotes.push_back(note);
      warnings.push_back("下げた床（1階 X" + std::to_string(r.x0) + "〜" + std::to_string(r.x1) + "・Y" + std::to_string(r.y0) + "〜" +
                         std::to_string(r.y1) + "、FL−" + keyNumber(f.drop) + "）：階の床組を抜き、周りに土台を入れ、中に大引 " +
                         std::to_string(girders) + " 本・床束 " + std::to_string(posts) + " か所・厚物合板 " + keyNumber(ply) +
                         " mm を下げて入れました。" +
                         (f.support ? "大引の下から下のコンクリートまで " + keyNumber(std::round(bottom - *f.support)) + " mm。"
                                    : std::string("下のコンクリートの高さが分からないので、床束の高さは未評価です（基礎を作ってからもう一度下げます）。")) +
                         "階の床の合板が段差で切れるので、水平構面としては未評価です（要確認）。");
    }
  }
  mutable json bathNotes = json::array();
  const std::vector<BathFloor>& bathFloors() const {
    if (bathCache) return *bathCache;
    bathCache.emplace();
    auto& out = *bathCache;
    const json asked = inputs.contains("bath_floors") ? inputs.at("bath_floors") : json("auto");
    const auto clear = [&](const Rect& rect) {
      std::vector<Rect> taken = earthFloors();
      for (const LowFloor& f : lowFloors()) taken.push_back(f.area);  // lane refbuild3
      for (const Rect& e : taken)
        if (std::max(rect.x0, e.x0) < std::min(rect.x1, e.x1) && std::max(rect.y0, e.y0) < std::min(rect.y1, e.y1)) return false;
      for (const auto& b : out)
        if (std::max(rect.x0, b.area.x0) < std::min(rect.x1, b.area.x1) && std::max(rect.y0, b.area.y0) < std::min(rect.y1, b.area.y1))
          return false;
      return true;
    };
    if (asked.is_boolean() && !asked.get<bool>()) return out;
    if (asked.is_array()) {
      need(asked.size() <= 20, "bath_floors needs at most 20 rectangles");
      for (const auto& entry : asked) {
        const Rect rect = rectangle(entry, nx, ny);
        need(full.covers(rect), "A bath floor is outside the first storey");
        need(clear(rect), "浴室の床（bath_floors）が、ほかの浴室の床・土間・下げた床と重なっています。bath_floors を直して架構を作り直してから、もう一度行います（bath_floors must not overlap each other or an earth floor）");
        out.push_back({rect, entry.is_object() ? entry.value("room", std::string()) : std::string(), std::string()});
      }
      return out;
    }
    need(asked.is_string() && asked.get<std::string>() == "auto", "bath_floors must be \"auto\", false or a list of {x, y}");
    const gp_Trsf toGrid = gridWorld.Inverted();
    const double firstTop = storeys == 2 ? height("second_fl") - 300 : height("eave_top");
    // the grid lines' indices of the smallest grid rectangle holding [lo, hi] (each side within 1 mm, or the next line out)
    const auto span = [](const auto& axes, double lo, double hi, int& i0, int& i1) {
      i0 = i1 = -1;
      for (std::size_t i = 0; i < axes.size(); ++i) {
        if (axes[i].offset <= lo + 1.0) i0 = static_cast<int>(i);
        if (i1 < 0 && axes[i].offset >= hi - 1.0) i1 = static_cast<int>(i);
      }
      return i0 >= 0 && i1 > i0;
    };
    const auto boxOf = [&](const std::vector<gp_Pnt>& outline, double& x0, double& y0, double& x1, double& y1) {
      x0 = y0 = 1e300, x1 = y1 = -1e300;
      for (const gp_Pnt& p : outline) {
        const gp_Pnt q = gp_Pnt(p.X(), p.Y(), 0).Transformed(toGrid);
        x0 = std::min(x0, q.X()), y0 = std::min(y0, q.Y()), x1 = std::max(x1, q.X()), y1 = std::max(y1, q.Y());
      }
    };
    const auto take = [&](json note, const std::string& what, const std::vector<gp_Pnt>& outline, const std::string& room,
                          const std::string& name, bool exact) {
      double x0, y0, x1, y1;
      boxOf(outline, x0, y0, x1, y1);
      int i0, i1, j0, j1;
      const bool on = span(grid.x, x0, x1, i0, i1) && span(grid.y, y0, y1, j0, j1) &&
                      (!exact || (std::abs(grid.x[i0].offset - x0) < 1 && std::abs(grid.x[i1].offset - x1) < 1 &&
                                  std::abs(grid.y[j0].offset - y0) < 1 && std::abs(grid.y[j1].offset - y1) < 1));
      if (!on) {
        note["status"] = "off_grid";
        note["text"] = what + "が通り芯の長方形に合わないので、床組を抜いていません（bath_floors に通り芯の番号で入れられます）";
        bathNotes.push_back(note);
        return;
      }
      const Rect rect{i0, i1, j0, j1};
      if (!full.covers(rect) || !clear(rect)) {
        note["status"] = "skipped";
        note["text"] = what + "は 1 階の範囲の外か、土間・ほかの浴室と重なるので、床組を抜いていません";
        bathNotes.push_back(note);
        return;
      }
      note["status"] = "made";
      note["x"] = {i0, i1};
      note["y"] = {j0, j1};
      bathNotes.push_back(note);
      out.push_back({rect, room, name});
    };
    // 1. the unit baths placed (place_fixture, kind unit_bath) on the first storey: the grid bays round each
    std::set<std::string> roomsWithBath;
    const auto rooms = modeler.rooms();
    const auto inside = [](const std::vector<gp_Pnt>& poly, double x, double y) {
      bool in = false;
      for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
        if ((poly[i].Y() > y) != (poly[j].Y() > y) &&
            x < (poly[j].X() - poly[i].X()) * (y - poly[i].Y()) / (poly[j].Y() - poly[i].Y()) + poly[i].X())
          in = !in;
      return in;
    };
    for (const auto& f : doc::fixturesIn(modeler.document())) {
      if (f.kind != "unit_bath" || f.position.Z() > firstTop || f.position.Z() < height("gl") - 1000) continue;
      std::string roomId, roomName;
      for (const auto& r : rooms)
        if (r.closed && r.centre.size() >= 3 && std::abs(r.at.Z() - f.position.Z()) < 300 && inside(r.centre, f.position.X(), f.position.Y())) {
          roomId = r.id, roomName = r.name;
          break;
        }
      if (!roomId.empty()) roomsWithBath.insert(roomId);
      take({{"fixture", f.id}, {"room", roomId}, {"name", roomName}}, "ユニットバス（" + roomName + "）", f.outline(), roomId,
           roomName.empty() ? std::string("ユニットバス") : roomName, false);
    }
    // 2. a room that is a bathroom alone (its name or use says 浴室・ユニットバス・風呂・バスルーム and not 洗面・脱衣),
    //    with no unit bath placed in it: the room, when its outline is a grid rectangle
    static const char* words[] = {"浴室", "ユニットバス", "風呂", "バスルーム"};
    static const char* shared[] = {"洗面", "脱衣", "洗濯"};
    const auto says = [&](const std::string& text, const auto& list) {
      for (const char* w : list)
        if (text.find(w) != std::string::npos) return true;
      return false;
    };
    for (const auto& r : rooms) {
      if (!r.closed || r.centre.size() < 4 || r.at.Z() > firstTop || r.at.Z() < height("gl") - 1000 || roomsWithBath.count(r.id)) continue;
      std::string use;
      if (const auto* marker = modeler.document().find(r.id)) use = doc::roomFinishOf(*marker).use;
      if (!says(r.name, words) && !says(use, words)) continue;
      json note = {{"room", r.id}, {"name", r.name}};
      if (says(r.name, shared)) {
        // Lane ownerans1 (the owner's answer 2026-12-16: 「慣習に合わせて組付けて」): a 洗面・浴室 of one room with no unit
        // bath placed: its bathroom is the usual 1 坪 (1,820 square: the 1616 unit bath's room, 住宅の慣行) in the corner of
        // the room with the most of its sides on the outer walls (a bathroom by the outer wall for its window, its vent and
        // its drain; the 洗面 left by the corridor), first in the order 左下・右下・左上・右上 when they tie; the 洗面's part
        // keeps at least one bay. The bathroom's floor framing taken out and sills round it, as for a unit bath.
        double rx0, ry0, rx1, ry1;
        boxOf(r.centre, rx0, ry0, rx1, ry1);
        int i0, i1, j0, j1;
        const bool onGrid = span(grid.x, rx0, rx1, i0, i1) && span(grid.y, ry0, ry1, j0, j1) &&
                            std::abs(grid.x[i0].offset - rx0) < 1 && std::abs(grid.x[i1].offset - rx1) < 1 &&
                            std::abs(grid.y[j0].offset - ry0) < 1 && std::abs(grid.y[j1].offset - ry1) < 1;
        // bays from one end reaching 1,820 (or the whole side)
        const auto reach = [](const auto& axes, int a0, int a1, bool fromLow) {
          for (int k = 1; k <= a1 - a0; ++k) {
            const double len = fromLow ? axes[a0 + k].offset - axes[a0].offset : axes[a1].offset - axes[a1 - k].offset;
            if (len >= 1820 - 1) return k;
          }
          return a1 - a0;
        };
        std::optional<Rect> best;
        double bestOuter = -1;
        if (onGrid)
          for (const auto& [low, bottom] : {std::pair{true, true}, std::pair{false, true}, std::pair{true, false}, std::pair{false, false}}) {
            const int bx = reach(grid.x, i0, i1, low), by = reach(grid.y, j0, j1, bottom);
            if (bx >= i1 - i0 && by >= j1 - j0) continue;  // the whole room: no 洗面 left
            const Rect b{low ? i0 : i1 - bx, low ? i0 + bx : i1, bottom ? j0 : j1 - by, bottom ? j0 + by : j1};
            double outer = 0;
            for (int k = b.x0; k < b.x1; ++k)
              for (int j : {b.y0, b.y1}) outer += full.bayX(k, j) == 1 ? x(k + 1) - x(k) : 0;
            for (int k = b.y0; k < b.y1; ++k)
              for (int i : {b.x0, b.x1}) outer += full.bayY(i, k) == 1 ? y(k + 1) - y(k) : 0;
            if (outer > bestOuter + 1 && full.covers(b) && clear(b)) bestOuter = outer, best = b;
          }
        if (!best) {
          note["status"] = "shared_room";
          note["text"] = "「" + r.name + "」は洗面・脱衣と浴室が一つの室で、ユニットバスも置かれていません。室が通り芯の長方形でないか、"
                         "1 坪（1,820 角）の浴室と洗面を分けるだけの広さが無いので、床組を抜いていません。ユニットバスを置く（place_fixture）か、"
                         "bath_floors に通り芯の番号で入れます";
          bathNotes.push_back(note);
          continue;
        }
        note["status"] = "made";
        note["rule"] = "shared_room_corner";
        note["x"] = {best->x0, best->x1};
        note["y"] = {best->y0, best->y1};
        note["text"] = "「" + r.name + "」は洗面・脱衣と浴室が一つの室なので、外壁に面する隅に浴室 1 坪（" + grid.x[best->x0].name + "〜" +
                       grid.x[best->x1].name + "・" + grid.y[best->y0].name + "〜" + grid.y[best->y1].name +
                       "）を取り、床組を抜いて周りに土台を入れました（住宅の慣行の目安。ユニットバスを置くとその位置で決め直します）";
        bathNotes.push_back(note);
        out.push_back({*best, r.id, r.name});
        continue;
      }
      double area = 0;
      for (std::size_t k = 0; k < r.centre.size(); ++k)
        area += r.centre[k].X() * r.centre[(k + 1) % r.centre.size()].Y() - r.centre[(k + 1) % r.centre.size()].X() * r.centre[k].Y();
      double x0, y0, x1, y1;
      boxOf(r.centre, x0, y0, x1, y1);
      if (std::abs(std::abs(area) / 2 - (x1 - x0) * (y1 - y0)) > 1000.0) {
        note["status"] = "off_grid";
        note["text"] = "浴室「" + r.name + "」の外形が長方形でないので、床組を抜いていません（bath_floors に通り芯の番号で入れられます）";
        bathNotes.push_back(note);
        continue;
      }
      take(note, "浴室「" + r.name + "」の外形", r.centre, r.id, r.name, true);
    }
    return out;
  }
  void interiorSills() {
    for (const auto& b : bathFloors()) {  // lane floorfound (D-24): a sill round the bathroom, as round an earth floor
      const Rect& r = b.area;
      for (int k = r.x0; k < r.x1; ++k)
        for (int j : {r.y0, r.y1})
          if (full.bayX(k, j) == 2) innerSills.insert({k, j, k + 1, j});
      for (int k = r.y0; k < r.y1; ++k)
        for (int i : {r.x0, r.x1})
          if (full.bayY(i, k) == 2) innerSills.insert({i, k, i, k + 1});
    }
    for (const Rect& r : earthFloors()) {
      // Lane houses3 (家 A-1): a side of the 土間 with nothing else asking for its sill is the floor's edge (a 上がり框), not
      // a wall's line: earthEdges, taken out again by run() below where a wall's or a brace's sill lies on it.
      const auto edge = [&](std::array<int, 4> bay) {
        if (innerSills.insert(bay).second) earthEdges.insert(bay);
      };
      for (int k = r.x0; k < r.x1; ++k)
        for (int j : {r.y0, r.y1})
          if (full.bayX(k, j) == 2) edge({k, j, k + 1, j});
      for (int k = r.y0; k < r.y1; ++k)
        for (int i : {r.x0, r.x1})
          if (full.bayY(i, k) == 2) edge({i, k, i, k + 1});
    }
    const auto lows = lowFloors();  // lane refbuild3: round each low floor, not between two rectangles of one room
    for (const LowFloor& f : lows) {
      const Rect& r = f.area;
      const auto edge = [&](std::array<int, 4> bay) {
        if (innerSills.insert(bay).second) earthEdges.insert(bay);
      };
      for (int k = r.x0; k < r.x1; ++k)
        for (int j : {r.y0, r.y1})
          if (full.bayX(k, j) == 2 && !(lowCell(lows, f.room, k, j - 1) && lowCell(lows, f.room, k, j))) edge({k, j, k + 1, j});
      for (int k = r.y0; k < r.y1; ++k)
        for (int i : {r.x0, r.x1})
          if (full.bayY(i, k) == 2 && !(lowCell(lows, f.room, i - 1, k) && lowCell(lows, f.room, i, k))) edge({i, k, i, k + 1});
    }
    const auto wallSill = [&](std::array<int, 4> bay) {
      innerSills.insert(bay);
      earthEdges.erase(bay);
    };
    auto run = [&](const json& from, const json& to, bool explicitRun) {
      need(from.is_array() && to.is_array() && from.size() == 2 && to.size() == 2 && from[0].is_number_integer() &&
               from[1].is_number_integer() && to[0].is_number_integer() && to[1].is_number_integer(),
           "interior_sills need grid index pairs from:[i,j], to:[i,j]");
      int i = from[0], j = from[1], u = to[0], v = to[1];
      need(full.contains(i, j) && full.contains(u, v) && (i == u || j == v) && (i != u || j != v),
           "An interior sill must lie on one grid line inside the frame");
      const bool alongX = j == v;
      if (alongX && i > u) std::swap(i, u);
      if (!alongX && j > v) std::swap(j, v);
      // Lane lshape: bay by bay. A bay on the outline already has the perimeter sill (an L's interior run may go on
      // along an outline side, from the 入隅); a bay outside the plan is refused.
      int inside = 0, outline = 0;
      for (int k = alongX ? i : j; k < (alongX ? u : v); ++k) {
        const int bay = alongX ? full.bayX(k, j) : full.bayY(i, k);
        need(bay > 0, "An interior sill must lie on one grid line inside the frame");
        (bay == 2 ? inside : outline) += 1;
      }
      if (inside == 0) {
        // Lane persona1a (K-01, ペルソナ点検 工務店): made again after the plan grew (a 下屋 added), a run kept from the
        // former frame may now lie on the outline: it has the perimeter sill there, so it is left out and told. A run
        // given for a new frame on the outline is refused, in words for a person (the English kept for the AI).
        const std::string where = "通り芯の番号 [" + std::to_string(i) + "," + std::to_string(j) + "]〜[" + std::to_string(u) + "," + std::to_string(v) + "]";
        if (explicitRun && regenerating) {
          warnings.push_back("内部の土台の区間（" + where + "）は、今の平面では外周の上なので、外周の土台にしました（内部の土台としては作りません）");
          return;
        }
        need(!explicitRun, "内部の土台の区間（" + where + "）は、どこも外周の上です（外周には土台があります）。内部の区間だけを渡します"
                           "（The perimeter already has sills; give interior grid runs only）");
        return;
      }
      if (alongX) { for (int k = i; k < u; ++k) if (full.bayX(k, j) == 2) wallSill({k, j, k + 1, j}); }
      else { for (int k = j; k < v; ++k) if (full.bayY(i, k) == 2) wallSill({i, k, i, k + 1}); }
    };
    for (const auto& s : inputs.value("interior_sills", json::array())) {
      need(s.is_object() && s.contains("from") && s.contains("to"), "interior_sills entries need from and to");
      // Lane bearingwall (M-5): add_bearing_wall's run (if_inside) is a sill where its bays are inside the plan only.
      run(s.at("from"), s.at("to"), !s.value("if_inside", false));
    }
    // Lane persona1a (K-03, ペルソナ点検 工務店): a first-storey brace inside the plan stands on a sill (土台) by default: a
    // brace runs from 横架材 to 横架材 (令第45条), and an outer wall that became inner (a 下屋 added) kept its braces but
    // lost its perimeter sill, the braced wall standing on the floor posts. sills_under_braces: false leaves them out (as
    // before, told).
    const bool underBraces = inputs.value("sills_under_braces", true);
    std::size_t missing = 0;
    for (const auto& brace : inputs.value("braces", json::array())) {
      if (integer(brace, "storey", 1, 1, storeys) != 1) continue;
      // Lane bearingwall (M-5): a brace put in by add_bearing_wall (sill: true) has its sill like sills_under_braces.
      if (brace.value("sill", false)) { run(brace.at("from"), brace.at("to"), false); continue; }
      if (underBraces) {  // lane persona1a (K-03): the default; a brace with a bay outside the plan is left to its own refusal
        const json a = brace.at("from"), b = brace.at("to");
        bool inPlan = a.is_array() && b.is_array() && a.size() == 2 && b.size() == 2;
        if (inPlan) {
          const int i = a[0], j = a[1], u = b[0], v = b[1];
          inPlan = full.contains(i, j) && full.contains(u, v) && (i == u || j == v) && (i != u || j != v);
          if (inPlan && j == v)
            for (int k = std::min(i, u); k < std::max(i, u); ++k) inPlan = inPlan && full.bayX(k, j) > 0;
          else if (inPlan)
            for (int k = std::min(j, v); k < std::max(j, v); ++k) inPlan = inPlan && full.bayY(i, k) > 0;
        }
        if (inPlan) {
          run(brace.at("from"), brace.at("to"), false);
          continue;
        }
      }
      const json a = brace.at("from"), b = brace.at("to");
      const int i = a[0], j = a[1], u = b[0], v = b[1];
      // Lane lshape: the bays on the outline stand on the perimeter sill; the others need an interior one.
      bool covered = true, inside = false;
      if (j == v) {
        for (int k = std::min(i, u); k < std::max(i, u); ++k)
          if (full.bayX(k, j) != 1) inside = true, covered = covered && innerSills.count({k, j, k + 1, j});
      } else {
        for (int k = std::min(j, v); k < std::max(j, v); ++k)
          if (full.bayY(i, k) != 1) inside = true, covered = covered && innerSills.count({i, k, i, k + 1});
      }
      if (!inside) continue;
      missing += !covered;
    }
    if (missing)
      warnings.push_back("1階の内部の筋かい壁 " + std::to_string(missing) +
                         " か所の下に土台がありません。sills_under_braces か interior_sills で土台を入れると基礎計画の対象になります。");
    // docs/362: the interior bays as runs (consecutive bays on one line), cut at joints like the perimeter.
    std::map<std::pair<bool, int>, std::set<int>> lines;  // along X?, line -> first index of each bay
    for (const auto& bay : innerSills) {
      const bool alongX = bay[1] == bay[3];
      lines[{alongX, alongX ? bay[1] : bay[0]}].insert(alongX ? bay[0] : bay[1]);
    }
    std::vector<SillRun> runs;
    for (const auto& [key, bays] : lines)
      for (const int k : bays) {
        if (!runs.empty() && runs.back().alongX == key.first && runs.back().line == key.second && runs.back().b == k) {
          runs.back().b = k + 1;
          continue;
        }
        runs.push_back({key.first, key.second, k, k + 1, ""});
      }
    for (SillRun& r : runs)
      r.prefix = std::string("sill/inner/") + (r.alongX ? "y" : "x") + std::to_string(r.line) + "/" + std::to_string(r.a) + "-" +
                 std::to_string(r.b);
    // docs/362: the perimeter's four sides, corner to corner, with the interior runs, so each end sees the others.
    // Lane lshape: the outline's sides (an L's six). A side keeps the key of its line ("sill/y0"); a line with two
    // sides (a U) adds the side's bays. An interior run going on along an outline side, end to end (from an L's 入隅
    // into the house), joins that side: one run, joined past a column like the rest, not two butting on a column.
    const auto sides = full.sides();
    for (const auto& s : sides) {
      const auto same = std::count_if(sides.begin(), sides.end(), [&](const Region::Side& o) {
        return o.alongX == s.alongX && o.line == s.line;
      });
      std::string prefix = std::string("sill/") + (s.alongX ? "y" : "x") + std::to_string(s.line);
      if (same > 1) prefix += "/" + std::to_string(s.from) + "-" + std::to_string(s.to);
      SillRun side{s.alongX, s.line, s.from, s.to, prefix};
      for (bool joined = true; joined;) {
        joined = false;
        for (auto r = runs.begin(); r != runs.end(); ++r)
          if (r->alongX == side.alongX && r->line == side.line && (r->b == side.a || r->a == side.b)) {
            // Lane refbuild3: an interior run between two sides of one line (a lowered room in the mouth of a U) makes all
            // three one run, under the first side's key: they ran half a sill into each other where they met.
            if (r->prefix.rfind("sill/inner/", 0) != 0) side.prefix = r->prefix;
            side.a = std::min(side.a, r->a);
            side.b = std::max(side.b, r->b);
            runs.erase(r);
            joined = true;
            break;
          }
      }
      runs.push_back(side);
    }
    sillRuns(runs);
  }
  // ---- Lane upperfree (docs/lanes/upperfree.md): the second floor of any plan, and its overhang ----
  std::vector<int> upperFloorLines;
  // A grid point of the first storey's outline along Y (x = const) under the second storey's floor: a cross beam
  // along X does not end there but runs on over it (the 1st storey's wall) out to the overhang.
  bool crossSupport(int i, int j) const {
    return storeys == 2 && upper.around(i, j) == 4 && (full.bayY(i, j - 1) == 1 || full.bayY(i, j) == 1);
  }
  // The second floor's cross beams on the row j: per run of the row's bays inside the plan, the points it is cut at
  // (the run's ends, the floor beams it meets on the way, but not at a support of an overhang).
  std::vector<std::vector<int>> crossBeamRuns(const Region& area, int j, const std::vector<int>& floorLines) const {
    std::vector<std::vector<int>> out;
    for (int i = area.x0; i < area.x1;) {
      if (area.bayX(i, j) != 2) { ++i; continue; }
      int e = i;
      while (e < area.x1 && area.bayX(e, j) == 2) ++e;
      std::vector<int> ends{i};
      for (const int k : floorLines)
        if (k > i && k < e && !crossSupport(k, j)) ends.push_back(k);
      ends.push_back(e);
      out.push_back(ends);
      i = e;
    }
    return out;
  }
  // The second floor's beam on the line i (along Y): its runs inside the plan, cut where a cross beam runs on over it.
  std::vector<std::pair<int, int>> upperBeamRuns(const Region& area, int i) const {
    std::vector<std::pair<int, int>> out;
    for (int j = area.y0; j < area.y1;) {
      if (area.bayY(i, j) != 2) { ++j; continue; }
      int e = j;
      while (e < area.y1 && area.bayY(i, e) == 2) ++e;
      int start = j;
      for (int k = j + 1; k < e; ++k)
        if (crossSupport(i, k)) out.emplace_back(start, k), start = k;
      out.emplace_back(start, e);
      j = e;
    }
    return out;
  }
  // The beams of the second floor that reach out past the first storey's outline (an overhang): each is told with the
  // length it reaches out past its last support on the first storey's wall (`over`) and the span inside (`back`), and
  // marked (attribute overhang: cantilever, or carried: a 胴差・床梁 wholly out there, carried by the cantilevers).
  // No table of roles.json gives a cantilever's length or section, and check_upper_column_beams reckons a beam held at
  // both ends only: each stays at its section, "要確認" (the owner's rule for a beam the table does not decide, その 27 の
  // 5). check_frame COM-02 tells a cantilever end longer than the span inside it (long_cantilever: not evaluated).
  json overhangNotes = json::array();
  void cantilevers(double beamZ) {
    if (!overhang()) return;
    const double tol = 1;
    // the first storey's plan, in mm: whether a plan point is over it (its outline included)
    const auto over1 = [&](double px, double py) {
      for (int i = full.x0; i < full.x1; ++i)
        for (int j = full.y0; j < full.y1; ++j)
          if (full.cell(i, j) && px >= x(i) - tol && px <= x(i + 1) + tol && py >= y(j) - tol && py <= y(j + 1) + tol) return true;
      return false;
    };
    int n = 0;
    for (auto& p : pieces) {
      if (!p.hardware.empty() || (p.role != "floor_beam" && p.role != "rim_beam") || std::abs(p.from.Z() - beamZ) > 1e-6) continue;
      const double length = p.from.Distance(p.to);
      if (length < 1) continue;
      // along it in 10 mm steps: the parts over the first storey and out past it
      std::vector<std::pair<double, bool>> marks;
      const int steps = std::max(2, static_cast<int>(length / 10));
      double inside = 0, outside = 0, firstOut = -1, lastIn = -1, firstIn = -1;
      for (int k = 0; k <= steps; ++k) {
        const double t = static_cast<double>(k) / steps;
        const double px = p.from.X() + (p.to.X() - p.from.X()) * t, py = p.from.Y() + (p.to.Y() - p.from.Y()) * t;
        const bool in = over1(px, py);
        if (k) (in ? inside : outside) += length / steps;
        if (in) { lastIn = t * length; if (firstIn < 0) firstIn = t * length; }
        else if (firstOut < 0) firstOut = t * length;
      }
      if (outside < tol) continue;
      json note = {{"key", p.key}, {"role", p.role}, {"status", "要確認"}};
      if (inside < tol) {
        p.attributes["overhang"] = "carried";
        note["kind"] = "carried";
        note["length_mm"] = std::round(length);
        note["why"] = "跳ね出しの先の横架材（跳ね出し梁に載ります）。表で断面が決まらないので、元の断面のままです";
      } else {
        p.attributes["overhang"] = "cantilever";
        note["kind"] = "cantilever";
        // out past the first storey at one end (or both): the longer reach, and the part over the first storey
        const double reach = std::max(firstIn, length - lastIn);
        note["over_mm"] = std::round(reach);
        note["back_mm"] = std::round(inside);
        note["why"] = "跳ね出し梁（1 階の壁から " + mm(reach) + " 持ち出し、内側 " + mm(inside) +
                      "）。持ち出しの長さ・断面は表（roles.json）でも法でも決まらないので、元の断面のまま要確認です";
      }
      note["section"] = p.catalog.empty() ? geom::sectionName(p.section) : p.catalog;
      overhangNotes.push_back(note);
      ++n;
    }
    warnings.push_back("要確認：2階が 1 階の外へ " + std::to_string(overhangCells()) + " マス張り出しています。床梁・胴差を 1 階の壁の上から持ち出して受けました（跳ね出し梁 " +
                       std::to_string(n) + " 本）。持ち出しの長さ・梁の断面は表で決まらないので、元の断面のままです。断面を設計で決めます。");
  }
  // Lane framefix (D-2): how far apart the first floor's girders and floor posts are: "module" (the default: every grid
  // line that is not secondary) or "two_modules" (every second one, as before).
  std::string girderSpacing() const {
    const std::string v = inputs.value("girder_spacing", std::string("module"));
    need(v == "module" || v == "two_modules", "girder_spacing must be module or two_modules");
    return v;
  }
  // Lane floorfound (D-17, docs/453 §4.2): the second floor's beams. "main_and_secondary" (the default): 大梁 along Y on
  // every second line (@1,820) and on every line a wall stands on, 小梁 along X between them on every row (@910, the
  // floor's board on them), the rows of a wall 大梁. "grid": as before (beams of one section both ways on every line).
  std::string floorBeamLayout() const {
    const std::string v = inputs.value("floor_beams", std::string("main_and_secondary"));
    need(v == "main_and_secondary" || v == "grid", "floor_beams must be main_and_secondary or grid");
    return v;
  }
  std::pair<int, int> beamLayoutCount{0, 0};  // 大梁・小梁 across (along X) made
  // The 小梁's section: inputs.sections.floor_secondary_beam, else the beams' width × 150 (住宅の床小梁の慣行の目安, not a
  // law value; told 要確認 in the result).
  geom::Section secondaryBeamSection() const {
    const json chosen = inputs.value("sections", json::object());
    if (chosen.is_object() && chosen.contains("floor_secondary_beam"))
      return construction::section(chosen.at("floor_secondary_beam").get<std::string>(), patch);
    const geom::Section main = section("floor_beam");
    const std::string id = "TIMBER-" + keyNumber(main.width) + "x150";
    if (data.at("sections").at("entries").contains(id)) return construction::section(id, patch);
    geom::Section s = main;
    s.depth = 150;
    s.catalog.clear();
    s.label.clear();
    return s;
  }
  // The walls the second floor's beams are laid out from, as bays: (along X?, line, first index). From the inputs that
  // name walls: interior sills (walls of the first storey), braces (both storeys), interior_studs (from_walls' interior
  // walls, both storeys), upper_wall_beams, and the columns asked for (a column stands on a 大梁's row).
  std::set<std::tuple<bool, int, int>> wallBays;
  bool wallBaysRead = false;
  void readWallBays() {
    if (wallBaysRead) return;
    wallBaysRead = true;
    const auto run = [&](const json& from, const json& to) {
      if (!from.is_array() || !to.is_array() || from.size() != 2 || to.size() != 2 || !from[0].is_number_integer() ||
          !from[1].is_number_integer() || !to[0].is_number_integer() || !to[1].is_number_integer())
        return;
      const int i = from[0], j = from[1], u = to[0], v = to[1];
      if (j == v && i != u)
        for (int k = std::min(i, u); k < std::max(i, u); ++k) wallBays.insert({true, j, k});
      else if (i == u && j != v)
        for (int k = std::min(j, v); k < std::max(j, v); ++k) wallBays.insert({false, i, k});
    };
    for (const char* list : {"interior_sills", "braces", "interior_studs", "upper_wall_beams"})
      for (const auto& e : inputs.value(list, json::array()))
        if (e.is_object() && e.contains("from") && e.contains("to")) run(e.at("from"), e.at("to"));
    for (const auto& node : inputs.value("columns", json::array())) {
      const json& pair = node.is_object() && node.contains("at") ? node.at("at") : node;
      if (!pair.is_array() || pair.size() != 2 || !pair[0].is_number_integer() || !pair[1].is_number_integer()) continue;
      const int i = pair[0], j = pair[1];
      wallBays.insert({true, j, i - 1});
      wallBays.insert({true, j, i});
    }
    // a second-floor opening (a stairwell): its sides are 大梁 (the trimmers of the hole frame into them; a 240 deep
    // trimmer would hang off a 小梁's side)
    for (const auto& e : floorOpeningsAll()) {
      if (!e.is_object() || e.value("storey", 2) != 2 || !e.contains("x") || !e.contains("y")) continue;
      const json x = e.at("x"), y = e.at("y");
      if (!x.is_array() || !y.is_array() || x.size() != 2 || y.size() != 2) continue;
      const int x0 = x[0], x1 = x[1], y0 = y[0], y1 = y[1];
      for (int k = x0; k < x1; ++k) wallBays.insert({true, y0, k}), wallBays.insert({true, y1, k});
      for (int k = y0; k < y1; ++k) wallBays.insert({false, x0, k}), wallBays.insert({false, x1, k});
    }
  }
  bool wallBeamLineX(int i) {
    readWallBays();
    for (const auto& [alongX, line, k] : wallBays)
      if (!alongX && line == i) return true;
    return false;
  }
  bool wallBeamRow(int j, int from, int to) {
    readWallBays();
    for (int k = from; k < to; ++k)
      if (wallBays.count({true, j, k})) return true;
    return false;
  }
  // Lane floorfound: what the result tells of the floor framing and the sills (D-12・D-17・D-24・D-26).
  json floorFoundNotes() const {
    json out;
    out["entrance_cuts"] = entranceNotes;
    out["bath_floors"] = bathNotes;
    if (!lowNotes.empty()) out["low_floors"] = lowNotes;  // lane refbuild3
    if (storeys == 2)
      out["floor_beams"] = {{"layout", floorBeamLayout()},
                            {"cross_main", beamLayoutCount.first},
                            {"cross_secondary", beamLayoutCount.second},
                            {"secondary_section", geom::sectionName(secondaryBeamSection())},
                            {"text", floorBeamLayout() == "grid"
                                         ? "2 階の床梁は前の並び（両方向に通り芯ごと、同じ断面）です"
                                         : "2 階の床梁：Y 方向の大梁は壁の通りと、前の大梁から 1,820 以内の最後の通り芯（910 の格子では 1 本おき）、X 方向は小梁（@910、床板を受ける）で、壁の通りは大梁。"
                                           "小梁の断面は住宅の慣行の目安（要確認、sections.floor_secondary_beam で変えられます）"}};
    const auto floor1 = inputs.value("first_floor_system", data.at("presets").at("entries").at("first_floor_system").at("value").get<std::string>());
    json layers = json::array();
    if (floor1 == "joist") {
      layers.push_back({{"layer", "根太"}, {"mm", section("joist").depth}});
      layers.push_back({{"layer", "下地合板"}, {"mm", board1}});
    } else {
      layers.push_back({{"layer", "床下地合板（根太レス）"}, {"mm", sheathingThickness()}});
    }
    layers.push_back({{"layer", "仕上げ"}, {"mm", finish}});
    const double over = height("first_fl") - height("sill_top");
    const bool complete = finish > 0 && (floor1 != "joist" || board1 > 0);
    // Lane ownerans1: where the layers came from, how the levels took them; the foundation's rise over GL beside the
    // notice's 30 cm (告示1347号 第一 第3項三号, 布基礎は第4項一号で同じ: 立上り部分の高さは地上部分で三十センチメートル以上;
    // the rise of the 基礎天端 over GL, a plan value: the ground's own height is the site's, so it is told, not judged).
    const double rise = height("foundation_top") - height("gl");
    std::string text = complete ? "1FL は土台天端の上に、床組・床板・仕上げを積んだ高さです"
                                : "1FL は土台天端＋床組だけで、床板（下地合板）か仕上げの厚みが 0 です。floor_buildup: standard で "
                                  "合板 12・仕上げ 12 を積みます（要確認）";
    if (buildupLevels == "foundation_follows_first_fl")
      text += "。1FL は与えられた高さのまま、基礎天端をその下に合わせました（基礎天端 GL+" + keyNumber(rise) + "）";
    if (buildupShortfall > 0.5)
      text = "1FL・土台天端のレベルが決まっていて、床の積み上げ（" + keyNumber(buildupWanted) + " mm）が " +
             keyNumber(buildupShortfall) + " mm 入りません。入らない標準の層（合板・仕上げ）は積んでいません。レベル編集で 1FL を上げるか、"
             "基礎天端・土台天端を下げます（基礎の立上りは地上 30 cm 以上：告示1347号 第一 第3項三号）";
    json notes = buildupNotes;
    if (rise < 300 - 1e-6)
      notes.push_back("基礎天端が GL+" + keyNumber(rise) + " mm です。告示1347号 第一 第3項三号（布基礎は第4項一号）は立上り部分の高さを"
                             "地上部分で 30 cm 以上としています。地盤面の高さと合わせて確かめます");
    const char* sourceName = buildupSource == "inputs" ? "入力の値" : buildupSource == "floor_type" ? "床の種類の層"
                             : buildupSource == "standard" ? "標準の積み上げ（住宅の仕様の慣行の目安：根太の上の下地合板 12・仕上げ 12）"
                                                           : "入力のまま（無い層は 0）";
    out["levels_from_model"] = levelsFromModel;  // lane persona1a (F-10)
    out["floor_buildup"] = {{"mode", floorBuildup},
                            {"source", buildupSource},
                            {"source_text", sourceName},
                            {"levels", buildupLevels},
                            {"sill_top_to_first_fl", std::round(over * 10) / 10},
                            {"wanted_mm", std::round(buildupWanted * 10) / 10},
                            {"shortfall_mm", std::round(buildupShortfall * 10) / 10},
                            {"foundation_rise_mm", std::round(rise * 10) / 10},
                            {"layers", layers},
                            {"complete", complete && buildupShortfall <= 0.5},
                            {"notes", notes},
                            {"text", text}};
    if (!buildupType.empty()) out["floor_buildup"]["floor_type"] = buildupType;
    out["floor_braces"] = floorBraceNotes;  // lane ownerans1: the floors' 火打梁 (none on a 剛床)
    return out;
  }
  // Lane subfloor1 (docs/lanes/subfloor1.md): inputs.edge_joists. "beside_wall": the floor's boards have a 際根太 under each edge that
  // runs along the joists at a wall, and a 受け材 under a lowered floor's edges between its beams. "on_line": the joist on the wall's
  // grid line, as before (the boards' edge, at the 土台's face, lies on nothing).
  int edgeJoistCount = 0, edgeLedgerCount = 0;
  std::string edgeJoistsHow() const {
    return inputs.contains("edge_joists") && inputs.at("edge_joists").is_string() ? inputs.at("edge_joists").get<std::string>() : std::string(construction::kEdgeJoistsDefault);
  }
  bool joistsBesideWalls() const { return edgeJoistsHow() == "beside_wall"; }
  // The 際根太 of the strip of bays i, rows first to last: each from a 大引 or a 土台 across it to one.
  template <class Edge>
  void edgeJoists(const std::string& key, int i, int first, int last, const std::vector<double>& ps, double top, const std::string& ref, const std::string& stage,
                  const std::vector<int>& girderLines, const Edge& boardEdge) {
    const double w = section("joist").width;
    const auto held = [&](int j) {
      return std::find(girderLines.begin(), girderLines.end(), j) != girderLines.end() || boardEdge(j, i, true) > 0;
    };
    for (int side = 0; side < 2; ++side) {
      const int line = i + side;
      std::vector<std::array<double, 3>> runs;  // rows a to b, how far in
      for (int a = first; a < last;) {
        const double in = boardEdge(line, a, false);
        int b = a + 1;
        while (b < last && std::abs(boardEdge(line, b, false) - in) < 0.01) ++b;
        if (in > 0) {
          int from = a, to = b;
          while (from > first && !held(from) && boardEdge(line, from - 1, false) <= 0) --from;
          while (to < last && !held(to) && boardEdge(line, to, false) <= 0) ++to;
          if (!runs.empty() && std::abs(runs.back()[2] - in) < 0.01 && runs.back()[1] > from) runs.back()[1] = to;
          else runs.push_back({double(from), double(to), in});
        }
        a = b;
      }
      for (const auto& r : runs) {
        const double mid = side ? x(line) - r[2] - w / 2 : x(line) + r[2] + w / 2;
        // A joist of the layout is there already (close ones): it holds the edge.
        if (std::any_of(ps.begin() + 1, ps.end() - 1, [&](double p) { return std::abs(p - mid) < w - 0.01; })) continue;
        // One from wall to wall: right beside the corner's 柱, where a wall across has the foot of its 筋かい (例題G), it ends on that 土台.
        for (int c = int(r[0]); c < int(r[1]);) {
          int d = c + 1;
          while (d < int(r[1]) && boardEdge(d, i, true) <= 0) ++d;
          const std::size_t made = pieces.size();
          member("joist", key + "/wall/" + std::to_string(side) + "/" + std::to_string(c), gp_Pnt(mid, y(c), top), gp_Pnt(mid, y(d), top), ref, ref, stage);
          pieces[made].attributes["joist_at"] = "wall_edge";
          ++edgeJoistCount;
          c = d;
        }
      }
    }
  }
  // A 受け材 under each part of the boards' edges (along X: at y `at`, from lo to hi; `in`: the way into the floor) that no timber holds by
  // the 20 mm of 公共建築木造工事標準仕様書 5.8.7: from one beam to the next, level with them.
  struct BoardSide {
    bool alongX;
    double at, lo, hi;
    int in;
  };
  void edgeLedgers(const std::vector<BoardSide>& sides, double z, const std::string& prefix, const std::string& ref, const std::string& stage) {
    if (!joistsBesideWalls()) return;
    static const std::set<std::string> bearers = {"sill", "floor_girder", "joist", "floor_beam", "rim_beam"};
    const auto ledger = construction::section("TIMBER-45x60", patch);
    int n = 0;
    for (const BoardSide& s : sides) {
      std::vector<std::pair<double, double>> taken;
      for (const auto& p : pieces) {
        if (!p.hardware.empty() || !bearers.count(p.role) || std::abs(p.from.Z() - p.to.Z()) > 1e-6 || std::abs(p.from.Z() - z) > 1) continue;
        const bool alongX = std::abs(p.from.Y() - p.to.Y()) < 0.5;
        const double half = p.section.width / 2, xs = alongX ? 0 : half, ys = alongX ? half : 0;
        const double box[] = {std::min(p.from.X(), p.to.X()) - xs + p.shiftX, std::max(p.from.X(), p.to.X()) + xs + p.shiftX,
                              std::min(p.from.Y(), p.to.Y()) - ys + p.shiftY, std::max(p.from.Y(), p.to.Y()) + ys + p.shiftY};
        const double a = s.alongX ? box[2] : box[0], b = s.alongX ? box[3] : box[1];
        if (s.in > 0 ? a > s.at + 1 || b < s.at + 20 : b < s.at - 1 || a > s.at - 20) {
          // not under the edge; one right beside it takes the ledger's place all the same
          if (std::max(a, std::min(s.at, s.at + s.in * ledger.width)) >= std::min(b, std::max(s.at, s.at + s.in * ledger.width)) - 1) continue;
        }
        taken.push_back({s.alongX ? box[0] : box[2], s.alongX ? box[1] : box[3]});
      }
      std::sort(taken.begin(), taken.end());
      taken.push_back({s.hi, s.hi});
      double from = s.lo;
      for (const auto& [a, b] : taken) {
        const double to = std::min(a, s.hi);
        if (to - from > 60) {
          const double mid = s.at + s.in * ledger.width / 2;
          const std::size_t made = pieces.size();
          member("joist", prefix + "/edge_ledger/" + std::to_string(n++), s.alongX ? gp_Pnt(from, mid, z) : gp_Pnt(mid, from, z), s.alongX ? gp_Pnt(to, mid, z) : gp_Pnt(mid, to, z), ref, ref, stage, 1, ledger);
          pieces[made].attributes["low_floor_part"] = "edge_ledger";
          ++edgeLedgerCount;
        }
        from = std::max(from, b);
      }
    }
  }
  void floors() {
    const std::string edges = edgeJoistsHow();
    need(!inputs.contains("edge_joists") || inputs.at("edge_joists").is_null() || (inputs.at("edge_joists").is_string() && (edges == "on_line" || edges == "beside_wall")),
         "edge_joists must be on_line or beside_wall");
    interiorSills();
    const double ply = sheathingThickness();
    for (int floor = 1; floor <= storeys; ++floor) {
      const Region area = floor == 1 ? full : upper;
      const std::string ref = floor == 1 ? "first_fl" : "second_fl",
                        stage = floor == 1 ? "1階床組" : "2階床組";
      const std::string system =
          inputs.value(floor == 1 ? "first_floor_system" : "second_floor_system",
                       data.at("presets")
                           .at("entries")
                           .at(floor == 1 ? "first_floor_system" : "second_floor_system")
                           .at("value")
                           .get<std::string>());
      need(system == "joist" || system == "joistless", "Floor system must be joist or joistless");
      const double board = floor == 1 ? board1 : 0;  // on the joists of a joist floor
      const double beamZ = height(ref) - finish - (system == "joistless" ? ply : section("joist").depth + board);
      if (floor == 2) ring(area, "rim_beam", ref, beamZ, stage, "floor2/rim", false, true);
      // Lane gridframe: the floor's lines are laid out on the grid lines that are not secondary (a 半間 line carries no
      // girder, floor beam or floor post of its own). The second floor's beams on each.
      // Lane framefix (D-2, docs/453 §4.2): the first floor's girders (大引) on each of them too, a module apart (910), and
      // their floor posts (床束) a module apart along them, so a joist (根太 45×60) or the 根太レス board spans one module,
      // as a house's floor is usually framed (住宅の仕様の慣行: 大引・床束 @910 程度; not a law value). Before, every second
      // line (1,820): the joists spanned 1,820. inputs.girder_spacing "two_modules" keeps the old layout.
      const bool girderEveryLine = girderSpacing() == "module";
      const bool gridBeams = floorBeamLayout() == "grid";  // lane floorfound (D-17): the old layout, both ways on every line
      std::vector<int> floorLines;
      {
        const auto& skip = floor == 1 ? secondaryY : secondaryX;
        // Lane bugfix1 (review 7): the second floor's 大梁 by distance, not by count: the first line inside, then the last
        // line within 1,820 of the 大梁 before it (so no 小梁 spans more than 1,820 where the lines allow; a bay wider than
        // that has a 大梁 on each of its lines). On a 910 grid the same lines as every second one (@1,820).
        std::vector<int> candidates;
        for (int i = (floor == 1 ? area.y0 : area.x0); i <= (floor == 1 ? area.y1 : area.x1); ++i)
          if (!skip.count(i)) candidates.push_back(i);
        double lastMain = 0;
        bool anyMain = false;
        int n = 0;
        for (std::size_t c = 0; c < candidates.size(); ++c) {
          const int i = candidates[c];
          const bool inner = i > (floor == 1 ? area.y0 : area.x0) && i < (floor == 1 ? area.y1 : area.x1);
          // Lane floorfound (D-17): the second floor's beams along Y (大梁) on every second line (@1,820) and on the
          // lines of a wall (beamLayout "main_and_secondary"); the beams across them are the 小梁 (one direction).
          bool byDistance = false;
          if (floor == 2 && inner) {
            const double next = c + 1 < candidates.size() ? x(candidates[c + 1]) : x(i);
            byDistance = !anyMain || next - lastMain > 1820 + 1;
          }
          const bool upperMain = floor == 2 && !gridBeams && (byDistance || wallBeamLineX(i));
          if (floor == 2 && inner && (gridBeams || upperMain)) {
            lastMain = x(i);
            anyMain = true;
          }
          if (inner && (floor == 1 ? (girderEveryLine || n % 2 == 1) : (gridBeams || upperMain))) floorLines.push_back(i);
          ++n;
        }
        // Lane wallframe2: a second-storey wall along Y over a room of the first (upper_wall_beams, from_walls writes
        // them) on a line with no floor beam of its own (a secondary line, a 半間 line drawn for that wall) gets one, as
        // the other lines have: rim to rim, the cross beams framing into its sides (horizontal_end_in_member).
        if (floor == 2)
          for (const auto& w : inputs.value("upper_wall_beams", json::array())) {
            need(w.is_object() && w.contains("from") && w.contains("to") && w.at("from").is_array() && w.at("to").is_array() &&
                     w.at("from").size() == 2 && w.at("to").size() == 2,
                 "upper_wall_beams entries need from:[i,j] and to:[i,j]");
            const int i = w.at("from")[0], u = w.at("to")[0];
            if (i != u || i <= area.x0 || i >= area.x1) continue;  // along X: the cross beams; on the rim: the rim beam
            if (std::find(floorLines.begin(), floorLines.end(), i) == floorLines.end()) floorLines.push_back(i);
          }
        std::sort(floorLines.begin(), floorLines.end());
        if (floor == 2) upperFloorLines = floorLines;  // lane upperfree
      }
      for (const int i : floorLines) {
        const auto role = floor == 1 ? "floor_girder" : "floor_beam";
        // A first-floor girder on the line of an interior sill gives way to it: the girder
        // is split into the runs between sill bays, and the sill carries the floor there.
        if (floor != 1) {
          // Lane upperfree: along the line's bays inside the second storey's plan (an L's line stops at its outline, on
          // the 胴差), and cut where a cross beam runs on over the line out to an overhang (cantilevers()): there this
          // beam frames into the cantilever's sides. A rectangle with no overhang: one beam rim to rim, as before.
          const auto runs = upperBeamRuns(area, i);
          const bool whole = runs.size() == 1 && runs[0].first == area.y0 && runs[0].second == area.y1;
          for (const auto& [a, b] : runs)
            member(role, "floor/" + std::to_string(floor) + "/beam/" + std::to_string(i) +
                             (whole ? std::string() : "/" + std::to_string(a) + "-" + std::to_string(b)),
                   at(i, a, beamZ), at(i, b, beamZ), ref, ref, stage);
          continue;
        }
        auto sillBay = [&](int k) { return innerSills.count({k, i, k + 1, i}) > 0; };
        // Lane lshape: and only inside the plan (an L's girder line stops at its outline, on the perimeter sill).
        auto open = [&](int k) { return !sillBay(k) && area.bayX(k, i) == 2; };
        // Lane frame238: and where an interior sill crosses the girder's line (a sill bay along Y touching the grid
        // point): the sill's top is the girder's, so the girder cannot pass over it; it ends in the sill's side there
        // (its 仕口: 大入れ蟻掛け and the like, as practice frames a 大引 into a 土台 — 慣行・要確認, not a law value).
        // Before, only a sill along the girder's own line split it, and a crossing one ran through it (COM-01).
        auto crossed = [&](int k) { return innerSills.count({k, i - 1, k, i}) > 0 || innerSills.count({k, i, k, i + 1}) > 0; };
        std::vector<std::pair<int, int>> runs;  // girder runs between sill bays, in grid indices
        for (int k = area.x0; k < area.x1;) {
          if (!open(k)) { ++k; continue; }
          const int start = k;
          while (k < area.x1 && open(k) && (k == start || !crossed(k))) ++k;
          runs.push_back({start, k});
        }
        const bool split = !(runs.size() == 1 && runs[0].first == area.x0 && runs[0].second == area.x1);
        // Lane frame238: a girder's end at a sill on its own line stops at that sill's end face. A sill run reaches past
        // its first grid point where it meets a crossing sill (docs/362: one run through the T), so the girder's last
        // half-width lay in the sill's end (COM-01, parallel members: never an end connection).
        const auto stopAtSill = [&](gp_Pnt end, const gp_Pnt& other) {
          for (const auto& p : pieces) {
            if (!p.hardware.empty() || p.role != "sill" || std::abs(p.from.Y() - end.Y()) > 1 ||
                std::abs(p.to.Y() - end.Y()) > 1)
              continue;
            const double lo = std::min(p.from.X(), p.to.X()), hi = std::max(p.from.X(), p.to.X());
            if (end.X() <= lo + 1e-6 || end.X() >= hi - 1e-6) continue;
            end.SetX(other.X() > end.X() ? hi : lo);
          }
          return end;
        };
        for (const auto& [a, b] : runs) {
          // Unchanged key when nothing is split, so existing frames regenerate the same parts.
          const std::string key = "floor/1/beam/" + std::to_string(i) +
                                  (split ? "/" + std::to_string(a) + "-" + std::to_string(b) : std::string());
          const gp_Pnt from = at(a, i, beamZ), to = at(b, i, beamZ);
          member(role, key, stopAtSill(from, to), stopAtSill(to, from), ref, ref, stage);
        }
        // docs/lanes/smallfix3.md: no floor post where a sill runs under the girder (the outline's sill at the girder's
        // ends, or an interior sill across it): the girder rests on the sill there. A post there stood on the stem just
        // under the girder (50 mm with the usual packing), out of any steel post's range (工程 8「土台・柱の支え」).
        auto onSill = [&](int j) {
          for (int k : {i - 1, i})
            if (area.bayY(j, k) == 1 || innerSills.count({j, k, j, k + 1})) return true;
          return false;
        };
        auto postAt = [&](int j) {
          if (onSill(j)) return false;
          if (!split) return true;
          if (sillBay(j - 1) || sillBay(j)) return false;  // the girder end rests on the sill
          for (const auto& [a, b] : runs) if (j >= a && j <= b) return true;
          return false;
        };
        std::vector<int> postLines;  // lane gridframe: the X lines that are not secondary (framefix D-2: each; before every second)
        for (int j = area.x0, n = 0; j <= area.x1; ++j) {
          if (secondaryX.count(j)) continue;
          if (girderEveryLine || n % 2 == 0) postLines.push_back(j);
          ++n;
        }
        for (const int j : postLines) {
            if (!postAt(j)) continue;
            const auto& entry = data.at("roles").at("entries").at("floor_post");
            const std::string id = inputs.value("sections", json::object())
                                       .value("floor_post", entry.at("default_section").get<std::string>());
            if (id == "STEEL-POST-UNSELECTED")
              hardware("floor_post", "floor/post/" + std::to_string(i) + "/" + std::to_string(j),
                       at(j, i, (height("foundation_top") + beamZ - section(role).depth) / 2), ref, stage);
            else
              member("floor_post", "floor/post/" + std::to_string(i) + "/" + std::to_string(j),
                     at(j, i, height("foundation_top")), at(j, i, beamZ - section(role).depth),
                     "foundation_top", ref, stage, 0, construction::section(id, patch));
          }
      }
      struct Zone {
        Rect area;
        std::string mode;
      };
      std::vector<Zone> zones;
      for (const auto& z : inputs.value("floor_zones", json::array())) {
        if (integer(z, "storey", 1, 1, 2) != floor) continue;
        const Rect rect = rectangle(z, nx, ny);
        need(area.covers(rect), "Floor zone is outside this storey");
        const std::string mode = z.at("system");
        need(mode == "joist" || mode == "joistless", "Unknown floor zone system");
        zones.push_back({rect, mode});
      }
      // Lane gridframe: a joistless floor's sheet is not cut at a secondary grid line (a 半間 line drawn for one wall):
      // the cells between two lines that are not secondary are one sheet (keyed by their first cell), where all of
      // them are in the plan and joistless and no floor opening or earth floor reaches into them; elsewhere, and with
      // no secondary line, a sheet per grid cell as before.
      std::set<std::pair<int, int>> sheeted;
      if (!secondaryX.empty() || !secondaryY.empty()) {
        std::vector<Rect> holes;
        if (floor == 1) {
          for (const Rect& r : earthFloors()) holes.push_back(r);
          for (const LowFloor& f : lowFloors()) holes.push_back(f.area);  // lane refbuild3
          for (const auto& b : bathFloors()) holes.push_back(b.area);  // lane floorfound (D-24)
        }
        if (floor == 2)
          for (const UpperLow& f : upperLowFloors()) holes.push_back(f.area);  // lane upperfloor1
        for (const auto& entry : floorOpeningsAll())
          if (entry.is_object() && integer(entry, "storey", 2, 1, storeys) == floor) holes.push_back(rectangle(entry, nx, ny));
        const auto lines = [&](int lo, int hi, const std::set<int>& skip) {
          std::vector<int> out;
          for (int n = lo; n <= hi; ++n)
            if (n == lo || n == hi || !skip.count(n)) out.push_back(n);
          return out;
        };
        const auto xs = lines(area.x0, area.x1, secondaryX), ys = lines(area.y0, area.y1, secondaryY);
        for (std::size_t a = 0; a + 1 < xs.size(); ++a)
          for (std::size_t b = 0; b + 1 < ys.size(); ++b) {
            const int i0 = xs[a], i1 = xs[a + 1], j0 = ys[b], j1 = ys[b + 1];
            if (i1 - i0 == 1 && j1 - j0 == 1) continue;  // one cell: as before
            bool whole = true;
            for (int i = i0; i < i1 && whole; ++i)
              for (int j = j0; j < j1 && whole; ++j) {
                whole = area.cell(i, j) && system == "joistless";
                for (const auto& z : zones)
                  if (i >= z.area.x0 && i < z.area.x1 && j >= z.area.y0 && j < z.area.y1) whole = whole && z.mode == "joistless";
              }
            for (const Rect& h : holes)
              if (std::max(h.x0, i0) < std::min(h.x1, i1) && std::max(h.y0, j0) < std::min(h.y1, j1)) whole = false;
            if (!whole) continue;
            geom::Section s;
            s.width = x(i1) - x(i0);
            s.depth = ply;
            const double mid = (x(i0) + x(i1)) / 2;
            member("floor_sheathing",
                   "floor/" + std::to_string(floor) + "/cell/" + std::to_string(i0) + "/" + std::to_string(j0) + "/ply",
                   gp_Pnt(mid, y(j0), height(ref) - finish), gp_Pnt(mid, y(j1), height(ref) - finish), ref, ref, stage, 1, s);
            for (int i = i0; i < i1; ++i)
              for (int j = j0; j < j1; ++j) sheeted.emplace(i, j);
          }
      }
      // How far from grid line `line` the boards on the joists stop in its bay k (along X or along Y): at a 土台's face (lane ownerans1:
      // 壁勝ち), 0 where there is none.
      const auto boardEdge = [&](int line, int k, bool alongX) {
        if (floor != 1) return 0.0;
        const int n = alongX ? full.bayX(k, line) : full.bayY(line, k);
        const bool on = n == 1 || innerSills.count(alongX ? std::array<int, 4>{k, line, k + 1, line} : std::array<int, 4>{line, k, line, k + 1}) > 0;
        return on ? section("sill").width / 2 + outlineInset("sill", {&full}, alongX, line, k) : 0.0;
      };
      // Plan every grid cell once. Boundaries get bearing members; mixed
      // systems keep their own depth, with the resulting step recorded.
      for (int i = area.x0; i < area.x1; ++i)
        for (int j = area.y0; j < area.y1; ++j) {
          if (!area.cell(i, j)) continue;  // lane lshape: outside an L
          if (sheeted.count({i, j})) continue;  // lane gridframe: in a sheet over a secondary line
          std::string mode = system;
          int covered = 0;
          for (const auto& z : zones)
            if (i >= z.area.x0 && i < z.area.x1 && j >= z.area.y0 && j < z.area.y1) {
              mode = z.mode;
              ++covered;
            }
          need(covered <= 1, "Floor zones must not overlap");
          const std::string key =
              "floor/" + std::to_string(floor) + "/cell/" + std::to_string(i) + "/" + std::to_string(j);
          if (mode == "joistless") {
            geom::Section s;
            s.width = x(i + 1) - x(i);
            s.depth = ply;
            const double mid = (x(i) + x(i + 1)) / 2;
            member("floor_sheathing", key + "/ply", gp_Pnt(mid, y(j), height(ref) - finish),
                   gp_Pnt(mid, y(j + 1), height(ref) - finish), ref, ref, stage, 1, s);
          } else if (board > 0) {
            // The subfloor board on the joists, one sheet per grid cell like the joistless floor. Lane ownerans1 (the
            // board stacked by default now): on a joist floor the board is laid between the walls (壁勝ち: 根太工法の
            // 下地合板は柱・間柱の際で切る), so a side on a sill's line (the outline, an interior sill) stops at the
            // sill's face (half its width in from the line): the studs on the wall no longer run through it.
            const double left = boardEdge(i, j, false), right = boardEdge(i + 1, j, false), front = boardEdge(j, i, true), back = boardEdge(j + 1, i, true);
            geom::Section s;
            s.width = x(i + 1) - x(i) - left - right;
            s.depth = board;
            const double mid = (x(i) + left + x(i + 1) - right) / 2;
            member("floor_sheathing", key + "/board", gp_Pnt(mid, y(j) + front, height(ref) - finish),
                   gp_Pnt(mid, y(j + 1) - back, height(ref) - finish), ref, ref, stage, 1, s);
          }
        }
      auto cellMode = [&](int i, int j) {
        if (!area.cell(i, j)) return std::string();  // lane lshape: outside an L, no joist
        for (const auto& zone : zones)
          if (i >= zone.area.x0 && i < zone.area.x1 && j >= zone.area.y0 && j < zone.area.y1)
            return zone.mode;
        return system;
      };
      for (int i = area.x0; i < area.x1; ++i) {
        const auto ps =
            positions(x(i), x(i + 1),
                      integer(inputs, "joist_divisions", defaults.at("joist_divisions"), 1, 12), "joist");
        int first = area.y0;
        while (first < area.y1) {
          if (cellMode(i, first) != "joist") {
            ++first;
            continue;
          }
          int last = first + 1;
          while (last < area.y1 && cellMode(i, last) == "joist") ++last;
          const std::string key =
              "floor/" + std::to_string(floor) + "/joists/" + std::to_string(i) + "/" + std::to_string(first);
          const double joistTop = height(ref) - finish - board;  // under the board, if any
          // Lane subfloor1: where the boards end at a 土台's face, no joist on its line (between the 柱 and 間柱, under no board) but a
          // 際根太 beside it under their edge.
          const bool beside = floor == 1 && board > 0 && joistsBesideWalls();
          for (std::size_t k = 0; k + 1 < ps.size(); ++k) {
            if (k == 0 && beside) {
              for (int a = first; a < last;) {
                if (boardEdge(i, a, false) > 0) { ++a; continue; }
                int b = a;
                while (b < last && boardEdge(i, b, false) <= 0) ++b;
                member("joist", key + "/0" + (a == first && b == last ? std::string() : "/" + std::to_string(a)), gp_Pnt(ps[0], y(a), joistTop), gp_Pnt(ps[0], y(b), joistTop), ref, ref, stage);
                a = b;
              }
              continue;
            }
            member("joist", key + "/" + std::to_string(k), gp_Pnt(ps[k], y(first), joistTop),
                   gp_Pnt(ps[k], y(last), joistTop), ref, ref, stage);
          }
          if (beside) edgeJoists(key, i, first, last, ps, joistTop, ref, stage, floorLines, boardEdge);
          // The last joist on the outline: at the box's end, or (lane lshape) where the bay beyond is outside an
          // L, over the part of the run that has it ("/end" for the whole run, as before; "/end/<j>" for a part).
          for (int a = first; a < last;) {
            if (area.cell(i + 1, a) || (beside && boardEdge(i + 1, a, false) > 0)) { ++a; continue; }
            int b = a;
            while (b < last && !area.cell(i + 1, b) && !(beside && boardEdge(i + 1, b, false) > 0)) ++b;
            member("joist", key + "/end" + (a == first && b == last ? std::string() : "/" + std::to_string(a)),
                   gp_Pnt(x(i + 1), y(a), joistTop), gp_Pnt(x(i + 1), y(b), joistTop), ref, ref, stage);
            a = b;
          }
          first = last;
        }
      }
      // Second-floor cross beams frame into the floor beams one bay at a time (they end at
      // the beams instead of crossing them at the same height).
      // Lane wallframe2: a cross beam ends only at a line that has a floor beam (or at the rim): across a line with
      // none (a secondary line) it goes on, so its end is never left on nothing - and the wall over it is carried from
      // beam to beam. With no secondary line the bays and keys are as before.
      if (floor == 2) {
        // Lane upperfree: along the row's bays inside the plan (an L's row stops at its outline), each from floor beam to
        // floor beam; over a line of the first storey's outline under the second storey's floor (the support of an
        // overhang along Y) it does not end but runs on out: a cantilever (跳ね出し梁), the floor beam on that line cut
        // at it. A rectangle with no overhang: the bays and keys as before.
        // Lane floorfound (D-17): the beams across (along X) are the 小梁 (floor beams of a smaller section, the floor's
        // board on them a module apart), from 大梁 to 大梁; on a row where a wall stands (a wall along X over or under the
        // floor, a column of the second storey, an interior sill) they are 大梁 of the beams' section. No beam on a
        // secondary row (a 半間 line) but where a wall stands. The old layout (floor_beams "grid"): every row, one section.
        for (int j = area.y0 + 1; j < area.y1; ++j) {
          if (!gridBeams && secondaryY.count(j) && !wallBeamRow(j, area.x0, area.x1)) continue;
          for (const auto& ends : crossBeamRuns(area, j, floorLines))
            for (std::size_t n = 0; n + 1 < ends.size(); ++n) {
              const std::string key = "floor2/cross/" + std::to_string(j) + "/" + std::to_string(ends[n]);
              const bool main = gridBeams || wallBeamRow(j, ends[n], ends[n + 1]);
              if (main) {
                member("floor_beam", key, at(ends[n], j, beamZ), at(ends[n + 1], j, beamZ), ref, ref, stage);
              } else {
                const std::size_t made = pieces.size();
                member("floor_beam", key, at(ends[n], j, beamZ), at(ends[n + 1], j, beamZ), ref, ref, stage, 1, secondaryBeamSection());
                pieces[made].attributes["floor_beam_grade"] = "小梁";
              }
              ++(main ? beamLayoutCount.first : beamLayoutCount.second);
            }
        }
        cantilevers(beamZ);
      }
      for (std::size_t n = 0; n < zones.size(); ++n) {
        ring(zones[n].area, "floor_girder", ref,
             height(ref) - finish - (zones[n].mode == "joistless" ? ply : section("joist").depth), stage,
             "floor/" + std::to_string(floor) + "/zone/" + std::to_string(n), false);
        warnings.push_back("床区域 " + std::to_string(floor) + "階：" + zones[n].mode +
                           "。境界受け材を生成。床組厚差=" + keyNumber(ply - section("joist").depth) +
                           " mm（同じ計画FL）。");
      }
      const double corner = std::min({module, x(area.x1) - x(area.x0), y(area.y1) - y(area.y0)}) * .7;
      int k = 0, omitted = 0, kept = 0;
      // At each outer corner (出隅), across the corner inside (lane lshape: an L's five as a rectangle's four; the
      // 入隅 gets none, its inside is three bays round).
      // Lane ownerans1 (the owner's answer 2026-12-16: 「剛床ならいらないよね」): a corner whose floor is a 剛床 (the
      // joistless floor: its 24 / 28 mm board nailed to the beams, the floor's diaphragm) gets no 火打梁; a joist floor
      // keeps them. One rule from how the floor is made (the corner's cell's system: the floor's, or its zone's).
      // 令46条3項 asks the floor to be held by boards nailed as the Minister's rule (平28国交告691号) says: 一 the 火打
      // at the corners, 二 boards of 30 × 180 on 根太・はり 500 apart or the like strength. Whether this board is "the
      // like" of 二 is not judged here (told, 要確認).
      const auto rigidAt = [&](int ci, int cj) {
        std::string mode = system;
        for (const auto& z : zones)
          if (ci >= z.area.x0 && ci < z.area.x1 && cj >= z.area.y0 && cj < z.area.y1) mode = z.mode;
        return mode == "joistless" && ply >= 24 - 1e-9;
      };
      for (int i = area.x0; i <= area.x1; ++i)
        for (int j = area.y0; j <= area.y1; ++j) {
          if (!area.convexCorner(i, j)) continue;
          const double sx = area.cell(i, j) || area.cell(i, j - 1) ? 1 : -1,
                       sy = area.cell(i, j) || area.cell(i - 1, j) ? 1 : -1;
          if (rigidAt(sx > 0 ? i : i - 1, sy > 0 ? j : j - 1)) {
            ++omitted;
            continue;
          }
          ++kept;
          const double d = cornerBrace(x(i), y(j), sx, sy, corner, beamZ);  // lane shapes3
          member("horizontal_brace",
                 "floor/" + std::to_string(floor) + "/horizontal_brace/" + std::to_string(k++),
                 gp_Pnt(x(i) + sx * d, y(j), beamZ), gp_Pnt(x(i), y(j) + sy * d, beamZ), ref, ref, stage);
        }
      floorBraceNotes.push_back(
          {{"floor", floor}, {"kept", kept}, {"omitted_rigid", omitted}, {"board_mm", ply},
           {"text", omitted == 0 ? std::string(floor == 1 ? "1階" : "2階") + "の床組の出隅に火打梁（根太の床）"
                                 : std::string(floor == 1 ? "1階" : "2階") + "の床は剛床（根太レス・厚物合板 " + keyNumber(ply) +
                                       " mm）なので、出隅の火打梁を省きました（" + std::to_string(omitted) +
                                       " か所）。令46条3項・平28国交告691号 二（根太・はりに板材を打ち付ける基準）と同等以上かは要確認（未評価）"}});
    }
  }
  json floorBraceNotes = json::array();  // lane ownerans1
  // Lane frame5 (G-09): the openings given (inputs.floor_openings) and, unless stair_openings is off, one over each stair
  // made by the stair tool that arrives at the second floor (the cells its opening touches, a plan box rounded out to
  // the grid: 概略). Given ones win where they meet. Told in stairOpeningNotes (and the warnings).
  json floorOpeningsAllCache = json::array(), stairOpeningNotes = json::array(), voidOpeningNotes = json::array(), voidOpenings = json::array();
  bool floorOpeningsAllMade = false;
  // Lane framefix1 (模擬審査 3 回目 §5.1): a stair's hole goes by the grid's bays and the stair does not. Where the hole goes on 300 mm
  // or more past the stair's own end, the floor comes up to a 受け梁 at that end. `cut`: that beam's middle on the sides x0, x1, y0,
  // y1 (mm on the grid); none: the grid line. Only for the hole the stair makes (or one given that is just that one); a person's
  // other hole is as given. In the manifest (stair_holes) with the bays it took, so it goes with the stair when that is moved.
  struct StairHole {
    std::string stair;
    Rect bays;
    bool whole;  // over all of the stair, its foot too (as the hole was given); else where there is no headroom over it
    std::array<std::optional<double>, 4> cut;
    bool trimmed() const { return cut[0] || cut[1] || cut[2] || cut[3]; }
  };
  std::vector<StairHole> stairHoles;
  std::map<int, std::string> stairOfHole;  // lane framefix2: by the second floor's openings in their order (the keys said that number)
  std::map<std::string, std::pair<Rect, bool>> stairHolesBefore;  // by the frame made before: the bays given or made for each stair, `whole`
  static bool sameBays(const Rect& a, const Rect& b) { return a.x0 == b.x0 && a.x1 == b.x1 && a.y0 == b.y0 && a.y1 == b.y1; }
  static constexpr double kPastStair = 300.0;
  json stairHolesNote() const {
    json out = json::array();
    for (const auto& h : stairHoles) {
      json row = {{"stair", h.stair}, {"storey", 2}, {"x", {h.bays.x0, h.bays.x1}}, {"y", {h.bays.y0, h.bays.y1}}};
      if (h.whole) row["whole"] = true;
      if (h.trimmed()) row["mm"] = {h.cut[0].value_or(x(h.bays.x0)), h.cut[1].value_or(x(h.bays.x1)), h.cut[2].value_or(y(h.bays.y0)), h.cut[3].value_or(y(h.bays.y1))};
      out.push_back(row);
    }
    return out;
  }
  const json& floorOpeningsAll() {
    if (floorOpeningsAllMade) return floorOpeningsAllCache;
    floorOpeningsAllMade = true;
    json all = inputs.value("floor_openings", json::array());
    if (!all.is_array()) all = json::array();
    const json mode = inputs.value("stair_openings", json("auto"));
    need(mode == "auto" || mode == "off" || mode == "grid", "stair_openings must be auto, grid or off (階段の上の床を自動で開けるか。grid：通り芯の升目まで)");
    if (storeys == 2 && mode != "off") {
      std::vector<Rect> taken;
      for (const auto& e : all)
        if (e.is_object() && e.value("storey", 2) == 2 && e.contains("x") && e.contains("y")) taken.push_back(rectangle(e, nx, ny));
      const gp_Trsf toGrid = gridWorld.Inverted();
      const auto overStairs = Modeler::stairFloorHoles(modeler.document(), height("second_fl"));
      for (const auto& h : overStairs) {
        const gp_Pnt a = gp_Pnt(h.x0, h.y0, 0).Transformed(toGrid), b = gp_Pnt(h.x1, h.y1, 0).Transformed(toGrid);
        const double lx0 = std::min(a.X(), b.X()), lx1 = std::max(a.X(), b.X()), ly0 = std::min(a.Y(), b.Y()), ly1 = std::max(a.Y(), b.Y());
        const double tol = 50;
        int i0 = -1, i1 = -1, j0 = -1, j1 = -1;
        for (int i = 0; i < nx; ++i)
          if (x(i + 1) > lx0 + tol && x(i) < lx1 - tol) i0 = i0 < 0 ? i : i0, i1 = i + 1;
        for (int j = 0; j < ny; ++j)
          if (y(j + 1) > ly0 + tol && y(j) < ly1 - tol) j0 = j0 < 0 ? j : j0, j1 = j + 1;
        if (i0 < 0 || j0 < 0) continue;
        const Rect r{i0, i1, j0, j1};
        const std::string where = grid.x.at(i0).name + "〜" + grid.x.at(i1).name + "・" + grid.y.at(j0).name + "〜" + grid.y.at(j1).name;
        json note = {{"stair", h.stair}, {"name", h.name}, {"storey", 2}, {"x", {i0, i1}}, {"y", {j0, j1}}, {"range", where}};
        if (!upper.covers(r)) {
          note["status"] = "outside";
          warnings.push_back("階段「" + h.name + "」の上の 2 階の床を開けられません（" + where +
                             " が 2 階の床の外にかかっています）。階段の位置か 2 階の平面を確かめます（要確認）。");
          stairOpeningNotes.push_back(note);
          continue;
        }
        // Lane framefix1: the hole given for this stair (its own bays, or those of the frame made before): it goes with the stair.
        std::optional<std::array<double, 4>> solid;  // the stair itself
        if (const Object* o = modeler.document().find(h.stair)) {
          Bnd_Box box = modeler.document().worldBounds(*o);
          box.SetGap(0);
          if (!box.IsVoid()) {
            const gp_Pnt c = box.CornerMin().Transformed(toGrid), d = box.CornerMax().Transformed(toGrid);
            solid = {std::min(c.X(), d.X()), std::max(c.X(), d.X()), std::min(c.Y(), d.Y()), std::max(c.Y(), d.Y())};
          }
        }
        Rect all2 = r;  // the bays over all of it
        if (solid) {
          for (int i = 0; i < nx; ++i)
            if (x(i + 1) > (*solid)[0] + tol && x(i) < (*solid)[1] - tol) all2.x0 = std::min(all2.x0, i), all2.x1 = std::max(all2.x1, i + 1);
          for (int j = 0; j < ny; ++j)
            if (y(j + 1) > (*solid)[2] + tol && y(j) < (*solid)[3] - tol) all2.y0 = std::min(all2.y0, j), all2.y1 = std::max(all2.y1, j + 1);
        }
        const auto trim = [&](const Rect& bays, bool whole) {
          StairHole hole{h.stair, bays, whole, {}};
          std::string where2;
          if (solid && mode == "auto") {
            const auto& all4 = *solid;
            const double half = section("floor_beam").width / 2;
            const double line[] = {x(bays.x0), x(bays.x1), y(bays.y0), y(bays.y1)};
            const std::string names[] = {grid.x.at(bays.x0).name, grid.x.at(bays.x1).name, grid.y.at(bays.y0).name, grid.y.at(bays.y1).name};
            for (int side = 0; side < 4; ++side) {
              const double out = side % 2 ? 1 : -1, end = all4[side];  // (at the foot the line is within the stair: not past its end)
              const double at = side % 2 ? std::ceil(end + half) : std::floor(end - half);
              if ((line[side] - end) * out < kPastStair || (line[side] - at) * out < 2 * half + 100) continue;
              // What is past the stair's end belongs to a 吹抜け: no floor there.
              const double mx = side < 2 ? (line[side] + at) / 2 : (all4[0] + all4[1]) / 2, my = side < 2 ? (all4[2] + all4[3]) / 2 : (line[side] + at) / 2;
              const gp_Pnt mid = gp_Pnt(mx, my, 0).Transformed(gridWorld);
              bool open = false;
              for (const VoidRoom& v : voidRooms(modeler.document()))
                for (const auto& p : v.parts) open = open || (mid.X() > p[0] && mid.X() < p[2] && mid.Y() > p[1] && mid.Y() < p[3]);
              // Nor over another stair that goes up through the same hole.
              const double strip[] = {side < 2 ? std::min(line[side], at) : line[0], side < 2 ? std::max(line[side], at) : line[1],
                                      side < 2 ? line[2] : std::min(line[side], at), side < 2 ? line[3] : std::max(line[side], at)};
              for (const auto& other : overStairs) {
                if (other.stair == h.stair) continue;
                const gp_Pnt c = gp_Pnt(other.x0, other.y0, 0).Transformed(toGrid), d = gp_Pnt(other.x1, other.y1, 0).Transformed(toGrid);
                open = open || (std::min(c.X(), d.X()) < strip[1] - 1 && std::max(c.X(), d.X()) > strip[0] + 1 && std::min(c.Y(), d.Y()) < strip[3] - 1 &&
                                std::max(c.Y(), d.Y()) > strip[2] + 1);
              }
              if (open) continue;
              hole.cut[side] = at;
              where2 += (where2.empty() ? "" : "、") + names[side] + " 通りの " + keyNumber(std::round(std::abs(line[side] - at))) + " mm 手前";
            }
          }
          if (!where2.empty()) {
            note["edge_beams"] = where2;
            warnings.push_back("階段「" + h.name + "」の上の床の開口は、階段の端までにしました（" + where2 +
                               " に受け梁。その先は床）。受け梁の断面・接合・階段の上り端の納まりは未照査（要確認）。升目まで開ける時は stair_openings: grid。");
          }
          stairHoles.push_back(hole);
        };
        const auto before = stairHolesBefore.find(h.stair);
        std::size_t own = taken.size();
        bool ownWhole = false;
        for (std::size_t k = 0, n = 0; k < all.size() && own == taken.size(); ++k) {
          const auto& e = all[k];
          if (!(e.is_object() && e.value("storey", 2) == 2 && e.contains("x") && e.contains("y"))) continue;
          const bool was = before != stairHolesBefore.end() && sameBays(taken[n], before->second.first);
          if (sameBays(taken[n], r) || sameBays(taken[n], all2) || was) {
            own = n;
            ownWhole = !sameBays(taken[n], r) && (sameBays(taken[n], all2) || before->second.second);
            const Rect to = ownWhole ? all2 : r;
            if (!sameBays(taken[n], to)) {
              const bool clear = std::none_of(taken.begin(), taken.end(), [&](const Rect& t) {
                return &t != &taken[n] && std::max(to.x0, t.x0) < std::min(to.x1, t.x1) && std::max(to.y0, t.y0) < std::min(to.y1, t.y1);
              });
              if (!clear || !upper.covers(to)) own = taken.size();
              else {
                all[k]["x"] = {to.x0, to.x1}, all[k]["y"] = {to.y0, to.y1};
                if (k < inputs["floor_openings"].size()) inputs["floor_openings"][k] = all[k];
                taken[n] = to;
                note["moved"] = true;
                warnings.push_back("階段「" + h.name + "」か通り芯が動いたので、その上の床の開口を " + grid.x.at(to.x0).name + "〜" + grid.x.at(to.x1).name + "・" +
                                   grid.y.at(to.y0).name + "〜" + grid.y.at(to.y1).name + " へ移しました。");
              }
            }
            break;
          }
          ++n;
        }
        if (own < taken.size()) {
          note["status"] = "given";
          note["x"] = {taken[own].x0, taken[own].x1}, note["y"] = {taken[own].y0, taken[own].y1};
          note["range"] = grid.x.at(taken[own].x0).name + "〜" + grid.x.at(taken[own].x1).name + "・" + grid.y.at(taken[own].y0).name + "〜" + grid.y.at(taken[own].y1).name;
          trim(taken[own], ownWhole);
          stairOpeningNotes.push_back(note);
          continue;
        }
        bool meets = false;
        for (const Rect& t : taken)
          meets = meets || (std::max(r.x0, t.x0) < std::min(r.x1, t.x1) && std::max(r.y0, t.y0) < std::min(r.y1, t.y1));
        if (meets) {
          note["status"] = "given";
          stairOpeningNotes.push_back(note);  // an opening given there: as given
          continue;
        }
        taken.push_back(r);
        all.push_back({{"storey", 2}, {"x", {i0, i1}}, {"y", {j0, j1}}, {"stair", h.stair}});
        note["status"] = "made";
        trim(r, false);
        stairOpeningNotes.push_back(note);
        warnings.push_back("階段「" + h.name + "」の上の 2 階の床を、" + where +
                           " の範囲で開けました（階段の段の上に頭上 2000 mm が無い所を通り芯の升目に切り上げた概略の範囲。受け梁の断面・"
                           "仕上げ後の有効寸法は未照査。開けない時は stair_openings: off）。");
      }
    }
    // Lane houses7 (E-3): a room of the second storey that is a 吹抜け has no floor: the beams, boards and the framing plan's
    // 「床の全面に張る」 went across it without a word unless floor_openings was given.
    const json voids = inputs.value("void_openings", json("auto"));
    need(voids == "auto" || voids == "off", "void_openings must be auto or off (吹抜けの室の床を自動で開けるか)");
    if (storeys == 2 && voids == "auto") {
      std::vector<Rect> taken;
      for (const auto& e : all)
        if (e.is_object() && e.value("storey", 2) == 2 && e.contains("x") && e.contains("y")) taken.push_back(rectangle(e, nx, ny));
      std::vector<Rect> persons;  // lane framefix1
      if (const json own = inputs.value("floor_openings", json::array()); own.is_array())
        for (const auto& e : own)
          if (e.is_object() && e.value("storey", 2) == 2 && e.contains("x") && e.contains("y")) {
            const Rect r = rectangle(e, nx, ny);  // one for a stair says nothing of the 吹抜け beside it
            if (std::none_of(stairHoles.begin(), stairHoles.end(), [&](const StairHole& h) { return sameBays(h.bays, r); })) persons.push_back(r);
          }
      const gp_Trsf toGrid = gridWorld.Inverted();
      for (const VoidRoom& v : voidRooms(modeler.document())) {
        double area = 0, onGrid = 0, byPerson = 0;
        std::set<std::pair<int, int>> cells;
        bool given = false;
        for (const auto& p : v.parts) {
          const gp_Pnt a = gp_Pnt(p[0], p[1], 0).Transformed(toGrid), b = gp_Pnt(p[2], p[3], 0).Transformed(toGrid);
          const double lx0 = std::min(a.X(), b.X()), lx1 = std::max(a.X(), b.X()), ly0 = std::min(a.Y(), b.Y()), ly1 = std::max(a.Y(), b.Y());
          area += (lx1 - lx0) * (ly1 - ly0);
          for (const Rect& t : persons)
            byPerson += std::max(0.0, std::min(x(t.x1), lx1) - std::max(x(t.x0), lx0) - 50) * std::max(0.0, std::min(y(t.y1), ly1) - std::max(y(t.y0), ly0) - 50);
          for (int i = 0; i < nx; ++i)
            for (int j = 0; j < ny; ++j) {
              const double w = std::min(x(i + 1), lx1) - std::max(x(i), lx0), d = std::min(y(j + 1), ly1) - std::max(y(j), ly0);
              if (w < x(i + 1) - x(i) - 50 || d < y(j + 1) - y(j) - 50 || !upper.cell(i, j)) continue;  // bays wholly in it
              onGrid += (x(i + 1) - x(i)) * (y(j + 1) - y(j));
              if (std::any_of(taken.begin(), taken.end(), [&](const Rect& t) { return i >= t.x0 && i < t.x1 && j >= t.y0 && j < t.y1; })) given = true;
              else cells.insert({i, j});
            }
        }
        if (cells.empty() && given) continue;  // an opening is there already
        json note = {{"room", v.id}, {"name", v.name}, {"storey", 2}};
        // Lane framefix1: a person gave an opening in this room: what is open there is that person's, never more.
        if (byPerson > 0) {
          note["status"] = "given_in_part";
          voidOpeningNotes.push_back(note);
          warnings.push_back("要確認：吹抜けの室「" + v.name + "」には、人が決めた床の開口（floor_openings）があるので、自動では広げていません。室の残りの所には床があります。"
                             "全部を開ける時は、floor_openings の範囲を室に合わせます。");
          continue;
        }
        std::string where;
        while (!cells.empty()) {
          const auto [i0, j0] = *cells.begin();
          int i1 = i0 + 1, j1 = j0 + 1;
          while (cells.count({i0, j1})) ++j1;
          const auto whole = [&](int i) {
            for (int j = j0; j < j1; ++j)
              if (!cells.count({i, j})) return false;
            return true;
          };
          while (whole(i1)) ++i1;
          for (int i = i0; i < i1; ++i)
            for (int j = j0; j < j1; ++j) cells.erase({i, j});
          const json made = {{"storey", 2}, {"x", {i0, i1}}, {"y", {j0, j1}}, {"room", v.id}};
          all.push_back(made);
          voidOpenings.push_back(made);
          taken.push_back({i0, i1, j0, j1});
          where += (where.empty() ? "" : "、") + grid.x.at(i0).name + "〜" + grid.x.at(i1).name + "・" + grid.y.at(j0).name + "〜" + grid.y.at(j1).name;
        }
        const bool all_ = area > 0 && onGrid > area * 0.98;
        note["range"] = where;
        note["status"] = where.empty() ? "not_made" : all_ ? "made" : "partly_made";
        voidOpeningNotes.push_back(note);
        if (!where.empty())
          warnings.push_back("吹抜けの室「" + v.name + "」の 2 階の床を、" + where +
                             " の範囲で開けました（床梁・根太・合板を入れません。まわりの梁の断面と、水平構面は未照査。開けない時は void_openings: off）。");
        if (!all_)
          warnings.push_back("要確認：吹抜けの室「" + v.name + "」の" + (where.empty() ? "" : "残りの") +
                             "床は、範囲が通り芯の升目に合わないので開けていません。床組が残ります。floor_openings で開ける範囲を決めます。");
      }
    }
    return floorOpeningsAllCache = all;
  }
  // Lane houses7 (E-4): the beams on an opening's edge end to end where a 大梁 went through them. Where the opening took that
  // beam's one side away, it ends in this edge and holds nothing: the two ends met in the air (the framing plan says so:
  // 「突き付けになっている」). With no post under them and no beam running through there, the edge is one beam.
  // Lane framefix1: one made of several keeps the first one's key; the others' keys are told (mergedBeams: the manifest, so that
  // one kept by hand stands for them all when the frame is made again).
  std::map<std::string, std::set<std::string>> mergedBefore, mergedBeams;
  void mergedInto(const std::string& own, const std::string& other) {
    auto all = std::move(mergedBeams[other]);
    mergedBeams.erase(other);
    all.insert(other);
    mergedBeams[own].insert(all.begin(), all.end());
  }
  // A beam edited by hand is kept as it is: it takes no other in, and none takes it in (both kept: neither is made here).
  bool mergeNone = false;  // a plan made only to see where each part stands
  bool mayMerge(const std::string& a, const std::string& b) const { return !mergeNone && keptKeys.count(a) == keptKeys.count(b); }
  void throughAtOpeningEdge(const gp_Pnt& a, const gp_Pnt& b, const std::string& ref, const std::string& stage) {
    const bool alongX = std::abs(b.Y() - a.Y()) < 1e-6;
    const auto on = [&](const gp_Pnt& p) { return alongX ? p.X() : p.Y(); };
    const auto off = [&](const gp_Pnt& p) { return alongX ? p.Y() : p.X(); };
    const double low = std::min(on(a), on(b)), high = std::max(on(a), on(b)), line = off(a);
    const auto beam = [&](const Piece& p) {
      return p.stage == stage && p.hardware.empty() && (p.role == "floor_beam" || p.role == "rim_beam") &&
             std::abs(p.from.Z() - a.Z()) < 1e-6 && std::abs(p.to.Z() - a.Z()) < 1e-6;
    };
    const auto mine = [&](const Piece& p) {
      return beam(p) && p.role == "floor_beam" && std::abs(off(p.from) - line) < 1e-6 && std::abs(off(p.to) - line) < 1e-6;
    };
    const auto held = [&](double s) {
      return std::any_of(pieces.begin(), pieces.end(), [&](const Piece& p) {
        if (p.hardware.empty() && (p.role == "column" || p.role == "through_column"))
          return std::abs(on(p.from) - s) < 1 && std::abs(off(p.from) - line) < 1 && std::min(p.from.Z(), p.to.Z()) < a.Z() - 600;
        if (!beam(p) || std::abs(on(p.from) - s) > 1 || std::abs(on(p.to) - s) > 1) return false;  // across the edge there
        return std::min(off(p.from), off(p.to)) < line - 1 && std::max(off(p.from), off(p.to)) > line + 1;
      });
    };
    // Lane framefix1: the beams that would be one, joint by joint; with one of them edited by hand none of that run is made one.
    std::vector<std::pair<std::string, std::string>> joints;
    for (const Piece& p : pieces) {
      if (!mine(p)) continue;
      const double end = std::max(on(p.from), on(p.to));
      if (end < low + 1 || end > high - 1 || held(end)) continue;
      for (const Piece& q : pieces)
        if (&q != &p && mine(q) && std::abs(std::min(on(q.from), on(q.to)) - end) < 1e-6) joints.emplace_back(p.key, q.key);
    }
    std::set<std::string> apart;
    for (const auto& [a, b] : joints)
      if (!mayMerge(a, b)) apart.insert({a, b});
    for (bool more = !apart.empty(); more;) {
      more = false;
      for (const auto& [a, b] : joints)
        if (apart.count(a) != apart.count(b)) apart.insert({a, b}), more = true;
    }
    if (!apart.empty()) {
      std::string names;
      for (const auto& key : apart) names += (names.empty() ? "" : "、") + key;
      warnings.push_back("要確認：床の開口の縁の梁（" + names +
                         "）は、手で直した梁があるので、1 本にまとめず分けたままにしました。継ぎ目の下に柱も梁も無いので、受け方を決めます。");
    }
    for (bool again = true; again;) {
      again = false;
      for (std::size_t i = 0; i < pieces.size() && !again; ++i) {
        if (!mine(pieces[i])) continue;
        const double end = std::max(on(pieces[i].from), on(pieces[i].to));
        if (end < low + 1 || end > high - 1 || held(end)) continue;
        for (std::size_t k = 0; k < pieces.size(); ++k) {
          if (k == i || !mine(pieces[k]) || std::abs(std::min(on(pieces[k].from), on(pieces[k].to)) - end) > 1e-6) continue;
          Piece one = pieces[i];
          const Piece next = pieces[k];
          if (apart.count(one.key) || apart.count(next.key)) continue;
          if (next.section.depth > one.section.depth) one.section = next.section, one.catalog = next.catalog, one.plannedDepth = next.plannedDepth;
          (on(one.from) < on(one.to) ? one.to : one.from) = on(next.from) < on(next.to) ? next.to : next.from;
          const std::string own = one.key, other = next.key;
          const auto part = [](const std::string& key, const std::string& of) { return key == of || key.rfind(of + "/fitting/", 0) == 0 || key.rfind(of + "/joint/", 0) == 0; };
          for (const Piece& p : pieces)
            if (part(p.key, own) || part(p.key, other)) keys.erase(p.key);
          pieces.erase(std::remove_if(pieces.begin(), pieces.end(), [&](const Piece& p) { return part(p.key, own) || part(p.key, other); }), pieces.end());
          add(one);
          mergedInto(own, other);
          hardware("beam_end_plate", own + "/fitting/start", one.from, ref, stage);
          hardware("beam_end_plate", own + "/fitting/end", one.to, ref, stage);
          const double length = one.from.Distance(one.to);
          for (const double at : spliced(one.role) && !jointOnSupport(one.role) ? stockJoints(length) : std::vector<double>{})
            hardware("joint", own + "/joint/" + keyNumber(at), one.from.Translated(gp_Vec(one.from, one.to) * (at / length)), ref, stage);
          again = true;
          break;
        }
      }
    }
  }
  void floorOpenings() {
    const auto requested = floorOpeningsAll();
    need(requested.is_array() && requested.size() <= 100, "floor_openings needs at most 100 rectangles");
    struct Void {
      int storey;
      Rect area;
      bool earth = false;  // lane doma: an earth floor (no boundary girder: sills stand on its sides)
      std::string bath;    // lane floorfound (D-24): a bathroom's (its name), as an earth floor
      bool low = false;    // lane refbuild3: a low floor (its own framing: lowFraming())
      std::array<std::optional<double>, 4> cut;  // lane framefix1: a stair's hole that ends short of the grid line (StairHole)
      std::string stair;                         // lane framefix2: the stair it is for
    };
    std::vector<Void> holes;
    for (const Rect& r : earthFloors()) holes.push_back({1, r, true});
    for (const LowFloor& f : lowFloors()) holes.push_back({1, f.area, true, {}, true});
    for (const auto& b : bathFloors()) holes.push_back({1, b.area, true, b.name.empty() ? std::string("浴室") : b.name});
    for (const auto& entry : requested) {
      const int floor = integer(entry, "storey", 2, 1, storeys);
      const Rect rect = rectangle(entry, nx, ny);
      const Region allowed = floor == 1 ? full : upper;
      need(allowed.covers(rect), "Floor opening is outside this storey");
      for (const auto& other : holes)
        need(other.storey != floor || std::max(rect.x0, other.area.x0) >= std::min(rect.x1, other.area.x1) ||
                 std::max(rect.y0, other.area.y0) >= std::min(rect.y1, other.area.y1),
             other.earth ? "A floor opening must not overlap an earth floor" : "Floor openings must not overlap");
      holes.push_back({floor, rect, false});
      if (floor == 2)
        for (const auto& s : stairHoles)
          if (sameBays(s.bays, rect)) holes.back().cut = s.cut, holes.back().stair = s.stair;
    }
    // Lane framefix1: the hole's sides (mm on the grid): x0, x1, y0, y1.
    const auto sidesOf = [&](const Void& h) {
      return std::array<double, 4>{h.cut[0].value_or(x(h.area.x0)), h.cut[1].value_or(x(h.area.x1)), h.cut[2].value_or(y(h.area.y0)), h.cut[3].value_or(y(h.area.y1))};
    };
    // Lane framefix1: openings side by side are one: nothing is made on the line between them, but under a wall of the storey.
    std::set<std::tuple<bool, int, int>> upperWalls;  // alongX, line, bay
    for (const auto& e : inputs.value("upper_wall_beams", json::array())) {
      if (!e.is_object() || !e.contains("from") || !e.contains("to")) continue;
      const auto &a = e.at("from"), &b = e.at("to");
      if (!a.is_array() || !b.is_array() || a.size() != 2 || b.size() != 2) continue;
      const int i = a[0], j = a[1], u = b[0], v = b[1];
      if (j == v) for (int k = std::min(i, u); k < std::max(i, u); ++k) upperWalls.insert({true, j, k});
      else if (i == u) for (int k = std::min(j, v); k < std::max(j, v); ++k) upperWalls.insert({false, i, k});
    }
    const auto openCell = [&](int storey, int i, int j) {
      return std::any_of(holes.begin(), holes.end(), [&](const Void& h) {
        return !h.earth && h.storey == storey && i >= h.area.x0 && i < h.area.x1 && j >= h.area.y0 && j < h.area.y1;
      });
    };
    // The bay k of a grid line: 0 not at an opening, 1 an opening's edge, 2 inside one (nothing there).
    const auto openBay = [&](int storey, bool alongX, int line, int k) {
      for (const auto& h : holes)  // a side the floor comes up to
        if (!h.earth && h.storey == storey)
          for (int side = 0; side < 4; ++side)
            if (h.cut[side] && (side >= 2) == alongX && line == (side == 0 ? h.area.x0 : side == 1 ? h.area.x1 : side == 2 ? h.area.y0 : h.area.y1) &&
                k >= (alongX ? h.area.x0 : h.area.y0) && k < (alongX ? h.area.x1 : h.area.y1))
              return 1;
      const bool a = alongX ? openCell(storey, k, line - 1) : openCell(storey, line - 1, k), b = alongX ? openCell(storey, k, line) : openCell(storey, line, k);
      return a && b && !(storey == 2 && upperWalls.count({alongX, line, k})) ? 2 : a || b ? 1 : 0;
    };
    const auto upperLows = upperLowRooms();  // lane upperfloor1
    for (const UpperLow& f : upperLowFloors())
      for (const auto& other : holes)
        need(other.storey != 2 || std::max(f.area.x0, other.area.x0) >= std::min(f.area.x1, other.area.x1) ||
                 std::max(f.area.y0, other.area.y0) >= std::min(f.area.y1, other.area.y1),
             "下げる床の範囲に、階段・吹抜けの床の開口があります。開口の無い側だけを、線で分けてから下げます");
    if (holes.empty() && upperLows.empty()) return;
    auto floorOf = [](const Piece& p) { return p.stage == "1階床組" ? 1 : p.stage == "2階床組" ? 2 : 0; };
    // Lane refbuild6fix: a bent room's low floor is several rectangles, and what stands on the line two of them meet in is in
    // neither: a 大引 on the line of the room's re-entrant side ran on over the low floor, at the storey's height. By the bays of
    // that line with the room on both sides.
    const auto lowRooms = lowFloors();
    const auto seams = [&](const Piece& p, const std::function<void(double, double)>& take) {
      if (lowRooms.size() < 2 || floorOf(p) != 1) return;
      const auto line = [](double v, int n, const auto& of) {
        for (int k = 0; k <= n; ++k)
          if (std::abs(of(k) - v) < 1e-6) return k;
        return -1;
      };
      const auto xs = [&](int k) { return x(k); };
      const auto ys = [&](int k) { return y(k); };
      std::set<std::string> rooms;
      for (const LowFloor& f : lowRooms) rooms.insert(f.room);
      const double dx = p.to.X() - p.from.X(), dy = p.to.Y() - p.from.Y();
      const int i = std::abs(dx) < 1e-6 ? line(p.from.X(), nx, xs) : -1, j = std::abs(dy) < 1e-6 ? line(p.from.Y(), ny, ys) : -1;
      for (const std::string& room : rooms) {
        const auto low = [&](int a, int b) { return lowCell(lowRooms, room, a, b); };
        if (std::abs(dx) < 1e-6 && std::abs(dy) < 1e-6) {  // a post: every bay it stands at is the room's
          const auto at = [](double v, int n, const auto& of) {
            int k = 0;
            while (k + 1 < n && of(k + 1) <= v + 1e-6) ++k;
            return k;
          };
          const int a = i >= 0 ? i : at(p.from.X(), nx, xs), b = j >= 0 ? j : at(p.from.Y(), ny, ys);
          if (low(a, b) && (i < 0 || low(a - 1, b)) && (j < 0 || low(a, b - 1)) && (i < 0 || j < 0 || low(a - 1, b - 1))) take(0, 1);
        } else if (j >= 0) {
          for (int k = 0; k < nx; ++k)
            if (low(k, j - 1) && low(k, j)) take((x(k) - p.from.X()) / dx, (x(k + 1) - p.from.X()) / dx);
        } else if (i >= 0) {
          for (int k = 0; k < ny; ++k)
            if (low(i - 1, k) && low(i, k)) take((y(k) - p.from.Y()) / dy, (y(k + 1) - p.from.Y()) / dy);
        }
      }
    };
    // Clip design axes, not B-reps: retain shared, editable member recipes.
    // A beam on an aperture boundary remains an edge support. The opening is
    // specified between grid axes; its finished clear width is not certified.
    auto intervals = [&](const Piece& p) {
      std::vector<std::pair<double, double>> spans{{0, 1}};
      const auto takeOut = [&spans](double first, double last) {
        std::vector<std::pair<double, double>> remaining;
        for (const auto& span : spans) {
          if (last <= span.first || first >= span.second)
            remaining.push_back(span);
          else {
            if (first > span.first + 1e-9) remaining.emplace_back(span.first, first);
            if (last < span.second - 1e-9) remaining.emplace_back(last, span.second);
          }
        }
        spans = std::move(remaining);
      };
      seams(p, [&](double a, double b) {
        a = std::clamp(a, 0.0, 1.0), b = std::clamp(b, 0.0, 1.0);
        if (std::abs(a - b) > 1e-9) takeOut(std::min(a, b), std::max(a, b));
      });
      for (const UpperLow& f : upperLows)
        if (givesWay(f, p))
          for (const auto& [a, b] : insideUpperLow(p, f.room)) takeOut(a, b);
      if (const int storey = floorOf(p); storey > 0) {  // lane framefix1: on the line between two openings
        const double dx = p.to.X() - p.from.X(), dy = p.to.Y() - p.from.Y();
        const bool alongX = std::abs(dy) < 1e-6;
        if (alongX != (std::abs(dx) < 1e-6))
          for (int line = 0; line <= (alongX ? ny : nx); ++line) {
            if (std::abs((alongX ? y(line) - p.from.Y() : x(line) - p.from.X())) > 1e-6) continue;
            for (int k = 0; k < (alongX ? nx : ny); ++k) {
              if (openBay(storey, alongX, line, k) != 2) continue;
              const double s = alongX ? (x(k) - p.from.X()) / dx : (y(k) - p.from.Y()) / dy, t = alongX ? (x(k + 1) - p.from.X()) / dx : (y(k + 1) - p.from.Y()) / dy;
              const double a = std::clamp(std::min(s, t), 0.0, 1.0), b = std::clamp(std::max(s, t), 0.0, 1.0);
              if (b > a + 1e-9) takeOut(a, b);
            }
          }
      }
      // Lane framefix1 (模擬審査 3 回目 §5.2): a joist on the line of an outer wall beside an earth floor has no floor to carry, and lay
      // across its door: not there (nor on the line between two earth floors).
      if (p.role == "joist" && floorOf(p) == 1) {
        const double dx = p.to.X() - p.from.X(), dy = p.to.Y() - p.from.Y();
        const bool alongX = std::abs(dy) < 1e-6;
        const auto earth = [&](int i, int j) {
          return !full.cell(i, j) || std::any_of(holes.begin(), holes.end(), [&](const Void& h) {
            return h.storey == 1 && h.earth && !h.low && h.bath.empty() && i >= h.area.x0 && i < h.area.x1 && j >= h.area.y0 && j < h.area.y1;
          });
        };
        if (alongX != (std::abs(dx) < 1e-6))
          for (int line = 0; line <= (alongX ? ny : nx); ++line) {
            if (std::abs(alongX ? y(line) - p.from.Y() : x(line) - p.from.X()) > 1e-6) continue;
            for (int k = 0; k < (alongX ? nx : ny); ++k) {
              if (!(alongX ? earth(k, line - 1) && earth(k, line) : earth(line - 1, k) && earth(line, k))) continue;
              const double s = alongX ? (x(k) - p.from.X()) / dx : (y(k) - p.from.Y()) / dy, t = alongX ? (x(k + 1) - p.from.X()) / dx : (y(k + 1) - p.from.Y()) / dy;
              const double a = std::clamp(std::min(s, t), 0.0, 1.0), b = std::clamp(std::max(s, t), 0.0, 1.0);
              if (b > a + 1e-9) takeOut(a, b);
            }
          }
      }
      for (const auto& hole : holes) {
        if (hole.storey != floorOf(p)) continue;
        double first = 0, last = 1;
        bool crosses = true;
        const double a[] = {p.from.X(), p.from.Y()}, b[] = {p.to.X(), p.to.Y()};
        const auto sides = sidesOf(hole);
        const double lo[] = {sides[0], sides[2]}, hi[] = {sides[1], sides[3]};
        for (int axis = 0; axis < 2; ++axis) {
          const double delta = b[axis] - a[axis];
          if (std::abs(delta) < 1e-9) {
            if (a[axis] <= lo[axis] + 1e-6 || a[axis] >= hi[axis] - 1e-6) crosses = false;
          } else {
            double t0 = (lo[axis] - a[axis]) / delta, t1 = (hi[axis] - a[axis]) / delta;
            if (t0 > t1) std::swap(t0, t1);
            first = std::max(first, t0);
            last = std::min(last, t1);
          }
        }
        if (!crosses || last <= first + 1e-9) continue;
        takeOut(first, last);
      }
      if (floorOf(p) && p.hardware.empty())  // lane framefix2
        for (const auto& [t, hand] : handEnds(p.role, p.stage, p.key, p.from, p.to)) {
          const double slack = 5 / std::max(1.0, p.from.Distance(p.to));
          for (std::size_t n = 0; n < spans.size(); ++n) {
            if (t <= spans[n].first + slack || t >= spans[n].second - slack) continue;
            const double last = spans[n].second;
            spans[n].second = t;
            spans.insert(spans.begin() + static_cast<std::ptrdiff_t>(n) + 1, {t, last});
            handsCutAt.insert(hand);
            break;
          }
        }
      return spans;
    };
    const auto original = std::move(pieces);
    pieces.clear();
    keys.clear();
    std::set<std::string> clipped;
    // Lane roofframe (D-6, docs/453 §4.2): a corner's 火打梁 is on the outline's beams (胴差・桁・土台), not on the floor's
    // own: over an opening or an earth floor at the corner it stays whole (it was dropped, so a floor had 3 corners of 4),
    // told so its height over the stair or the 土間 is looked at.
    std::vector<std::string> bracesOverHoles;
    // Lane refbuild3: over a low floor it would stand above that floor: taken out, told.
    std::set<std::string> bracesOverLow;
    const auto lows = lowFloors();
    for (const auto& p : original) {
      if (p.role != "horizontal_brace" || floorOf(p) != 1) continue;
      const double mx = (p.from.X() + p.to.X()) / 2, my = (p.from.Y() + p.to.Y()) / 2;
      for (const LowFloor& f : lows)
        if (mx > x(f.area.x0) && mx < x(f.area.x1) && my > y(f.area.y0) && my < y(f.area.y1)) bracesOverLow.insert(p.key);
    }
    std::size_t upperBraces = 0;  // lane upperfloor1: and a corner's 火打梁 of the second storey
    for (const auto& p : original) {
      for (const UpperLow& f : upperLows)
        if (givesWay(f, p))
          for (const auto& [a, b] : insideUpperLow(p, f.room)) lowCuts.push_back({f, p, a, b});
      if (p.role != "horizontal_brace" || floorOf(p) != 2) continue;
      const gp_Pnt middle((p.from.X() + p.to.X()) / 2, (p.from.Y() + p.to.Y()) / 2, 0);
      for (const UpperLow& f : upperLows)
        if (f.method != "layers" && amidUpperLow(f.room, middle)) upperBraces += bracesOverLow.insert(p.key).second;
    }
    if (upperBraces)
      warnings.push_back("2 階の下げた床の隅の火打梁 " + std::to_string(upperBraces) +
                         " 本は、下げた床の上に出るので入れていません。隅の固め方（水平構面）は未評価です。");
    if (bracesOverLow.size() > upperBraces)
      warnings.push_back("下げた床の隅の火打土台 " + std::to_string(bracesOverLow.size() - upperBraces) +
                         " 本は、床の上に出るので入れていません。隅の固め方（水平構面）は未評価です。");
    for (const auto& p : original) {
      if (bracesOverLow.count(p.key)) continue;
      if (!floorOf(p) || (!p.hardware.empty() && p.role != "floor_post")) continue;
      const auto spans = intervals(p);
      if (spans.size() != 1 || spans[0].first != 0 || spans[0].second != 1) {
        if (p.role == "horizontal_brace") bracesOverHoles.push_back(p.key);
        else clipped.insert(p.key);
      }
    }
    if (!bracesOverHoles.empty())
      warnings.push_back("床の隅の火打梁 " + std::to_string(bracesOverHoles.size()) +
                         " 本が床の開口（階段）・土間にかかります。外まわりの梁・土台に掛けたまま残しました（隅の火打は全部の隅に入れる）。"
                         "階段の頭上・土間の納まりを確かめます（要確認）。");
    // Lane framefix1: a floor board at a side the floor comes up to: what is left of it, whichever way it lies.
    const auto boardAtCut = [&](const Piece& p) {
      if (p.role != "floor_sheathing" || !p.hardware.empty() || floorOf(p) != 2 || std::abs(p.from.X() - p.to.X()) > 1e-6) return false;
      using Box4 = std::array<double, 4>;
      const Box4 whole{p.from.X() - p.section.width / 2, p.from.X() + p.section.width / 2, std::min(p.from.Y(), p.to.Y()), std::max(p.from.Y(), p.to.Y())};
      const auto meet = [](const Box4& a, const Box4& b) {
        return std::max(a[0], b[0]) < std::min(a[1], b[1]) - 1 && std::max(a[2], b[2]) < std::min(a[3], b[3]) - 1;
      };
      std::vector<Box4> byHand;  // lane framefix2: the boards of this one edited or deleted by hand
      for (const Hand& h : hands)
        if (h.width > 0 && h.role == p.role && h.stage == p.stage && (std::abs(h.a.Z() - p.from.Z()) <= 1 || openingBase(h.key) == p.key))
          if (const Box4 box{h.a.X() - h.width / 2, h.a.X() + h.width / 2, std::min(h.a.Y(), h.b.Y()), std::max(h.a.Y(), h.b.Y())}; meet(whole, box)) byHand.push_back(box);
      if (byHand.empty() && std::none_of(holes.begin(), holes.end(), [&](const Void& h) {
            return h.storey == 2 && std::any_of(h.cut.begin(), h.cut.end(), [](const auto& c) { return c.has_value(); }) && meet(whole, sidesOf(h));
          }))
        return false;
      std::vector<Box4> left{whole};
      const auto without = [&](const Box4& o, bool inside) {  // inside: the piece within it kept, as one of its own
        std::vector<Box4> next;
        for (const Box4& b : left) {
          if (!meet(b, o)) {
            next.push_back(b);
            continue;
          }
          const double c0 = std::max(b[0], o[0]), c1 = std::min(b[1], o[1]);
          for (const Box4& part : {Box4{b[0], c0, b[2], b[3]}, Box4{c1, b[1], b[2], b[3]}, Box4{c0, c1, b[2], std::max(b[2], o[2])}, Box4{c0, c1, std::min(b[3], o[3]), b[3]}})
            if (part[1] - part[0] > 20 && part[3] - part[2] > 20) next.push_back(part);
          if (inside) next.push_back({c0, c1, std::max(b[2], o[2]), std::min(b[3], o[3])});
        }
        left = std::move(next);
      };
      for (const auto& h : holes)
        if (h.storey == 2) without(sidesOf(h), false);
      for (const Box4& o : byHand) without(o, true);
      if (left.size() == 1 && left.front() == whole) return false;
      int n = 0;
      for (const Box4& b : left) {
        Piece part = p;
        part.key += "/opening/" + std::to_string(n++);
        part.section.width = b[1] - b[0];
        part.from.SetX((b[0] + b[1]) / 2), part.to.SetX((b[0] + b[1]) / 2);
        const bool up = p.to.Y() > p.from.Y();
        part.from.SetY(up ? b[2] : b[3]), part.to.SetY(up ? b[3] : b[2]);
        add(part);
      }
      return true;
    };
    for (const auto& p : original) {
      if (bracesOverLow.count(p.key)) continue;
      if (boardAtCut(p)) continue;
      if (clipped.count(p.key)) {
        if (!p.hardware.empty()) continue;
        int n = 0;
        for (const auto& span : intervals(p)) {
          Piece segment = p;
          segment.from = p.from.Translated(gp_Vec(p.from, p.to) * span.first);
          segment.to = p.from.Translated(gp_Vec(p.from, p.to) * span.second);
          if (segment.from.Distance(segment.to) <= tolerance::kMinDimension) continue;
          segment.key += "/opening/" + std::to_string(n++);
          // Lane examplefix1: the part a floor opening left has its own key, so a section chosen for it (inputs.member_sections,
          // set_frame_member_sections with that beam's id) is its own too: it was told as chosen and never made.
          if (const auto own = memberSection(p.role, segment.key)) {
            const double planned = p.plannedDepth > 0 ? p.plannedDepth : p.section.depth;
            if (std::abs(own->depth - planned) > 1e-9 || std::abs(own->width - p.section.width) > 1e-9) segment.plannedDepth = planned;
            segment.section = *own;
            segment.catalog = own->catalog;
            segment.attributes["section_override"] = own->catalog;
          }
          add(segment);
          const auto ref = floorOf(p) == 1 ? "first_fl" : "second_fl";
          if (p.role == "floor_beam" || p.role == "rim_beam") {
            hardware("beam_end_plate", segment.key + "/fitting/start", segment.from, ref, p.stage);
            hardware("beam_end_plate", segment.key + "/fitting/end", segment.to, ref, p.stage);
          }
          const double length = segment.from.Distance(segment.to);
          for (const double at : spliced(p.role) && !jointOnSupport(p.role) ? stockJoints(length) : std::vector<double>{})
            hardware("joint", segment.key + "/joint/" + keyNumber(at),
                     segment.from.Translated(gp_Vec(segment.from, segment.to) * (at / length)), ref, p.stage);
        }
        continue;
      }
      if (!p.hardware.empty()) {
        const auto fitting = p.key.find("/fitting/"), joint = p.key.find("/joint/");
        const auto end = fitting != std::string::npos ? fitting : joint;
        if (end != std::string::npos && clipped.count(p.key.substr(0, end))) continue;
      }
      add(p);
    }
    // Lane framefix1: each end of a joist cut at an earth floor on a 土台 or a 大引; what holds it is not made up here: told.
    std::string loose;
    for (const auto& p : pieces) {
      if (p.role != "joist" || floorOf(p) != 1 || !p.hardware.empty() || p.key.find("/opening/") == std::string::npos) continue;
      for (const gp_Pnt& end : {p.from, p.to}) {
        const bool atEarth = std::any_of(holes.begin(), holes.end(), [&](const Void& h) {
          return h.storey == 1 && h.earth && !h.low && h.bath.empty() && end.X() > x(h.area.x0) - 1 && end.X() < x(h.area.x1) + 1 && end.Y() > y(h.area.y0) - 1 && end.Y() < y(h.area.y1) + 1;
        });
        if (!atEarth) continue;
        if (std::none_of(pieces.begin(), pieces.end(), [&](const Piece& s) {
              if (!s.hardware.empty() || (s.role != "sill" && s.role != "floor_girder")) return false;
              const gp_Pnt flat(end.X(), end.Y(), s.from.Z());
              return onSegment(s, flat);  // across it, or the outer wall's own 土台 it lies along
            }))
          loose += (loose.empty() ? "" : "、") + p.key;
      }
    }
    if (!loose.empty())
      warnings.push_back("要確認：土間の際で止めた根太（" + loose + "）の端を受ける土台・大引が決められません。受け方を決めます。");
    // The openings keep their numbers in the keys ("floor/opening/<storey>/<n>") as before the earth floors.
    for (std::size_t m = 0, n = 0; m < holes.size(); ++m) {
      const auto& hole = holes[m];
      if (hole.low) continue;  // told by lowFraming()
      if (hole.earth && !hole.bath.empty()) {
        warnings.push_back("浴室「" + hole.bath + "」（1階 X" + std::to_string(hole.area.x0) + "〜" + std::to_string(hole.area.x1) + "・Y" +
                           std::to_string(hole.area.y0) + "〜" + std::to_string(hole.area.y1) +
                           "）：ユニットバスとして床組（大引・根太・床板・床束）を抜き、周りに土台を入れました。ユニットバスの脚は基礎の"
                           "コンクリートに載ります（製品の据え付けの条件は確かめていません）。在来の浴室にするには bath_floors: false。");
        continue;
      }
      if (hole.earth) {
        warnings.push_back("土間（1階 X" + std::to_string(hole.area.x0) + "〜" + std::to_string(hole.area.x1) + "・Y" +
                           std::to_string(hole.area.y0) + "〜" + std::to_string(hole.area.y1) +
                           "）：床組（大引・根太・床板・床束）を抜き、周りに土台を入れました。土間コンクリートと立上りは"
                           "基礎計画で作ります（基礎を作り直します）。");
        continue;
      }
      // Lane framefix2: a stair's hole by the stair's id: by its number, an opening given before it made it another's.
      const std::size_t count = n++;
      const std::string number = hole.stair.empty() ? std::to_string(count) : hole.stair;
      if (!hole.stair.empty()) stairOfHole[static_cast<int>(count)] = hole.stair;
      const auto& a = hole.area;
      const std::string ref = hole.storey == 1 ? "first_fl" : "second_fl";
      const std::string stage = hole.storey == 1 ? "1階床組" : "2階床組";
      const std::string mode =
          inputs.value(hole.storey == 1 ? "first_floor_system" : "second_floor_system",
                       data.at("presets")
                           .at("entries")
                           .at(hole.storey == 1 ? "first_floor_system" : "second_floor_system")
                           .at("value")
                           .get<std::string>());
      const double ply = sheathingThickness();
      const double z = height(ref) - finish - (mode == "joistless" ? ply : section("joist").depth);
      const gp_Pnt corners[] = {at(a.x0, a.y0, z), at(a.x1, a.y0, z), at(a.x1, a.y1, z), at(a.x0, a.y1, z)};
      for (int edge = 0; edge < 4; ++edge) {
        const auto start = corners[edge], end = corners[(edge + 1) % 4];
        const bool alongX = std::abs(end.Y() - start.Y()) < 1e-6;
        const double low = alongX ? std::min(start.X(), end.X()) : std::min(start.Y(), end.Y());
        const double high = alongX ? std::max(start.X(), end.X()) : std::max(start.Y(), end.Y());
        std::vector<std::pair<double, double>> gaps;
        {  // lane framefix1: not where the opening goes on past this side
          const int line = alongX ? (edge == 0 ? a.y0 : a.y1) : (edge == 1 ? a.x1 : a.x0);
          for (int k = alongX ? a.x0 : a.y0; k < (alongX ? a.x1 : a.y1); ++k) {
            if (openBay(hole.storey, alongX, line, k) == 2) continue;
            const double s = alongX ? x(k) : y(k), t = alongX ? x(k + 1) : y(k + 1);
            if (!gaps.empty() && std::abs(gaps.back().second - s) < 1e-6) gaps.back().second = t;
            else gaps.emplace_back(s, t);
          }
          if (gaps.size() == 1 && std::abs(gaps[0].first - low) < 1e-6 && std::abs(gaps[0].second - high) < 1e-6) gaps[0] = {low, high};
        }
        for (const auto& existing : pieces) {
          if (existing.stage != stage || !existing.hardware.empty() ||
              (existing.role != "floor_beam" && existing.role != "rim_beam" &&
               existing.role != "floor_girder") ||
              std::abs(existing.from.Z() - z) > 1e-6 || std::abs(existing.to.Z() - z) > 1e-6)
            continue;
          if (alongX ? (std::abs(existing.from.Y() - start.Y()) > 1e-6 ||
                        std::abs(existing.to.Y() - start.Y()) > 1e-6)
                     : (std::abs(existing.from.X() - start.X()) > 1e-6 ||
                        std::abs(existing.to.X() - start.X()) > 1e-6))
            continue;
          const double e0 = alongX ? existing.from.X() : existing.from.Y(),
                       e1 = alongX ? existing.to.X() : existing.to.Y();
          std::vector<std::pair<double, double>> remaining;
          for (const auto& gap : gaps) {
            if (std::max(e0, e1) <= gap.first || std::min(e0, e1) >= gap.second)
              remaining.push_back(gap);
            else {
              if (std::min(e0, e1) > gap.first + 1e-6) remaining.emplace_back(gap.first, std::min(e0, e1));
              if (std::max(e0, e1) < gap.second - 1e-6) remaining.emplace_back(std::max(e0, e1), gap.second);
            }
          }
          gaps = std::move(remaining);
        }
        // lane framefix2
        for (const auto& [t, hand] : handEnds(hole.storey == 1 ? "floor_girder" : "floor_beam", stage, "", alongX ? gp_Pnt(low, start.Y(), z) : gp_Pnt(start.X(), low, z),
                                              alongX ? gp_Pnt(high, start.Y(), z) : gp_Pnt(start.X(), high, z)))
          for (std::size_t g = 0; g < gaps.size(); ++g) {
            const double at = low + t * (high - low), last = gaps[g].second;
            if (at <= gaps[g].first + 5 || at >= last - 5) continue;
            gaps[g].second = at;
            gaps.insert(gaps.begin() + static_cast<std::ptrdiff_t>(g) + 1, {at, last});
            handsCutAt.insert(hand);
            break;
          }
        int part = 0;
        for (const auto& gap : gaps)
          member(hole.storey == 1 ? "floor_girder" : "floor_beam",
                 "floor/opening/" + std::to_string(hole.storey) + "/" + number + "/edge/" +
                     std::to_string(edge) + "/" + std::to_string(part++),
                 alongX ? gp_Pnt(gap.first, start.Y(), z) : gp_Pnt(start.X(), gap.first, z),
                 alongX ? gp_Pnt(gap.second, start.Y(), z) : gp_Pnt(start.X(), gap.second, z), ref, ref,
                 stage);
      }
      // Lane framefix1: the 受け梁 at the stair's end: across Y from beam to beam of the bays, and across X between those.
      const auto side4 = sidesOf(hole);
      const char* names[] = {"x0", "x1", "y0", "y1"};
      for (int side = 0; side < 4; ++side) {
        if (!hole.cut[side]) continue;
        const double at = *hole.cut[side];
        const std::string key = "floor/opening/" + std::to_string(hole.storey) + "/" + number + "/stair_edge/" + names[side];
        const gp_Pnt from = side < 2 ? gp_Pnt(at, y(a.y0), z) : gp_Pnt(side4[0], at, z), to = side < 2 ? gp_Pnt(at, y(a.y1), z) : gp_Pnt(side4[1], at, z);
        std::vector<double> ends{0};  // lane framefix2
        for (const auto& [t, hand] : handEnds("floor_beam", stage, key, from, to))
          if (t > ends.back() + 1e-6) ends.push_back(t), handsCutAt.insert(hand);
        ends.push_back(1);
        for (std::size_t e = 0; e + 1 < ends.size(); ++e)
          member("floor_beam", e == 0 ? key : key + "/" + std::to_string(e), from.Translated(gp_Vec(from, to) * ends[e]), from.Translated(gp_Vec(from, to) * ends[e + 1]), ref, ref, stage);
      }
      warnings.push_back(std::to_string(hole.storey) +
                         "階の床開口：通り芯間の概略範囲。受け梁の断面・接合・柱への荷重伝達と仕上げ後の有効"
                         "寸法は未照査。保持した編集部材・柱が開口内に残る場合は別途確認します。");
    }
    if (std::any_of(holes.begin(), holes.end(), [](const Void& h) { return !h.earth && h.storey == 2; })) {
      const bool joistless = inputs.value("second_floor_system", data.at("presets").at("entries").at("second_floor_system").at("value").get<std::string>()) == "joistless";
      const double z = height("second_fl") - finish - (joistless ? sheathingThickness() : section("joist").depth);
      for (const bool alongX : {true, false})
        for (int line = 0; line <= (alongX ? ny : nx); ++line)
          for (int k = 0, n = alongX ? nx : ny; k < n; ++k) {
            if (openBay(2, alongX, line, k) != 1) continue;
            const int first = k;
            while (k + 1 < n && openBay(2, alongX, line, k + 1) == 1) ++k;
            throughAtOpeningEdge(alongX ? at(first, line, z) : at(line, first, z), alongX ? at(k + 1, line, z) : at(line, k + 1, z), "second_fl", "2階床組");
          }
    }
  }
  void roofArea(const Rect& area, const std::string& ref, const std::string& kind, const std::string& prefix,
                std::optional<bool> orientation = std::nullopt, bool reverse = false) {
    const bool alongX = orientation.value_or(axisX);
    const std::string stage = "小屋組";
    const double z = height(ref);
    // Lane upperfree (wallframe.md §10): a rough lean-to (下屋) against the second storey's wall. Its 桁 is not made
    // along the wall (the 胴差 runs there: the two lay in each other), and on its high side, along the wall, no purlin
    // and no post stand in the wall, and the rafters stop at the wall's face (the ledger on it, 垂木掛け, is not
    // modelled), as a lean-to fitted to a drawn roof is made (fitRoof(), lane frame238b). Before, they ran through the
    // wall's columns, studs and braces (COM-01).
    const bool leanTo = storeys == 2 && ref == "second_fl";
    ring(Region::of(area), "eave_beam", ref, z, stage, prefix + "/eaves", false, true,
         leanTo ? std::function<bool(bool, int, int)>([&](bool along, int line, int k) {
           return (along ? upper.bayX(k, line) : upper.bayY(line, k)) == 1;
         })
                : std::function<bool(bool, int, int)>());
    // Ties on the interior lines only: the end lines already have the eave beams of the ring.
    for (int i = (alongX ? area.x0 : area.y0) + 1; i < (alongX ? area.x1 : area.y1); ++i) {
      if ((alongX ? secondaryX : secondaryY).count(i)) continue;  // lane gridframe: no tie on a secondary line
      member("roof_beam", prefix + "/tie/" + std::to_string(i),
             alongX ? at(i, area.y0, z) : at(area.x0, i, z), alongX ? at(i, area.y1, z) : at(area.x1, i, z),
             ref, ref, stage);
    }
    const double a0 = alongX ? x(area.x0) : y(area.y0), a1 = alongX ? x(area.x1) : y(area.y1);
    const double c0 = alongX ? y(area.y0) : x(area.x0), c1 = alongX ? y(area.y1) : x(area.x1),
                 middle = (c0 + c1) / 2;
    auto roofZ = [&](double cross) {
      return z + pitch * (kind == "gable" ? (middle - c0) - std::abs(cross - middle)
                                          : (reverse ? c1 - cross : cross - c0));
    };
    auto p = [&](double along, double cross, double h) {
      return alongX ? gp_Pnt(along, cross, h) : gp_Pnt(cross, along, h);
    };
    // Lane examplefix1: the 桁 on the eaves' lines out to the verges
    for (const double cross : {c0, c1})
      if (gableOver > 0 && (kind == "gable" || roofZ(cross) <= z + 1e-6))
        runEaveToVerge(p(a0 - gableOver, cross, z), p(a1 + gableOver, cross, z), Region::of(area), prefix + "/eaves", leanTo);
    farEavesToCorners();
    // the high side of a lean-to lies on the second storey's wall
    const double high = reverse ? c0 : c1;
    const bool againstWall = leanTo && kind != "gable" && alongUpperSide(p(a0, high, 0), p(a1, high, 0));
    std::vector<double> crosses;
    if (alongX)
      for (int j = area.y0; j <= area.y1; ++j) crosses.push_back(y(j));
    else
      for (int i = area.x0; i <= area.x1; ++i) crosses.push_back(x(i));
    if (kind == "gable") crosses.push_back(middle);
    std::sort(crosses.begin(), crosses.end());
    crosses.erase(std::unique(crosses.begin(), crosses.end()), crosses.end());
    int k = 0;
    for (double cross : crosses) {
      const std::string role = kind == "gable" && std::abs(cross - middle) < 1e-6 ? "ridge" : "purlin";
      const std::string key = prefix + "/purlin/" + std::to_string(k++);
      // On an eave line the eave beam already carries the rafters at this height: a purlin
      // there would be a duplicate in the same place. (The key number is still used up, so
      // the other purlins keep their keys.)
      if (role == "purlin" && roofZ(cross) <= z + 1e-6) continue;
      if (againstWall && std::abs(cross - high) < 1e-6) continue;  // lane upperfree: in the wall
      member(role, key, p(a0 - gableOver, cross, roofZ(cross)), p(a1 + gableOver, cross, roofZ(cross)), ref,
             ref, stage);
      const auto& alongLines = alongX ? grid.x : grid.y;
      for (const auto& axis : alongLines)
        if (axis.offset >= a0 - 1e-6 && axis.offset <= a1 + 1e-6) {
          const double top = roofZ(cross) - section(role).depth;
          if (top > z + 1)
            member("roof_post", key + "/post/" + axis.id, p(axis.offset, cross, z),
                   p(axis.offset, cross, top), ref, ref, stage, 0);
        }
    }
    // Lane roofdraw: the outermost rafters' outer faces on the verge (they stood centred on it, half their width
    // outside the roof).
    const double verge = std::min(section("rafter").width / 2, gableOver > 0 ? gableOver : 0.0);
    const auto ps =
        positions(a0 - gableOver + verge, a1 + gableOver - verge,
                  integer(inputs, "rafter_divisions", defaults.at("rafter_divisions"), 1, 12), "rafter");
    // Rafters sit on the purlins, ridge and eave beams (whose tops follow roofZ): the rafter
    // axis is its top edge, lifted by its depth measured plumb, so its underside is on the plane through the middle
    // of their tops, which is the underside of the roof drawn over them (lane roofdraw: so the rafters lie in the
    // roof's 垂木 layer and never stand through its top; they were lifted by the slope's rise across half a
    // support to clear its uphill edge, 24 mm at 4 寸, and stood through a roof 73 thick). The seat (the support's
    // edge planed to the slope, 小返り) is not modelled: check_frame counts that wedge as the seat, not a clash.
    const double lift = section("rafter").depth * std::sqrt(1 + pitch * pitch);
    auto rafterZ = [&](double cross) { return roofZ(cross) + lift; };
    int n = 0;
    for (double along : ps) {
      const std::string key = prefix + "/rafter/" + std::to_string(n++);
      if (kind == "gable") {
        member("rafter", key + "/left", p(along, c0 - over, rafterZ(c0 - over)),
               p(along, middle, rafterZ(middle)), ref, ref, stage);
        pieces.back().stagger = prefix + "/rafter/left";
        member("rafter", key + "/right", p(along, middle, rafterZ(middle)),
               p(along, c1 + over, rafterZ(c1 + over)), ref, ref, stage);
        pieces.back().stagger = prefix + "/rafter/right";
      } else if (againstWall) {
        // lane upperfree: from the eave up to the wall's face, its end cut's lower corner clear of the wall
        double wallHalf = upperWallHalf();
        const double corner = section("rafter").depth * pitch / std::sqrt(1 + pitch * pitch);
        const gp_Pnt atWall = p(along, reverse ? c0 : c1, 0);
        wallHalf += sheetsOut(std::pair{atWall.X(), atWall.Y()});  // lane houses7
        const double low = reverse ? c1 + over : c0 - over, top = reverse ? c0 + wallHalf + corner : c1 - wallHalf - corner;
        member("rafter", key, p(along, low, rafterZ(low)), p(along, top, rafterZ(top)), ref, ref, stage);
        pieces.back().stagger = prefix + "/rafter";
        pieces.back().attributes["upper_wall_end"] = "end";
      } else {
        member("rafter", key, p(along, c0 - over, rafterZ(c0 - over)), p(along, c1 + over, rafterZ(c1 + over)),
               ref, ref, stage);
        pieces.back().stagger = prefix + "/rafter";
      }
    }
  }
  // Lane lshape: the roof frame over a one-storey L: the eave beams round its outline and the roof beams across it
  // (inside the plan), as roofArea() makes them over a rectangle; no purlins, ridge, posts or rafters (an L's roof
  // has a valley and its form, hip or gable, is the designer's).
  // Lane upperfree: also the lean-tos (下屋) round a second storey that is not a rectangle inside the first (lower):
  // their 桁 not along the second storey's wall (the 胴差 runs there), the roof beams inside them.
  void roofOutline(const Region& area, const std::string& ref, const std::string& prefix, bool lower = false) {
    const std::string stage = "小屋組";
    const double z = height(ref);
    ring(area, "eave_beam", ref, z, stage, prefix + "/eaves", false, true,
         lower ? std::function<bool(bool, int, int)>([&](bool along, int line, int k) {
           return (along ? upper.bayX(k, line) : upper.bayY(line, k)) == 1;
         })
               : std::function<bool(bool, int, int)>());
    for (int line = (axisX ? area.x0 : area.y0) + 1; line < (axisX ? area.x1 : area.y1); ++line)
      for (int k = axisX ? area.y0 : area.x0; k < (axisX ? area.y1 : area.x1);) {
        if ((axisX ? secondaryX : secondaryY).count(line)) break;  // lane gridframe: no tie on a secondary line
        const auto inside = [&](int n) { return (axisX ? area.bayY(line, n) : area.bayX(n, line)) == 2; };
        if (!inside(k)) { ++k; continue; }
        const int start = k;
        while (k < (axisX ? area.y1 : area.x1) && inside(k)) ++k;
        member("roof_beam", prefix + "/tie/" + std::to_string(line) + "/" + std::to_string(start) + "-" + std::to_string(k),
               axisX ? at(line, start, z) : at(start, line, z), axisX ? at(line, k, z) : at(k, line, z), ref, ref,
               stage);
      }
    if (lower)
      warnings.push_back("下屋（2階がL字・張り出し・凹凸の時）の小屋組は、桁と小屋梁までです。母屋・小屋束・垂木は作っていません"
                         "（片流れの向き・谷・2階の壁との取り合いは設計で決めて、屋根を描いてから作り直すと、屋根の形に合わせます）。");
    else
      warnings.push_back("L 字の平屋の小屋組は、桁と小屋梁までです。母屋・棟木・小屋束・垂木は作っていません"
                         "（屋根の形と谷は設計で決めて、屋根を別に作ります）。");
  }
  // The cells of a rectangle that are in a region, as rectangles: from the lowest row up, each as wide as its row
  // goes, then as tall as the rows above are as wide (a rectangle wholly in the region is itself).
  static std::vector<Rect> cutTo(const Region& region, const Rect& r) {
    std::set<std::pair<int, int>> left;
    for (int j = r.y0; j < r.y1; ++j)
      for (int i = r.x0; i < r.x1; ++i)
        if (region.cell(i, j)) left.emplace(i, j);
    std::vector<Rect> out;
    for (int j = r.y0; j < r.y1; ++j)
      for (int i = r.x0; i < r.x1; ++i) {
        if (!left.count({i, j})) continue;
        int u = i;
        while (u < r.x1 && left.count({u, j})) ++u;
        int v = j + 1;
        for (; v < r.y1; ++v) {
          bool row = true;
          for (int k = i; k < u && row; ++k) row = left.count({k, v}) > 0;
          if (!row) break;
        }
        for (int a = i; a < u; ++a)
          for (int b = j; b < v; ++b) left.erase({a, b});
        out.push_back({i, u, j, v});
      }
    return out;
  }
  // ---- Lane frame-roof (roadmap C2-5, docs/lanes/frame-roof.md): the 小屋組 follows the roofs in the model ----
  // inputs.roof_fit: auto (default) | off. With auto, a roof made by the roof tool (create_roof: 切妻・寄棟・片流れ,
  // an L with its valley, cut by the upper storey) standing over a part of the frame gives that part its 小屋組:
  // the rafters along each plane's fall from the eave's edge to the ridge / hip / valley / wall, the purlins on the
  // grid lines across the fall, the ridges, the hip and valley rafters (隅木・谷木) on the lines where the planes
  // meet, and a post (小屋束) wherever one of those passes over a beam on a grid line. The 桁 stay on the frame's
  // levels (the roof is not moved and the frame's heights are not changed: a roof that bears at another height is
  // told). A part with no roof over it is made as before, and so is a roof of the frame's own form (a 切妻 / 片流れ
  // over the rectangle with the frame's pitch and overhangs): the same parts with the same keys.
  json roofFitNotes = json::array();
  std::vector<construction::RoofFit> modelRoofs;
  struct RoofZone {
    Region area;
    // The rectangles the area is framed by, each with the way its ridge runs when no roof says so.
    std::vector<std::pair<Rect, bool>> parts;
    std::string ref, prefix, name, label;  // name: main | lower; label: as told to people
    bool lower = false;
  };
  static std::string mm(double value) {
    const long long n = std::llround(std::abs(value));
    const std::string digits = std::to_string(n);
    std::string out = value < -0.5 ? "-" : "";
    for (std::size_t i = 0; i < digits.size(); ++i) {
      if (i && (digits.size() - i) % 3 == 0) out += ",";
      out += digits[i];
    }
    return out;
  }
  static std::string roofKindName(const std::string& kind) {
    return kind == "hip" ? "寄棟" : kind == "shed" ? "片流れ" : "切妻";
  }
  static int cellsUnder(const Region& area, const construction::RoofFit& roof, const Plan& plan) {
    int n = 0;
    for (int i = area.x0; i < area.x1; ++i)
      for (int j = area.y0; j < area.y1; ++j)
        if (area.cell(i, j) && roof.planeAt((plan.x(i) + plan.x(i + 1)) / 2, (plan.y(j) + plan.y(j + 1)) / 2) >= 0) ++n;
    return n;
  }
  // The roofs over a rectangle are the roof roofArea() frames (the frame's own 切妻 / 片流れ with its pitch and
  // overhangs): the same heights over the whole of it, and nothing beyond its edges.
  bool sameAsBuiltIn(const Rect& area, const std::string& ref, const std::vector<const construction::RoofFit*>& roofs) const {
    const double z = height(ref);
    const double a0 = (axisX ? x(area.x0) : y(area.y0)) - gableOver, a1 = (axisX ? x(area.x1) : y(area.y1)) + gableOver;
    const double c0 = axisX ? y(area.y0) : x(area.x0), c1 = axisX ? y(area.y1) : x(area.x1), middle = (c0 + c1) / 2;
    const auto over_ = [&](double along, double cross) -> std::optional<double> {
      const double px = axisX ? along : cross, py = axisX ? cross : along;
      for (const auto* r : roofs)
        if (const int k = r->planeAt(px, py); k >= 0) return r->planes[k].z(px, py);
      return std::nullopt;
    };
    for (const double fa : {.03, .27, .49, .73, .97})
      for (const double fc : {.03, .27, .49, .73, .97}) {
        const double along = a0 + fa * (a1 - a0), cross = c0 - over + fc * (c1 - c0 + 2 * over);
        const double own = z + pitch * (roof == "gable" ? (middle - c0) - std::abs(cross - middle) : cross - c0);
        const auto there = over_(along, cross);
        if (!there || std::abs(*there - own) > .5) return false;
      }
    for (const double f : {.25, .75}) {
      const double along = a0 + f * (a1 - a0), cross = c0 - over + f * (c1 - c0 + 2 * over);
      if (over_(a0 - 5, cross) || over_(a1 + 5, cross) || over_(along, c0 - over - 5) || over_(along, c1 + over + 5))
        return false;
    }
    return true;
  }
  // Lane upperfree: the second storey's walls are its outline's sides, corner to corner (a rectangle's four, an L's six).
  // A plan point strictly inside one (not at its ends): 1 on a side x = const, 2 on a side y = const, 0 on none.
  int onUpperSide(double px, double py) const {
    for (const auto& s : upper.sides())
      if (!s.alongX && std::abs(px - x(s.line)) < 1 && py > y(s.from) + 1 && py < y(s.to) - 1) return 1;
    for (const auto& s : upper.sides())
      if (s.alongX && std::abs(py - y(s.line)) < 1 && px > x(s.from) + 1 && px < x(s.to) - 1) return 2;
    return 0;
  }
  // Lane houses7: how far the 面材 of the second storey's bearing walls (inputs.panels) stand out of the outer face of those
  // walls: the thickest on the side through the plan point; anywhere on the outline without a point; 0 with none. The
  // sheets go on first and run past the 下屋's roof (they are not cut round it): the 垂木掛け goes on over them, and what
  // stops at the wall's face stops at theirs.
  double sheetsOut(std::optional<std::pair<double, double>> at = {}) const {
    const json given = inputs.value("panels", json::array());
    if (storeys != 2 || !given.is_array()) return 0;
    double out = 0;
    const auto pair = [](const json& e, const char* k) {
      return e.is_object() && e.contains(k) && e.at(k).is_array() && e.at(k).size() == 2 && e.at(k)[0].is_number_integer() && e.at(k)[1].is_number_integer();
    };
    for (const auto& s : upper.sides()) {
      if (at) {
        const double off = s.alongX ? at->second - y(s.line) : at->first - x(s.line), along = s.alongX ? at->first : at->second;
        if (std::abs(off) > 1 || along < (s.alongX ? x(s.from) : y(s.from)) - 1 || along > (s.alongX ? x(s.to) : y(s.to)) + 1) continue;
      }
      for (const auto& e : given) {
        if (!pair(e, "from") || !pair(e, "to") || !e.contains("storey") || e.at("storey") != 2) continue;
        const int i = e.at("from")[0], j = e.at("from")[1], u = e.at("to")[0], v = e.at("to")[1];
        if ((i != u && j != v) || (i == u && j == v) || (j == v) != s.alongX || (s.alongX ? j : i) != s.line) continue;
        if (std::max(s.alongX ? i : j, s.alongX ? u : v) <= s.from || std::min(s.alongX ? i : j, s.alongX ? u : v) >= s.to) continue;
        const PanelSide side = panelSign(e, s.alongX, i, j, u, v, upper);
        if (!side.outline || side.sign != (side.outsideNegative ? -1 : 1)) continue;  // on the room's face
        out = std::max(out, e.contains("thickness_mm") && e.at("thickness_mm").is_number() ? std::max(3.0, e.at("thickness_mm").get<double>()) : 9.0);
      }
    }
    return out;
  }
  // The plan line a-b lying on one of those sides over part of it.
  bool alongUpperSide(const gp_Pnt& a, const gp_Pnt& b) const {
    for (const auto& s : upper.sides()) {
      if (s.alongX) {
        const double w = y(s.line);
        if (std::abs(a.Y() - w) < 1 && std::abs(b.Y() - w) < 1 && std::max(a.X(), b.X()) > x(s.from) + 1 &&
            std::min(a.X(), b.X()) < x(s.to) - 1)
          return true;
      } else {
        const double w = x(s.line);
        if (std::abs(a.X() - w) < 1 && std::abs(b.X() - w) < 1 && std::max(a.Y(), b.Y()) > y(s.from) + 1 &&
            std::min(a.Y(), b.Y()) < y(s.to) - 1)
          return true;
      }
    }
    return false;
  }
  // The highest beam (桁・小屋梁・胴差・床梁, level) under a plan point, its top between `low` and `high`.
  std::optional<double> bearerTop(double px, double py, double low, double high) const {
    static const std::set<std::string> roles = {"eave_beam", "roof_beam", "rim_beam", "floor_beam"};
    std::optional<double> best;
    for (const auto& s : pieces) {
      if (!s.hardware.empty() || !roles.count(s.role) || std::abs(s.from.Z() - s.to.Z()) > 1e-6) continue;
      const double top = s.from.Z();
      if (top < low || top > high || (best && top <= *best)) continue;
      const double dx = s.to.X() - s.from.X(), dy = s.to.Y() - s.from.Y(), span2 = dx * dx + dy * dy;
      if (span2 < 1e-9) continue;
      const double t = std::clamp(((px - s.from.X()) * dx + (py - s.from.Y()) * dy) / span2, 0.0, 1.0);
      if (std::hypot(px - s.from.X() - t * dx, py - s.from.Y() - t * dy) <= 1) best = top;
    }
    return best;
  }
  // Lane shapes3 (C-1): 段違いの屋根. Where a roof's edge lies on a grid line and another roof of the same zone goes on from
  // there, one of the two carries what stands on that line (小屋束・母屋), or both stood in the same place: the higher one;
  // of two at one height (`level`), the first. The lower one's members stop at the face of the higher one's 小屋束.
  struct RoofStep {
    bool alongX;
    double w, lo, hi;  // the line, and where along it
    bool level;
    std::string ref;
    int line;
  };
  std::map<std::string, std::vector<RoofStep>> roofSteps;  // by the roof that gives way
  double stepHalf() const {
    const geom::Section post = section("roof_post");
    return std::max({post.width, post.depth, section("purlin").width, section("ridge").width}) / 2;
  }
  void findRoofSteps(const std::vector<const construction::RoofFit*>& roofs, const RoofZone& zone) {
    const double zRing = height(zone.ref);
    std::set<std::pair<std::string, std::string>> overrun;
    for (std::size_t n = 0; n < roofs.size(); ++n)
      for (std::size_t m = 0; m < roofs.size(); ++m) {
        if (n == m) continue;
        for (const bool alongX : {true, false}) {
          const auto& lines = alongX ? grid.y : grid.x;
          for (std::size_t line = 0; line < lines.size(); ++line)
            for (const int sign : {1, -1}) {
              const double w = lines[line].offset, mine = w + sign * 10, theirs = w - sign * 10;
              const auto stretch = [&](const construction::RoofFitPlane& p, double at) {
                return alongX ? p.clip(0, at, 1, 0) : p.clip(at, 0, 0, 1);
              };
              for (const auto& p : roofs[n]->planes)
                for (const auto& [a0, a1] : stretch(p, mine))
                  for (const auto& q : roofs[m]->planes)
                    for (const auto& [b0, b1] : stretch(q, theirs)) {
                      const double lo = std::max(a0, b0), hi = std::min(a1, b1), mid = (lo + hi) / 2;
                      if (hi - lo < 100) continue;
                      if ((alongX ? roofs[n]->planeAt(mid, theirs) : roofs[n]->planeAt(theirs, mid)) >= 0) {  // it goes on past the line
                        // only its overhang, under (or into) the higher roof: told, the edge should have none there
                        const double zn = alongX ? p.z(mid, w) : p.z(w, mid), zm = alongX ? q.z(mid, w) : q.z(w, mid);
                        const auto inOutline = [&](double at) {
                          const double px = alongX ? mid : at, py = alongX ? at : mid;
                          const auto& o = roofs[n]->outline;
                          bool in = false;
                          for (std::size_t i = 0, j = o.size() - 1; i < o.size(); j = i++)
                            if ((o[i].y > py) != (o[j].y > py) && px < (o[j].x - o[i].x) * (py - o[i].y) / (o[j].y - o[i].y) + o[i].x) in = !in;
                          return in;
                        };
                        if (zn < zm - 1 && inOutline(mine) && !inOutline(theirs)) overrun.emplace(roofs[n]->name, lines[line].name);
                        continue;
                      }
                      const double zp = alongX ? p.z(mid, w) : p.z(w, mid), zq = alongX ? q.z(mid, w) : q.z(w, mid);
                      const bool level = std::abs(zp - zq) <= 1;
                      if (level ? m > n || zp <= zRing + 1 : zq < zp) continue;
                      roofSteps[roofs[n]->id].push_back({alongX, w, lo, hi, level, zone.ref, static_cast<int>(line)});
                    }
            }
        }
      }
    for (const auto& [name, line] : overrun)
      warnings.push_back("屋根「" + name + "」の軒やけらばの出が、" + line + " 通りを越えて高い方の屋根の下に入っています（屋根と小屋組が重なります）。"
                         "屋根の編集（change_roof）で、その通りの辺を壁に当たる辺（wall_sides、出なし）にしてから、架構を作り直します。");
  }
  // Lane shapes3 (E-4): how long a 火打 across the corner (px, py) can be along each side, `d` asked: where a bay beside the corner
  // is narrow (500 at the end of a grid of 1,000) the beam on the next line runs through it. It stops short of that beam; under
  // 300 there is no room for one (as asked: check_frame COM-01 tells).
  int cornerBracesShortened = 0;
  double cornerBrace(double px, double py, double sx, double sy, double d, double z) {
    const geom::Section own = section("horizontal_brace");
    double fits = d;
    for (const auto& p : pieces) {
      if (!p.hardware.empty() || p.role == "horizontal_brace" || p.role == "floor_sheathing" || std::abs(p.from.Z() - p.to.Z()) > 1e-6) continue;
      if (p.from.Z() - p.section.depth > z - 1 || p.from.Z() < z - own.depth + 1) continue;
      for (const bool alongX : {true, false}) {
        if (std::abs(alongX ? p.from.Y() - p.to.Y() : p.from.X() - p.to.X()) > 1e-6) continue;
        const double away = alongX ? (p.from.Y() - py) * sy : (p.from.X() - px) * sx;
        const double u = alongX ? (p.from.X() - px) * sx : (p.from.Y() - py) * sy, v = alongX ? (p.to.X() - px) * sx : (p.to.Y() - py) * sy;
        if (away < 100 || std::max(u, v) < 1 || std::min(u, v) > d) continue;
        if (std::min(u, v) + away > d + own.width) continue;  // it starts past the 火打
        const double room = away - p.section.width / 2 - own.width * std::sqrt(.5) - 1;
        if (room < fits) fits = room;
      }
    }
    if (fits > d - 1 || fits < 300) return d;
    ++cornerBracesShortened;
    return fits;
  }
  // The 小屋組 of one roof: what stands on the beams (made before, fitBeams()).
  json fitRoof(const construction::RoofFit& fit, const RoofZone& zone) {
    const std::string stage = "小屋組", prefix = "roof/fit/" + fit.id, ref = zone.ref;
    const double zRing = height(ref), low = supportTop(ref) - 1;
    const geom::Section purlin = section("purlin"), ridge = section("ridge"), rafter = section("rafter");
    const std::size_t first = pieces.size();
    // The lowest underside of what passes over each grid-line crossing (0.1 mm): one post there.
    std::map<std::pair<long long, long long>, double> tops;
    const auto carried = [&](const gp_Pnt& a, const gp_Pnt& b, double drop) {
      const double dx = b.X() - a.X(), dy = b.Y() - a.Y();
      const auto offer = [&](double t) {
        if (t < -1e-9 || t > 1 + 1e-9) return;
        const std::pair<long long, long long> k{std::llround((a.X() + t * dx) * 10), std::llround((a.Y() + t * dy) * 10)};
        const double top = a.Z() + t * (b.Z() - a.Z()) - drop;
        const auto it = tops.find(k);
        if (it == tops.end()) tops[k] = top;
        else it->second = std::min(it->second, top);
      };
      if (std::abs(dx) > 1e-6)
        for (const auto& g : grid.x) offer((g.offset - a.X()) / dx);
      if (std::abs(dy) > 1e-6)
        for (const auto& g : grid.y) offer((g.offset - a.Y()) / dy);
    };
    // Along the upper storey's wall (a lean-to's top): the rafters end on the wall there (its 胴差 and columns; the
    // ledger on their face, 垂木掛け, is not modelled), so no purlin runs through the columns.
    const auto alongUpperWall = [&](const gp_Pnt& a, const gp_Pnt& b) { return zone.lower && alongUpperSide(a, b); };
    // Lane shapes3 (C-1): the lines where a higher roof of the zone (or one as high, made before) stands on (RoofStep).
    const std::vector<RoofStep> steps = roofSteps.count(fit.id) ? roofSteps.at(fit.id) : std::vector<RoofStep>{};
    const auto stepAt = [&](double px, double py, bool levelToo) -> const RoofStep* {
      for (const auto& t : steps)
        if ((levelToo || !t.level) && std::abs((t.alongX ? py : px) - t.w) < 1 && (t.alongX ? px : py) > t.lo - 1 && (t.alongX ? px : py) < t.hi + 1)
          return &t;
      return nullptr;
    };
    const auto alongStep = [&](const gp_Pnt& a, const gp_Pnt& b, bool levelToo) {
      const RoofStep* t = stepAt((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2, levelToo);
      return t && std::abs(t->alongX ? a.Y() - b.Y() : a.X() - b.X()) < 1;
    };
    // A column standing through the place of a post (the upper storey's, at the wall): it carries what is there.
    const auto columnAt = [&](double px, double py, double from, double to) {
      for (const auto& s : pieces)
        if (s.hardware.empty() &&
            (s.role == "column" || s.role == "through_column" || (!steps.empty() && s.role == "roof_post")) &&  // shapes3: the other roof's 束
            std::hypot(s.from.X() - px, s.from.Y() - py) <= 1 && std::min(s.from.Z(), s.to.Z()) < to - 1 &&
            std::max(s.from.Z(), s.to.Z()) > from + 1)
          return true;
      return false;
    };
    // Lane frame238b: the upper storey's wall's half-thickness (its columns' and studs'), and the place where a member's
    // end lies on that wall's line (a lean-to's 垂木・棟木・母屋・隅木・谷木 running up to the wall). There the end
    // stops at the wall's face (the ledger or hanger on it, 垂木掛け・受け材, is not modelled): drawn to the wall's
    // centre line it went through the wall's studs and, between its columns, through its braces (令45条4項: a brace is
    // not notched; examples F・N・H, COM-01). A 棟木・母屋・隅木・谷木 whose end meets a column there keeps it in the
    // column (the 仕口 into its side, as before); a 垂木 always stops at the face.
    double wallHalf = upperWallHalf();
    const auto wallAxisAt = [&](const gp_Pnt& p) -> int {  // 1: a wall x = const, 2: y = const, 0: none
      return zone.lower ? onUpperSide(p.X(), p.Y()) : 0;
    };
    // The member a-b (its section's depth `depth`) with its ends on the wall moved back along it to the wall's face
    // (`keepAtColumns`: not where a column of the wall stands at the end); a sloped one by the rise of its end cut's
    // end cut's corner too (the cut is square to its axis), so no corner stays in the wall. Returns which ends moved (1: a,
    // 2: b), told on the part (upper_wall_end) for check_frame COM-02: its 受け on the wall is not modelled.
    int wallStops = 0, stepStops = 0;
    const auto stopAtUpperWall = [&](gp_Pnt& a, gp_Pnt& b, bool keepAtColumns, double depth) {
      int moved = 0;
      for (gp_Pnt* end : {&a, &b}) {
        const gp_Pnt& other = end == &a ? b : a;
        int axis = wallAxisAt(*end);
        const RoofStep* step = axis ? nullptr : stepAt(end->X(), end->Y(), false);
        if (step) axis = step->alongX ? 2 : 1;
        if (!axis) continue;
        const double half = step ? stepHalf() : wallHalf;
        const double across = axis == 1 ? std::abs(other.X() - end->X()) : std::abs(other.Y() - end->Y());
        const double run = std::hypot(other.X() - end->X(), other.Y() - end->Y());
        if (across < half + 1 || run < 1) continue;  // along the wall, or too short to stop
        if (keepAtColumns && columnAt(end->X(), end->Y(), std::min(a.Z(), b.Z()) - 1, std::max(a.Z(), b.Z()) + 1)) continue;
        const double slope = std::abs(other.Z() - end->Z()) / run;
        // in plan, along the member: the end cut's far corner, the whole depth off the axis (it is the section's top
        // or its middle, whichever the member is drawn on)
        const double corner = depth * slope / std::sqrt(1 + slope * slope);
        const double face = half + (keepAtColumns || step ? 0.0 : sheetsOut(std::pair{end->X(), end->Y()}));  // lane houses7: a 垂木 at the 面材's face
        const double f = (face + corner * across / run) / across;
        end->SetCoord(end->X() + (other.X() - end->X()) * f, end->Y() + (other.Y() - end->Y()) * f,
                      end->Z() + (other.Z() - end->Z()) * f);
        moved |= end == &a ? 1 : 2;
        ++(step ? stepStops : wallStops);
      }
      return moved;
    };
    const auto markWallEnds = [&](const std::string& key, int moved) {
      if (!moved) return;
      for (auto it = pieces.rbegin(); it != pieces.rend(); ++it)
        if (it->key == key && it->hardware.empty()) {
          it->attributes["upper_wall_end"] = moved == 3 ? "both" : moved == 1 ? "start" : "end";
          break;
        }
    };
    // 棟木 on the level lines; 隅木・谷木 on the falling ones, their underside on the line (they sit on the ends
    // of the purlins and on the 桁's corner, as the rafters sit on the purlins).
    int ridges = 0, hips = 0, valleys = 0;
    for (const auto& l : fit.lines) {
      const double run = std::hypot(l.to.X() - l.from.X(), l.to.Y() - l.from.Y());
      if (run < 100) continue;
      if (l.kind == construction::RoofFitLine::Kind::Ridge) {
        gp_Pnt a = l.from, b = l.to;
        const std::string key = prefix + "/ridge/" + std::to_string(ridges++);
        const int moved = stopAtUpperWall(a, b, true, ridge.depth);  // lane frame238b
        member("ridge", key, a, b, ref, ref, stage);
        markWallEnds(key, moved);
        carried(a, b, ridge.depth);
        continue;
      }
      const bool hip = l.kind == construction::RoofFitLine::Kind::Hip;
      // Lane ownerans1: its own section (member_sections, set_frame_member_sections / the screen's 断面) sets its seat and
      // the posts under it too (they took the role's before, so a deeper 隅木 chosen for one piece hung through them).
      const std::string key = prefix + (hip ? "/hip/" + std::to_string(hips) : "/valley/" + std::to_string(valleys));
      const geom::Section s = memberSection(hip ? "hip_rafter" : "valley_rafter", key).value_or(section(hip ? "hip_rafter" : "valley_rafter"));
      // Lane roofdraw: their top on the line of the rafters' tops (the two planes' rafters meet over it), so they
      // lie in the roof's 垂木 layer too; a deeper one hangs below the line (its seat on the 桁's corner and the
      // purlins' ends is not modelled). They stood with their underside on the line, through the roof's top.
      double flush = 1e300;
      for (const int k : l.planes)
        if (k >= 0 && k < static_cast<int>(fit.planes.size())) {
          const double sk = fit.planes[static_cast<std::size_t>(k)].slope();
          flush = std::min(flush, rafter.depth * std::sqrt(1 + sk * sk));
        }
      const double slope = (l.to.Z() - l.from.Z()) / run, drop = s.depth * std::sqrt(1 + slope * slope);
      // A 隅木's top is level across its width while the planes fall away from the line on both sides: lowered by
      // that fall across half its width, so its edges stay under the rafters' tops (its top is planed to the two
      // slopes in fact: not modelled). A 谷木's planes rise away from it: nothing to lower.
      double fall = 0;
      if (hip)
        for (const int k : l.planes)
          if (k >= 0 && k < static_cast<int>(fit.planes.size())) {
            const auto& plane = fit.planes[static_cast<std::size_t>(k)];
            fall = std::max(fall, std::abs(plane.a * -(l.to.Y() - l.from.Y()) + plane.b * (l.to.X() - l.from.X())) / run * s.width / 2);
          }
      const double up = flush < 1e299 ? flush - fall : drop;
      gp_Pnt a = l.from.Translated(gp_Vec(0, 0, up)), b = l.to.Translated(gp_Vec(0, 0, up));
      ++(hip ? hips : valleys);
      const int moved = stopAtUpperWall(a, b, true, s.depth);  // lane frame238b
      member(hip ? "hip_rafter" : "valley_rafter", key, a, b, ref, ref, stage);
      markWallEnds(key, moved);
      carried(a, b, drop);
    }
    // Lane workset2 (例題K): the parts of a 母屋's level line where no 棟木 runs. The line of a ridge that stops short (an L's,
    // where the higher wing's plane goes on up) goes on as a 母屋: with the whole line taken for the ridge by its middle, the
    // rafters past the ridge's end were left without it.
    // Lane shapes3 (E-3): a 棟木 off the grid (a width that is no even number of bays) stands beside the grid line's 母屋: closer than
    // both can stand apart (their half widths and 100 between), the 棟木 carries the rafters there and no 母屋 is made.
    const double beside = (ridge.width + purlin.width) / 2 + 100;
    const auto besideRidges = [&](const gp_Pnt& a, const gp_Pnt& b) {
      const gp_Vec along(a, b);
      const double length = along.Magnitude();
      std::vector<std::pair<double, double>> taken, out;
      for (const auto& l : fit.lines) {
        if (l.kind != construction::RoofFitLine::Kind::Ridge) continue;
        const double p = gp_Vec(a, l.from).Dot(along) / length, q = gp_Vec(a, l.to).Dot(along) / length;
        const auto off = [&](const gp_Pnt& r, double t) { return r.Distance(a.Translated(along * (t / length))); };
        if (std::abs(q - p) > 1 && off(l.from, p) < beside && off(l.to, q) < beside) taken.emplace_back(std::min(p, q), std::max(p, q));
      }
      std::sort(taken.begin(), taken.end());
      double from = 0;
      for (const auto& [p, q] : taken) {
        if (p - from >= 100) out.emplace_back(from / length, std::min(p, length) / length);
        from = std::max(from, q);
      }
      if (length - from >= 100) out.emplace_back(from / length, 1.0);
      return out;
    };
    const int divisions = integer(inputs, "rafter_divisions", defaults.at("rafter_divisions"), 1, 12);
    for (std::size_t k = 0; k < fit.planes.size(); ++k) {
      const auto& plane = fit.planes[k];
      const double s = plane.slope(), gx = plane.a / s, gy = plane.b / s;  // (gx, gy): uphill in plan
      // The plane's extent along its contours (u) and uphill (v).
      double u0 = 1e300, u1 = -1e300, v1 = -1e300;
      for (const auto& face : plane.faces)
        for (const auto& loop : face)
          for (const auto& q : loop) {
            u0 = std::min(u0, -gy * q.x + gx * q.y);
            u1 = std::max(u1, -gy * q.x + gx * q.y);
            v1 = std::max(v1, gx * q.x + gy * q.y);
          }
      // Lane examplefix1: the 桁 on the plane's eave line, out to the verges the plane has there (a 寄棟's ends at its corners).
      if (std::abs(gx) < 1e-9 || std::abs(gy) < 1e-9) {
        const double v = (fit.bearing - plane.c) / s, ox = v * gx, oy = v * gy;
        for (const auto& [t0, t1] : plane.clip(ox, oy, -gy, gx))
          if (t1 - t0 >= 100)
            runEaveToVerge(gp_Pnt(ox - gy * t0, oy + gx * t0, zRing), gp_Pnt(ox - gy * t1, oy + gx * t1, zRing), zone.area,
                           zone.prefix + "/eaves", zone.lower);
      }
      // 母屋: level lines on the plane, on the grid lines across its fall (a fall not along the grid: a module apart
      // uphill from where the roof bears), above the 桁.
      std::vector<std::pair<double, double>> origins;
      if (std::abs(gy) < 1e-9)
        for (const auto& g : grid.x) origins.emplace_back(g.offset, 0.0);
      else if (std::abs(gx) < 1e-9)
        for (const auto& g : grid.y) origins.emplace_back(0.0, g.offset);
      else
        for (double v = (fit.bearing - plane.c) / s + module; v < v1; v += module) origins.emplace_back(v * gx, v * gy);
      int number = 0;
      for (const auto& [ox, oy] : origins) {
        const int index = number++;  // used up, so the other purlins keep their keys
        const double zp = plane.z(ox, oy);
        if (zp <= zRing + 1e-6) continue;
        int part = 0;
        for (const auto& [t0, t1] : plane.clip(ox, oy, -gy, gx)) {
          if (t1 - t0 < 100) continue;
          const gp_Pnt whole0(ox - gy * t0, oy + gx * t0, zp), whole1(ox - gy * t1, oy + gx * t1, zp);
          for (const auto& [f0, f1] : besideRidges(whole0, whole1)) {
            gp_Pnt a = whole0.Translated(gp_Vec(whole0, whole1) * f0), b = whole0.Translated(gp_Vec(whole0, whole1) * f1);
            if (alongUpperWall(a, b) || alongStep(a, b, true)) continue;  // the wall, or the other roof's 母屋, is there
            const std::string key = prefix + "/purlin/" + std::to_string(k) + "/" + std::to_string(index) +
                                    (part ? "/" + std::to_string(part) : std::string());
            const int moved = stopAtUpperWall(a, b, true, purlin.depth);  // lane frame238b
            member("purlin", key, a, b, ref, ref, stage);
            markWallEnds(key, moved);
            ++part;
            carried(a, b, purlin.depth);
          }
        }
      }
      // 垂木: along the fall, over the whole plane (to the eave's edge, the verge, the 隅木・谷木, the wall).
      // Their underside on the plane (the roof's underside), as roofArea()'s.
      if (u1 - u0 < 100) continue;
      const double lift = rafter.depth * std::sqrt(1 + s * s);
      number = 0;
      // (the outermost ones' outer faces on the plane's edge: lane roofdraw)
      // Lane frame238: an edge of a lean-to's plane along its fall that lies on the upper storey's wall (the 下屋's side
      // against the 2nd storey's side wall): the outermost rafter there stands against the wall's face, not in the wall
      // (it ran through the wall's columns, studs and braces: COM-01). The wall's half-thickness: its columns' and studs'.
      double inset0 = 0, inset1 = 0;
      if (zone.lower) {
        const double half = wallHalf + sheetsOut();  // lane houses7: clear of the 面材 on it
        const auto onWall = [&](double u) {
          for (const auto& [t0, t1] : plane.clip(-gy * u, gx * u, gx, gy))
            if (t1 - t0 >= 100 &&
                alongUpperWall(gp_Pnt(-gy * u + gx * t0, gx * u + gy * t0, 0), gp_Pnt(-gy * u + gx * t1, gx * u + gy * t1, 0)))
              return true;
          return false;
        };
        if (onWall(u0)) inset0 = half;
        if (onWall(u1)) inset1 = half;
      }
      if (!steps.empty()) {  // lane shapes3: a verge against a higher roof's 小屋束, clear of them
        const auto onStep = [&](double u) {
          for (const auto& [t0, t1] : plane.clip(-gy * u, gx * u, gx, gy))
            if (t1 - t0 >= 100 && alongStep(gp_Pnt(-gy * u + gx * t0, gx * u + gy * t0, 0), gp_Pnt(-gy * u + gx * t1, gx * u + gy * t1, 0), false))
              return true;
          return false;
        };
        if (onStep(u0)) inset0 = std::max(inset0, stepHalf());
        if (onStep(u1)) inset1 = std::max(inset1, stepHalf());
      }
      for (const double u : positions(u0 + inset0 + rafter.width / 2, u1 - inset1 - rafter.width / 2, divisions, "rafter")) {
        const int index = number++;
        int part = 0;
        for (const auto& [t0, t1] : plane.clip(-gy * u, gx * u, gx, gy)) {
          if (t1 - t0 < 100) continue;
          gp_Pnt a(-gy * u + gx * t0, gx * u + gy * t0, 0), b(-gy * u + gx * t1, gx * u + gy * t1, 0);
          a.SetZ(plane.z(a.X(), a.Y()) + lift);
          b.SetZ(plane.z(b.X(), b.Y()) + lift);
          const std::string key = prefix + "/rafter/" + std::to_string(k) + "/" + std::to_string(index) +
                                  (part ? "/" + std::to_string(part) : std::string());
          const int moved = stopAtUpperWall(a, b, false, rafter.depth);  // lane frame238b: every 垂木 at the wall's face
          member("rafter", key, a, b, ref, ref, stage);
          markWallEnds(key, moved);
          pieces.back().stagger = prefix + "/rafter/" + std::to_string(k);
          ++part;
        }
      }
    }
    farEavesToCorners();
    // 小屋束: on a beam, up to the lowest underside over the point.
    for (const auto& [k, top] : tops) {
      const double px = k.first / 10.0, py = k.second / 10.0;
      const auto base = bearerTop(px, py, low, top - 1);
      if (!base || columnAt(px, py, *base, top)) continue;
      member("roof_post", prefix + "/post/" + keyNumber(px) + "," + keyNumber(py), gp_Pnt(px, py, *base),
             gp_Pnt(px, py, top), ref, ref, stage, 0);
    }
    if (stepStops)
      warnings.push_back("段違いの屋根：屋根「" + fit.name + "」が高い方の屋根と同じ通りで出合うので、その通りの小屋束と母屋は高い方の"
                         "屋根のものだけにし、こちらの垂木などの端 " + std::to_string(stepStops) + " か所をその小屋束の面で止めました。垂木の端は"
                         "小屋束に付けた垂木掛けで受けます（rafter_hangers）。屋根と屋根の間に見える壁の下地（間柱）と雨押えは"
                         "描いていません。留め方は設計で確かめます（慣行・要確認）。");
    if (wallStops)
      warnings.push_back("下屋の垂木・棟木などの端 " + std::to_string(wallStops) +
                         " か所を、上の階の壁の外の面で止めました（壁の柱・間柱・筋かいの中に入れない。筋かいは欠き込めません：令45条4項）。"
                         "垂木の端は壁に付けた垂木掛けで受けます（rafter_hangers）。棟木・母屋・隅木・谷木の端の受け材（棟木受けなど）は"
                         "描いていません。納まりと緊結は設計で確かめます（慣行）。");
    json counts = json::object();
    for (std::size_t n = first; n < pieces.size(); ++n)
      if (pieces[n].hardware.empty()) counts[pieces[n].role] = counts.value(pieces[n].role, 0) + 1;
    return counts;
  }
  // The beams of a zone that follows its roofs: the 桁 round its outline (not along the upper storey's wall, where
  // the 胴差 runs), a 小屋梁 where two of its rectangles meet, and in each rectangle the 小屋梁 on the grid lines,
  // along the fall of the roof over it (across its ridge), as roofArea()'s ties.
  void fitBeams(const RoofZone& zone, const std::vector<const construction::RoofFit*>& roofs, bool nobori = false) {
    const std::string stage = "小屋組";
    const double z = height(zone.ref);
    const Region top = upper;
    ring(zone.area, "eave_beam", zone.ref, z, stage, zone.prefix + "/eaves", false, true,
         zone.lower ? std::function<bool(bool, int, int)>([&](bool alongX, int line, int k) {
           return (alongX ? top.bayX(k, line) : top.bayY(line, k)) == 1;
         })
                    : std::function<bool(bool, int, int)>());
    const bool single = zone.parts.size() == 1;
    std::set<std::tuple<bool, int, int>> shared;  // (alongX, line, k): inside the zone, on a rectangle's side
    for (const auto& [r, ridgeX] : zone.parts) {
      for (int i = r.x0; i < r.x1; ++i)
        for (int j : {r.y0, r.y1})
          if (zone.area.bayX(i, j) == 2) shared.emplace(true, j, i);
      for (int j = r.y0; j < r.y1; ++j)
        for (int i : {r.x0, r.x1})
          if (zone.area.bayY(i, j) == 2) shared.emplace(false, i, j);
    }
    for (auto it = shared.begin(); it != shared.end();) {
      const auto [alongX, line, start] = *it;
      int end = start;
      for (; it != shared.end() && std::get<0>(*it) == alongX && std::get<1>(*it) == line && std::get<2>(*it) == end; ++it)
        ++end;
      const std::string key = zone.prefix + "/part/" + (alongX ? "x/" : "y/") + std::to_string(line) + "/" +
                              std::to_string(start) + "-" + std::to_string(end);
      const gp_Pnt a = alongX ? at(start, line, z) : at(line, start, z), b = alongX ? at(end, line, z) : at(line, end, z);
      if (nobori) spareTies.push_back({key, a, b, zone.ref});  // lane nobori1: only over a column that needs it
      else member("roof_beam", key, a, b, zone.ref, zone.ref, stage);
    }
    int n = 0;
    for (const auto& [r, fallback] : zone.parts) {
      // The way the roof over the rectangle falls, by the plan area of its planes.
      double alongXFall = 0, alongYFall = 0;
      for (int i = r.x0; i < r.x1; ++i)
        for (int j = r.y0; j < r.y1; ++j) {
          const double px = (x(i) + x(i + 1)) / 2, py = (y(j) + y(j + 1)) / 2;
          for (const auto* roof : roofs)
            if (const int k = roof->planeAt(px, py); k >= 0) {
              const auto& plane = roof->planes[k];
              (std::abs(plane.a) > std::abs(plane.b) ? alongXFall : alongYFall) += (x(i + 1) - x(i)) * (y(j + 1) - y(j));
              break;
            }
        }
      const bool ridgeX = alongXFall + alongYFall < 1 ? fallback : alongYFall >= alongXFall;
      const std::string prefix = zone.prefix + "/tie/" + (single ? std::string() : std::to_string(n) + "/");
      for (int i = (ridgeX ? r.x0 : r.y0) + 1; i < (ridgeX ? r.x1 : r.y1); ++i)
        if (!(ridgeX ? secondaryX : secondaryY).count(i)) {  // lane gridframe: no tie on a secondary line
          const gp_Pnt a = ridgeX ? at(i, r.y0, z) : at(r.x0, i, z), b = ridgeX ? at(i, r.y1, z) : at(r.x1, i, z);
          if (nobori) spareTies.push_back({prefix + std::to_string(i), a, b, zone.ref});  // lane nobori1
          else member("roof_beam", prefix + std::to_string(i), a, b, zone.ref, zone.ref, stage);
        }
      ++n;
    }
  }
  std::set<std::string> lowerRoofPrefixes = {"roof/lower/"};  // lane roofframe (D-21): the 下屋's parts' keys
  void fitZone(const RoofZone& zone, std::vector<const construction::RoofFit*> roofs) {
    if (zone.lower)
      for (const auto* roof : roofs) lowerRoofPrefixes.insert("roof/fit/" + roof->id + "/");
    for (const auto* roof : roofs) framedRoofs.push_back({roof, framingOf(zone.name) == "noboribari", zone.lower});  // lane roofparts1
    const double z = height(zone.ref);
    // Lane nobori1: a 登り梁 zone has no 小屋梁 across it (only over a column that has nothing else on it).
    const bool nobori = framingOf(zone.name) == "noboribari";
    spareTies.clear();
    fitBeams(zone, roofs, nobori);
    if (!nobori) {  // lane shapes3 (C-1): the roof that carries a shared line before the one that gives way on it
      findRoofSteps(roofs, zone);
      std::stable_sort(roofs.begin(), roofs.end(), [&](const auto* a, const auto* b) { return !roofSteps.count(a->id) && roofSteps.count(b->id); });
    }
    json list = json::array();
    std::string names;
    for (const auto* roof : roofs) {
      const json counts = nobori ? fitRoofNobori(*roof, zone) : fitRoof(*roof, zone);
      if (nobori) noboriBraces(*roof, zone);  // lane nobori2
      if (nobori && !roofPartsChoice().vergeArms) vergeNote(*roof, zone);  // lane roofframe (D-23); lane roofparts1: its own notes
      // The roof's underside in plan and along its slopes (overhangs included): what a load per roof surface is
      // multiplied by (told only; no load is worked out here).
      double plan = 0, slope = 0;
      for (const auto& p : roof->planes) {
        plan += p.planArea();
        slope += p.planArea() * std::sqrt(1 + p.slope() * p.slope());
      }
      list.push_back({{"id", roof->id},
                      {"name", roof->name},
                      {"kind", roof->kind},
                      {"bearing", roof->bearing},
                      {"counts", counts},
                      {"plan_area_m2", std::round(plan / 1e4) / 100},
                      {"slope_area_m2", std::round(slope / 1e4) / 100}});
      names += (names.empty() ? "" : "・") + ("「" + roof->name + "」（" + roofKindName(roof->kind) + "）");
      if (!nobori && std::abs(roof->bearing - z) > 1)  // lane nobori1: a 登り梁 zone says its own (roof_adjust)
        warnings.push_back("屋根「" + roof->name + "」の載る高さ（" + mm(roof->bearing) + "）が、架構の" + zone.label + "の桁の天端（" +
                           mm(z) + "）より " + mm(std::abs(roof->bearing - z)) + (roof->bearing > z ? " 高い" : " 低い") +
                           "です。小屋束・母屋・垂木は屋根の面に合わせました。屋根の高さを桁の天端に合わせるか、"
                           "架構の階高・軒高（レベル）を屋根に合わせます。");
      if (roof->joined)
        warnings.push_back("屋根「" + roof->name + "」はほかの屋根につないであります。つなぎ目の谷の谷木は作っていません"
                           "（屋根ごとの小屋組です）。");
      if (zone.lower && cellsUnder(upper, *roof, *this) > 0)
        warnings.push_back("屋根「" + roof->name + "」が 2 階の範囲に入っています。屋根を「上の階の形で切る」"
                           "（cut_roof_by_upper_storey）で切ってから、架構を作り直します。");
    }
    // The bays of the zone with no roof over them: beams only.
    int bare = 0, underBalcony = 0;
    std::string example, balconies;
    for (int i = zone.area.x0; i < zone.area.x1; ++i)
      for (int j = zone.area.y0; j < zone.area.y1; ++j) {
        if (!zone.area.cell(i, j)) continue;
        const double px = (x(i) + x(i + 1)) / 2, py = (y(j) + y(j + 1)) / 2;
        if (std::any_of(roofs.begin(), roofs.end(), [&](const auto* r) { return r->planeAt(px, py) >= 0; })) continue;
        if (const std::string over = zone.lower ? roofBalconyAt(px, py) : std::string(); !over.empty()) {  // lane houses7 (E-1)
          ++underBalcony;
          if (balconies.find("「" + over + "」") == std::string::npos) balconies += (balconies.empty() ? "" : "・") + ("「" + over + "」");
          continue;
        }
        if (!bare++) example = grid.x[i].name + "〜" + grid.x[i + 1].name + "・" + grid.y[j].name + "〜" + grid.y[j + 1].name;
      }
    if (underBalcony)
      warnings.push_back(zone.label + "のうち " + std::to_string(underBalcony) + " マスは、バルコニー" + balconies +
                         "の下です（屋根はありません）。桁と小屋梁までを作りました。床の下地・水勾配・防水の立上りは設計で決めます。");
    if (bare)
      warnings.push_back(zone.label + "のうち " + std::to_string(bare) + " マス（" + example + (bare > 1 ? " ほか" : "") +
                         "）の上に屋根がありません。そこは桁と小屋梁までです。屋根を描いてから、架構を作り直します。");
    roofFitNotes.push_back({{"zone", zone.name},
                            {"status", "fitted"},
                            {"framing", nobori ? "noboribari" : "wagoya"},  // lane nobori1
                            {"roofs", list},
                            {"bays_without_roof", bare},
                            {"text", zone.label + "の小屋組を、屋根" + names + "の形に合わせました" +
                                         (nobori ? "（登り梁）。" : "。")}});
  }

  // Lane roofframe (D-23): a 登り梁 roof's verge (けらば) past its gable wall: the 和小屋's 母屋・棟木 run out under it
  // (出し母屋), but with 登り梁 only the 棟木 does, and nothing carries the roof's edge between the eaves and the ridge.
  // Which form carries it (a けらば垂木 on 出し桁 and the 棟木, はね木 from the second 登り梁, ...) is the designer's: told,
  // with the side and how far out, never made up.
  json vergeNotes = json::array();
  void vergeNote(const construction::RoofFit& fit, const RoofZone& zone) {
    const Rect box = zone.area.box();
    const double bx0 = x(box.x0), bx1 = x(box.x1), by0 = y(box.y0), by1 = y(box.y1);
    double rx0 = 1e300, rx1 = -1e300, ry0 = 1e300, ry1 = -1e300;
    for (const auto& plane : fit.planes)
      for (const auto& face : plane.faces)
        for (const auto& loop : face)
          for (const auto& q : loop) {
            rx0 = std::min(rx0, q.x), rx1 = std::max(rx1, q.x), ry0 = std::min(ry0, q.y), ry1 = std::max(ry1, q.y);
          }
    if (rx0 > rx1) return;
    const auto outside = [&](int side) {  // a 登り梁 or 垂木 of this roof lying past that side
      for (const auto& p : pieces) {
        if (!p.hardware.empty() || (p.role != "sloped_beam" && p.role != "rafter") || p.key.rfind("roof/fit/" + fit.id + "/", 0) != 0) continue;
        // its farthest end out on that side
        const double a = side == 0 ? -std::min(p.from.X(), p.to.X()) : side == 1 ? std::max(p.from.X(), p.to.X())
                       : side == 2 ? -std::min(p.from.Y(), p.to.Y()) : std::max(p.from.Y(), p.to.Y());
        const double edge = side == 0 ? -bx0 : side == 1 ? bx1 : side == 2 ? -by0 : by1;
        if (a > edge + 50) return true;
      }
      return false;
    };
    const double overs[4] = {bx0 - rx0, rx1 - bx1, by0 - ry0, ry1 - by1};
    const std::string names[4] = {grid.x[box.x0].name, grid.x[box.x1].name, grid.y[box.y0].name, grid.y[box.y1].name};
    for (int side = 0; side < 4; ++side) {
      if (overs[side] < 100 || outside(side)) continue;
      // Lane refbuild2: a side the roof falls to is its 軒, not a けらば: what carries it is told with the 登り梁's own length
      // (大入れ: they stop at the 桁), not here as a verge with nothing made.
      bool eave = false;
      for (const auto& plane : fit.planes) {
        const double out = side == 0 ? plane.a : side == 1 ? -plane.a : side == 2 ? plane.b : -plane.b;  // the rise going in
        if (out < 1e-6 || out < plane.slope() * 0.7) continue;
        for (const auto& face : plane.faces)
          for (const auto& loop : face)
            for (const auto& q : loop)
              eave = eave || std::abs(side == 0 ? q.x - rx0 : side == 1 ? q.x - rx1 : side == 2 ? q.y - ry0 : q.y - ry1) < 1;
      }
      if (eave) continue;
      vergeNotes.push_back({{"roof", fit.name}, {"zone", zone.name}, {"wall", names[side]}, {"projection", std::round(overs[side])},
                            {"status", "not_made"}});
      warnings.push_back("屋根「" + fit.name + "」の " + names[side] + " 通りのけらばの出 " + mm(overs[side]) +
                         " mm を受ける材（けらば垂木と出し桁、はね木など）は作っていません。登り梁の屋根では、棟木だけがけらばまで出ます。"
                         "受け方を設計で決めます（要確認）。");
    }
  }

  // ---- Lane nobori2 (令46条3項・平28国交告691号 一): the 火打ち of a 登り梁 zone ----
  // A 登り梁 zone has no 小屋梁 to brace: its level frame is the 桁's ring, braced at each outer corner (出隅) under
  // this roof, at the 桁's top, across the corner inside (as the floors' 火打梁). The corners are kept in the frame's
  // record (noboriCorners) for check_frame NOB-03 to look for a 火打ち at each, whatever is edited later.
  json noboriCorners = json::array();
  void noboriBraces(const construction::RoofFit& fit, const RoofZone& zone) {
    const NoboriOptions opt = noboriOptions();
    const double z = height(zone.ref);
    const auto& area = zone.area;
    const double d = std::min({module, x(area.x1) - x(area.x0), y(area.y1) - y(area.y0)}) * .7;
    for (int i = area.x0; i <= area.x1; ++i)
      for (int j = area.y0; j <= area.y1; ++j) {
        if (!area.convexCorner(i, j)) continue;
        const double sx = area.cell(i, j) || area.cell(i, j - 1) ? 1 : -1,
                     sy = area.cell(i, j) || area.cell(i - 1, j) ? 1 : -1;
        if (fit.planeAt(x(i) + sx * d / 2, y(j) + sy * d / 2) < 0) continue;  // not under this roof
        const std::string key = zone.prefix + "/nobori/horizontal_brace/" + std::to_string(i) + "/" + std::to_string(j);
        if (std::any_of(noboriCorners.begin(), noboriCorners.end(), [&](const json& c) { return c.at("key") == key; })) continue;
        noboriCorners.push_back({{"zone", zone.name}, {"key", key}, {"at", {x(i), y(j), z}}, {"diaphragm", opt.diaphragm}});
        if (opt.diaphragm != "hiuchi") continue;
        const double e = cornerBrace(x(i), y(j), sx, sy, d, z);  // lane shapes3
        member("horizontal_brace", key, gp_Pnt(x(i) + sx * e, y(j), z), gp_Pnt(x(i), y(j) + sy * e, z), zone.ref, zone.ref,
               "小屋組");
      }
  }

  // ---- Lane nobori1 (docs/406 その 22, docs/lanes/nobori1.md): 登り梁 (sloped beams) ----
  // inputs.roof_framing: wagoya (the default: 小屋梁・小屋束・母屋・垂木) | noboribari, for the whole frame or per roof
  // zone ({"main": …, "lower": …}: main is the roof over the top storey (a one-storey house's roof), lower the 下屋).
  // A noboribari zone follows its roofs (roof_fit, the roofs made by create_roof) as a 和小屋 zone does, but with no
  // 小屋梁 across it and no 小屋束 on them: 登り梁 (role sloped_beam) at inputs.noboribari.spacing along each plane's fall,
  // their tops on the roof's underside (野地の下), from the 桁 (水平切り over it, 鉛直切り at the end, out to the
  // eave as far as eave_projection) to the 棟木 (on it or against it: ridge_joint); the 棟木 (and a 片流れ's top 母屋,
  // and the 母屋 asked for by `purlins`) on 束 over the 桁 at the walls and on the columns under them (棟持ち柱, made
  // to go up to them). The 仕口 are chosen by form only (eave_joint, ridge_joint); a product is a free text.
  json noboriNotes = json::array();
  std::vector<std::tuple<std::string, gp_Pnt, gp_Pnt, std::string>> spareTies;  // key, ends, level (a zone's 小屋梁)
  std::string framingOf(const std::string& zone) const {
    const json spec = inputs.value("roof_framing", json());
    const auto known = [](const json& v) { return v.is_string() && (v == "wagoya" || v == "noboribari"); };
    if (spec.is_null()) return "wagoya";
    if (spec.is_string()) {
      need(known(spec), "roof_framing must be wagoya (和小屋) or noboribari (登り梁), or per zone {\"main\": …, \"lower\": …}");
      return spec.get<std::string>();
    }
    need(spec.is_object(), "roof_framing must be wagoya, noboribari or {\"main\": …, \"lower\": …}");
    for (const auto& [key, value] : spec.items()) {
      need(key == "main" || key == "lower",
           "roof_framing: the zones are main (the roof over the top storey) and lower (下屋), not " + key);
      need(value.is_null() || known(value), "roof_framing." + key + " must be wagoya or noboribari");
    }
    return spec.contains(zone) && spec.at(zone).is_string() ? spec.at(zone).get<std::string>() : "wagoya";
  }
  struct NoboriOptions {
    double spacing = 910, seatDepth = 0;
    std::optional<double> projection;  // from the 桁芯 (the roof's outline) outward; none: to the roof's eave edge
    std::string eaveJoint = "nosekake", ridgeJoint = "on_ridge", eaveHardware, ridgeHardware;
    // Lane refbuild5 (docs/lanes/refbuild5.md): eave_joint "arms": the 登り梁 stop at the 桁's inner face, the eave is carried
    // by 軒の腕木 (role eave_arm) over the 桁: how far each runs back into the house from the 桁芯 (none: twice its reach
    // out, 慣行の目安), and its fastening's product.
    std::optional<double> armBack;
    std::string armHardware;
    std::string purlins = "none";
    std::set<std::string> purlinLines;  // grid names, when purlins is a list
    // Lane nobori2 (令46条3項・平28国交告691号): the 小屋ばり組's level frame, 火打ち at the 桁's corners (hiuchi) or the
    // roof's boards (roof_sheathing: no 火打ち; told as not evaluated), and the 振れ止め: 転び止め between the 登り梁
    // over the 桁・棟木・母屋 they sit on (blocking).
    std::string diaphragm = "hiuchi";
    bool blocking = true;
    // Lane nobori7 (nobori5 §4 B3): the section of a column raised up to the 棟木 (棟持ち柱): longer, its 小径 (令43条)
    // is asked of the longer height; none: it keeps its own.
    std::optional<geom::Section> ridgePost;
  };
  NoboriOptions noboriOptions() const {
    NoboriOptions o;
    o.spacing = module;
    const json spec = inputs.value("noboribari", json::object());
    need(spec.is_object(), "noboribari must be an object of the 登り梁's choices");
    static const std::set<std::string> keys = {"spacing", "eave_joint", "seat_depth", "eave_projection", "ridge_joint",
                                               "purlins", "eave_hardware", "ridge_hardware", "diaphragm", "blocking",
                                               "ridge_post_section", "eave_arm_back", "eave_arm_hardware"};
    for (const auto& [key, unused] : spec.items()) {
      (void)unused;
      need(keys.count(key) > 0, "noboribari." + key + " is not a choice (spacing, eave_joint, seat_depth, eave_projection, "
                                "ridge_joint, purlins, eave_hardware, ridge_hardware, diaphragm, blocking, ridge_post_section, "
                                "eave_arm_back, eave_arm_hardware)");
    }
    o.spacing = num(spec, "spacing", module);
    need(o.spacing >= 300 && o.spacing <= 2000, "noboribari.spacing must be 300 to 2000 mm (the 登り梁's @)");
    o.eaveJoint = spec.value("eave_joint", std::string("nosekake"));
    need(o.eaveJoint == "nosekake" || o.eaveJoint == "watariago" || o.eaveJoint == "ookire" || o.eaveJoint == "arms",
         "noboribari.eave_joint must be nosekake (乗せ掛け), watariago (渡り腮), ookire (大入れ蟻掛け, 桁の内側に納める) or arms "
         "(桁の内側で止め、軒は桁の上の腕木で受ける)");
    if (spec.contains("eave_arm_back") && !spec.at("eave_arm_back").is_null()) {
      o.armBack = num(spec, "eave_arm_back", 0);
      need(*o.armBack >= 200 && *o.armBack <= 4000,
           "noboribari.eave_arm_back must be 200 to 4000 mm (腕木の引き込み：桁芯から室内側), or null for twice its reach out");
    }
    o.seatDepth = num(spec, "seat_depth", o.eaveJoint == "watariago" ? 30.0 : 0.0);
    need(o.seatDepth >= 0 && o.seatDepth <= 100, "noboribari.seat_depth must be 0 to 100 mm (渡り腮の欠きの深さ)");
    if (o.eaveJoint != "watariago") o.seatDepth = 0;
    if (spec.contains("eave_projection") && !spec.at("eave_projection").is_null()) {
      o.projection = num(spec, "eave_projection", 0);
      need(*o.projection >= 0 && *o.projection <= 2000,
           "noboribari.eave_projection must be 0 to 2000 mm (from the 桁芯 outward), or null for the roof's eave");
    }
    o.ridgeJoint = spec.value("ridge_joint", std::string("on_ridge"));
    need(o.ridgeJoint == "on_ridge" || o.ridgeJoint == "butt",
         "noboribari.ridge_joint must be on_ridge (棟木に乗せる) or butt (棟木に突き付け)");
    if (spec.contains("purlins") && spec.at("purlins").is_array()) {
      o.purlins = "lines";
      for (const auto& name : spec.at("purlins")) {
        need(name.is_string(), "noboribari.purlins: grid line names such as \"X3\"");
        o.purlinLines.insert(name.get<std::string>());
      }
    } else {
      o.purlins = spec.value("purlins", std::string("none"));
      need(o.purlins == "none" || o.purlins == "middle",
           "noboribari.purlins must be none, middle or a list of grid line names (母屋 under the 登り梁)");
    }
    const auto text = [&](const char* key) {
      if (!spec.contains(key) || spec.at(key).is_null()) return std::string();
      need(spec.at(key).is_string(), std::string("noboribari.") + key + " must be text (the product's name)");
      return spec.at(key).get<std::string>();
    };
    o.eaveHardware = text("eave_hardware");
    o.ridgeHardware = text("ridge_hardware");
    o.armHardware = text("eave_arm_hardware");
    if (spec.contains("diaphragm") && !spec.at("diaphragm").is_null()) {
      need(spec.at("diaphragm").is_string(), "noboribari.diaphragm must be hiuchi or roof_sheathing");
      o.diaphragm = spec.at("diaphragm").get<std::string>();
      need(o.diaphragm == "hiuchi" || o.diaphragm == "roof_sheathing",
           "noboribari.diaphragm must be hiuchi (桁の高さの火打ち) or roof_sheathing (屋根面の板材。火打ちは作らない)");
    }
    if (spec.contains("blocking") && !spec.at("blocking").is_null()) {
      need(spec.at("blocking").is_boolean(), "noboribari.blocking must be true or false (転び止め＝振れ止め)");
      o.blocking = spec.at("blocking").get<bool>();
    }
    if (spec.contains("ridge_post_section") && !spec.at("ridge_post_section").is_null()) {
      need(spec.at("ridge_post_section").is_string(), "noboribari.ridge_post_section must be a section id such as TIMBER-120x120");
      const std::string id = spec.at("ridge_post_section").get<std::string>();
      bool listed = false;
      for (const char* role : {"column", "through_column"})
        for (const auto& s : data.at("roles").at("entries").at(role).at("sections")) listed |= s == id;
      need(listed, "noboribari.ridge_post_section must be one of the columns' sections (管柱・通し柱), not " + id);
      o.ridgePost = construction::section(id, patch);
    }
    return o;
  }
  static const char* eaveJointName(const std::string& j) {
    return j == "watariago" ? "渡り腮" : j == "ookire" ? "大入れ蟻掛け" : j == "arms" ? "桁の内側で止め、軒は腕木" : "乗せ掛け";
  }
  // A role's section in a 登り梁 zone: the one chosen in inputs.sections, else the 登り梁's (a 棟木・母屋・隅木・谷木
  // carries 登り梁, it is not the 105 角 of a 和小屋).
  geom::Section noboriSection(const std::string& role) const {
    if (inputs.contains("sections") && inputs.at("sections").is_object() && inputs.at("sections").contains(role))
      return section(role);
    return section("sloped_beam");
  }
  void noboriWithoutRoof(const RoofZone& zone, bool off) {
    warnings.push_back(zone.label + "は登り梁（roof_framing: noboribari）ですが、" +
                       (off ? std::string("「屋根に合わせる」を切ってある（roof_fit: off）ので")
                            : std::string("上に屋根の物がまだ無いので")) +
                       "、和小屋で作りました。登り梁は屋根の面に合わせて架けます。屋根を描いて（create_roof）から作り直します。");
    noboriNotes.push_back({{"zone", zone.name}, {"status", off ? "roof_fit_off" : "no_roof"}, {"text", warnings.back()}});
  }
  // A sloped member along the plan line (ox, oy) + t (dx, dy) (unit, uphill), its top on z0 + s t, over [tStart, tEnd]:
  // the ends cut plumb (鉛直切り) where asked, and a 水平切り over each flat beam already made that it passes over
  // (桁・母屋・棟木・梁: the part of it below that beam's top, over its width). A seat it cannot be cut to (the beam's
  // top at or over the member's top: the member would be cut through) is told in `conflicts` and not cut.
  // seated false (lane refbuild5, a 軒の腕木): it lies on a beam as a 垂木 does, its underside over the middle of the beam's
  // top and the beam's corner cut for it (垂木欠き, not modelled), itself not cut: the beams it lies on are told in `seats`,
  // one it goes deeper into than that in `conflicts`.
  void sloped(const std::string& role, const std::string& key, double ox, double oy, double dx, double dy, double z0,
              double s, double tStart, double tEnd, const geom::Section& given, bool plumbStart, bool plumbEnd,
              const std::string& ref, json& seats, json& conflicts, bool seated = true) {
    const geom::Section sec = memberSection(role, key).value_or(given);  // lane frameinputs: its own section, by key
    const double cosT = 1 / std::sqrt(1 + s * s), sinT = s * cosT, d = sec.depth, plumb = d / cosT;
    const double tA = plumbStart ? tStart - d * sinT : tStart;
    const auto zt = [&](double t) { return z0 + s * t; };
    const std::size_t index = pieces.size();
    member(role, key, gp_Pnt(ox + dx * tA, oy + dy * tA, zt(tA)), gp_Pnt(ox + dx * tEnd, oy + dy * tEnd, zt(tEnd)), ref,
           ref, "小屋組", 1, sec);
    // (along, up) in the member's frame: up from its axis line (the definition's), its top at +d/2.
    const auto local = [&](double t, double z) -> std::array<double, 2> {
      const double dt = t - tA, dz = z - zt(tA);
      return {dt * cosT + dz * sinT, -dt * sinT + dz * cosT + d / 2};
    };
    const double big = 3 * plumb + 200;
    const auto box = [&](double t0, double t1, double zlo, double zhi) {
      return geom::MemberCut{local(t0, zlo), local(t1, zlo), local(t1, zhi), local(t0, zhi)};
    };
    std::vector<geom::MemberCut> cuts;
    std::vector<Piece::Seat> seatedOn;
    if (plumbStart) cuts.push_back(box(tA - big, tStart, zt(tStart) - big, zt(tStart) + big));
    if (plumbEnd) cuts.push_back(box(tEnd, tEnd + big, zt(tEnd) - big, zt(tEnd) + big));
    static const std::set<std::string> bearers = {"eave_beam", "roof_beam", "purlin", "ridge", "rim_beam", "floor_beam"};
    for (std::size_t n = 0; n < index; ++n) {
      const Piece& q = pieces[n];
      if (!q.hardware.empty() || !bearers.count(q.role) || std::abs(q.from.Z() - q.to.Z()) > 1e-6) continue;
      const double qx = q.to.X() - q.from.X(), qy = q.to.Y() - q.from.Y(), qlen = std::hypot(qx, qy);
      if (qlen < 1) continue;
      const double sinA = std::abs(cross2(dx, dy, qx / qlen, qy / qlen));
      if (sinA < .05) {
        if (!seated) continue;
        // Along it, over it (a 登り梁 on a gable wall over its 桁): the part below its top over their common length.
        const double off = std::abs(cross2(dx, dy, q.from.X() - ox, q.from.Y() - oy));
        if (off > (q.section.width + sec.width) / 2 - .5) continue;
        const double a0 = (q.from.X() - ox) * dx + (q.from.Y() - oy) * dy, a1 = (q.to.X() - ox) * dx + (q.to.Y() - oy) * dy;
        const double p0 = std::max(std::min(a0, a1), tStart), p1 = std::min(std::max(a0, a1), tEnd);
        if (p1 - p0 < .5) continue;
        const double top = q.from.Z();
        if (zt(p0) - plumb >= top - .5 || zt(p1) < top - q.section.depth) continue;  // over it / under it
        // where its underside is below the beam's top: from p0 to where it rises over it
        const double q1 = std::min(p1, (top + plumb - z0) / s);
        if (q1 - p0 < .5) continue;
        if (zt(p0) <= top + 1) {
          conflicts.push_back({{"member", key}, {"support", q.key}, {"role", q.role}, {"depth", std::round(top - (zt(p0) - plumb))}});
          continue;
        }
        cuts.push_back(box(p0, q1, top - big, top));
        seats.push_back({{"member", key}, {"support", q.key}, {"role", q.role}, {"depth", std::round((top - (zt(p0) - plumb)) * 10) / 10}});
        continue;
      }
      const double denom = cross2(dx, dy, qx, qy);
      const double wx = q.from.X() - ox, wy = q.from.Y() - oy;
      const double tc = cross2(wx, wy, qx, qy) / denom, v = cross2(wx, wy, dx, dy) / denom;
      const double cosA = std::sqrt(std::max(0.0, 1 - sinA * sinA));
      const double half = q.section.width / 2 / sinA + sec.width / 2 * cosA / sinA;
      if (v * qlen < -half || v * qlen > qlen + half) continue;  // past its ends
      const double p0 = std::max(tc - half, tStart), p1 = std::min(tc + half, tEnd);
      if (p1 - p0 < .5) continue;
      const double top = q.from.Z();
      if (zt(p1) < top - q.section.depth) continue;          // passes under it
      if (zt(p0) - plumb >= top - .5) continue;              // over it: no seat to cut
      const double deepest = top - (zt(p0) - plumb);
      if (!seated) {
        (deepest > s * half + 1.5 ? conflicts : seats)
            .push_back({{"member", key}, {"support", q.key}, {"role", q.role}, {"depth", std::round(deepest * 10) / 10}});
        continue;
      }
      if (zt(p0) <= top + 1) {  // its top under the beam's: it would be cut through
        conflicts.push_back({{"member", key}, {"support", q.key}, {"role", q.role}, {"depth", std::round(deepest)}});
        continue;
      }
      cuts.push_back(box(p0, p1, top - big, top));
      {
        const auto here = local(p0, top), next = local(p0 + 1, top);
        seatedOn.push_back({cuts.size() - 1, q.key, dx, dy, {next[0] - here[0], next[1] - here[1]}});  // lane outerface1
      }
      seats.push_back({{"member", key}, {"support", q.key}, {"role", q.role}, {"depth", std::round(deepest * 10) / 10}});
    }
    pieces[index].cuts = std::move(cuts);
    pieces[index].seats = std::move(seatedOn);
    // What the read-back (sloped_beams, member_info) tells: the tops at its two cut ends (天端), its run and pitch.
    pieces[index].marks["low_end_top"] = gp_Pnt(ox + dx * tStart, oy + dy * tStart, zt(tStart));
    pieces[index].marks["high_end_top"] = gp_Pnt(ox + dx * tEnd, oy + dy * tEnd, zt(tEnd));
    pieces[index].attributes["run_mm"] = keyNumber(std::round((tEnd - tStart) * 10) / 10);
    pieces[index].attributes["pitch_sun"] = keyNumber(std::round(s * 1000) / 100);  // 寸 (rise per 10 of run)
  }
  // Where a member running along (dx, dy) ends against a member of width `width` along (lx, ly) that it meets at t:
  // the nearer corner of its own width touches the other's face.
  static double against(double t, double dx, double dy, double lx, double ly, double width, double own) {
    const double l = std::hypot(lx, ly);
    const double sinA = std::max(.05, std::abs(cross2(dx, dy, lx / l, ly / l)));
    const double cosA = std::sqrt(std::max(0.0, 1 - sinA * sinA));
    return t - width / 2 / sinA - own / 2 * cosA / sinA;
  }
  // Lane framefix (D-4, docs/453 §4.2; docs/lanes/wallframe2.md 問い 2 案 B, the owner's pick 2026-12-15): under a 登り梁
  // roof the top storey's interior wall on a line across the fall (the line under the 棟木, 例題N の 2 階 Y5) had no
  // level 横架材 over it: the 棟持ち柱 rose to the 棟木, the braces ran from 2FL to the 棟木 (about 4.1 m), the studs
  // stopped in the air and the 束 under the 棟木 stood on nothing. A 頭つなぎ (head tie, role roof_beam, the 桁's
  // section, its top with the 桁's) now runs along such a wall over the bays that have no level 横架材 there, end to
  // end of the wall (from the 桁 at the outline into its side, horizontal_end_in_member), cut at the columns rising
  // through it (the 棟持ち柱): the braces stop under it (横架材 to 横架材, 令45条・告示1460号 第一号), the studs and the
  // 窓柱 reach it, the 束 stand on it. The wall is what the frame knows of it: the storey's interior_studs runs (made
  // from the walls) and its braces on the line. Lines along the fall (a 登り梁 may lie on them) are not given one.
  json headTieNotes = json::array();
  void headTies(const construction::RoofFit& fit, const RoofZone& zone,
                const std::set<std::pair<long long, long long>>& raisedAt) {
    if (zone.lower) return;
    // inputs.head_ties: false leaves them out (the wall's head then as before: told, BRC-02 要確認)
    if (inputs.contains("head_ties")) need(inputs.at("head_ties").is_boolean(), "head_ties must be true or false");
    if (!inputs.value("head_ties", true)) return;
    const int storey = storeys;
    const double zRing = height(zone.ref);
    const geom::Section tieSec = section("eave_beam");
    bool acrossX = true, acrossY = true;  // a line along X (y fixed) lies across every plane's fall
    for (const auto& plane : fit.planes) {
      const double s = plane.slope();
      if (s < 1e-6) continue;
      if (std::abs(plane.a / s) > 1e-6) acrossX = false;
      if (std::abs(plane.b / s) > 1e-6) acrossY = false;
    }
    // bays (alongX, line, k) of the storey's walls
    std::set<std::tuple<bool, int, int>> bays;
    const auto addRun = [&](const json& from, const json& to) {
      if (!from.is_array() || !to.is_array() || from.size() != 2 || to.size() != 2) return;
      const int i = from[0], j = from[1], u = to[0], v = to[1];
      if (j == v && i != u)
        for (int k = std::min(i, u); k < std::max(i, u); ++k) bays.insert({true, j, k});
      else if (i == u && j != v)
        for (int k = std::min(j, v); k < std::max(j, v); ++k) bays.insert({false, i, k});
    };
    for (const auto& r : inputs.value("interior_studs", json::array()))
      if (r.is_object() && r.value("storey", 0) == storey) addRun(r.value("from", json()), r.value("to", json()));
    for (const auto& b : inputs.value("braces", json::array()))
      if (b.is_object() && b.value("storey", 1) == storey) addRun(b.value("from", json()), b.value("to", json()));
    // Lane refbuild2: a bearing wall's 面材 has to be nailed to a 横架材 at its head (告示1100号 第一第二号): its bays get a tie
    // in either direction (along the fall too: over an inner wall there is nothing but the 登り梁, and the columns under a
    // 母屋 rise past the 桁's height).
    std::set<std::tuple<bool, int, int>> boarded;
    {
      const auto before = bays;
      bays.clear();
      for (const auto& b : inputs.value("panels", json::array()))
        if (b.is_object() && b.value("storey", 1) == storey) addRun(b.value("from", json()), b.value("to", json()));
      boarded = bays;
      bays.insert(before.begin(), before.end());
    }
    const Region& area = zone.area;
    const auto inZone = [&](bool alongX, int line, int k) {
      // interior of the zone (not its outline: the 桁 is there)
      return alongX ? line > area.y0 && line < area.y1 && k >= area.x0 && k < area.x1 && area.bayX(k, line) == 2
                    : line > area.x0 && line < area.x1 && k >= area.y0 && k < area.y1 && area.bayY(line, k) == 2;
    };
    const auto pointOf = [&](bool alongX, int line, int k) { return alongX ? gp_Pnt(x(k), y(line), zRing) : gp_Pnt(x(line), y(k), zRing); };
    // A level 横架材 along the bay at the 桁's height already.
    const auto headed = [&](bool alongX, int line, int k) {
      const gp_Pnt a = pointOf(alongX, line, k), b = pointOf(alongX, line, k + 1);
      gp_Pnt mid((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2, 0);
      static const std::set<std::string> roles = {"rim_beam", "floor_beam", "eave_beam", "roof_beam"};
      for (const auto& h : pieces) {
        if (!h.hardware.empty() || !roles.count(h.role) || std::abs(h.from.Z() - h.to.Z()) > 1e-6 || !onSegment(h, mid)) continue;
        const double top = h.from.Z() - (h.anchorUp - 1) * h.section.depth / 2;
        if (top > zRing - tieSec.depth && top < zRing + tieSec.depth) return true;
      }
      return false;
    };
    // runs of consecutive bays needing a tie
    std::map<std::pair<bool, int>, std::vector<int>> lines;
    for (const auto& [alongX, line, k] : bays) {
      if ((alongX ? !acrossX : !acrossY) && !boarded.count({alongX, line, k})) continue;
      if (!inZone(alongX, line, k) || headed(alongX, line, k)) continue;
      // under this roof
      const gp_Pnt a = pointOf(alongX, line, k), b = pointOf(alongX, line, k + 1);
      if (fit.planeAt((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2) < 0) continue;
      lines[{alongX, line}].push_back(k);
    }
    for (auto& [id, ks] : lines) {
      const auto [alongX, line] = id;
      std::sort(ks.begin(), ks.end());
      for (std::size_t m = 0; m < ks.size();) {
        std::size_t e = m;
        while (e + 1 < ks.size() && ks[e + 1] == ks[e] + 1) ++e;
        // cut at the columns rising through the tie's height inside the run
        std::vector<int> cuts{ks[m]};
        for (int k = ks[m] + 1; k <= ks[e]; ++k) {
          const gp_Pnt p = pointOf(alongX, line, k);
          const bool rising = raisedAt.count({std::llround(p.X() * 10), std::llround(p.Y() * 10)}) > 0 ||
                              std::any_of(pieces.begin(), pieces.end(), [&](const Piece& c) {
                                return c.hardware.empty() && (c.role == "column" || c.role == "through_column") &&
                                       std::hypot(c.from.X() - p.X(), c.from.Y() - p.Y()) < 1 &&
                                       std::hypot(c.to.X() - p.X(), c.to.Y() - p.Y()) < 1 &&
                                       std::max(c.from.Z(), c.to.Z()) > zRing + 1;
                              });
          if (rising) cuts.push_back(k);
        }
        cuts.push_back(ks[e] + 1);
        json made = json::array();
        for (std::size_t c = 0; c + 1 < cuts.size(); ++c) {
          const std::string key = "head_tie/" + std::string(alongX ? "x/" : "y/") + std::to_string(line) + "/" +
                                  std::to_string(cuts[c]) + "-" + std::to_string(cuts[c + 1]);
          member("roof_beam", key, pointOf(alongX, line, cuts[c]), pointOf(alongX, line, cuts[c + 1]), zone.ref, zone.ref,
                 "小屋組", 1, tieSec);
          if (Piece* tie = pieceByKey(key)) tie->attributes["head_tie"] = "頭つなぎ";  // (member() adds its end plates after it)
          made.push_back(key);
        }
        headTieNotes.push_back({{"zone", zone.name},
                                {"line", alongX ? grid.y[line].name : grid.x[line].name},
                                {"from", alongX ? pointName(ks[m], line) : pointName(line, ks[m])},
                                {"to", alongX ? pointName(ks[e] + 1, line) : pointName(line, ks[e] + 1)},
                                {"members", made}});
        m = e + 1;
      }
    }
  }
  // The 小屋組 of one roof in a 登り梁 zone.
  json fitRoofNobori(const construction::RoofFit& fit, const RoofZone& zone) {
    const std::string stage = "小屋組", prefix = "roof/fit/" + fit.id, ref = zone.ref;
    const NoboriOptions opt = noboriOptions();
    const double zRing = height(ref), low = supportTop(ref) - 1;
    const geom::Section beam = section("sloped_beam"), ridgeSec = noboriSection("ridge"),
                        purlinSec = noboriSection("purlin");
    const double ringWidth = section("eave_beam").width;
    const std::size_t first = pieces.size();
    json seats = json::array(), conflicts = json::array(), raised = json::array(), kept = json::array(),
         unsupported = json::array(), shortEaves = json::array();
    std::map<std::pair<long long, long long>, double> tops;  // crossings of 棟木・母屋 over grid lines: their underside
    const auto carried = [&](const gp_Pnt& a, const gp_Pnt& b, double drop) {
      const double dx = b.X() - a.X(), dy = b.Y() - a.Y();
      const auto offer = [&](double t) {
        if (t < -1e-9 || t > 1 + 1e-9) return;
        const std::pair<long long, long long> k{std::llround((a.X() + t * dx) * 10), std::llround((a.Y() + t * dy) * 10)};
        const double top = a.Z() + t * (b.Z() - a.Z()) - drop;
        const auto it = tops.find(k);
        if (it == tops.end()) tops[k] = top;
        else it->second = std::min(it->second, top);
      };
      if (std::abs(dx) > 1e-6)
        for (const auto& g : grid.x) offer((g.offset - a.X()) / dx);
      if (std::abs(dy) > 1e-6)
        for (const auto& g : grid.y) offer((g.offset - a.Y()) / dy);
    };
    const auto plumbOf = [&](int k) {
      const double s = fit.planes[static_cast<std::size_t>(k)].slope();
      return beam.depth * std::sqrt(1 + s * s);
    };
    // 棟木: on it, its top under the 登り梁's underside at the ridge line; against it, its top under the roof's
    // underside at its sides (the 登り梁 end at its faces, their tops with its top).
    struct LineMember { const construction::RoofFitLine* line; double width; };
    std::vector<LineMember> lineMembers;
    int ridges = 0, hips = 0, valleys = 0;
    for (const auto& l : fit.lines) {
      const double run = std::hypot(l.to.X() - l.from.X(), l.to.Y() - l.from.Y());
      if (run < 100) continue;
      if (l.kind != construction::RoofFitLine::Kind::Ridge) continue;
      double drop = 0;
      for (const int k : l.planes)
        if (k >= 0 && k < static_cast<int>(fit.planes.size()))
          drop = std::max(drop, opt.ridgeJoint == "on_ridge" ? plumbOf(k)
                                                             : fit.planes[static_cast<std::size_t>(k)].slope() * ridgeSec.width / 2);
      const gp_Pnt a = l.from.Translated(gp_Vec(0, 0, -drop)), b = l.to.Translated(gp_Vec(0, 0, -drop));
      member("ridge", prefix + "/ridge/" + std::to_string(ridges++), a, b, ref, ref, stage, 1, ridgeSec);
      if (!opt.ridgeHardware.empty()) pieces.back().attributes["joint_hardware"] = opt.ridgeHardware;
      carried(a, b, pieces.back().section.depth);  // (its own section when member_sections chose one)
      lineMembers.push_back({&l, ridgeSec.width});
    }
    // 隅木・谷木: their top on the roof's underside along the line (a 隅木's lowered by the planes' fall across half
    // its width), cut plumb at both ends, seated on the 桁 they cross. The 登り梁 beside them end against them.
    json hipSeats = json::array();
    for (const auto& l : fit.lines) {
      const double run = std::hypot(l.to.X() - l.from.X(), l.to.Y() - l.from.Y());
      if (run < 100 || l.kind == construction::RoofFitLine::Kind::Ridge) continue;
      const bool hip = l.kind == construction::RoofFitLine::Kind::Hip;
      const std::string key = prefix + (hip ? "/hip/" + std::to_string(hips) : "/valley/" + std::to_string(valleys));
      const geom::Section s =  // lane ownerans1: its own section (member_sections) for its seat too
          memberSection(hip ? "hip_rafter" : "valley_rafter", key).value_or(noboriSection(hip ? "hip_rafter" : "valley_rafter"));
      double fall = 0;
      if (hip)
        for (const int k : l.planes)
          if (k >= 0 && k < static_cast<int>(fit.planes.size())) {
            const auto& plane = fit.planes[static_cast<std::size_t>(k)];
            fall = std::max(fall, std::abs(plane.a * -(l.to.Y() - l.from.Y()) + plane.b * (l.to.X() - l.from.X())) / run * s.width / 2);
          }
      const double dx = (l.to.X() - l.from.X()) / run, dy = (l.to.Y() - l.from.Y()) / run;
      const double slope = (l.to.Z() - l.from.Z()) / run;
      ++(hip ? hips : valleys);
      sloped(hip ? "hip_rafter" : "valley_rafter", key, l.from.X(),
             l.from.Y(), dx, dy, l.from.Z() - fall, slope, 0, run, s, true, true, ref, hipSeats, conflicts);
      lineMembers.push_back({&l, s.width});
    }
    // (a 隅木・谷木 before the 棟木: at the 棟木's end, where the 隅木 meet, a 登り梁 ends against them)
    std::stable_sort(lineMembers.begin(), lineMembers.end(), [](const LineMember& a, const LineMember& b) {
      return (a.line->kind != construction::RoofFitLine::Kind::Ridge) > (b.line->kind != construction::RoofFitLine::Kind::Ridge);
    });
    const auto onLine = [&](double px, double py) -> const LineMember* {
      for (const auto& m : lineMembers) {
        const auto& l = *m.line;
        const double lx = l.to.X() - l.from.X(), ly = l.to.Y() - l.from.Y(), l2 = lx * lx + ly * ly;
        const double t = std::clamp(((px - l.from.X()) * lx + (py - l.from.Y()) * ly) / l2, 0.0, 1.0);
        if (std::hypot(px - l.from.X() - t * lx, py - l.from.Y() - t * ly) < 1) return &m;
      }
      return nullptr;
    };
    const auto alongUpperWall = [&](const gp_Pnt& a, const gp_Pnt& b) { return zone.lower && alongUpperSide(a, b); };
    // 母屋: on a grid line across a plane's fall that lies over a wall of the zone (a 片流れ's top, over the 桁) always;
    // inside, as asked (purlins: none | middle | grid names). Their top under the 登り梁's underside.
    const auto onOutline = [&](const gp_Pnt& a, const gp_Pnt& b) {
      for (const auto& p : pieces)
        if (p.hardware.empty() && p.role == "eave_beam" && std::abs(p.from.Z() - zRing) < 1e-6) {
          const double px = p.to.X() - p.from.X(), py = p.to.Y() - p.from.Y(), len = std::hypot(px, py);
          if (len < 1) continue;
          const auto off = [&](const gp_Pnt& q) { return std::abs(cross2(px, py, q.X() - p.from.X(), q.Y() - p.from.Y())) / len; };
          if (off(a) < 1 && off(b) < 1) return true;
        }
      return false;
    };
    int purlinCount = 0;
    for (std::size_t k = 0; k < fit.planes.size(); ++k) {
      const auto& plane = fit.planes[k];
      const double s = plane.slope();
      if (s < 1e-6) continue;
      const double gx = plane.a / s, gy = plane.b / s;
      double v1 = -1e300;
      for (const auto& face : plane.faces)
        for (const auto& loop : face)
          for (const auto& q : loop) v1 = std::max(v1, gx * q.x + gy * q.y);
      struct Line { double ox, oy; std::string name; };
      std::vector<Line> origins;
      if (std::abs(gy) < 1e-9)
        for (const auto& g : grid.x) origins.push_back({g.offset, 0.0, g.name});
      else if (std::abs(gx) < 1e-9)
        for (const auto& g : grid.y) origins.push_back({0.0, g.offset, g.name});
      else
        for (double v = (fit.bearing - plane.c) / s + module; v < v1; v += module) origins.push_back({v * gx, v * gy, ""});
      // middle: the line nearest the middle of the run from the 桁 to the top of the plane
      std::optional<std::size_t> middle;
      if (opt.purlins == "middle") {
        const double vb = (fit.bearing - plane.c) / s, mid = (vb + v1) / 2;
        double best = 1e300;
        for (std::size_t n = 0; n < origins.size(); ++n) {
          const double v = gx * origins[n].ox + gy * origins[n].oy;
          if (plane.z(origins[n].ox, origins[n].oy) <= fit.bearing + 1 || v >= v1 - 1) continue;
          if (std::abs(v - mid) < best) best = std::abs(v - mid), middle = n;
        }
      }
      const double plumb = plumbOf(static_cast<int>(k));
      for (std::size_t n = 0; n < origins.size(); ++n) {
        const auto& [ox, oy, gridName] = origins[n];
        const double zp = plane.z(ox, oy);
        if (zp <= fit.bearing + 1) continue;  // the eave's line (the roof may stand over the 桁, raised for the 登り梁)
        int part = 0;
        for (const auto& [t0, t1] : plane.clip(ox, oy, -gy, gx)) {
          if (t1 - t0 < 100) continue;
          const gp_Pnt a(ox - gy * t0, oy + gx * t0, zp - plumb), b(ox - gy * t1, oy + gx * t1, zp - plumb);
          if (onLine((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2) || alongUpperWall(a, b)) continue;
          // lane shapes3 (E-3): beside a 棟木 off the grid line, closer than both can stand: the 棟木 is there
          if (std::any_of(lineMembers.begin(), lineMembers.end(), [&](const LineMember& m) {
                const auto& l = *m.line;
                const gp_Vec2d d(l.to.X() - l.from.X(), l.to.Y() - l.from.Y()), w(b.X() - a.X(), b.Y() - a.Y());
                const gp_Pnt2d c((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2);
                const double t = gp_Vec2d(gp_Pnt2d(l.from.X(), l.from.Y()), c).Dot(d) / d.SquareMagnitude();
                return l.kind == construction::RoofFitLine::Kind::Ridge && std::abs(d.Crossed(w)) < 1e-3 * d.Magnitude() * w.Magnitude() && t > 0 && t < 1 &&
                       c.Distance(gp_Pnt2d(l.from.X() + t * d.X(), l.from.Y() + t * d.Y())) < (m.width + purlinSec.width) / 2 + 100;
              }))
            continue;
          const bool wall = onOutline(a, b);
          const bool asked = (opt.purlins == "middle" && middle && *middle == n) ||
                             (opt.purlins == "lines" && opt.purlinLines.count(gridName));
          if (!wall && !asked) continue;
          member("purlin",
                 prefix + "/purlin/" + std::to_string(k) + "/" + std::to_string(n) + (part ? "/" + std::to_string(part) : std::string()),
                 a, b, ref, ref, stage, 1, purlinSec);
          ++part;
          ++purlinCount;
          carried(a, b, pieces.back().section.depth);
        }
      }
    }
    // The supports of the 棟木・母屋 at the grid crossings: a column under it goes up to it (棟持ち柱); else a 束 on
    // a beam (the 桁 at a wall, a 小屋梁 kept below); else the crossing is told (unsupported).
    std::set<std::pair<long long, long long>> raisedAt;
    const auto columnUnder = [&](double px, double py, double top) -> Piece* {
      Piece* best = nullptr;
      for (auto& c : pieces) {
        if (!c.hardware.empty() || (c.role != "column" && c.role != "through_column")) continue;
        if (std::hypot(c.from.X() - px, c.from.Y() - py) > 1 || std::hypot(c.to.X() - px, c.to.Y() - py) > 1) continue;
        const double head = std::max(c.from.Z(), c.to.Z());
        if (head > top - 1 || head < zRing - 1000) continue;
        if (!best || head > std::max(best->from.Z(), best->to.Z())) best = &c;
      }
      return best;
    };
    for (const auto& [k, top] : tops) {
      const double px = k.first / 10.0, py = k.second / 10.0;
      if (bearerTop(px, py, low, top - 1)) continue;  // a 束 on the beam, below
      Piece* c = columnUnder(px, py, top);
      if (!c) continue;
      gp_Pnt& head = c->to.Z() >= c->from.Z() ? c->to : c->from;
      const double before = head.Z();
      for (auto& h : pieces)
        if (h.hardware == "column_connection" && std::hypot(h.from.X() - px, h.from.Y() - py) < 1 &&
            std::abs(h.from.Z() - before) < 1)
          h.from.SetZ(top), h.to.SetZ(top);
      head.SetZ(top);
      raisedAt.insert(k);
      // Lane nobori7 (nobori5 §4 B3): its section as chosen for the 棟持ち柱 (its own member_sections first), and
      // how long it is now, for the 柱の小径 (令43条: the height between the 横架材 it stands between).
      const bool own = inputs.value("member_sections", json::object()).contains(c->key);
      if (opt.ridgePost && !own) {
        c->section = *opt.ridgePost;
        c->catalog = c->section.catalog;
      }
      raised.push_back({{"column", c->key},
                        {"top_before", before},
                        {"top", top},
                        {"raised_mm", std::round(top - before)},
                        {"length", std::round(top - std::min(c->from.Z(), c->to.Z()))},
                        {"section", c->catalog.empty() ? geom::sectionName(c->section) : c->catalog}});
    }
    // A column inside the zone with nothing on its head now (its 小屋梁 not made): the 小屋梁 over it is kept, cut at
    // the columns raised through its line.
    const auto interior = [&](double px, double py) {
      for (int i = zone.area.x0; i <= zone.area.x1; ++i)
        for (int j = zone.area.y0; j <= zone.area.y1; ++j)
          if (std::abs(x(i) - px) < 1 && std::abs(y(j) - py) < 1)
            return zone.area.around(i, j) == 4 && !(zone.lower && upper.contains(i, j));
      return false;
    };
    const auto capped = [&](double px, double py, double head) {
      for (const auto& b : pieces) {
        if (!b.hardware.empty() || std::abs(b.from.Z() - b.to.Z()) > 1e-6 || b.role == "sill" || b.role == "floor_sheathing")
          continue;
        const double bx = b.to.X() - b.from.X(), by = b.to.Y() - b.from.Y(), len = std::hypot(bx, by);
        if (len < 1) continue;
        const double t = ((px - b.from.X()) * bx + (py - b.from.Y()) * by) / len;
        if (t < -1 || t > len + 1 || std::abs(cross2(bx, by, px - b.from.X(), py - b.from.Y())) / len > b.section.width / 2 + 1)
          continue;
        if (std::abs(b.from.Z() - b.section.depth - head) < 1.5) return true;
      }
      return false;
    };
    std::set<std::string> restored;
    for (const auto& c : std::vector<Piece>(pieces)) {
      if (!c.hardware.empty() || (c.role != "column" && c.role != "through_column")) continue;
      if (std::hypot(c.from.X() - c.to.X(), c.from.Y() - c.to.Y()) > 1e-6) continue;
      const double px = c.from.X(), py = c.from.Y(), head = std::max(c.from.Z(), c.to.Z());
      if (head > zRing || head < zRing - 1000 || !interior(px, py) || capped(px, py, head)) continue;
      bool done = false;
      for (const auto& [key, a, b, level] : spareTies) {
        const double bx = b.X() - a.X(), by = b.Y() - a.Y(), len = std::hypot(bx, by);
        if (std::abs(cross2(bx, by, px - a.X(), py - a.Y())) / len > 1) continue;
        const double t = ((px - a.X()) * bx + (py - a.Y()) * by) / len;
        if (t < -1 || t > len + 1) continue;
        done = true;
        if (!restored.insert(key).second) break;
        // cut at the columns raised through it
        std::vector<double> cutsAt;
        for (const auto& r : raisedAt) {
          const double rx = r.first / 10.0, ry = r.second / 10.0;
          const double u = ((rx - a.X()) * bx + (ry - a.Y()) * by) / len;
          if (u > 1 && u < len - 1 && std::abs(cross2(bx, by, rx - a.X(), ry - a.Y())) / len < 1) cutsAt.push_back(u);
        }
        std::sort(cutsAt.begin(), cutsAt.end());
        cutsAt.insert(cutsAt.begin(), 0.0);
        cutsAt.push_back(len);
        for (std::size_t m = 0; m + 1 < cutsAt.size(); ++m)
          member("roof_beam", cutsAt.size() == 2 ? key : key + "/" + std::to_string(m),
                 a.Translated(gp_Vec(bx, by, 0) * (cutsAt[m] / len)), a.Translated(gp_Vec(bx, by, 0) * (cutsAt[m + 1] / len)),
                 level, level, stage);
        kept.push_back({{"tie", key}, {"column", c.key}});
        break;
      }
      if (!done) unsupported.push_back({{"column", c.key}, {"text", "上に横架材がありません"}});
    }
    headTies(fit, zone, raisedAt);  // lane framefix (D-4)
    // 束 on the beams under the other crossings.
    for (const auto& [k, top] : tops) {
      if (raisedAt.count(k)) continue;
      const double px = k.first / 10.0, py = k.second / 10.0;
      const auto base = bearerTop(px, py, low, top - 1);
      if (!base) {
        unsupported.push_back({{"at", {px, py}}, {"top", top}});
        continue;
      }
      bool through = false;
      for (const auto& s : pieces)
        through |= s.hardware.empty() && (s.role == "column" || s.role == "through_column") &&
                   std::hypot(s.from.X() - px, s.from.Y() - py) <= 1 && std::min(s.from.Z(), s.to.Z()) < top - 1 &&
                   std::max(s.from.Z(), s.to.Z()) > *base + 1;
      if (through) continue;
      member("roof_post", prefix + "/post/" + keyNumber(px) + "," + keyNumber(py), gp_Pnt(px, py, *base),
             gp_Pnt(px, py, top), ref, ref, stage, 0);
    }
    // 登り梁: along each plane's fall at the spacing (on the grid lines across it where they fall in, the bays between
    // divided equally), over the walls' extent (the verges are carried by the 棟木・母屋 running out).
    double outlineU0 = 0, outlineU1 = 0;
    double needed = -1e300;
    int count = 0, skippedOnWalls = 0, leftInEaves = 0;
    // Lane refbuild5: the 軒の腕木
    const bool arms = opt.eaveJoint == "arms", inside = arms || opt.eaveJoint == "ookire";
    const geom::Section armSec = arms ? section("eave_arm") : beam;
    json armSeats = json::array();
    int armCount = 0, armsLeftOut = 0, armsShort = 0;
    double armReach = 0, armBackMost = 0, onPlate = 1e300, overPlate = 0;
    for (std::size_t k = 0; k < fit.planes.size(); ++k) {
      const auto& plane = fit.planes[k];
      const double s = plane.slope();
      if (s < 1e-6) continue;
      const double gx = plane.a / s, gy = plane.b / s;
      double u0 = 1e300, u1 = -1e300;
      for (const auto& face : plane.faces)
        for (const auto& loop : face)
          for (const auto& q : loop) u0 = std::min(u0, -gy * q.x + gx * q.y), u1 = std::max(u1, -gy * q.x + gx * q.y);
      outlineU0 = 1e300, outlineU1 = -1e300;
      for (const auto& q : fit.outline)
        outlineU0 = std::min(outlineU0, -gy * q.x + gx * q.y), outlineU1 = std::max(outlineU1, -gy * q.x + gx * q.y);
      const double lo = std::max(u0, outlineU0), hi = std::min(u1, outlineU1);
      if (hi - lo < 100) continue;
      std::vector<double> stops{lo, hi};
      if (std::abs(gx) < 1e-9)
        for (const auto& g : grid.x) stops.push_back(-gy * g.offset);
      else if (std::abs(gy) < 1e-9)
        for (const auto& g : grid.y) stops.push_back(gx * g.offset);
      std::sort(stops.begin(), stops.end());
      std::vector<double> us;
      for (std::size_t n = 0; n + 1 < stops.size(); ++n) {
        const double a = std::max(lo, stops[n]), b = std::min(hi, stops[n + 1]);
        if (b - a < 1) continue;
        const int parts = std::max(1, static_cast<int>(std::ceil((b - a) / opt.spacing - 1e-6)));
        for (int m = 0; m <= parts; ++m) us.push_back(a + (b - a) * m / parts);
      }
      // Lane ownerans1 (the owner's answer 2026-12-16 to roofframe 問い 2, 「参考図面に準じて」: the reference drawings
      // read have no 登り梁 roof, so the usual way, 慣行): a verge (けらば) past the gable wall by 100 mm or more is carried
      // by a 登り梁 on its edge (けらばの登り梁, its outer face on the verge) from the 出し桁 (the 桁 run out past the gable
      // wall along the eave, under it) to the 棟木 (which runs out to the verge already). Both made here; told in verges.
      std::set<long> vergeUs;
      {
        double zMin = 1e300;
        for (const auto& face : plane.faces)
          for (const auto& loop : face)
            for (const auto& q : loop) zMin = std::min(zMin, plane.z(q.x, q.y));
        const bool eaveOnBeam = zMin <= fit.bearing + 1;
        for (const int side : {0, 1}) {
          const double edge = side == 0 ? u0 : u1, wall = side == 0 ? outlineU0 : outlineU1;
          if ((side == 0 ? wall - edge : edge - wall) < 100) continue;
          if (roofPartsChoice().vergeArms) continue;  // lane roofparts1: けらばの腕木 chosen instead (roofPartsOver)
          const double uv = side == 0 ? edge + beam.width / 2 : edge - beam.width / 2;
          // only where its upper end is on the 棟木 (a 片流れ against a wall or a high 桁 has nothing there: told as before)
          {
            const double vx = -gy * uv, vy = gx * uv;
            bool onRidge = false;
            for (const auto& [t0, t1] : plane.clip(vx, vy, gx, gy)) {
              (void)t0;
              if (const auto* lm = onLine(vx + gx * t1, vy + gy * t1)) onRidge |= lm->line->kind == construction::RoofFitLine::Kind::Ridge;
            }
            if (!onRidge) continue;
          }
          us.push_back(uv);
          vergeUs.insert(std::lround(uv * 10));
          json note = {{"roof", fit.name}, {"zone", zone.name}, {"plane", k}, {"side", side == 0 ? "start" : "end"},
                       {"projection", std::round(side == 0 ? wall - edge : edge - wall)}, {"status", "made"},
                       {"form", "出し桁＋けらばの登り梁"}, {"basis", "参考図面に無し、慣行（要確認）"}};
          if (eaveOnBeam) {
            const double c = plane.z(-gy * wall, gx * wall), tb = (fit.bearing - c) / s;
            const auto at = [&](double u) { return gp_Pnt(-gy * u + gx * tb, gx * u + gy * tb, zRing); };
            std::string key, why;
            if (vergeBeamsHow() == "through") key = eaveOutTo(at(wall), at(edge), zone.area, zone.prefix + "/eaves", zone.lower, why);  // lane frameends1
            if (key.empty()) {
              key = prefix + "/verge_eave/" + std::to_string(k) + "/" + std::to_string(side);
              member("eave_beam", key, at(wall), at(edge), ref, ref, "小屋組");
              for (auto& q : pieces)
                if (q.key == key && q.hardware.empty()) q.attributes["verge_eave"] = "true";
              if (!why.empty()) {
                warnings.push_back("要確認：けらばの出し桁 " + key + " は、壁の桁と 1 本で通せないので、角の柱の上で別の材に分けました（" + why + "）。受け方を決めます。");
                note["split_why"] = why;
                note["status"] = "要確認";
              }
            } else {
              note["one_timber"] = true;
            }
            note["verge_eave"] = key;
          } else {
            note["status"] = "made_without_eave_beam";
          }
          vergeNotes.push_back(note);
        }
      }
      std::sort(us.begin(), us.end());
      us.erase(std::unique(us.begin(), us.end(), [](double p, double q) { return q - p < 1; }), us.end());
      // Lane houses6a: a 登り梁 on the upper storey's wall line would run up inside its columns and studs: it goes beside
      // the wall, on the 下屋's side, clear of the columns' face and a sheet nailed on it (15 mm).
      if (zone.lower) {
        const auto underUpper = [&](double px, double py) {
          for (int i = upper.x0; i < upper.x1; ++i)
            for (int j = upper.y0; j < upper.y1; ++j)
              if (upper.cell(i, j) && px > x(i) && px < x(i + 1) && py > y(j) && py < y(j + 1)) return true;
          return false;
        };
        const double off = section("column").width / 2 + 15 + beam.width / 2;
        std::vector<double> moved;
        for (double& u : us)
          for (const auto& [t0, t1] : plane.clip(-gy * u, gx * u, gx, gy)) {
            if (!alongUpperWall(gp_Pnt(-gy * u + gx * t0, gx * u + gy * t0, 0), gp_Pnt(-gy * u + gx * t1, gx * u + gy * t1, 0))) continue;
            const auto free = [&](double v) {
              if (v < lo || v > hi) return false;
              for (int q = 1; q < 20; ++q) {
                const double t = t0 + (t1 - t0) * q / 20;
                if (underUpper(-gy * v + gx * t, gx * v + gy * t)) return false;
              }
              return true;
            };
            const double to = free(u + off) ? u + off : free(u - off) ? u - off : u;
            if (to != u) moved.push_back(u = to);
            break;
          }
        for (const double v : moved)  // one it now stands against is not needed beside it
          us.erase(std::remove_if(us.begin(), us.end(), [&](double u) { return u != v && std::abs(u - v) < beam.width; }), us.end());
        std::sort(us.begin(), us.end());
      }
      const double plumb = beam.depth * std::sqrt(1 + s * s);
      // The roof's height (at its outline) for the 登り梁 to sit on the 桁: its underside at the 桁's inner face on the
      // 桁's top (乗せ掛け), that less the notch (渡り腮), its top at the inner face with the 桁's (大入れ).
      // (腕木: the arm's underside at the 桁芯 on the 桁's top, as a 垂木's)
      if (arms) {
        const double rise = armSec.depth * std::sqrt(1 + s * s) + s * ringWidth / 2;  // the 登り梁's top over the 桁's, at its face
        overPlate = std::max(overPlate, rise);
        onPlate = std::min(onPlate, std::min(plumb - rise, section("eave_beam").depth));
        need(plumb - rise > 1, "腕木（" + armSec.catalog + "）が深すぎて、登り梁（" + beam.catalog +
                                   "）が桁の側面に掛かりません。腕木を浅くするか、登り梁のせいを大きくします（sections.eave_arm・sloped_beam）");
        needed = std::max(needed, zRing + armSec.depth * std::sqrt(1 + s * s));
      } else {
        needed = std::max(needed, opt.eaveJoint == "ookire" ? zRing - s * ringWidth / 2
                                                            : zRing + plumb - opt.seatDepth - s * ringWidth / 2);
      }
      int index = 0;
      for (const double u : us) {
        const int number = index++;
        int part = 0;
        const double ox = -gy * u, oy = gx * u, z0 = plane.z(ox, oy);
        // 大入れ: its top is with the 桁's at the eave, so over a wall along the fall (a gable wall's 桁) it would lie
        // in that 桁: none there (the wall carries the roof's edge).
        if (opt.eaveJoint == "ookire" && (std::abs(u - outlineU0) < 1 || std::abs(u - outlineU1) < 1)) {
          ++skippedOnWalls;
          continue;
        }
        for (const auto& [t0, t1] : plane.clip(ox, oy, gx, gy)) {
          if (t1 - t0 < 100) continue;
          const double tb = (fit.bearing - z0) / s;  // over the 桁芯 (the roof's outline)
          double ts = t0, te = t1;
          // the lower end: at the eave (projection, or into the 桁), or against a 谷木
          if (z0 + s * t0 <= fit.bearing + 1) {
            if (inside) ts = tb + ringWidth / 2;
            else if (opt.projection) ts = std::max(t0, tb - *opt.projection);
            if (ts > t0 + 1 && !arms) shortEaves.push_back(std::round(ts - t0));
          } else if (const auto* m = onLine(ox + gx * t0, oy + gy * t0)) {
            const auto& l = *m->line;
            ts = -against(-t0, -gx, -gy, l.to.X() - l.from.X(), l.to.Y() - l.from.Y(), m->width, beam.width);
          }
          // the upper end: on or against the 棟木, against a 隅木・谷木, against the upper storey's wall, or the edge
          const gp_Pnt top(ox + gx * t1, oy + gy * t1, 0);
          if (const auto* m = onLine(top.X(), top.Y())) {
            const auto& l = *m->line;
            const bool ridge = l.kind == construction::RoofFitLine::Kind::Ridge;
            if (!(ridge && opt.ridgeJoint == "on_ridge"))
              te = against(t1, gx, gy, l.to.X() - l.from.X(), l.to.Y() - l.from.Y(), m->width, beam.width);
          } else if (zone.lower && alongUpperWall(gp_Pnt(top.X() - gy * 10, top.Y() + gx * 10, 0),
                                                  gp_Pnt(top.X() + gy * 10, top.Y() - gx * 10, 0))) {
            te = t1 - section("column").width / 2;
          }
          if (te - ts < 100) continue;
          // Lane nobori2 (check_frame NOB-01 found them): at a 寄棟's corner the 登り梁 on the wall's line runs into the
          // 隅木 over the eave before it reaches the 桁: nothing under it but its end on the 隅木. None there (the 隅木
          // carries that bit of the eave).
          if (z0 + s * t0 <= fit.bearing + 1 && te < tb + ringWidth / 2) {
            ++leftInEaves;
            continue;
          }
          const std::string key = prefix + "/sloped/" + std::to_string(k) + "/" + std::to_string(number) +
                                  (part ? "/" + std::to_string(part) : std::string());
          sloped("sloped_beam", key, ox, oy, gx, gy, z0, s, ts, te, beam, true, true, ref, seats, conflicts);
          auto& placed = pieces.back().key == key ? pieces.back() : *std::find_if(pieces.begin(), pieces.end(), [&](const Piece& p) { return p.key == key; });
          placed.attributes["eave_joint"] = opt.eaveJoint;
          placed.attributes["ridge_joint"] = opt.ridgeJoint;
          if (vergeUs.count(std::lround(u * 10))) placed.attributes["verge"] = "true";  // lane ownerans1
          if (!opt.eaveHardware.empty()) placed.attributes["eave_hardware"] = opt.eaveHardware;
          if (!opt.ridgeHardware.empty()) placed.attributes["ridge_hardware"] = opt.ridgeHardware;
          placed.attributes["low_end"] = z0 + s * t0 <= fit.bearing + 1 ? "eave" : onLine(ox + gx * t0, oy + gy * t0) ? "valley" : "edge";
          {
            const auto* m = onLine(top.X(), top.Y());
            placed.attributes["high_end"] =
                m ? (m->line->kind == construction::RoofFitLine::Kind::Ridge ? "ridge"
                     : m->line->kind == construction::RoofFitLine::Kind::Hip ? "hip" : "valley")
                  : te < t1 - 1 ? "wall" : "edge";
          }
          // Lane refbuild5: its 軒の腕木, against its side (towards the middle of the plane, so a verge's stays under the
          // roof), from the eave over the 桁 and back into the house beside the 登り梁 it is fastened to.
          if (arms && z0 + s * t0 <= fit.bearing + 1 && tb - t0 >= 100) {
            const std::string armKey = prefix + "/eave_arm/" + std::to_string(k) + "/" + std::to_string(number) +
                                       (part ? "/" + std::to_string(part) : std::string());
            const geom::Section own = memberSection("eave_arm", armKey).value_or(armSec);
            const double beamWidth = placed.section.width, side = u <= (lo + hi) / 2 ? 1 : -1;
            const double ua = u + side * (beamWidth + own.width) / 2, ax = -gy * ua, ay = gx * ua, az = plane.z(ax, ay);
            // the next 登り梁 that close (a narrow verge's beside the gable wall's) leaves no room for it
            bool room = std::none_of(us.begin(), us.end(), [&](double v) {
              return (v - u) * side > 1 && (v - u) * side < beamWidth + own.width - .5;
            });
            double from = 0, to = 0;
            if (room) {
              room = false;
              for (const auto& [a0, a1] : plane.clip(ax, ay, gx, gy)) {
                if (az + s * a0 > fit.bearing + 1 || a1 < tb + ringWidth / 2) continue;
                from = opt.projection ? std::max(a0, tb - *opt.projection) : a0;
                double last = std::min(te, a1);
                if (const auto* m = onLine(ax + gx * a1, ay + gy * a1)) {
                  const auto& l = *m->line;
                  last = std::min(last, against(a1, gx, gy, l.to.X() - l.from.X(), l.to.Y() - l.from.Y(), m->width, own.width));
                }
                to = std::min(tb + opt.armBack.value_or(2 * (tb - from)), last);
                room = tb - from >= 1 && to >= tb + ringWidth / 2 + 100;
                if (from > a0 + 1) shortEaves.push_back(std::round(from - a0));
                break;
              }
            }
            if (room) {
              placed.attributes["eave_arm"] = armKey;  // (before the pieces grow)
              sloped("eave_arm", armKey, ax, ay, gx, gy, az, s, from, to, armSec, true, true, ref, armSeats, conflicts, false);
              Piece& arm = pieces.back();
              arm.attributes["arm_of"] = key;
              arm.attributes["overhang_mm"] = keyNumber(std::round((tb - from) * 10) / 10);
              arm.attributes["back_mm"] = keyNumber(std::round((to - tb) * 10) / 10);
              if (!opt.armHardware.empty()) arm.attributes["arm_hardware"] = opt.armHardware;
              armReach = std::max(armReach, tb - from);
              armBackMost = std::max(armBackMost, to - tb);
              if (to - tb < 2 * (tb - from) - 1) ++armsShort;
              ++armCount;
            } else {
              ++armsLeftOut;
            }
          }
          ++part;
          ++count;
        }
      }
    }
    // Lane nobori2 (令46条3項 振れ止め): 転び止め between two 登り梁 side by side over a 桁・棟木・母屋 they are both
    // seated on: on its top, from the one's side to the other's, under the roof's underside (else left out, told).
    int blockCount = 0, blockSkipped = 0;
    if (opt.blocking && conflicts.empty()) {
      const geom::Section block = section("blocking");
      std::map<std::string, std::vector<std::pair<double, double>>> along;  // support key -> (station, 登り梁's width)
      std::map<std::string, Piece> supportOf;  // copies: member() below grows the pieces
      const auto pieceByKey = [&](const std::string& key) -> const Piece* {
        for (std::size_t n = first; n < pieces.size(); ++n)
          if (pieces[n].key == key && pieces[n].hardware.empty()) return &pieces[n];
        for (const auto& p : pieces)
          if (p.key == key && p.hardware.empty()) return &p;
        return nullptr;
      };
      json both = seats;
      for (const auto& seat : armSeats) both.push_back(seat);  // lane refbuild5: between the 腕木 over the 桁 (面戸の位置)
      for (const auto& seat : both) {
        const std::string role = seat.at("role");
        if (role != "eave_beam" && role != "ridge" && role != "purlin") continue;
        const Piece* m = pieceByKey(seat.at("member"));
        const Piece* q = pieceByKey(seat.at("support"));
        if (!m || !q || (m->role != "sloped_beam" && m->role != "eave_arm")) continue;
        const double qx = q->to.X() - q->from.X(), qy = q->to.Y() - q->from.Y(), qlen = std::hypot(qx, qy);
        const double mx = m->to.X() - m->from.X(), my = m->to.Y() - m->from.Y(), mlen = std::hypot(mx, my);
        if (qlen < 1 || mlen < 1 || std::abs(cross2(mx / mlen, my / mlen, qx / qlen, qy / qlen)) < .9) continue;  // across it
        const double denom = cross2(mx, my, qx, qy);
        const double wx = q->from.X() - m->from.X(), wy = q->from.Y() - m->from.Y();
        const double v = cross2(wx, wy, mx, my) / denom;  // along q, 0..1
        along[q->key].push_back({v * qlen, m->section.width});
        supportOf.emplace(q->key, *q);
      }
      for (auto& [key, list] : along) {
        const Piece* q = &supportOf.at(key);
        std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        const double qx = q->to.X() - q->from.X(), qy = q->to.Y() - q->from.Y(), qlen = std::hypot(qx, qy);
        const double ux = qx / qlen, uy = qy / qlen, top = q->from.Z();
        for (std::size_t n = 0; n + 1 < list.size(); ++n) {
          const double s0 = list[n].first, s1 = list[n + 1].first;
          const double a = s0 + list[n].second / 2, b = s1 - list[n + 1].second / 2;
          if (b - a < 20 || s1 - s0 > opt.spacing * 1.5 + 1) continue;  // touching, or not neighbours
          // (lane refbuild5: over the 桁 of 腕木 the room is the arm's depth: the deepest of these that goes in)
          std::vector<geom::Section> tried{block};
          if (arms && q->role == "eave_beam")
            for (const char* id : {"TIMBER-45x90", "TIMBER-45x60", "TIMBER-45x45"})
              if (const auto other = construction::section(id, patch); other.depth < block.depth) tried.push_back(other);
          bool under = false;
          for (const geom::Section& block : tried) {
          const gp_Pnt pa(q->from.X() + ux * a, q->from.Y() + uy * a, top + block.depth),
              pb(q->from.X() + ux * b, q->from.Y() + uy * b, top + block.depth);
          // its top under the roof's underside over its whole width
          under = true;
          for (const auto& p : {pa, pb})
            for (const double side : {-1.0, 1.0}) {
              const double px = p.X() - uy * side * block.width / 2, py = p.Y() + ux * side * block.width / 2;
              const int k = fit.planeAt(px, py);
              const double roof = k >= 0 ? fit.planes[static_cast<std::size_t>(k)].z(px, py) : -1e300;
              under = under && k >= 0 && p.Z() <= roof - .5;
            }
          if (!under) continue;
          member("blocking", prefix + "/blocking/" + key + "/" + std::to_string(n), pa, pb, ref, ref, stage, 1, block);
          ++blockCount;
          break;
          }
          if (!under) ++blockSkipped;
        }
      }
      if (blockSkipped)
        warnings.push_back("登り梁の間の転び止め " + std::to_string(blockSkipped) +
                           " か所は、屋根の下面に納まらないので作っていません（振れ止めは check_frame NOB-04 で確かめます）。");
    }

    // What a person needs to do or know.
    json adjust = nullptr;
    const double height = std::ceil(needed - 1e-6);  // whole mm, up: never short of the seat
    if (needed > -1e299 && std::abs(height - fit.bearing) > .5) {
      adjust = {{"roof", fit.id},
                {"name", fit.name},
                {"height", std::round(fit.bearing * 10) / 10},
                {"height_needed", height},
                {"raise_mm", std::round((height - fit.bearing) * 10) / 10},
                {"change_roof", {{"id", fit.id}, {"height", height}}}};
      warnings.push_back((arms ? std::string("軒の腕木（" + armSec.catalog + "）が桁に載るには、屋根「")
                               : "登り梁が桁に" + std::string(eaveJointName(opt.eaveJoint)) + "で載るには、屋根「") + fit.name +
                         "」の高さ（外周での屋根の下面）を " + mm(height) + " にします（今 " + mm(fit.bearing) + "、" +
                         (height > fit.bearing ? "+" : "") + mm(height - fit.bearing) +
                         " mm）。屋根の編集（change_roof）で高さを直してから、架構を作り直します。" +
                         (conflicts.empty() ? std::string() : "今は登り梁" + std::string(arms ? "・腕木" : "") + "が桁などに食い込む所（" + std::to_string(conflicts.size()) +
                                                                   " か所）の欠きを作っていません。"));
    }
    // Lane nobori7 (nobori5 §4 B2): a 棟木・母屋 is carried at its supports (a column raised to it, a 束) and spans
    // between them by bending: a crossing between two supports of the same member is a span, not an unsupported
    // point. The spans are told per member, and one longer than 令84条's table (もや 4 m) is warned of, as the loads
    // (工程 8) and check_frame NOB-02 count it.
    json ridgeSpans = json::array();
    {
      std::set<std::pair<long long, long long>> lacking, spanned;
      for (const auto& u : unsupported)
        if (u.contains("at")) lacking.insert({std::llround(u.at("at")[0].get<double>() * 10), std::llround(u.at("at")[1].get<double>() * 10)});
      for (std::size_t n = first; n < pieces.size(); ++n) {
        const Piece& r = pieces[n];
        if (!r.hardware.empty() || (r.role != "ridge" && r.role != "purlin")) continue;
        const double dx = r.to.X() - r.from.X(), dy = r.to.Y() - r.from.Y(), len = std::hypot(dx, dy);
        if (len < 1) continue;
        std::vector<double> held, open;
        std::vector<std::pair<long long, long long>> openKeys;
        for (const auto& [k, unusedTop] : tops) {
          (void)unusedTop;
          const double px = k.first / 10.0, py = k.second / 10.0;
          if (std::abs(cross2(dx, dy, px - r.from.X(), py - r.from.Y())) / len > 1) continue;
          const double t = ((px - r.from.X()) * dx + (py - r.from.Y()) * dy) / len;
          if (t < -1 || t > len + 1) continue;
          if (lacking.count(k)) open.push_back(t), openKeys.push_back(k);
          else held.push_back(t);
        }
        std::sort(held.begin(), held.end());
        json spans = json::array();
        double widest = 0;
        for (std::size_t m = 0; m + 1 < held.size(); ++m) {
          spans.push_back(std::round(held[m + 1] - held[m]));
          widest = std::max(widest, held[m + 1] - held[m]);
        }
        if (held.size() >= 2)
          for (std::size_t m = 0; m < open.size(); ++m)
            if (open[m] > held.front() && open[m] < held.back()) spanned.insert(openKeys[m]);
        ridgeSpans.push_back({{"member", r.key}, {"role", r.role}, {"supports", held.size()}, {"spans", spans}, {"max_span", std::round(widest)}});
        if (held.size() >= 2 && widest > 4000 + 1)
          warnings.push_back(std::string(r.role == "ridge" ? "棟木" : "母屋") + " " + r.key + " の支点間が " + mm(widest) +
                             " mm です。令84条の表（もやの支点間 4 m 以下）に行が無く、屋根の重さを決められません。棟木の下に柱（columns、"
                             "棟持ち柱）か束を足すか、構造計算で確かめます（check_frame NOB-02）。");
      }
      json still = json::array();
      for (const auto& u : unsupported)
        if (!u.contains("at") ||
            !spanned.count({std::llround(u.at("at")[0].get<double>() * 10), std::llround(u.at("at")[1].get<double>() * 10)}))
          still.push_back(u);
      unsupported = still;
    }
    if (!raised.empty()) {
      std::string list;
      for (const auto& r : raised) list += (list.empty() ? "" : "、") + r.at("column").get<std::string>() + "（" + mm(r.at("length").get<double>()) + "）";
      warnings.push_back("棟木の下の柱 " + std::to_string(raised.size()) + " 本を棟木まで伸ばしました（棟持ち柱：" + list + "、断面 " +
                         raised[0].at("section").get<std::string>() +
                         "）。柱の小径（令43条）は横架材の相互間の垂直距離で決まるので、伸ばした柱は要る太さが変わります。断面は "
                         "noboribari.ridge_post_section（1 本ごとは member_sections）で選べます。");
    }
    if (!unsupported.empty()) {
      std::string list;
      int n = 0;
      for (const auto& u : unsupported)
        if (u.contains("at") && n++ < 4)
          list += (list.empty() ? "" : "、") + std::string("(") + mm(u.at("at")[0].get<double>()) + ", " + mm(u.at("at")[1].get<double>()) + ")";
        else if (u.contains("column") && n++ < 4)
          list += (list.empty() ? "" : "、") + u.at("column").get<std::string>();
      warnings.push_back("登り梁の区域で、棟木・母屋の下に柱も束も無い通りの交点、上に横架材の無い柱が " +
                         std::to_string(unsupported.size()) + " か所あります（" + list + (n > 4 ? " ほか" : "") +
                         "）。棟木を受ける柱（columns）を足すか、受け方を確かめます（支えの照合は未評価）。");
    }
    if (!kept.empty())
      warnings.push_back("登り梁の区域の中の柱 " + std::to_string(kept.size()) +
                         " 本の上に横架材が無いので、その通りの小屋梁を残しました。勾配天井で梁を見せたくない時は、柱を棟木・母屋の下へ動かすか、"
                         "柱の位置を見直します。");
    if (!shortEaves.empty())
      warnings.push_back((arms ? "腕木" : "登り梁") + std::string("の軒の持ち出しが屋根の軒先より短い所があります（最大 ") +
                         mm(*std::max_element(shortEaves.begin(), shortEaves.end(), [](const json& a, const json& b) {
                           return a.get<double>() < b.get<double>();
                         })) +
                         " mm 手前）。残りの軒を受ける垂木・鼻隠しは作っていません。" +
                         (arms ? "軒先まで受ける時は、「軒への持ち出し」（eave_projection）を屋根の軒先までにします。"
                               : "登り梁で軒まで受ける時は、小屋組の設定の「桁との仕口」（eave_joint）を乗せ掛けか渡り腮にします。"
                                 "登り梁を桁で止めたまま軒を受ける時は、腕木（arms）にします。") +
                         (opt.eaveJoint == "ookire" ? "今は大入れなので、登り梁は桁で止まります。" : ""));
    // Lane refbuild5: what the 腕木's form leaves to be settled on site.
    json armNote = nullptr;
    if (arms) {
      double hipCut = 0;
      for (const auto& h : hipSeats)
        if (h.at("role") == "eave_beam") hipCut = std::max(hipCut, h.at("depth").get<double>());
      std::set<std::string> onPlates;
      for (const auto& seat : armSeats)
        if (seat.at("role") == "eave_beam") onPlates.insert(seat.at("member").get<std::string>());
      for (const auto& seat : conflicts)
        if (seat.at("role") == "eave_beam") onPlates.insert(seat.at("member").get<std::string>());
      int bare = 0;  // over a terrace the 桁 does not run under
      for (std::size_t n = first; n < pieces.size(); ++n) bare += pieces[n].role == "eave_arm" && !onPlates.count(pieces[n].key);
      if (bare)
        warnings.push_back("軒の腕木 " + std::to_string(bare) + " 本の下に桁がありません（屋根がはり出した所など）。桁と柱を足すか、屋根の形を見直します。");
      armNote = {{"count", armCount}, {"section", armSec.catalog}, {"overhang_mm", std::round(armReach)},
                 {"back_mm", std::round(armBackMost)}, {"shorter_than_twice", armsShort}, {"left_out", armsLeftOut},
                 {"without_plate", bare},
                 {"hardware", opt.armHardware}, {"beam_on_plate_mm", std::round(onPlate)}, {"beam_over_plate_mm", std::round(overPlate)},
                 {"hip_cut_mm", std::round(hipCut)}, {"status", "not_evaluated"}};
      if (armCount)
        warnings.push_back("要確認：軒の腕木 " + std::to_string(armCount) + " 本（" + armSec.catalog + "、桁芯から外へ最大 " + mm(armReach) +
                           "・内へ最大 " + mm(armBackMost) + " mm）を、登り梁の側面に添えて桁に載せました。引き込みは出る長さの 2 倍が慣行の目安です。"
                           "腕木の強さ・たわみ・吹き上げと、桁・登り梁への留め付けは未評価です。登り梁は桁の側面に上から " + mm(onPlate) +
                           " mm だけ掛かり、上の " + mm(overPlate) + " mm は桁の上に出ます（仕口・金物は設計で決めます）。");
      if (armsShort)
        warnings.push_back("要確認：腕木 " + std::to_string(armsShort) + " 本は、引き込みが出る長さの 2 倍（慣行の目安）より短いです。");
      if (armsLeftOut)
        warnings.push_back("要確認：登り梁 " + std::to_string(armsLeftOut) +
                           " 本は、隣の登り梁か隅木・谷木が近くて腕木を入れる場所がありません。そこの軒は隣の腕木・隅木で受けるか、確かめます。");
      if (hipCut > .5)
        warnings.push_back("要確認：隅木・谷木は腕木にせず、今までどおり軒先まで 1 本で出し、桁の所で下から最大 " + mm(hipCut) +
                           " mm 欠きます。残るせいで持つかは未評価です。");
    }
    json counts = json::object();
    for (std::size_t n = first; n < pieces.size(); ++n)
      if (pieces[n].hardware.empty()) counts[pieces[n].role] = counts.value(pieces[n].role, 0) + 1;
    noboriNotes.push_back({{"zone", zone.name},
                           {"status", "made"},
                           {"roof", fit.id},
                           {"roof_name", fit.name},
                           {"sloped_beams", count},
                           {"section", beam.catalog},
                           {"spacing", opt.spacing},
                           {"eave_joint", opt.eaveJoint},
                           {"eave_joint_name", eaveJointName(opt.eaveJoint)},
                           {"seat_depth", opt.seatDepth},
                           {"eave_projection", opt.projection ? json(*opt.projection) : json(nullptr)},
                           {"ridge_joint", opt.ridgeJoint},
                           {"ridge_joint_name", opt.ridgeJoint == "butt" ? "棟木に突き付け" : "棟木に乗せる"},
                           {"purlins", opt.purlins == "lines" ? json(opt.purlinLines) : json(opt.purlins)},
                           {"purlin_count", purlinCount},
                           {"eave_hardware", opt.eaveHardware},
                           {"ridge_hardware", opt.ridgeHardware},
                           {"diaphragm", opt.diaphragm},          // lane nobori2
                           {"blocking", opt.blocking},
                           {"blocks", blockCount},
                           {"blocks_left_out", blockSkipped},
                           {"seats", seats.size()},
                           {"left_on_walls", skippedOnWalls},
                           {"left_in_eaves", leftInEaves},  // lane nobori2
                           {"seat_conflicts", conflicts},
                           {"eave_arms", armNote},  // lane refbuild5
                           {"roof_adjust", adjust},
                           {"raised_columns", raised},
                           {"kept_ties", kept},
                           {"unsupported", unsupported},
                           {"ridge_spans", ridgeSpans},  // lane nobori7
                           {"counts", counts},
                           {"text", zone.label + "は登り梁（" + beam.catalog + " @" + mm(opt.spacing) + "、桁へ" +
                                        eaveJointName(opt.eaveJoint) + "、" +
                                        (opt.ridgeJoint == "butt" ? "棟木に突き付け" : "棟木に乗せる") + "）。垂木・小屋束は作っていません。"}});
    return counts;
  }
  // Lane upperfree: the lean-tos (下屋) of a second storey that is not a rectangle inside the first (an L, or reaching out
  // past it): the first storey's bays not under the second, each given to the side of the second storey it lies against.
  // A bay reaching a second storey's wall along its row (across X) or else along its column (across Y), through bays of
  // the lean-to only, lies against that wall (the nearer when both); one against neither (a corner, as a rectangle's
  // strips give the corners to the sides across X) takes the side of a bay beside it, along its column first. The bays of
  // one side and one way are cut into rectangles (cutTo()), each a lean-to falling away from the wall: as the strips of a
  // rectangle. A part against no wall at all (a wing far from the second storey) falls across its longer side, told.
  std::vector<bool> lowFallsAway;
  void lowerParts(RoofZone& low) {
    std::map<std::pair<int, int>, std::tuple<int, int, bool>> side;  // bay -> (way: 0 E, 1 W, 2 N, 3 S of the wall; line; reach)
    const auto lean = [&](int i, int j) { return full.cell(i, j) && !upper.cell(i, j); };
    for (int i = full.x0; i < full.x1; ++i)
      for (int j = full.y0; j < full.y1; ++j) {
        if (!lean(i, j)) continue;
        low.area.cells.emplace(i, j);
        // along the row, then along the column: the first second-storey bay reached through lean-to bays
        const auto reach = [&](int di, int dj) -> int {
          for (int a = i + di, b = j + dj, n = 1;; a += di, b += dj, ++n) {
            if (upper.cell(a, b)) return n;
            if (!lean(a, b)) return 0;
          }
        };
        const int east = reach(1, 0), west = reach(-1, 0), north = reach(0, 1), south = reach(0, -1);
        if (east || west) {
          const bool toEast = east && (!west || east <= west);  // the wall is east of the bay: the lean-to is west of it
          side[{i, j}] = {toEast ? 1 : 0, toEast ? i + east : i - west + 1, true};
        } else if (north || south) {
          const bool toNorth = north && (!south || north <= south);
          side[{i, j}] = {toNorth ? 3 : 2, toNorth ? j + north : j - south + 1, true};
        }
      }
    if (low.area.cells.empty()) return;
    // the corners: the side of a bay beside them, along the column first
    // (along the column as far as it goes before any along the row, so a corner block goes with the strip beside it)
    for (bool changed = true; changed;) {
      changed = false;
      for (int pass = 0; pass < 2 && !changed; ++pass)
        for (const auto& c : low.area.cells) {
          if (side.count(c)) continue;
          const std::vector<std::pair<int, int>> steps =
              pass == 0 ? std::vector<std::pair<int, int>>{{0, -1}, {0, 1}} : std::vector<std::pair<int, int>>{{-1, 0}, {1, 0}};
          for (const auto& [di, dj] : steps) {
            const auto it = side.find({c.first + di, c.second + dj});
            if (it == side.end()) continue;
            side[c] = it->second;
            std::get<2>(side[c]) = false;
            changed = true;
            break;
          }
          if (changed && pass == 1) break;  // one along the row, then the columns again
        }
    }
    low.area.x0 = low.area.y0 = 1 << 20;
    low.area.x1 = low.area.y1 = -1;
    for (const auto& [i, j] : low.area.cells) {
      low.area.x0 = std::min(low.area.x0, i), low.area.x1 = std::max(low.area.x1, i + 1);
      low.area.y0 = std::min(low.area.y0, j), low.area.y1 = std::max(low.area.y1, j + 1);
    }
    std::map<std::pair<int, int>, Region> groups;  // (way, line) -> its bays; way 4: against no wall
    for (const auto& c : low.area.cells) {
      const auto it = side.find(c);
      const std::pair<int, int> key = it == side.end() ? std::pair{4, 0} : std::pair{std::get<0>(it->second), std::get<1>(it->second)};
      auto& g = groups[key];
      g.rect = false;
      g.cells.insert(c);
      g.x0 = low.area.x0, g.x1 = low.area.x1, g.y0 = low.area.y0, g.y1 = low.area.y1;
    }
    std::string alone;
    for (const auto& [key, g] : groups)
      for (const auto& a : cutTo(g, g.box())) {
        // way 0/1 (the wall east or west of it): falls across X, its ridge along Y; reverse = high on its west side
        const int way = key.first;
        bool alongX, reverse;
        if (way == 4) {
          alongX = x(a.x1) - x(a.x0) >= y(a.y1) - y(a.y0), reverse = false;
          alone += (alone.empty() ? "" : "、") + grid.x[a.x0].name + "〜" + grid.x[a.x1].name + "・" + grid.y[a.y0].name + "〜" +
                   grid.y[a.y1].name;
        } else {
          alongX = way >= 2, reverse = way == 0 || way == 2;
        }
        low.parts.emplace_back(a, alongX);
        lowFallsAway.push_back(reverse);
      }
    if (!alone.empty())
      warnings.push_back("下屋のうち " + alone + " は 2 階の壁に接していないので、長い辺の向きの片流れの概略形にしました（屋根の形は設計で決めます）。");
  }
  void roofParts() {
    const std::string mode = inputs.value("roof_fit", std::string("auto"));
    need(mode == "auto" || mode == "off", "roof_fit must be auto or off");
    // The lean-tos (下屋) round the second floor: the strips on its four sides across the first floor's box, each
    // (lane lshape) cut to the first floor's plan; a strip wholly in it is one roof, as before.
    RoofZone low{Region{}, {}, "second_fl", "roof/lower", "lower", "下屋", true};
    low.area.rect = false;
    if (storeys == 2 && (!upper.rect || overhang())) {
      lowerParts(low);
    } else if (storeys == 2) {
      std::vector<Rect> strips;
      if (upper.x0 > full.x0) strips.push_back({full.x0, upper.x0, full.y0, full.y1});
      if (upper.x1 < full.x1) strips.push_back({upper.x1, full.x1, full.y0, full.y1});
      if (upper.y0 > full.y0) strips.push_back({upper.x0, upper.x1, full.y0, upper.y0});
      if (upper.y1 < full.y1) strips.push_back({upper.x0, upper.x1, upper.y1, full.y1});
      for (const auto& strip : strips) {
        const bool side = strip.x1 <= upper.x0 || strip.x0 >= upper.x1;
        for (const auto& a : cutTo(full, strip)) {
          low.parts.emplace_back(a, !side);
          for (int i = a.x0; i < a.x1; ++i)
            for (int j = a.y0; j < a.y1; ++j) low.area.cells.emplace(i, j);
        }
      }
      if (!low.area.cells.empty()) {
        low.area.x0 = low.area.y0 = 1 << 20;
        low.area.x1 = low.area.y1 = -1;
        for (const auto& [i, j] : low.area.cells) {
          low.area.x0 = std::min(low.area.x0, i), low.area.x1 = std::max(low.area.x1, i + 1);
          low.area.y0 = std::min(low.area.y0, j), low.area.y1 = std::max(low.area.y1, j + 1);
        }
      }
    }
    const bool lower = !low.area.cells.empty();
    RoofZone top{storeys == 2 ? upper : full, {}, "eave_top", "roof/main", "main", lower ? "2階の屋根" : "屋根", false};
    for (const auto& a : cutTo(top.area, top.area.box())) top.parts.emplace_back(a, axisX);
    // Each roof to the zone it stands over (over both: the one whose 桁 it bears nearer to).
    std::vector<const construction::RoofFit*> mainRoofs, lowerRoofs;
    if (mode == "auto") {
      modelRoofs = construction::roofsToFit(modeler.document(), gridWorld.Inverted());
      for (const auto& r : modelRoofs) {
        const int overMain = cellsUnder(top.area, r, *this), overLower = lower ? cellsUnder(low.area, r, *this) : 0;
        if (!overMain && !overLower) continue;
        const bool toLower = overLower && (!overMain || std::abs(r.bearing - height("second_fl")) <
                                                            std::abs(r.bearing - height("eave_top")));
        (toLower ? lowerRoofs : mainRoofs).push_back(&r);
      }
    }
    const auto note = [&](const RoofZone& zone, const char* status, const std::string& text) {
      roofFitNotes.push_back({{"zone", zone.name}, {"status", status}, {"roofs", json::array()}, {"text", text}});
    };
    const std::string off = "「屋根に合わせる」を切ってあります（roof_fit: off）。";
    framingOf("main");  // lane nobori1: the input is checked even with no roof
    const bool noboriMain = framingOf(top.name) == "noboribari", noboriLower = framingOf(low.name) == "noboribari";
    const bool own = !mainRoofs.empty() && top.area.rect && !noboriMain && sameAsBuiltIn(top.area.box(), top.ref, mainRoofs);
    if (noboriMain && mainRoofs.empty())
      noboriWithoutRoof(top, mode == "off");
    if (noboriLower && lower && lowerRoofs.empty())
      noboriWithoutRoof(low, mode == "off");
    if (mainRoofs.empty() || own) {
      // lane upperfree: an L of the second storey as an L of a one-storey house (桁 and 小屋梁)
      if (!(storeys == 2 ? upper : full).rect)
        roofOutline(storeys == 2 ? upper : full, "eave_top", "roof/main");
      else
        roofArea(storeys == 2 ? upper.box() : full.box(), "eave_top", roof, "roof/main");
      if (own) {
        json list = json::array();
        for (const auto* r : mainRoofs) list.push_back({{"id", r->id}, {"name", r->name}, {"kind", r->kind}, {"bearing", r->bearing}});
        for (const auto* r : mainRoofs) framedRoofs.push_back({r, false, false});  // lane roofparts1
        roofFitNotes.push_back({{"zone", top.name},
                                {"status", "same"},
                                {"roofs", list},
                                {"text", top.label + "は、屋根「" + mainRoofs.front()->name + "」と同じ形です（架構の" +
                                             roofKindName(roof == "shed" ? "shed" : "gable") + "のまま）。"}});
      } else {
        note(top, mode == "off" ? "off" : "no_roof",
             mode == "off" ? off
                           : top.label + "の上に屋根の物がまだありません。架構の入力の形（" +
                                 std::string(!(storeys == 2 ? upper : full).rect ? "桁と小屋梁まで" : roofKindName(roof == "shed" ? "shed" : "gable")) +
                                 "）で作りました。屋根を描いてから作り直すと、屋根の形に合わせます。");
      }
    } else {
      fitZone(top, mainRoofs);
    }
    if (!lower) return;
    if (lowerRoofs.empty() && !lowFallsAway.empty()) {
      // lane upperfree: round an L / an overhang, a lean-to per side would cross the second storey's wall at its ends
      // and the next lean-to (their valleys are the designer's): the 桁 and the roof beams only, as an L of one storey.
      roofOutline(low.area, "second_fl", "roof/lower", true);
      note(low, mode == "off" ? "off" : "no_roof",
           mode == "off" ? off
                         : "下屋の上に屋根の物がまだありません。桁と小屋梁までを作りました。屋根を描いてから作り直すと、屋根の形に合わせます。");
    } else if (lowerRoofs.empty()) {
      int i = 0;
      for (std::size_t n = 0; n < low.parts.size(); ++n) {
        const auto& [a, alongX] = low.parts[n];
        // lane upperfree: the side the 2nd storey is on, as lowerParts() read it (a rectangle's strips as before)
        const bool reverse = n < lowFallsAway.size() ? lowFallsAway[n] : alongX ? a.y0 >= upper.y1 : a.x0 >= upper.x1;
        roofArea(a, "second_fl", "shed", "roof/lower/" + std::to_string(i++), alongX, reverse);
      }
      warnings.push_back(
          "下屋は区域ごとの片流れの概略形です。上階の壁・屋根との取り合いを調整します。");
      note(low, mode == "off" ? "off" : "no_roof",
           mode == "off" ? off
                         : "下屋の上に屋根の物がまだありません。区域ごとの片流れの概略形で作りました。屋根を描いてから"
                           "作り直すと、屋根の形に合わせます。");
    } else {
      fitZone(low, lowerRoofs);
    }
  }
  // Lane roofframe (D-6, docs/453 §4.2): the 小屋ばり組 of a 和小屋 had no 火打梁 (the floors and a 登り梁 zone had them):
  // at each outer corner (出隅) of each roof zone - the roof over the top storey (a one-storey house's roof) and the
  // 下屋 round the second storey - a 火打梁 at the 桁's top across the corner inside, as the floors' (令46条3項・平28国交告691号
  // 一: 隅角に火打ち材; the same form NOB-03 looks for in a 登り梁 zone, which noboriBraces() makes). The 入隅 gets none,
  // as the floors. A 登り梁 zone keeps its own (noboriBraces). inputs.roof_braces: false leaves them out (told).
  // Lane sway1 (docs/lanes/sway1.md): the 振れ止め of a 和小屋 (令46条3項「小屋組には振れ止めを設けなければならない」).
  // inputs.roof_sway: {members: none (default) | nuki | brace, when: over600 (default) | all, route: notice691_3?}.
  // Along each 母屋・棟木 (the 小屋組's 桁行方向, 平28国交告691号 第三号ホ as amended by 令和5年国交告第229号), between the 小屋束 standing under
  // it side by side: a 小屋貫 (27×105, through the posts at the middle of their common height) or a 桁行筋かい (15×90, on
  // the posts' face, from one's foot to the next's head, turning each bay on the other face; its ends N50 × 2 told on it). over600:
  // only a pair where a post is taller than 600 mm (第三号ホ's 「小屋束に接する横架材の相互間の垂直距離が六百ミリメートルを
  // 超える場合」, read as the post's own length between them). `route` is the person's word that the 小屋ばり組 is made as
  // 第三号 (火打ち・板なし): check_frame SWAY-01 then judges the 600 mm; otherwise it asks only to show the 振れ止め.
  json swayNotes = json::object();
  void roofSway() {
    const json spec = inputs.value("roof_sway", json());
    if (spec.is_null()) return;
    need(spec.is_object(), "roof_sway must be {members: none|nuki|brace, when: over600|all, route: notice691_3}");
    for (const auto& [k, v] : spec.items())
      need(k == "members" || k == "when" || k == "route", "roof_sway: unknown key " + k + " (members・when・route)");
    const std::string kind = spec.value("members", std::string("none")), when = spec.value("when", std::string("over600"));
    need(kind == "none" || kind == "nuki" || kind == "brace", "roof_sway.members must be none, nuki (小屋貫) or brace (桁行筋かい)");
    need(when == "over600" || when == "all", "roof_sway.when must be over600 or all");
    if (spec.contains("route") && !spec.at("route").is_null())
      need(spec.at("route") == "notice691_3", "roof_sway.route is notice691_3 (平28国交告691号 第三号の小屋ばり組) or null");
    swayNotes = {{"members", kind}, {"when", when}, {"route", spec.value("route", json())}, {"made", 0}, {"lines", 0}, {"skipped", json::array()}};
    if (kind == "none") return;
    // The posts under each 母屋・棟木: its axis over the post in plan (60 mm), its underside at the post's head (60 mm).
    std::map<std::string, std::vector<std::size_t>> under;  // the purlin's key -> posts
    for (std::size_t i = 0; i < pieces.size(); ++i) {
      const Piece& post = pieces[i];
      if (!post.hardware.empty() || post.role != "roof_post") continue;
      const double top = std::max(post.from.Z(), post.to.Z());
      for (const Piece& b : pieces) {
        if (!b.hardware.empty() || (b.role != "purlin" && b.role != "ridge")) continue;
        if (std::abs(b.from.Z() - b.to.Z()) > 1) continue;
        const gp_Vec along(gp_Pnt(b.from.X(), b.from.Y(), 0), gp_Pnt(b.to.X(), b.to.Y(), 0));
        const double length = along.Magnitude();
        if (length < 1) continue;
        const gp_Vec to(gp_Pnt(b.from.X(), b.from.Y(), 0), gp_Pnt(post.from.X(), post.from.Y(), 0));
        const double t = to.Dot(along) / length;
        const double off = (to - along * (t / length)).Magnitude();
        const double underside = std::min(b.from.Z(), b.to.Z()) - b.section.depth / 2;
        if (t < -60 || t > length + 60 || off > 60 || std::abs(underside - top) > 60) continue;
        under[b.key].push_back(i);
        break;
      }
    }
    const geom::Section nuki = section("roof_nuki"), brace = section("roof_sway_brace");
    int made = 0, lines = 0;
    std::set<std::string> reached;  // the posts a 小屋貫・桁行筋かい was made against
    json skipped = json::array();
    for (auto& [purlin, posts] : under) {
      if (posts.size() < 2) continue;
      const Piece* line = nullptr;
      for (const Piece& b : pieces)
        if (b.key == purlin) line = &b;
      const gp_Vec dir = gp_Vec(gp_Pnt(line->from.X(), line->from.Y(), 0), gp_Pnt(line->to.X(), line->to.Y(), 0)).Normalized();
      std::sort(posts.begin(), posts.end(), [&](std::size_t a, std::size_t b) {
        return gp_Vec(line->from, pieces[a].from).Dot(dir) < gp_Vec(line->from, pieces[b].from).Dot(dir);
      });
      bool any = false;
      for (std::size_t n = 0; n + 1 < posts.size(); ++n) {
        const Piece a = pieces[posts[n]], b = pieces[posts[n + 1]];
        const double aLow = std::min(a.from.Z(), a.to.Z()), aTop = std::max(a.from.Z(), a.to.Z());
        const double bLow = std::min(b.from.Z(), b.to.Z()), bTop = std::max(b.from.Z(), b.to.Z());
        if (when == "over600" && aTop - aLow <= 600 && bTop - bLow <= 600) continue;
        const double lo = std::max(aLow, bLow), hi = std::min(aTop, bTop);
        const std::string key = purlin + "/sway/" + std::to_string(n);
        if (kind == "nuki") {
          if (hi - lo < nuki.depth + 20) {
            skipped.push_back(key);
            continue;
          }
          const double z = (lo + hi) / 2;
          Piece p = a;
          p.role = "roof_nuki";
          p.key = key;
          // face to face between the two posts (the 貫 goes through them: the 貫穴 is not drawn)
          p.from = gp_Pnt(a.from.X(), a.from.Y(), z).Translated(dir * (a.section.width / 2));
          p.to = gp_Pnt(b.from.X(), b.from.Y(), z).Translated(-dir * (b.section.width / 2));
          p.section = nuki;
          p.catalog = nuki.catalog;
          p.anchorUp = 0;
          p.roll = 0;
          p.attributes["sway"] = "小屋貫（平28国交告691号 第三号ホ：厚さ27・幅105 以上、桁行方向）";
          add(std::move(p));
        } else {
          if (hi - lo < 320) {
            skipped.push_back(key);
            continue;
          }
          // on the posts' face, from a's foot to b's head; each next bay the other way on the posts' other face (the two
          // braces meeting at one post do not lie in each other)
          const bool up = n % 2 == 0;
          const gp_Vec side = gp_Vec(-dir.Y(), dir.X(), 0) * ((a.section.width / 2 + brace.width / 2) * (up ? 1 : -1));
          Piece p = a;
          p.role = "roof_sway_brace";
          p.key = key;
          // 60 mm in from the beam under and the purlin over (the brace's square end stays clear of them)
          p.from = gp_Pnt(a.from.X(), a.from.Y(), up ? lo + 60 : hi - 60).Translated(side);
          p.to = gp_Pnt(b.from.X(), b.from.Y(), up ? hi - 60 : lo + 60).Translated(side);
          p.section = brace;
          p.catalog = brace.catalog;
          p.anchorUp = 0;
          p.roll = 0;
          p.attributes["sway"] = "桁行筋かい（平28国交告691号 第三号ホ：厚さ15・幅90 以上、端部を N50 二本以上で小屋束に打ち付け）";
          p.attributes["nails"] = "N50×2（両端、小屋束へ）";
          add(std::move(p));
        }
        ++made;
        any = true;
        reached.insert(a.key);
        reached.insert(b.key);
      }
      lines += any;
    }
    swayNotes["made"] = made;
    swayNotes["lines"] = lines;
    swayNotes["skipped"] = skipped;
    // The posts that should have one and got none: no other post under the same 母屋・棟木 to join (a 束 under a 隅木・谷木,
    // a lone one): told, to be put in by hand or checked otherwise.
    json notReached = json::array();
    for (const Piece& post : pieces) {
      if (!post.hardware.empty() || post.role != "roof_post" || reached.count(post.key)) continue;
      const double h = std::abs(post.to.Z() - post.from.Z());
      if (when == "over600" && h <= 600) continue;
      notReached.push_back({{"key", post.key}, {"height_mm", std::round(h)}, {"at", {std::round(post.from.X()), std::round(post.from.Y())}}});
    }
    swayNotes["not_reached"] = notReached;
    if (!notReached.empty())
      warnings.push_back("小屋束 " + std::to_string(notReached.size()) + " 本は、同じ母屋・棟木の下に並ぶ束が無いので" +
                         (kind == "nuki" ? "小屋貫" : "桁行筋かい") +
                         "を入れていません（隅木・谷木の下の束など。roof_sway.not_reached）。振れ止めは手で入れるか、設計で確かめます");
    if (!skipped.empty())
      warnings.push_back("小屋束の間 " + std::to_string(skipped.size()) + " か所は、共通の高さが足りないので" +
                         (kind == "nuki" ? "小屋貫" : "桁行筋かい") + "を入れていません（roof_sway.skipped）");
  }
  json roofBraceNotes = json::array();
  void roofBraces() {
    const json asked = inputs.value("roof_braces", json(true));
    need(asked.is_boolean(), "roof_braces must be true or false (小屋ばり組の隅の火打梁)");
    if (!asked.get<bool>()) {
      warnings.push_back("小屋ばり組の隅の火打梁を作っていません（roof_braces: false）。水平構面（平28国交告691号）は設計で確かめます。");
      return;
    }
    Region lowerArea;
    lowerArea.rect = false;
    if (storeys == 2)
      for (int i = full.x0; i < full.x1; ++i)
        for (int j = full.y0; j < full.y1; ++j)
          if (full.cell(i, j) && !upper.cell(i, j)) lowerArea.cells.emplace(i, j);
    if (!lowerArea.cells.empty()) {
      lowerArea.x0 = lowerArea.y0 = 1 << 20;
      lowerArea.x1 = lowerArea.y1 = -1;
      for (const auto& [i, j] : lowerArea.cells) {
        lowerArea.x0 = std::min(lowerArea.x0, i), lowerArea.x1 = std::max(lowerArea.x1, i + 1);
        lowerArea.y0 = std::min(lowerArea.y0, j), lowerArea.y1 = std::max(lowerArea.y1, j + 1);
      }
    }
    struct Zone {
      const Region* area;
      std::string ref, prefix, name;
    };
    const Region& mainArea = storeys == 2 ? upper : full;
    std::vector<Zone> zones{{&mainArea, "eave_top", "roof/main", "main"}};
    if (!lowerArea.cells.empty()) zones.push_back({&lowerArea, "second_fl", "roof/lower", "lower"});
    for (const auto& zone : zones) {
      if (framingOf(zone.name) == "noboribari") continue;  // noboriBraces()
      const Region& area = *zone.area;
      const double z = height(zone.ref);
      const double most = std::min({module, x(area.x1) - x(area.x0), y(area.y1) - y(area.y0)}) * .7;
      int made = 0, shortened = 0;
      for (int i = area.x0; i <= area.x1; ++i)
        for (int j = area.y0; j <= area.y1; ++j) {
          if (!area.convexCorner(i, j)) continue;
          const double sx = area.cell(i, j) || area.cell(i, j - 1) ? 1 : -1,
                       sy = area.cell(i, j) || area.cell(i - 1, j) ? 1 : -1;
          // Lane houses3 (家 C-2): in a narrow arm of the plan (a 下屋 one bay wide) the two corners' 火打 crossed each other:
          // each within its half of the width there, the width told where that is short.
          const int ci = sx > 0 ? i : i - 1, cj = sy > 0 ? j : j - 1;
          int ei = ci, ej = cj;
          while (area.cell(ei + (sx > 0 ? 1 : -1), cj)) ei += sx > 0 ? 1 : -1;
          while (area.cell(ci, ej + (sy > 0 ? 1 : -1))) ej += sy > 0 ? 1 : -1;
          const double wide = std::min(std::abs(x(sx > 0 ? ei + 1 : ei) - x(i)), std::abs(y(sy > 0 ? ej + 1 : ej) - y(j)));
          double d = std::min(most, wide * .4);
          if (d < most - 1) ++shortened;
          else d = cornerBrace(x(i), y(j), sx, sy, d, z);  // lane shapes3
          member("horizontal_brace", zone.prefix + "/horizontal_brace/" + std::to_string(i) + "/" + std::to_string(j),
                 gp_Pnt(x(i) + sx * d, y(j), z), gp_Pnt(x(i), y(j) + sy * d, z), zone.ref, zone.ref, "小屋組");
          ++made;
        }
      roofBraceNotes.push_back({{"zone", zone.name}, {"corners", made}, {"level", zone.ref}});
      if (shortened)
        warnings.push_back("小屋ばり組の隅の火打梁 " + std::to_string(shortened) +
                           " 本は、平面の幅が狭いので短くしました（向かいの隅の火打と交差しない長さ）。効くかどうかは設計で確かめます（要確認）。");
    }
  }
  // Lane roofframe (D-7, docs/453 §4.2): a 下屋's 垂木 stopped at the face of the second storey's wall with nothing under
  // its top end (the 垂木掛け was "not modelled"). Now a 垂木掛け (role rafter_hanger, 45×105 by default: 慣行・要確認) runs
  // along that wall's outer face, under the top ends of the rafters that stop there: its inner face on the wall's face
  // (the columns' and studs' half-thickness off the wall's line), its top on the rafters' underside at its outer face (so
  // they sit on it), from the grid line at or before the first of them to the one at or after the last (it is fixed to
  // the wall's columns), within the wall's side. One per wall side and roof plane height (a step in the rafters' tops
  // starts another). The fixing (ボルト・釘) is not modelled.
  json hangerNotes = json::array();
  void rafterHangers() {
    if (storeys != 2 && roofSteps.empty()) return;
    double wallHalf = upperWallHalf();
    // Lane shapes3 (C-1): and along the 小屋束 of a higher roof (RoofStep).
    struct Side {
      bool alongX;
      int line;
      double w, lo, hi;
      bool step;
      std::string ref;
    };
    std::vector<Side> sides;
    if (storeys == 2)
      for (const auto& s : upper.sides())
        sides.push_back({s.alongX, s.line, s.alongX ? y(s.line) : x(s.line), s.alongX ? x(s.from) : y(s.from), s.alongX ? x(s.to) : y(s.to), false, "second_fl"});
    for (const auto& [id, list] : roofSteps)
      for (const auto& t : list)
        if (!t.level) sides.push_back({t.alongX, t.line, t.w, t.lo, t.hi, true, t.ref});
    // Lane houses7: over the 面材 of the wall's outer face, where it has them (at the wall's own face it stood in them).
    std::vector<double> face(sides.size(), wallHalf);
    for (std::size_t k = 0; k < sides.size(); ++k) {
      const auto& s = sides[k];
      const double mid = (s.lo + s.hi) / 2;
      if (s.step) face[k] = stepHalf();
      else face[k] += s.alongX ? sheetsOut(std::pair{mid, s.w}) : sheetsOut(std::pair{s.w, mid});
    }
    bool overSheets = false;
    int onWalls = 0;
    struct Group {
      std::size_t side;
      int sign;
      std::string prefix, ref;
      double top;
      double lo = 1e300, hi = -1e300;
      int rafters = 0;
    };
    std::vector<Group> groups;
    std::vector<std::pair<std::size_t, std::size_t>> seated;  // rafter index, group
    for (std::size_t n = 0; n < pieces.size(); ++n) {
      const Piece& r = pieces[n];
      if (!r.hardware.empty() || r.role != "rafter") continue;
      const auto told = r.attributes.find("upper_wall_end");
      if (told == r.attributes.end()) continue;
      const std::size_t cut = r.key.rfind("/rafter/");
      if (cut == std::string::npos) continue;
      for (const bool atEnd : {false, true}) {
        if (told->second != "both" && told->second != (atEnd ? "end" : "start")) continue;
        const gp_Pnt e = atEnd ? r.to : r.from, o = atEnd ? r.from : r.to;
        const double run = std::hypot(o.X() - e.X(), o.Y() - e.Y());
        if (run < 1) continue;
        const double slope = std::abs(o.Z() - e.Z()) / run;
        for (std::size_t k = 0; k < sides.size(); ++k) {
          const auto& s = sides[k];
          const double w = s.w;
          const double de = (s.alongX ? e.Y() : e.X()) - w, d0 = (s.alongX ? o.Y() : o.X()) - w;
          const double along = s.alongX ? e.X() : e.Y();
          const double lo = s.lo, hi = s.hi;
          if (std::abs(de) < face[k] - 1 || std::abs(de) > face[k] + r.section.depth + 5 || along < lo - 1 || along > hi + 1 ||
              std::abs(d0) <= std::abs(de) || (de > 0) != (d0 > 0))
            continue;
          // its underside where the hanger's outer face is
          const double reach = face[k] + section("rafter_hanger").width;
          const double t = (reach - std::abs(de)) / (std::abs(d0) - std::abs(de));
          const double under = e.Z() + (o.Z() - e.Z()) * t - r.section.depth * std::sqrt(1 + slope * slope);
          const int sign = de > 0 ? 1 : -1;
          const std::string prefix = r.key.substr(0, cut);
          auto g = std::find_if(groups.begin(), groups.end(), [&](const Group& q) {
            return q.side == k && q.sign == sign && q.prefix == prefix && std::abs(q.top - under) < 2;
          });
          if (g == groups.end()) {
            groups.push_back({k, sign, prefix, s.ref, under});
            g = groups.end() - 1;
          }
          g->top = std::min(g->top, under);
          g->lo = std::min(g->lo, along - r.section.width / 2);
          g->hi = std::max(g->hi, along + r.section.width / 2);
          ++g->rafters;
          seated.emplace_back(n, static_cast<std::size_t>(g - groups.begin()));
          break;
        }
      }
    }
    std::map<std::string, int> numbers;
    std::vector<std::string> groupKeys;
    for (const auto& g : groups) {
      const auto& s = sides[g.side];
      const auto& lines = s.alongX ? grid.x : grid.y;
      const double lo = s.lo, hi = s.hi;
      double a = lo, b = hi;
      for (const auto& axis : lines) {
        if (axis.offset <= g.lo + 1e-6 && axis.offset >= lo - 1e-6) a = std::max(a, axis.offset);
        if (axis.offset >= g.hi - 1e-6 && axis.offset <= hi + 1e-6) b = std::min(b, axis.offset);
      }
      // Lane houses6a: at an inside corner of the upper storey it stops at the face of the wall across it (it ran on into that
      // wall's middle, through the foot of a 筋かい there).
      const auto across = [&](double along) {
        if (s.step) return false;
        const double px = s.alongX ? along : s.w + g.sign * 10, py = s.alongX ? s.w + g.sign * 10 : along;
        for (int i = upper.x0; i < upper.x1; ++i)
          for (int j = upper.y0; j < upper.y1; ++j)
            if (upper.cell(i, j) && px > x(i) && px < x(i + 1) && py > y(j) && py < y(j + 1)) return true;
        return false;
      };
      if (std::abs(a - lo) < 1 && across(lo - 10)) a += wallHalf;
      if (std::abs(b - hi) < 1 && across(hi + 10)) b -= wallHalf;
      if (b - a < 100) {
        groupKeys.emplace_back();
        continue;
      }
      const double w = s.w + g.sign * (face[g.side] + section("rafter_hanger").width / 2);
      const std::string key = g.prefix + "/rafter_hanger/" + std::to_string(numbers[g.prefix]++);
      // in lengths of the stock (定尺) at most, jointed at grid lines (on the wall's columns): from a, the farthest grid line
      // within the stock, and so on
      std::vector<double> cuts{a};
      while (b - cuts.back() > stock + 1e-6) {
        double next = cuts.back();
        for (const auto& axis : lines)
          if (axis.offset > cuts.back() + 1 && axis.offset < b - 1 && axis.offset <= cuts.back() + stock + 1e-6) next = std::max(next, axis.offset);
        if (next <= cuts.back() + 1) break;  // no grid line within the stock: one piece (told by COM-03)
        cuts.push_back(next);
      }
      cuts.push_back(b);
      for (std::size_t n = 0; n + 1 < cuts.size(); ++n) {
        const double u = cuts[n], v = cuts[n + 1];
        const gp_Pnt pa = s.alongX ? gp_Pnt(u, w, g.top) : gp_Pnt(w, u, g.top), pb = s.alongX ? gp_Pnt(v, w, g.top) : gp_Pnt(w, v, g.top);
        member("rafter_hanger", cuts.size() == 2 ? key : key + "/" + std::to_string(n), pa, pb, g.ref, g.ref, "小屋組");
        pieces.back().attributes["rafter_hanger_run"] = key;
      }
      groupKeys.push_back(key);
      const auto name = [&](double v) {
        for (const auto& axis : lines)
          if (std::abs(axis.offset - v) < 1) return axis.name;
        return mm(v);
      };
      hangerNotes.push_back({{"key", key},
                             {"wall", (s.alongX ? grid.y[s.line].name : grid.x[s.line].name)},
                             {"from", name(a)},
                             {"to", name(b)},
                             {"top", std::round(g.top * 10) / 10},
                             {"rafters", g.rafters},
                             {"pieces", cuts.size() - 1},
                             {"section", section("rafter_hanger").catalog}});
      if (s.step) hangerNotes.back()["on"] = "roof_posts";
      else ++onWalls;
      if (!s.step && face[g.side] > wallHalf) {
        overSheets = true;
        hangerNotes.back()["over_panels_mm"] = face[g.side] - wallHalf;
      }
    }
    for (const auto& [n, g] : seated)
      if (!groupKeys[g].empty()) pieces[n].attributes["rafter_hanger"] = groupKeys[g];
    if (onWalls)
      warnings.push_back("下屋の垂木の上の端を、2 階の壁の外の面に付けた垂木掛け（" + std::to_string(onWalls) +
                         " 本）で受けました。垂木掛けの留め方（柱へのボルト・釘）は描いていません。断面は慣行の値です（要確認）。" +
                         (overSheets ? "耐力壁の面材がある壁では、面材の上から付けました（面材は切りません。面材の無い所は、同じ厚さの飼木を挟みます）。" : ""));
  }
  // Lane roofframe (D-23, docs/453 §4.2): the triangle of a gable wall (妻壁) over its 桁 - up to the roof's underside, or
  // the 登り梁 lying along the wall - had nothing in it but the 束 under the 棟木 / 母屋 (and under a 登り梁 roof not even
  // those): its sheathing had nothing to be nailed to and the 母屋・登り梁 over it nothing under them. Now, along each side
  // of each roof zone's outline (not a 下屋's side on the upper storey's wall), at each grid line a 妻小屋束 (roof_post) and
  // between two lines a 間柱 (stud) - @455 on a 910 grid - stand on the 桁 and reach the underside of what is over them
  // (the 登り梁, the 棟木・母屋, a 垂木), or where nothing is, the roof's underside (the line through the 母屋' tops and the
  // 垂木' undersides on both sides). Where the triangle is under 100 mm high (the eaves' sides), nothing; where a column or
  // a 束 already stands (the 棟持ち柱, the 母屋's 束), nothing more.
  json gableNotes = json::array();
  void gableFill() {
    static const std::set<std::string> overRoles = {"rafter", "sloped_beam", "purlin", "ridge", "hip_rafter", "valley_rafter"};
    Region lowerArea;
    lowerArea.rect = false;
    if (storeys == 2)
      for (int i = full.x0; i < full.x1; ++i)
        for (int j = full.y0; j < full.y1; ++j)
          if (full.cell(i, j) && !upper.cell(i, j)) lowerArea.cells.emplace(i, j);
    if (!lowerArea.cells.empty()) {
      lowerArea.x0 = lowerArea.y0 = 1 << 20;
      lowerArea.x1 = lowerArea.y1 = -1;
      for (const auto& [i, j] : lowerArea.cells) {
        lowerArea.x0 = std::min(lowerArea.x0, i), lowerArea.x1 = std::max(lowerArea.x1, i + 1);
        lowerArea.y0 = std::min(lowerArea.y0, j), lowerArea.y1 = std::max(lowerArea.y1, j + 1);
      }
    }
    struct Zone {
      const Region* area;
      std::string ref, prefix;
      bool lower;
    };
    const Region& mainArea = storeys == 2 ? upper : full;
    std::vector<Zone> zones{{&mainArea, "eave_top", "roof/main", false}};
    if (!lowerArea.cells.empty()) zones.push_back({&lowerArea, "second_fl", "roof/lower", true});
    const std::size_t made0 = pieces.size();
    for (const auto& zone : zones) {
      const double z = height(zone.ref);
      const auto sides = zone.area->sides();
      for (std::size_t k = 0; k < sides.size(); ++k) {
        const auto& s = sides[k];
        const double w = s.alongX ? y(s.line) : x(s.line);
        const auto at2 = [&](double t) { return s.alongX ? gp_Pnt(t, w, 0) : gp_Pnt(w, t, 0); };
        if (zone.lower && alongUpperSide(at2(s.alongX ? x(s.from) : y(s.from)), at2(s.alongX ? x(s.to) : y(s.to)))) continue;
        // the positions: each grid line inside the side (a 束), and the middle of each bay (a 間柱)
        std::vector<std::pair<double, bool>> spots;  // along, at a grid line
        for (int g = s.from; g < s.to; ++g) {
          const double a = s.alongX ? x(g) : y(g), b = s.alongX ? x(g + 1) : y(g + 1);
          if (g > s.from) spots.emplace_back(a, true);
          if (b - a > module * .75) spots.emplace_back((a + b) / 2, false);
        }
        // what is over each: the lowest underside of a roof member across the spot, and the roof's underside there
        struct Over {
          std::optional<double> under, line;
        };
        std::vector<Over> over(spots.size());
        const auto overAt = [&](const gp_Pnt& p) {
          Over found;
          for (const auto& q : pieces) {
            if (!q.hardware.empty() || !overRoles.count(q.role)) continue;
            // Lane drawreview7: the eave of the 2nd storey's roof hangs over the corner of a 下屋 beside it: not what the 下屋's
            // wall goes up to (its 束 and 間柱 stood out of the 下屋's roof, 2 m and more).
            if (zone.lower && q.key.rfind("roof/", 0) == 0 &&
                std::none_of(lowerRoofPrefixes.begin(), lowerRoofPrefixes.end(), [&](const std::string& k) { return q.key.rfind(k, 0) == 0; }))
              continue;
            const double dx = q.to.X() - q.from.X(), dy = q.to.Y() - q.from.Y(), run2 = dx * dx + dy * dy;
            if (run2 < 1) continue;
            const double t = ((p.X() - q.from.X()) * dx + (p.Y() - q.from.Y()) * dy) / run2;
            if (t < -1e-6 || t > 1 + 1e-6) continue;
            if (std::hypot(p.X() - q.from.X() - t * dx, p.Y() - q.from.Y() - t * dy) > q.section.width / 2 + 1) continue;
            const double slope = std::abs(q.to.Z() - q.from.Z()) / std::sqrt(run2);
            const double top = q.from.Z() + t * (q.to.Z() - q.from.Z());
            const double under = top - (q.anchorUp == 1 ? q.section.depth * std::sqrt(1 + slope * slope) : q.section.depth / 2);
            if (top < z + 1) continue;  // under the 桁's top: not over the triangle
            found.under = std::min(found.under.value_or(1e300), under);
            const double line = q.role == "purlin" || q.role == "ridge" ? top : under;
            found.line = std::min(found.line.value_or(1e300), line);
          }
          return found;
        };
        for (std::size_t n = 0; n < spots.size(); ++n) over[n] = overAt(at2(spots[n].first));
        int number = 0;
        for (std::size_t n = 0; n < spots.size(); ++n) {
          const int index = number++;
          std::optional<double> head = over[n].under;
          if (!head) {  // nothing over it: the roof's underside, between what is on both sides
            std::optional<std::pair<double, double>> before, after;
            for (std::size_t m = n; m-- > 0;)
              if (over[m].line) { before = std::make_pair(spots[m].first, *over[m].line); break; }
            for (std::size_t m = n + 1; m < spots.size(); ++m)
              if (over[m].line) { after = std::make_pair(spots[m].first, *over[m].line); break; }
            // the side's ends: on the 桁 (an eave's corner), but not an end on the upper storey's wall (a 下屋's high end)
            const auto anchor = [&](int g) -> std::optional<std::pair<double, double>> {
              const int i = s.alongX ? g : s.line, j = s.alongX ? s.line : g;
              if (zone.lower && upper.contains(i, j)) return std::nullopt;
              // Lane houses3 (家 A-3): the high end of a 片流れ is not on the 桁: the roof's underside is where the 母屋 of the
              // high wall is (the 間柱 of the last bay stopped half way up to it, 700 mm short).
              const double along = s.alongX ? x(g) : y(g);
              const auto line = overAt(at2(along)).line;
              return std::make_pair(along, line && *line > z + 100 ? *line : z);
            };
            if (!before) before = anchor(s.from);
            if (!after) after = anchor(s.to);
            if (!before || !after) continue;
            const double f = (spots[n].first - before->first) / (after->first - before->first);
            head = before->second + f * (after->second - before->second);
          }
          // Lane roofux1fix: with 野地板 chosen, not over the roof's own underside there: a height read between two far-off members
          // (along an L's eave), or that of another roof's eave over this one, took it up through the roof and its boards. Without
          // them the frame is as it was.
          // Lane shapes3: nor under stepped roofs: between the higher one's 母屋 on the step and the lower one's next it stood up out of it.
          if (roofPartsChoice().sheathing || !roofSteps.empty()) {
            const geom::Section own = section(spots[n].second ? "roof_post" : "stud");
            const double wide = std::max(own.width, own.depth) / 2, less = spots[n].second ? 0 : own.width / 2 * pitch;
            const gp_Pnt middle = at2(spots[n].first);
            for (const auto& framed : framedRoofs) {
              if (framed.lower != zone.lower) continue;
              const int here = framed.fit->planeAt(middle.X(), middle.Y());
              if (here < 0 || (over[n].under && *head < framed.fit->planes[static_cast<std::size_t>(here)].z(middle.X(), middle.Y()) + 50)) continue;
              for (const auto& [i, j] : {std::pair{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) {
                const double px = middle.X() + i * (spots[n].second || !s.alongX ? wide : own.width / 2);
                const double py = middle.Y() + j * (spots[n].second || s.alongX ? wide : own.width / 2);
                if (const int k = framed.fit->planeAt(px, py); k >= 0) head = std::min(*head, framed.fit->planes[static_cast<std::size_t>(k)].z(px, py) + less);
              }
            }
          }
          if (*head - z < 100) continue;
          const gp_Pnt p = at2(spots[n].first);
          // Lane houses6a: a window in the triangle (傾いた窓・高窓): nothing stands inside it. The part over its まぐさ stands
          // on the まぐさ, the part under its 窓台 is a short 間柱 up to it.
          double foot = z;
          std::optional<double> sillUnder;
          {
            const double w2 = section(spots[n].second ? "roof_post" : "stud").width / 2;
            for (const auto& o : openings) {
              if (std::abs(s.alongX ? o.along.X() : o.along.Y()) < 0.99 || std::abs((s.alongX ? o.center.Y() : o.center.X()) - w) > 1) continue;
              if (std::abs(spots[n].first - (s.alongX ? o.center.X() : o.center.Y())) >= o.width / 2 + w2) continue;
              const double over = std::max(o.topAt(at2(spots[n].first - w2)), o.topAt(at2(spots[n].first + w2))) + o.plumb(section("lintel").depth);
              const double under = o.bottom - (isDoor(o) ? 0 : section("window_sill").depth);
              if (over <= z + 1 || under >= *head - 1) continue;
              foot = std::max(foot, over);
              if (under - z > 1) sillUnder = std::min(sillUnder.value_or(1e300), under);
            }
          }
          const std::string wallName = s.alongX ? grid.y[s.line].name : grid.x[s.line].name;
          if (sillUnder && *sillUnder - z >= 30) {
            member("stud", zone.prefix + "/gable/" + std::to_string(k) + "/" + std::to_string(index) + "/under", gp_Pnt(p.X(), p.Y(), z),
                   gp_Pnt(p.X(), p.Y(), *sillUnder), zone.ref, zone.ref, "小屋組", 0, std::nullopt, s.alongX ? 0.0 : M_PI / 2);
            pieces.back().attributes["gable_wall"] = wallName;
          }
          if (foot > z && *head - foot < 100) continue;
          const bool taken = std::any_of(pieces.begin(), pieces.end(), [&](const Piece& c) {
            return c.hardware.empty() &&
                   (c.role == "column" || c.role == "through_column" || c.role == "roof_post" || c.role == "stud") &&
                   std::hypot(c.from.X() - p.X(), c.from.Y() - p.Y()) < 60 && std::max(c.from.Z(), c.to.Z()) > z + 1 &&
                   std::min(c.from.Z(), c.to.Z()) < *head - 1;
          });
          if (taken) continue;
          const std::string key = zone.prefix + "/gable/" + std::to_string(k) + "/" + std::to_string(index);
          if (spots[n].second) {
            member("roof_post", key, gp_Pnt(p.X(), p.Y(), foot), gp_Pnt(p.X(), p.Y(), *head), zone.ref, zone.ref, "小屋組", 0);
          } else {
            // a stud's top cut level: under the lower of its two edges' heights
            member("stud", key, gp_Pnt(p.X(), p.Y(), foot), gp_Pnt(p.X(), p.Y(), *head - section("stud").width / 2 * pitch), zone.ref,
                   zone.ref, "小屋組", 0, std::nullopt, s.alongX ? 0.0 : M_PI / 2);
          }
          pieces.back().attributes["gable_wall"] = wallName;
        }
      }
    }
    std::map<std::string, std::pair<int, int>> byWall;
    for (std::size_t n = made0; n < pieces.size(); ++n)
      if (pieces[n].hardware.empty()) {
        auto& c = byWall[pieces[n].attributes["gable_wall"]];
        (pieces[n].role == "roof_post" ? c.first : c.second)++;
      }
    for (const auto& [wall, c] : byWall)
      gableNotes.push_back({{"wall", wall}, {"posts", c.first}, {"studs", c.second}});
  }
  void braces() {
    int k = 0;
    for (const auto& brace : inputs.value("braces", json::array())) {
      const int floor = integer(brace, "storey", 1, 1, storeys);
      const json a = brace.at("from"), b = brace.at("to");
      need(a.is_array() && b.is_array() && a.size() == 2 && b.size() == 2,
           "brace endpoints need grid index pairs");
      const int i = a[0], j = a[1], u = b[0], v = b[1];
      const Region& reach = floor == 2 ? upper : full;  // lane upperfree: a second-storey brace over an overhang
      need((reach.contains(i, j) || full.contains(i, j)) && (reach.contains(u, v) || full.contains(u, v)) &&
               (i == u || j == v) && (i != u || j != v),
           "brace must be on one grid line");
      if (floor == 2)
        need(upper.contains(i, j) && upper.contains(u, v), "Upper brace is outside second floor");
      const std::string base = floor == 1 ? "sill_top" : "second_fl",
                        top = floor == 1 && storeys == 2 ? "second_fl" : "eave_top",
                        stage = floor == 1 ? "1階軸組" : "2階軸組";
      // A brace runs between horizontal members (横架材): from the top of the member under it
      // (the sill, or the second-floor beam under the 24 mm floor board) to the bottom of the
      // member over it (the 胴差 on the outer lines or a floor beam inside, or the eave beam).
      // On the outline (every bay of it; lane lshape: an L's six sides), under the 胴差.
      const Region plan = floor == 1 ? full : upper;
      bool outer = true;
      for (int k = (i == u ? std::min(j, v) : std::min(i, u)); k < (i == u ? std::max(j, v) : std::max(i, u)); ++k) {
        const int bay = i == u ? plan.bayY(i, k) : plan.bayX(k, j);
        need(bay > 0, "brace is outside the plan (first_floor)");
        outer = outer && bay == 1;
      }
      const double bottom = floor == 1 ? height("sill_top") : supportTop("second_fl");
      const double head = top == "eave_top" ? height("eave_top") - section("eave_beam").depth
                                            : supportTop("second_fl") - section(outer ? "rim_beam" : "floor_beam").depth;
      const auto from = at(i, j, bottom), to = at(u, v, head);
      const std::string key = "brace/" + std::to_string(k++);
      // Lane bearingwall (M-5): a brace of its own section (one of roles.json brace's sections: add_bearing_wall's kind
      // 30×90 / 45×90 / 90×90) over sections.brace, and the bearing wall it belongs to (wall: the wall calculation's id).
      std::optional<geom::Section> own;
      if (brace.contains("section") && !brace.at("section").is_null()) {
        need(brace.at("section").is_string(), "brace section must be a section id such as TIMBER-45x90");
        const std::string id = brace.at("section");
        const auto& allowed = data.at("roles").at("entries").at("brace").at("sections");
        need(std::find(allowed.begin(), allowed.end(), json(id)) != allowed.end(),
             "brace section " + id + " is not one of the brace sections (roles.json brace)");
        own = construction::section(id, patch);
      }
      member("brace", key, from, to, base, top, stage, 0, own);
      if (brace.contains("wall") && brace.at("wall").is_string())
        pieces.back().attributes["bearing_wall"] = brace.at("wall").get<std::string>();
      hardware("brace_plate", key + "/foot", from, base, stage);
      hardware("brace_plate", key + "/head", to, top, stage);
    }
  }
  // Lane lshape: what an L's plan is, for the checks that take a plan as input (check_wall_quantity's floors[].plan
  // and side_areas_m2, 四分割法): its outline (grid indices, counter-clockwise from the lowest-left corner), its
  // floor area by the column axes (柱芯), its box, and the floor area in each side part (the quarters of the box at
  // both ends, across each direction, as ConstructionWall's quarterBalance() takes them). Null for a rectangle (its
  // plan is its box). The box and the parts are in the grid's coordinates (world mm when the grid is not turned).
  json planNote() const {
    if (full.rect) return nullptr;
    std::map<std::pair<int, int>, std::pair<int, int>> next;  // directed outline bays, inside on the left
    for (int i = full.x0; i <= full.x1; ++i)
      for (int j = full.y0; j <= full.y1; ++j) {
        if (i < full.x1 && full.bayX(i, j) == 1) {
          if (full.cell(i, j)) next[{i, j}] = {i + 1, j};
          else next[{i + 1, j}] = {i, j};
        }
        if (j < full.y1 && full.bayY(i, j) == 1) {
          if (full.cell(i - 1, j)) next[{i, j}] = {i, j + 1};
          else next[{i, j + 1}] = {i, j};
        }
      }
    json outline = json::array();
    const auto start = next.begin()->first;  // lowest i, then lowest j: a corner
    auto at = start;
    do {
      const auto to = next.at(at), after = next.at(to);
      const bool turns = (to.first - at.first) != (after.first - to.first) || (to.second - at.second) != (after.second - to.second);
      if (turns) outline.push_back({to.first, to.second});
      at = to;
    } while (at != start);
    // The walk ends on the start corner: put it first.
    outline.insert(outline.begin(), outline.back());
    outline.erase(outline.end() - 1);
    double area = 0;
    for (const auto& [i, j] : full.cells) area += (x(i + 1) - x(i)) * (y(j + 1) - y(j));
    const double bx0 = x(full.x0), bx1 = x(full.x1), by0 = y(full.y0), by1 = y(full.y1);
    const gp_XYZ shift = gridWorld.TranslationPart();
    const bool turned = std::abs(gridWorld.Value(1, 2)) > 1e-9 || std::abs(gridWorld.Value(2, 1)) > 1e-9;
    json sides = json::object();
    for (const std::string direction : {"X", "Y"}) {
      // X-direction walls: the side parts are the quarters at both Y ends (and the other way round).
      const bool alongX = direction == "X";
      const double lo = alongX ? by0 : bx0, hi = alongX ? by1 : bx1, quarter = (hi - lo) / 4;
      json parts = json::array();
      for (int side = 0; side < 2; ++side) {
        const double a = side == 0 ? lo : hi - quarter, b = side == 0 ? lo + quarter : hi;
        double part = 0;
        for (const auto& [i, j] : full.cells) {
          const double c0 = alongX ? y(j) : x(i), c1 = alongX ? y(j + 1) : x(i + 1);
          part += std::max(0.0, std::min(b, c1) - std::max(a, c0)) * (alongX ? x(i + 1) - x(i) : y(j + 1) - y(j));
        }
        parts.push_back(std::round(part / 1e4) / 100);
      }
      sides[direction] = parts;
    }
    json note = {{"outline", outline},
                 {"area_m2", std::round(area / 1e4) / 100},
                 {"side_areas_m2", sides},
                 {"basis", "柱芯（通り芯）で囲む範囲。側端部分は外形の箱の両端 1/4（check_wall_quantity の四分割法と同じ取り方）"}};
    note["plan"] = turned ? json(nullptr)
                          : json{{"x", {bx0 + shift.X(), bx1 + shift.X()}}, {"y", {by0 + shift.Y(), by1 + shift.Y()}}};
    return note;
  }
  void build() {
    prepareGrid();
    readOpenings();
    braceBays();  // lane gridframe
    throughColumns();
    verticals();
    floors();
    floorOpenings();
    lowFraming();  // lane refbuild3
    roofParts();
    roofBraces();     // lane roofframe (D-6)
    if (cornerBracesShortened)
      warnings.push_back("隅の火打 " + std::to_string(cornerBracesShortened) + " 本は、隅の隣の間が狭く、次の通りの横架材に当たるので短くしました（その手前まで）。"
                         "効くかどうかは設計で確かめます（要確認）。");
    rafterHangers();  // lane roofframe (D-7)
    gableFill();      // lane roofframe (D-23)
    roofSway();       // lane sway1: 小屋貫・桁行筋かい between the 小屋束 (令46条3項・平28国交告691号 第三号ホ)
    roofEdgeParts();  // lane roofparts1: 野地板・鼻隠し・けらばの腕木 (inputs.roof_parts)
    // Lane roofframe (D-21): the 下屋's 小屋組 told on its parts, so the 小屋伏図 and the 下屋伏図 are drawn apart.
    for (auto& p : pieces)
      if (p.stage == "小屋組" && std::any_of(lowerRoofPrefixes.begin(), lowerRoofPrefixes.end(),
                                              [&](const std::string& k) { return p.key.rfind(k, 0) == 0; }))
        p.attributes["roof_zone"] = "lower";
    braces();
    interiorStuds();  // lane wallframe2: once the beams over and under the walls are planned
  }
  // Lane roofparts1 (docs/lanes/roofparts1.md, その 2): the 野地板, the 鼻隠し and the けらばの腕木 of each roof the 小屋組 is made
  // for, whatever the 小屋組 is, only where inputs.roof_parts names them (ConstructionRoofParts.cpp works them out).
  struct FramedRoof {
    const construction::RoofFit* fit;
    bool nobori, lower;
  };
  std::vector<FramedRoof> framedRoofs;
  json roofPartNotes = json::array();
  std::optional<construction::RoofPartsChoice> roofPartsRead;
  const construction::RoofPartsChoice& roofPartsChoice() {
    if (!roofPartsRead) roofPartsRead = construction::roofPartsChoice(inputs);
    return *roofPartsRead;
  }
  void roofEdgeParts() {
    if (!roofPartsChoice().any()) return;
    if (framedRoofs.empty())
      warnings.push_back("野地板・鼻隠し・けらばの腕木（roof_parts）は、屋根の物に合わせて作ります。屋根がまだ無いか、「屋根に合わせる」を切ってある（roof_fit: off）ので、"
                         "作っていません。屋根を描いてから、架構を作り直します。");
    for (const auto& [fit, nobori, lower] : framedRoofs) {
      construction::RoofPartsIn in;
      in.choice = roofPartsChoice();
      in.nobori = nobori;
      in.prefix = "roof/fit/" + fit->id;
      in.rafterDepth = nobori ? 0 : section("rafter").depth;
      if (const auto spec = Modeler::roofSpecIn(modeler.document(), fit->id)) in.roofThickness = spec->thickness;
      if (const auto* o = modeler.document().find(fit->id))
        if (const auto usage = Modeler::layerUsage(modeler.document(), *o))
          for (const auto& layer : usage->layers) in.layers.emplace_back(layer.name, layer.thickness);
      if (in.choice.vergeArms) {
        in.armSection = construction::section(in.choice.vergeArms->section, patch);
        need(in.armSection.kind == geom::Section::Kind::Rectangle, "roof_parts.verge_arms.section must be a TIMBER section");
      }
      in.stock = stock;
      in.wallHalf = upperWallHalf();
      in.wallHalf += sheetsOut();  // lane houses7
      if (lower) in.onUpperWall = [this](const gp_Pnt& a, const gp_Pnt& b) { return alongUpperSide(a, b); };
      std::vector<construction::RoofTimber> timbers;
      std::vector<std::size_t> of;
      for (std::size_t n = 0; n < pieces.size(); ++n) {
        const Piece& p = pieces[n];
        if (!p.hardware.empty() || p.role.empty()) continue;
        timbers.push_back({p.key, p.role, p.from, p.to, p.section, p.anchorUp, p.roll, p.cuts, p.attributes, false});
        of.push_back(n);
      }
      const auto made = construction::roofPartsOver(*fit, in, timbers);
      for (std::size_t n = 0; n < timbers.size(); ++n) {
        if (!timbers[n].changed) continue;
        Piece& p = pieces[of[n]];
        p.from = timbers[n].from, p.to = timbers[n].to, p.cuts = timbers[n].cuts, p.attributes = timbers[n].attributes;
      }
      const std::string ref = lower ? "second_fl" : "eave_top";
      for (const auto& part : made.parts) {
        member(part.role, part.key, part.from, part.to, ref, ref, "小屋組", part.anchorUp, part.section, part.roll);
        for (const auto& [key, value] : part.attributes) pieces.back().attributes[key] = value;
        pieces.back().cuts = part.cuts;
      }
      roofPartNotes.push_back(made.note);
      for (const auto& w : made.warnings) warnings.push_back(w);
    }
  }
  // Lane wallframe2 (docs/lanes/wallframe2.md): the studs (間柱) of the interior walls, inputs.interior_studs:
  // [{storey, from: [i, j], to: [u, v]}] (generate_frame {from_walls} writes the interior walls' runs). As on the outline
  // (verticals()): one stud in the middle of each grid bay of the run, cut round the openings (stud()), the openings'
  // uprights taking the studs near them later (openingFraming(): one upright each side, docs/452 の補足). A stud stands
  // on what is under the wall - on the first storey a sill (an interior sill: interior_sills), on the second a
  // second-floor beam - and reaches the underside of the lowest level beam over it. A bay with nothing under it gets no
  // stud (told); one with no beam over it stops at the storey's usual head height (told: 要確認). The stud's spacing
  // (one per bay) is the generator's as on the outline (慣行, not a law value).
  json interiorStudNotes = json::object();
  void interiorStuds() {
    const auto& list = inputs.value("interior_studs", json::array());
    if (list.empty()) return;
    need(list.is_array(), "interior_studs must be a list of {storey, from, to}");
    const std::set<std::string> overRoles = {"rim_beam", "floor_beam", "eave_beam", "roof_beam"};
    int made = 0;
    json runs = json::array(), noBase = json::array(), noHead = json::array();
    for (const auto& s : list) {
      need(s.is_object() && s.contains("from") && s.contains("to"), "interior_studs entries need storey, from and to");
      const int floor = integer(s, "storey", 1, 1, storeys);
      const json from = s.at("from"), to = s.at("to");
      need(from.is_array() && to.is_array() && from.size() == 2 && to.size() == 2 && from[0].is_number_integer() &&
               from[1].is_number_integer() && to[0].is_number_integer() && to[1].is_number_integer(),
           "interior_studs need grid index pairs from:[i,j], to:[i,j]");
      int i = from[0], j = from[1], u = to[0], v = to[1];
      const Region& reach = floor == 2 ? upper : full;  // lane upperfree: over an overhang too
      need((reach.contains(i, j) || full.contains(i, j)) && (reach.contains(u, v) || full.contains(u, v)) &&
               (i == u || j == v) && (i != u || j != v),
           "An interior stud run must lie on one grid line inside the frame");
      const bool alongX = j == v;
      if (alongX && i > u) std::swap(i, u);
      if (!alongX && j > v) std::swap(j, v);
      const Region area = floor == 1 ? full : upper;
      const std::string base = floor == 1 ? "sill_top" : "second_fl",
                        top = floor == 1 && storeys == 2 ? "second_fl" : "eave_top";
      const double usualHead = supportTop(top) - section(top == "second_fl" ? "floor_beam" : "eave_beam").depth;
      json note = {{"storey", floor}, {"from", pointName(i, j)}, {"to", pointName(u, v)}, {"studs", json::array()}};
      for (int k = alongX ? i : j; k < (alongX ? u : v); ++k) {
        // the outline's bays have their studs (verticals())
        if ((alongX ? area.bayX(k, j) : area.bayY(i, k)) != 2) continue;
        const gp_Pnt mid = alongX ? gp_Pnt((x(k) + x(k + 1)) / 2, y(j), 0) : gp_Pnt(x(i), (y(k) + y(k + 1)) / 2, 0);
        const std::string where = alongX ? pointName(k, j) + "〜" + pointName(k + 1, j) : pointName(i, k) + "〜" + pointName(i, k + 1);
        // what it stands on
        std::optional<double> foot;
        for (const auto& p : pieces) {
          if (!p.hardware.empty() || std::abs(p.from.Z() - p.to.Z()) > 1e-6 || !onSegment(p, mid)) continue;
          if (floor == 1 ? p.role == "sill" : (p.stage == "2階床組" && (p.role == "floor_beam" || p.role == "rim_beam")))
            foot = floor == 1 ? height("sill_top") : std::max(foot.value_or(-1e300), p.from.Z());
        }
        if (!foot) {
          noBase.push_back({{"storey", floor}, {"bay", where}});
          continue;
        }
        // what is over it
        std::optional<double> head;
        for (const auto& p : pieces) {
          if (!p.hardware.empty() || !overRoles.count(p.role) || std::abs(p.from.Z() - p.to.Z()) > 1e-6 || !onSegment(p, mid))
            continue;
          const double underside = p.from.Z() - p.section.depth;
          if (underside > *foot + 300 && (!head || underside < *head)) head = underside;
        }
        if (!head) noHead.push_back({{"storey", floor}, {"bay", where}});
        const double h = head.value_or(usualHead);
        if (h <= *foot + 300) continue;
        // a column or a stud standing there already
        const bool taken = std::any_of(pieces.begin(), pieces.end(), [&](const Piece& p) {
          if (!p.hardware.empty() || (p.role != "column" && p.role != "through_column" && p.role != "stud")) return false;
          if (std::abs(p.from.X() - p.to.X()) > 1e-6 || std::abs(p.from.Y() - p.to.Y()) > 1e-6) return false;
          const double d = alongX ? std::abs(p.from.X() - mid.X()) + 1e3 * std::abs(p.from.Y() - mid.Y())
                                  : std::abs(p.from.Y() - mid.Y()) + 1e3 * std::abs(p.from.X() - mid.X());
          const double low = std::min(p.from.Z(), p.to.Z()), high = std::max(p.from.Z(), p.to.Z());
          return d < (p.section.width + section("stud").width) / 2 && low < h - 1 && high > *foot + 1;
        });
        if (taken) continue;
        const std::string key = "stud/" + std::to_string(floor) + "/inner/" + (alongX ? "x/" : "y/") +
                                std::to_string(alongX ? k : i) + "/" + std::to_string(alongX ? j : k);
        const auto before = pieces.size();
        gp_Pnt at = mid;
        at.SetZ(*foot);
        stud(at, floor, base, top, *foot, h, key, alongX ? 0.0 : M_PI / 2);
        made += static_cast<int>(pieces.size() - before);
        // lane gui2 (docs/453 §2.3): the stud with no 横架材 over it, by its key (the frame's member_notes)
        if (!head && pieces.size() > before) noHead.back()["key"] = key;
        note["studs"].push_back(key);
      }
      runs.push_back(note);
    }
    if (!noBase.empty())
      warnings.push_back("内部の壁の " + std::to_string(noBase.size()) + " 区間は、下に" +
                         "土台・2階の床梁が無いので間柱を立てていません（1 階は interior_sills で土台を入れると立ちます）。");
    if (!noHead.empty())
      warnings.push_back("要確認：内部の壁の " + std::to_string(noHead.size()) +
                         " 区間は、間柱の頭に横架材がありません（階の上の横架材の高さで止めました。頭つなぎ・梁を設計で確かめます）。");
    interiorStudNotes = {{"runs", runs}, {"made", made}, {"no_base", noBase}, {"no_head", noHead}};
  }
  // A1-15: joint marks placed from the supports, once every member is planned (docs/research/
  // joint_positions_jhf_spec.md, 木造住宅工事仕様書 2025年版; not law):
  // - "support" (垂木・根太): over a support, at its centre line (5.9.4 根太: 受け材の心で突付け継ぎ). The
  //   supports are the horizontal members the member crosses in plan with its underside on their top.
  //   Rafters are staggered (5.6.6: 乱に配置): a rafter's first joint is the farthest support that is not
  //   where the rafter before it (in the generation order, side by side) has its first joint.
  // - "past_support" (大引・2階床梁・小屋梁・母屋・棟木): beam_joint_offset_mm (default 150) past a post,
  //   column or member under it (5.9.1 大引: 床束心から 150 mm 内外; 5.9.5 2階床ばり: 受け材心から 150 mm
  //   内外; 5.6.2 小屋ばり・5.6.4 母屋: 柱・束から持ち出す, no number: the same 150), never on a support.
  // Like the sills (docs/362), from the start each joint is the farthest such place within one stock
  // length; with none, the joint is at the stock length and the result warns.
  std::string jointMode(const std::string& role) const {
    const auto& entries = data.at("roles").at("entries");
    return entries.contains(role) ? entries.at(role).value("joint_at", std::string("stock")) : "stock";
  }
  static double cross2(double ax, double ay, double bx, double by) { return ax * by - ay * bx; }
  // The supports of a member (supportJoints()), as distances from its start, inside it (its ends left out), sorted,
  // one place once: the horizontal members it crosses in plan with its underside on their top (past_support: on
  // their top; support: within half the widest support's rise on a slope), and (past_support) the posts, columns
  // and studs-like uprights standing under it or passing by it (a through column).
  // A floor post that is only a hardware mark (STEEL-POST-UNSELECTED, a point at mid height) is under a first-floor
  // girder (大引) only: lane struct3 found it taken for a support of the second-floor beams and roof beams over it
  // (any mark lower than their underside on their line), so they were joined "past" a 床束 two storeys down.
  std::vector<double> supportStations(const Piece& m) const {
    static const std::set<std::string> beams = {"sill",      "floor_girder", "floor_beam", "rim_beam",
                                                "eave_beam", "roof_beam",    "purlin",     "ridge"};
    static const std::set<std::string> posts = {"column", "through_column", "roof_post", "floor_post"};
    std::vector<double> at;
    const bool past = jointMode(m.role) == "past_support";
    const double length = m.from.Distance(m.to);
    const double rx = m.to.X() - m.from.X(), ry = m.to.Y() - m.from.Y(), run = std::hypot(rx, ry);
    if (run < 1e-6) return at;
    double widest = 0;
    for (const auto& p : pieces)
      if (p.hardware.empty() && beams.count(p.role) && std::abs(p.from.Z() - p.to.Z()) < 1e-6)
        widest = std::max(widest, p.section.width);
    const double slope = std::abs(m.to.Z() - m.from.Z()) / run;
    // The member axis is its top edge (anchor up): its underside at t, measured plumb.
    const auto underside = [&](double t) {
      return m.from.Z() + t * (m.to.Z() - m.from.Z()) - m.section.depth * std::sqrt(1 + slope * slope);
    };
    for (const auto& s : pieces) {
      if (!s.hardware.empty() || !beams.count(s.role) || std::abs(s.from.Z() - s.to.Z()) >= 1e-6) continue;
      const double qx = s.to.X() - s.from.X(), qy = s.to.Y() - s.from.Y(), span = std::hypot(qx, qy);
      const double denom = cross2(rx, ry, qx, qy);
      if (span < 1e-6 || std::abs(denom) < 1e-9 * run * span) continue;  // parallel
      const double wx = s.from.X() - m.from.X(), wy = s.from.Y() - m.from.Y();
      const double t = cross2(wx, wy, qx, qy) / denom, v = cross2(wx, wy, rx, ry) / denom;
      if (v < -1 / span || v > 1 + 1 / span || t * length <= 1e-6 || t * length >= length - 1e-6) continue;
      const double gap = underside(t) - s.from.Z();
      // Lane roofdraw: a 隅木 / 谷木 has its top with the rafters' and hangs below their line: seated in its support.
      const double seated = m.role == "hip_rafter" || m.role == "valley_rafter" ? m.section.depth * std::sqrt(1 + slope * slope) : 1;
      if (gap < -seated || gap > (past ? 1 : slope * widest / 2 + 1)) continue;
      at.push_back(t * length);
    }
    if (past)
      for (const auto& s : pieces) {
        if (!posts.count(s.role) || !(s.hardware.empty() || s.hardware == "floor_post")) continue;
        if (!s.hardware.empty() && m.role != "floor_girder") continue;  // a 床束 mark: under a 大引 only
        const double wx = s.from.X() - m.from.X(), wy = s.from.Y() - m.from.Y();
        if (std::abs(cross2(rx, ry, wx, wy)) / run > 1) continue;  // not on the member's line
        const double t = (wx * rx + wy * ry) / (run * run);
        if (t * length <= 1e-6 || t * length >= length - 1e-6) continue;
        const double bottom = underside(t), low = std::min(s.from.Z(), s.to.Z()),
                     high = std::max(s.from.Z(), s.to.Z());
        // Standing under it (its top at the underside) or passing by it (a through column).
        if (s.hardware.empty() ? (high >= bottom - 1 && low <= bottom + 1) : high < bottom) at.push_back(t * length);
      }
    std::sort(at.begin(), at.end());
    // One place once: two members meeting over the line (beams cut per bay) are one support.
    at.erase(std::unique(at.begin(), at.end(), [](double x, double y) { return y - x < 1; }), at.end());
    return at;
  }
  // Lane frameends1: is this end of a level member held - by a post under it or passing by it, or by a beam or a 隅木 / 谷木 it
  // meets or lies on (one lying on the member's top holds nothing)?
  bool endHeld(const Piece& m, bool start) const {
    static const std::set<std::string> beams = {"sill",   "floor_girder", "floor_beam", "rim_beam",   "eave_beam",
                                                "roof_beam", "purlin",    "ridge",      "hip_rafter", "valley_rafter"};
    static const std::set<std::string> posts = {"column", "through_column", "roof_post"};
    const gp_Pnt& end = start ? m.from : m.to;
    const double rx = m.to.X() - m.from.X(), ry = m.to.Y() - m.from.Y(), run = std::hypot(rx, ry);
    const double top = end.Z(), bottom = top - m.section.depth;
    for (const auto& s : pieces) {
      if (!s.hardware.empty() || s.key == m.key) continue;
      const double low = std::min(s.from.Z(), s.to.Z()), high = std::max(s.from.Z(), s.to.Z());
      if (posts.count(s.role)) {
        if (std::hypot(s.from.X() - end.X(), s.from.Y() - end.Y()) <= (s.section.width + m.section.width) / 2 && high >= bottom - 1 && low <= bottom + 1) return true;
        continue;
      }
      if (!beams.count(s.role)) continue;
      const double qx = s.to.X() - s.from.X(), qy = s.to.Y() - s.from.Y(), span = std::hypot(qx, qy);
      if (span < 1 || std::abs(cross2(rx, ry, qx, qy)) < 0.1 * run * span) continue;  // along it
      const double wx = end.X() - s.from.X(), wy = end.Y() - s.from.Y(), along = (wx * qx + wy * qy) / (span * span);
      const double near = (s.section.width + m.section.width) / 2;
      if (std::abs(cross2(qx, qy, wx, wy)) / span > near || along < -near / span || along > 1 + near / span) continue;
      const double over = s.from.Z() + std::clamp(along, 0.0, 1.0) * (s.to.Z() - s.from.Z());
      if (over >= bottom - 1 && over - s.section.depth < top - 1) return true;
    }
    return false;
  }
  void supportJoints() {
    static const std::set<std::string> beams = {"sill",      "floor_girder", "floor_beam", "rim_beam",
                                                "eave_beam", "roof_beam",    "purlin",     "ridge"};
    static const std::set<std::string> posts = {"column", "through_column", "roof_post", "floor_post"};
    const double offset = jointOffset();
    std::vector<std::size_t> uprights, members;
    for (std::size_t n = 0; n < pieces.size(); ++n) {
      const auto& p = pieces[n];
      if (posts.count(p.role) && (p.hardware.empty() || p.hardware == "floor_post")) uprights.push_back(n);
      if (!p.hardware.empty()) continue;
      if (jointMode(p.role) != "stock" && spliced(p.role) && p.from.Distance(p.to) > stockOf(p.role) + 1e-6)
        members.push_back(n);
    }
    const auto cross = cross2;
    std::map<std::string, int> between, inLoadedBay, shortLeft;  // shortLeft: lane housefix1
    std::vector<long> longCantilevers;  // lane houses2: the lengths of the 跳ね出し梁's timbers longer than the stock
    std::map<std::string, double> previous;  // stagger series -> the last rafter's first joint
    for (const auto n : members) {
      const Piece m = pieces[n];  // a copy: hardware() grows the pieces
      const bool past = jointMode(m.role) == "past_support";
      const double length = m.from.Distance(m.to), pieceStock = stockOf(m.role);
      const double rx = m.to.X() - m.from.X(), ry = m.to.Y() - m.from.Y(), run = std::hypot(rx, ry);
      if (run < 1e-6) continue;
      const double slope = std::abs(m.to.Z() - m.from.Z()) / run;
      const auto underside = [&](double t) {
        return m.from.Z() + t * (m.to.Z() - m.from.Z()) - m.section.depth * std::sqrt(1 + slope * slope);
      };
      const std::vector<double> at = supportStations(m);  // supports, as distances from the start
      std::vector<double> places;  // where a joint may go
      // Lane examplefix2 (例題H DS04: 40 mm from the post beside a window of the storey over it): the posts standing on the member,
      // and how far a joint keeps from the middle of each (SiteFit.h kJointFromPostMm from its face).
      std::vector<std::pair<double, double>> onTop;
      std::vector<double> crowded;
      if (past && std::abs(m.from.Z() - m.to.Z()) < 1e-6)
        for (const auto k : uprights) {
          const auto& s = pieces[k];
          if (!s.hardware.empty() || (s.role != "column" && s.role != "through_column")) continue;
          const double foot = std::min(s.from.Z(), s.to.Z());
          if (foot < m.from.Z() - 5 || foot > m.from.Z() + doc::kPostOverBeamMm) continue;
          const double wx = s.from.X() - m.from.X(), wy = s.from.Y() - m.from.Y();
          if (std::abs(cross(rx, ry, wx, wy)) / run <= m.section.width / 2) onTop.push_back({(wx * rx + wy * ry) / run, s.section.width / 2 + doc::kJointFromPostMm});
        }
      const auto underPost = [&](double place) {
        return std::any_of(onTop.begin(), onTop.end(), [&](const auto& p) { return std::abs(p.first - place) < p.second - 1e-6; });
      };
      for (const double a : at) {
        double place = past ? a + offset : a;
        if (past && underPost(place)) {  // the other side of the support, when that is free
          const double back = a - offset;
          if (back <= 1e-6 || underPost(back) || std::any_of(at.begin(), at.end(), [&](double b) { return std::abs(b - back) < std::max(offset / 2, 1.0); })) {
            if (place < length - 1e-6) crowded.push_back(place);
            continue;
          }
          place = back;
        }
        if (place >= length - 1e-6) continue;
        if (past && std::any_of(at.begin(), at.end(), [&](double b) {
              return std::abs(b - place) < std::max(offset / 2, 1.0);
            }))
          continue;  // would land on another support
        places.push_back(place);
      }
      std::sort(places.begin(), places.end());
      // Lane frameends1: nor in the bay next to a part past the last support (a verge): the piece there would be held at one place,
      // and its tip would lift the joint. The bay goes to the next support at least as far in as the part is out (600 or more).
      std::vector<double> atRoots;
      double firstHeldAt = 0, lastHeldAt = length;
      if (past && vergeBeamsHow() == "through" && at.size() > 1 && (m.role == "eave_beam" || m.role == "purlin" || m.role == "ridge")) {
        // (the stations leave a member's ends out: an end on a post, or at a beam or a 隅木 it meets, is no part past the wall)
        const bool outAtStart = at.front() >= 100 && !endHeld(m, true), outAtEnd = length - at.back() >= 100 && !endHeld(m, false);
        double low = -1, high = length + 1;
        if (outAtStart)
          for (const double a : at)
            if (a - at.front() >= std::max(600.0, at.front()) - 1) { low = a; break; }
        if (outAtEnd)
          for (auto a = at.rbegin(); a != at.rend(); ++a)
            if (at.back() - *a >= std::max(600.0, length - at.back()) - 1) { high = *a; break; }
        std::vector<double> clear;
        for (const double p : places)
          if (p >= low && p <= high) clear.push_back(p);
          else if (p > at.front() && p < at.back()) atRoots.push_back(p);  // (never on the part past the last support)
        places = std::move(clear);
        if (outAtStart) firstHeldAt = at.front();
        if (outAtEnd) lastHeldAt = at.back();
      }
      // Lane rim-eave-runs: roles.json "joint_avoid_loaded_bays" (胴差・桁; 木造住宅工事仕様書 5.1.6・5.1.7:
      // 梁・筋かいを受ける柱の間を避け): no joint in a bay (between two columns on the member's line) that has a
      // brace under or on the member, or where a beam frames into it between the columns (a beam on a column
      // is that column's; the joint past it is as the spec sets). With no other place within a stock length,
      // a joint in such a bay is kept and the result warns.
      std::vector<double> loadedPlaces;
      if (past && avoidsLoadedBays(m.role)) {
        std::vector<double> columns;  // stations of the columns under or passing the member, ends included
        for (const auto k : uprights) {
          const auto& s = pieces[k];
          if (!s.hardware.empty() || (s.role != "column" && s.role != "through_column")) continue;
          const double wx = s.from.X() - m.from.X(), wy = s.from.Y() - m.from.Y();
          if (std::abs(cross(rx, ry, wx, wy)) / run > 1) continue;
          const double t = (wx * rx + wy * ry) / (run * run);
          if (t * length < -1 || t * length > length + 1) continue;
          const double bottom = underside(std::clamp(t, 0.0, 1.0));
          const double low = std::min(s.from.Z(), s.to.Z()), high = std::max(s.from.Z(), s.to.Z());
          if (high >= bottom - 1 && low <= bottom + 1) columns.push_back(t * length);
        }
        std::sort(columns.begin(), columns.end());
        const double top = m.from.Z(), bottomZ = underside(0), half = std::max(m.section.width / 2, 1.0);
        std::vector<double> loads;  // stations of a brace's middle or a beam framing in
        for (const auto& s : pieces) {
          if (!s.hardware.empty()) continue;
          const auto station = [&](const gp_Pnt& p) { return ((p.X() - m.from.X()) * rx + (p.Y() - m.from.Y()) * ry) / run; };
          const auto onLine = [&](const gp_Pnt& p) {
            return std::abs(cross(rx, ry, p.X() - m.from.X(), p.Y() - m.from.Y())) / run <= 1;
          };
          if (s.role == "brace") {
            if (!avoidsBracedBays(m.role)) continue;  // lane struct3: 5.1.7 軒げた names the beams only
            const double high = std::max(s.from.Z(), s.to.Z()), low = std::min(s.from.Z(), s.to.Z());
            if (onLine(s.from) && onLine(s.to) && (std::abs(high - bottomZ) <= 1 || std::abs(low - top) <= 1))
              loads.push_back((station(s.from) + station(s.to)) / 2);
          } else if (beams.count(s.role) && std::abs(s.from.Z() - s.to.Z()) < 1e-6 &&
                     std::abs(s.from.Z() - top) < m.section.depth) {
            const double sx = s.to.X() - s.from.X(), sy = s.to.Y() - s.from.Y();
            if (std::abs(cross(rx, ry, sx, sy)) < 1e-9 * run * std::hypot(sx, sy) + 1e-12) continue;  // parallel
            for (const gp_Pnt& end : {s.from, s.to})
              if (onLine(end)) {
                const double at = station(end);
                if (at > 0 && at < length &&
                    std::none_of(columns.begin(), columns.end(), [&](double c) { return std::abs(c - at) <= half; }))
                  loads.push_back(at);
              }
          }
        }
        const auto loaded = [&](double place) {
          const auto next = std::upper_bound(columns.begin(), columns.end(), place);
          const double lo = next == columns.begin() ? -1e300 : *std::prev(next);
          const double hi = next == columns.end() ? 1e300 : *next;
          return std::any_of(loads.begin(), loads.end(), [&](double l) { return l > lo && l < hi; });
        };
        std::vector<double> clear;
        for (const double p : places) (loaded(p) ? loadedPlaces : clear).push_back(p);
        places = std::move(clear);
      }
      // Lane houses2 (例題K, two readers): a 跳ね出し梁 is not joined on its part out past its last column (150 past the wall's
      // column was 150 out over nothing): its joints only between columns, else the next such place further than the stock
      // length (a longer timber, told); with none, one timber end to end (told).
      const auto reaches = m.attributes.find("overhang");
      const bool cantilever = past && ((reaches != m.attributes.end() && reaches->second == "cantilever") || m.attributes.count("cantilever_run"));
      if (cantilever) {
        std::vector<double> held;  // the columns under or passing it, its ends' too
        for (const auto k : uprights) {
          const auto& s = pieces[k];
          if (!s.hardware.empty() || (s.role != "column" && s.role != "through_column")) continue;
          const double wx = s.from.X() - m.from.X(), wy = s.from.Y() - m.from.Y();
          if (std::abs(cross(rx, ry, wx, wy)) / run > 1) continue;
          const double bottom = underside(0);
          if (std::max(s.from.Z(), s.to.Z()) < bottom - 150 || std::min(s.from.Z(), s.to.Z()) > bottom + 1) continue;
          held.push_back((wx * rx + wy * ry) / (run * run) * length);
        }
        // Lane examplefix1 (例題E, X9): an end framed into a 胴差 or 大梁 over a window has no column under it and is no part
        // run out: held there too (taken as one, the whole far bay was "out past the last column" and the 8.2 m beam unjoined).
        for (const bool start : {true, false}) {
          const gp_Pnt& end = start ? m.from : m.to;
          for (const auto& s : pieces) {
            if (!s.hardware.empty() || (s.role != "rim_beam" && s.role != "floor_beam" && s.role != "eave_beam") || s.key == m.key ||
                s.attributes.count("overhang") || std::abs(s.from.Z() - s.to.Z()) > 1e-6 || std::abs(s.from.Z() - m.from.Z()) > 1 || !onSegment(s, end))
              continue;
            const double sx = s.to.X() - s.from.X(), sy = s.to.Y() - s.from.Y();
            if (std::abs(cross(rx, ry, sx, sy)) < 1e-6 * run * std::hypot(sx, sy)) continue;  // going on along the same line
            held.push_back(start ? 0 : length);
            break;
          }
        }
        // nor on its run back into the house (twice the reach, the generator's own 引き込み): just inside the wall's column is
        // where it bends the most.
        const auto out = [&](double place) {
          if (held.empty()) return true;
          const double firstHeld = std::max(0.0, *std::min_element(held.begin(), held.end())),
                       lastHeld = std::min(length, *std::max_element(held.begin(), held.end()));
          return place < firstHeld * 3 + 1 || place > length - (length - lastHeld) * 3 - 1;
        };
        places.erase(std::remove_if(places.begin(), places.end(), out), places.end());
        loadedPlaces.erase(std::remove_if(loadedPlaces.begin(), loadedPlaces.end(), out), loadedPlaces.end());
      }
      const gp_Vec axis(m.from, m.to);
      bool first = true;
      std::vector<double> joints;  // lane housefix1: chosen first, then marked
      int betweenHere = 0, loadedHere = 0, rootsHere = 0;
      const auto previousFirst = previous.find(m.stagger);
      const std::optional<double> beside = !m.stagger.empty() && previousFirst != previous.end() ? std::optional<double>(previousFirst->second) : std::nullopt;
      for (double start = 0; length - start > pieceStock + 1e-6;) {
        std::vector<double> reach;
        for (const double a : places)
          if (a > start + 1e-6 && a <= start + pieceStock + 1e-6) reach.push_back(a);
        if (reach.empty())  // lane frameends1: the spec's rule (no joint in a loaded bay) comes before this one
          for (const double a : atRoots)
            if (a > start + 1e-6 && a <= start + pieceStock + 1e-6) reach.push_back(a);
        if (!reach.empty() && std::find(atRoots.begin(), atRoots.end(), reach.back()) != atRoots.end()) ++rootsHere;
        if (reach.empty())
          for (const double a : loadedPlaces)
            if (a > start + 1e-6 && a <= start + pieceStock + 1e-6) reach.push_back(a);
        if (reach.empty() && !cantilever)  // lane examplefix2: under a post only when there is nowhere else (the drawings say it)
          for (const double a : crowded)
            if (a > start + 1e-6 && a <= start + pieceStock + 1e-6) reach.push_back(a);
        if (!reach.empty() && std::find(loadedPlaces.begin(), loadedPlaces.end(), reach.back()) != loadedPlaces.end())
          ++loadedHere;
        double joint;
        if (reach.empty() && cantilever) {
          std::optional<double> next;
          for (const auto* list : {&places, &loadedPlaces})
            for (const double a : *list)
              if (a > start + pieceStock && (!next || a < *next)) next = a;
          longCantilevers.push_back(std::lround((next ? *next : length) - start));
          if (!next) break;
          joint = *next;
        } else if (reach.empty()) {
          joint = start + pieceStock;
          // Lane housefix1: nothing to go by here: back, so that what is left is not short.
          if (length - joint < shortestPiece() - 1e-6 && pieceStock > 2 * shortestPiece()) joint = length - shortestPiece();
          if (const double inner = lastHeldAt - shortestPiece(); lastHeldAt < length && joint > inner && inner > start + shortestPiece() && inner > firstHeldAt && length - inner <= pieceStock)
            joint = inner;  // lane frameends1: not out past the wall, nor beside it
          ++betweenHere;
        } else {
          joint = reach.back();
          if (first && beside)
            for (auto it = reach.rbegin(); it != reach.rend(); ++it)
              if (std::abs(*it - *beside) > 1) {
                joint = *it;
                break;
              }
        }
        first = false;
        joints.push_back(joint);
        start = joint;
      }
      // Lane housefix1 (houses2 §6 の 12): with a short piece left, the joints chosen again among the same places (the unloaded
      // bays' first), in the same number of pieces or fewer. A 跳ね出し梁 with a timber over the stock stays as it is.
      if (shortPiece(0, length, joints)) {
        std::vector<double> all = places;
        all.insert(all.end(), loadedPlaces.begin(), loadedPlaces.end());
        std::vector<double> even;
        bool unloaded = true;
        for (const bool clearOnly : {true, false})
          for (std::size_t count = static_cast<std::size_t>(std::ceil(length / pieceStock - 1e-9)); even.empty() && count <= joints.size() + 1; ++count) {
            even = evenJoints(0, length, clearOnly ? places : all, pieceStock, count, beside);
            unloaded = clearOnly;
          }
        const auto least = [&](const std::vector<double>& js) {
          double start = 0, v = length;
          for (const double j : js) v = std::min(v, j - start), start = j;
          return std::min(v, length - start);
        };
        // (into a loaded bay only when the first choice had one there too: the spec's rule comes before the length)
        if (!even.empty() && least(even) > least(joints) + 1 && (unloaded || loadedHere > 0)) {
          joints = std::move(even);
          betweenHere = rootsHere = 0;
          loadedHere = 0;
          for (const double j : joints) loadedHere += std::find(loadedPlaces.begin(), loadedPlaces.end(), j) != loadedPlaces.end();
        }
        if (shortPiece(0, length, joints)) ++shortLeft[m.role];
      }
      jointsAtRoots += rootsHere;
      if (betweenHere > 0) between[m.role] += betweenHere;
      if (loadedHere > 0) inLoadedBay[m.role] += loadedHere;
      if (!m.stagger.empty() && !joints.empty()) previous[m.stagger] = joints.front();
      for (const double joint : joints)
        hardwareOn("joint", m.key + "/joint/" + keyNumber(joint), m.from.Translated(axis * (joint / length)),
                   m.startLevel, m.stage);
    }
    // Lane housefix1: a 小屋束 shorter than it is wide (例題K の下屋 32 mm) is no post: told, so it is looked at (飼木, or the 母屋 or
    // the beam at another height).
    {
      int low = 0;
      double least = 1e300;
      for (const auto& p : pieces)
        if (p.hardware.empty() && p.role == "roof_post" && p.from.Distance(p.to) < p.section.width - 1e-6)
          ++low, least = std::min(least, p.from.Distance(p.to));
      if (low > 0)
        warnings.push_back("要確認：小屋束 " + std::to_string(low) + " 本は、束の幅より短く（最小 " + std::to_string(std::lround(least)) +
                           " mm）、束として作れません。飼木（かいぎ）で受けるか、母屋・梁の高さを変えるかを決めます。");
      // and a 土台 left beside an entrance door (例題I 36 mm)
      low = 0, least = 1e300;
      for (const auto& p : pieces)
        if (p.hardware.empty() && p.role == "sill" && p.from.Distance(p.to) < p.section.width - 1e-6)
          ++low, least = std::min(least, p.from.Distance(p.to));
      if (low > 0)
        warnings.push_back("要確認：土台 " + std::to_string(low) + " 本は、土台の幅より短く（最小 " + std::to_string(std::lround(least)) +
                           " mm）、1 本の材として作れません。玄関などの開口の位置か幅を見直すか、柱の下の納まりを決めます。");
    }
    for (const auto& [role, count] : shortLeft)
      warnings.push_back("要確認：" + data.at("roles").at("entries").at(role).at("name").get<std::string>() + " " + std::to_string(count) + " 本に、" +
                         keyNumber(shortestPiece()) + " mm より短い材が残ります（支えの位置と定尺の中で、ほかに継ぐ所がありません）。継ぐ位置か材の長さを決めます。");
    if (!longCantilevers.empty()) {
      std::string lengths;
      for (const long l : longCantilevers) lengths += (lengths.empty() ? "" : "・") + std::to_string(l);
      warnings.push_back("要確認：跳ね出し梁は、跳ね出しの部分と、家の中への引き込み（跳ね出しの 2 倍）の中では継ぎません。定尺（" + std::to_string(std::lround(stock)) +
                         " mm）より長い材（" + lengths + " mm）を使います。手に入る長さを確かめます。"
                         "短くするなら、バルコニーに受け柱を立てる（AI は change_balcony の posts）か、定尺（stock_length）を長くして作り直します。");
    }
    for (const auto& [role, count] : between)
      warnings.push_back(data.at("roles").at("entries").at(role).at("name").get<std::string>() + "の継手 " +
                         std::to_string(count) +
                         " か所：定尺の長さの中に継ぐ所（支えの上、または支えから持ち出した所）が無いため、"
                         "定尺の所に継手の印を置きました。");
    if (jointsAtRoots > 0)
      warnings.push_back("要確認：桁・母屋・棟木の継手 " + std::to_string(jointsAtRoots) +
                         " か所は、けらばへ持ち出す部分のすぐ内側の柱間にあります（定尺の中に、ほかに継ぐ所がありません）。材の長さ（stock_length）か、柱の位置を見直します。");
    for (const auto& [role, count] : inLoadedBay)
      warnings.push_back(data.at("roles").at("entries").at(role).at("name").get<std::string>() + "の継手 " +
                         std::to_string(count) +
                         " か所：定尺の長さの中に、筋かい・梁を受ける柱の間を避けて継ぐ所が無いため、その柱の間で"
                         "柱から持ち出した所に継手の印を置きました（木造住宅工事仕様書 5.1.6・5.1.7）。");
  }
  // Lane rim-eave-runs: roles.json "joint_avoid_loaded_bays" (胴差・桁).
  bool avoidsLoadedBays(const std::string& role) const {
    const auto& entries = data.at("roles").at("entries");
    return entries.contains(role) && entries.at(role).value("joint_avoid_loaded_bays", false);
  }
  // Lane struct3: of the loaded bays, the braced ones too (roles.json "joint_avoid_braced_bays", default true with
  // joint_avoid_loaded_bays). 木造住宅工事仕様書（2025年版）5.1.6 胴差 names 梁・筋かい; 5.1.7 軒げた (and 5.1.8
  // 間仕切りげた, the same) names 梁 only, so eave_beam has it false.
  bool avoidsBracedBays(const std::string& role) const {
    const auto& entries = data.at("roles").at("entries");
    return avoidsLoadedBays(role) && entries.at(role).value("joint_avoid_braced_bays", true);
  }
  double jointOffset() const {
    const double offset = num(inputs, "beam_joint_offset_mm", 150.0);
    need(offset >= 0 && offset <= 600, "beam_joint_offset_mm must be 0..600");
    return offset;
  }

  // Lane struct3 (A1-15): a support for a long floor beam (床梁) or roof beam (小屋梁) that has no place to be joined
  // within one stock length (supportJoints() would put the joint at the stock length, between supports, and warn).
  // inputs.beam_supports: "auto" (the default) adds one, "none" leaves the beam as it is (the warning stays).
  // Where (木造住宅工事仕様書 2025年版 5.9.5 2階床ばり・5.6.2 小屋ばり: joined past a column / 受け材; no new value:
  // the stock length and beam_joint_offset_mm decide it, as for the other joints):
  // - at a grid point on the beam's line, the farthest from the last joint (or the start) whose joint place
  //   (beam_joint_offset_mm past it) is still within the stock;
  // - a column there: on the first storey it must stand on a sill (土台; the 2nd-floor beams over an interior
  //   bearing wall with interior_sills), on the second storey on a 2nd-floor beam that is held up at that point
  //   (a column or a 受け梁 under it: the load goes straight down, never onto a beam's mid-span);
  // - where that point is in a door or window of the wall under it (no column in an opening, docs/343), a 受け梁
  //   along the wall over the opening, from the nearest grid points on each side where a column can stand (as
  //   above, outside the openings, within one stock length), with a column at each end; the beams over it rest
  //   on it. On the second storey it is a 間仕切りげた (eave_beam, 5.1.8: like a 軒げた), on the first a floor beam.
  // - lane examplefix1: a floor beam with a bay longer than the stock left after that (its joint can be placed, or no
  //   point was within the stock from the start): the same support at the point nearest the bay's middle.
  // Nothing else is added: no point found leaves the beam as it was, with the warning. What was added is listed in
  // the result (added_supports) and on the parts (attribute beam_support = the beam it holds).
  json supportNotes = json::array();
  const Opening* openingAt(int storey, const gp_Pnt& p) const {
    for (const auto* list : {&openings, &otherOpenings})
    for (const auto& o : *list) {
      if (o.storey != storey) continue;
      const double dx = p.X() - o.center.X(), dy = p.Y() - o.center.Y();
      if (std::abs(dx * o.along.Y() - dy * o.along.X()) > 1) continue;
      if (std::abs(dx * o.along.X() + dy * o.along.Y()) < o.width / 2 - 1e-6) return &o;
    }
    return nullptr;
  }
  static bool onSegment(const Piece& s, const gp_Pnt& p) {
    const double qx = s.to.X() - s.from.X(), qy = s.to.Y() - s.from.Y(), span = std::hypot(qx, qy);
    if (span < 1e-6) return false;
    const double wx = p.X() - s.from.X(), wy = p.Y() - s.from.Y();
    if (std::abs(cross2(qx, qy, wx, wy)) / span > 1) return false;
    const double t = (wx * qx + wy * qy) / span;
    return t >= -1 && t <= span + 1;
  }
  // Where a column for a beam support may stand at p: the top of what it stands on, or nothing.
  std::optional<double> supportBase(int storey, const gp_Pnt& p) const {
    if (openingAt(storey, p)) return std::nullopt;
    if (storey == 1) {
      for (const auto& s : pieces)
        if (s.hardware.empty() && s.role == "sill" && onSegment(s, p)) return height("sill_top");
      return std::nullopt;
    }
    // Lane framefix3: the highest of those held there (a 受け梁 under the floor's beams was taken as well, and the column stood
    // on it through the floor beam over it).
    std::optional<double> base;
    for (const auto& f : pieces) {
      if (!f.hardware.empty() || f.stage != "2階床組" || (f.role != "floor_beam" && f.role != "rim_beam") ||
          std::abs(f.from.Z() - f.to.Z()) > 1e-6 || f.from.Z() > p.Z() || !onSegment(f, p))
        continue;
      if ((!base || f.from.Z() > *base) && heldBelow(f, p)) base = f.from.Z();
    }
    return base;
  }
  // Lane framefix3: the lowest underside of the level beams at p in the plane whose top is `top` (the floor's or the roof's), as
  // the columns under beams of two depths go to the deeper one (followRimSection()).
  std::optional<double> undersideAt(const gp_Pnt& p, double top) const {
    std::optional<double> lowest;
    for (const auto& b : pieces) {
      if (!b.hardware.empty() || b.anchorUp != 1 || std::abs(b.from.Z() - top) > 1 || std::abs(b.to.Z() - top) > 1 ||
          (b.role != "floor_beam" && b.role != "rim_beam" && b.role != "eave_beam" && b.role != "roof_beam") || !onSegment(b, p))
        continue;
      if (const double under = b.from.Z() - b.section.depth; !lowest || under < *lowest) lowest = under;
    }
    return lowest;
  }
  // Lane houses3 (家 A-1): on the first storey, p on a sill that is only the 土間's edge (the line of a 上がり框, open over
  // it): a column added there for a beam stood in the middle of the entrance. The end of a wall on that line, and a line with
  // the wall's own 間柱 beside p, are a wall's.
  bool onOpenFloorEdge(const gp_Pnt& p) const {
    bool edge = false;
    for (const auto& bay : innerSills) {
      const gp_Pnt a = at(bay[0], bay[1], 0), b = at(bay[2], bay[3], 0);
      const double qx = b.X() - a.X(), qy = b.Y() - a.Y(), span = std::hypot(qx, qy);
      if (span < 1e-6) continue;
      const double wx = p.X() - a.X(), wy = p.Y() - a.Y(), t = (wx * qx + wy * qy) / span;
      if (std::abs(cross2(qx, qy, wx, wy)) / span > 1 || t < -1 || t > span + 1) continue;
      if (!earthEdges.count(bay)) return false;
      for (const auto& s : pieces) {
        if (!s.hardware.empty() || s.role != "stud" || std::min(s.from.Z(), s.to.Z()) > height("sill_top") + 1) continue;
        const double sx = s.from.X() - a.X(), sy = s.from.Y() - a.Y(), u = (sx * qx + sy * qy) / span;
        if (std::hypot(s.from.X() - s.to.X(), s.from.Y() - s.to.Y()) < 1 && std::abs(cross2(qx, qy, sx, sy)) / span <= 1 &&
            u > 1 && u < span - 1)
          return false;
      }
      edge = true;
    }
    if (!edge) return false;
    for (const auto& s : pieces)  // the outer walls' sills
      if (s.hardware.empty() && s.role == "sill" && s.key.rfind("sill/inner/", 0) != 0 && onSegment(s, p)) return false;
    return true;
  }
  // Something under the level beam f at the plan point p holds it up there: a column standing under it (its top at
  // the underside) or passing by it (a through column it frames into), or a level beam under it (its top at the
  // underside). A beam framing into another's side at its end (the 2nd-floor cross beams) is not held there.
  bool heldBelow(const Piece& f, const gp_Pnt& p) const {
    if (const auto form = f.attributes.find("opening_beam"); form != f.attributes.end() && form->second == "one") return true;  // lane frameends1: the beam over the opening itself
    const double underside = f.from.Z() - f.section.depth;
    for (const auto& s : pieces) {
      if (!s.hardware.empty()) continue;
      const double low = std::min(s.from.Z(), s.to.Z()), high = std::max(s.from.Z(), s.to.Z());
      if (s.role == "column" || s.role == "through_column") {
        if (std::hypot(s.from.X() - p.X(), s.from.Y() - p.Y()) < 1 && high >= underside - 1 && low <= underside + 1)
          return true;
      } else if ((s.role == "floor_beam" || s.role == "rim_beam" || s.role == "eave_beam" || s.role == "sill") &&
                 std::abs(s.from.Z() - s.to.Z()) < 1e-6 && std::abs(s.from.Z() - underside) <= 1 && onSegment(s, p)) {
        return true;
      }
    }
    return false;
  }
  Piece* pieceByKey(const std::string& key) {
    for (auto& p : pieces)
      if (p.key == key) return &p;
    return nullptr;
  }
  static std::string columnKey(int i, int j, int storey) {
    return "column/" + std::to_string(i) + "/" + std::to_string(j) + "/" + std::to_string(storey);
  }
  std::string levelKey(const std::string& id) const {
    for (const auto& [key, value] : levelIds)
      if (value == id) return key;
    return "eave_top";
  }
  // Lane houses5: a first-storey column asked for (columns) where no 土台 runs: no 立上り is made under it either (the foundation
  // follows the sills), which only check_foundation_supports said, afterwards.
  void askedColumnsWithoutSill() {
    std::string names;
    std::set<std::pair<int, int>> told;
    for (const auto& node : inputs.value("columns", json::array())) {
      const json& pair = node.is_object() && node.contains("at") ? node.at("at") : node;
      if (!pair.is_array() || pair.size() != 2 || !pair[0].is_number_integer() || !pair[1].is_number_integer()) continue;
      const int i = pair[0], j = pair[1];
      const Piece* column = pieceByKey(columnKey(i, j, 1));
      if (!column || !told.insert({i, j}).second) continue;
      const gp_Pnt foot = column->from;
      if (std::any_of(pieces.begin(), pieces.end(), [&](const Piece& s) { return s.hardware.empty() && s.role == "sill" && onSegment(s, foot); })) continue;
      names += (names.empty() ? "" : "、") + pointName(i, j);
    }
    if (!names.empty())
      warnings.push_back("足した 1 階の柱（columns）" + names + " の下に土台がありません。土台も基礎の立上りも付かないので、柱が基礎まで届きません。"
                         "その通りに内部の土台（interior_sills）を入れて基礎を作り直すか、柱を壁の線の上へ移します。");
  }
  bool supportColumn(int storey, int i, int j, double base, double top, const std::string& forKey) {
    const std::string key = columnKey(i, j, storey);
    const std::string stem = "column/" + std::to_string(i) + "/" + std::to_string(j) + (storey == 1 ? "" : "/2");
    if (keys.count(key) || keys.count(stem + "/foot") || keys.count(stem + "/head") || top - base < 100) return false;
    if (braceInner[storey].count({i, j})) return false;  // lane gridframe: no column between a brace's ends
    for (const auto& s : pieces)
      if (s.hardware.empty() && (s.role == "column" || s.role == "through_column") &&
          std::hypot(s.from.X() - x(i), s.from.Y() - y(j)) < 1 &&
          std::max(s.from.Z(), s.to.Z()) > base + 1 && std::min(s.from.Z(), s.to.Z()) < top - 1)
        return false;
    const std::string baseRef = storey == 1 ? "sill_top" : "second_fl",
                      topRef = storey == 1 && storeys == 2 ? "second_fl" : "eave_top",
                      stage = storey == 1 ? "1階軸組" : "2階軸組";
    member("column", key, at(i, j, base), at(i, j, top), baseRef, topRef, stage, 0);
    pieces.back().attributes["beam_support"] = forKey;
    hardware("column_connection", stem + "/foot", at(i, j, base), baseRef, stage);
    hardware("column_connection", stem + "/head", at(i, j, top), topRef, stage);
    supportNotes.push_back({{"kind", "column"}, {"key", key}, {"at", pointName(i, j)}, {"storey", storey}, {"for", forKey}});
    return true;
  }
  // Lane frameends1: how far a balcony reaches out past the beam's end `end` on the wall, out along `way` (0: none there).
  double balconyReach(const gp_Pnt& end, const gp_Vec& way) const {
    double reach = 0;
    const gp_Trsf toGrid = gridWorld.Inverted();
    for (const auto& o : modeler.document().objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "balcony") continue;
      const Bnd_Box box = modeler.document().worldBounds(o).Transformed(toGrid);
      if (box.IsVoid()) continue;
      const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
      if (end.X() < lo.X() - 300 || end.X() > hi.X() + 300 || end.Y() < lo.Y() - 300 || end.Y() > hi.Y() + 300 || end.Z() < lo.Z() - 1500 || end.Z() > hi.Z()) continue;
      reach = std::max(reach, std::abs(way.X()) > std::abs(way.Y()) ? (way.X() > 0 ? hi.X() - end.X() : end.X() - lo.X()) : (way.Y() > 0 ? hi.Y() - end.Y() : end.Y() - lo.Y()));
    }
    return reach;
  }
  void dropPiece(const std::string& key) {
    for (auto it = pieces.begin(); it != pieces.end();)
      if (it->key == key || it->key.rfind(key + "/fitting/", 0) == 0 || it->key.rfind(key + "/joint/", 0) == 0) keys.erase(it->key), it = pieces.erase(it);
      else ++it;
  }
  // Lane frameends1: where the floor beam m crosses a wall over a door or window at (i, j), one beam along the wall in the floor
  // beams' own plane, from the column on one side to that on the other. It takes the place of the floor's beams on the wall's line
  // there, and the beams across it end at its sides. Before, a 受け梁 of its own lay under them, and the two looked like one beam
  // made twice. False, with why it cannot be so (empty: not a place for one).
  std::vector<std::string> hungParts;  // the beams it cut, each part's key
  bool beamOverOpening(const Piece& m, int i, int j, std::string& why) {
    why.clear();
    const double beamZ = m.from.Z();
    if (storeys != 2 || m.role != "floor_beam" || m.stage != "2階床組") return false;
    if (m.attributes.count("low_floor") || std::abs(beamZ - supportTop("second_fl")) > 1e-6) return why = "下げた床の梁を受けます", false;
    const gp_Pnt p = at(i, j, beamZ);
    const Opening* o = openingAt(1, p);
    if (!o) return false;
    const bool alongX = std::abs(o->along.X()) > 0.99;
    const auto columnAt = [&](const gp_Pnt& q) -> Piece* {
      for (auto& s : pieces)
        if (s.hardware.empty() && (s.role == "column" || s.role == "through_column") && std::hypot(s.from.X() - q.X(), s.from.Y() - q.Y()) < 1 &&
            std::min(s.from.Z(), s.to.Z()) < beamZ - 1000 && std::max(s.from.Z(), s.to.Z()) > beamZ - 1000)
          return &s;
      return nullptr;
    };
    std::array<std::pair<int, int>, 2> ends;
    for (int side = 0; side < 2; ++side) {
      bool found = false;
      for (int k = 1; !found; ++k) {
        const int step = side == 0 ? -k : k, u = alongX ? i + step : i, v = alongX ? j : j + step;
        if (u < 0 || u > nx || v < 0 || v > ny || at(u, v, beamZ).Distance(p) > stock) return why = "開口の脇に、定尺の中で柱が立つ所がありません", false;
        const gp_Pnt q = at(u, v, beamZ);
        if (const Piece* there = columnAt(q)) {
          if (std::min(there->from.Z(), there->to.Z()) > height("sill_top") + 1) return why = "開口の脇の柱が、土台から立っていません", false;
          found = true;
        } else if (supportBase(1, q) && !onOpenFloorEdge(q) && !braceInner[1].count({u, v})) {
          found = true;
        }
        ends[side] = {u, v};
      }
    }
    const gp_Pnt a = at(ends[0].first, ends[0].second, beamZ), b = at(ends[1].first, ends[1].second, beamZ);
    const double length = a.Distance(b);
    if (length > stock + 1e-6) return why = "開口の両脇の柱の間が、定尺を超えます", false;
    const std::string key = spanKey("support/1", ends[0].first, ends[0].second, ends[1].first, ends[1].second);
    if (keys.count(key)) return false;
    if (keptKeys.count(key))
      for (const auto& have : modeler.document().objects())
        if (const auto k = have.attributes.find("frame_key"); k != have.attributes.end() && k->second == key && !have.shape.IsNull())
          if (modeler.document().worldBounds(have).CornerMax().Z() < beamZ - 50) return why = "受け梁が、手で直してあります", false;
    const gp_Vec way = gp_Vec(a, b).Normalized();
    const auto along = [&](const gp_Pnt& q) { return gp_Vec(a, q).Dot(way); };
    const auto off = [&](const gp_Pnt& q) { return cross2(way.X(), way.Y(), q.X() - a.X(), q.Y() - a.Y()); };
    const auto isOut = [](const Piece& s) { return s.attributes.count("overhang") || s.attributes.count("cantilever_run"); };
    std::vector<Piece> onLine, across;
    Piece deepest;
    deepest.section = section("floor_beam"), deepest.catalog = deepest.section.catalog;
    const auto deeper = [&](const Piece& s) {
      if (s.section.depth > deepest.section.depth) deepest.section = s.section, deepest.catalog = s.catalog;
    };
    for (const Piece& s : pieces) {
      if (!s.hardware.empty() || s.stage != "2階床組" || (s.role != "floor_beam" && s.role != "rim_beam")) continue;
      const double f = off(s.from), t = off(s.to), sf = along(s.from), st = along(s.to);
      if (std::abs(f) < 1 && std::abs(t) < 1) {
        if (std::min(std::max(sf, st), length) - std::max(std::min(sf, st), 0.0) < 1) continue;
        if (std::abs(s.from.Z() - beamZ) > 1) return why = "壁の線に、高さの違う梁があります", false;
        if (s.role == "rim_beam" || s.attributes.count("beam_support") || isOut(s)) return why = "壁の線に、胴差か、ほかの受け梁・跳ね出し梁があります", false;
        if (keptKeys.count(s.key)) return why = "壁の線の床梁が、手で直してあります", false;
        onLine.push_back(s), deeper(s);
        continue;
      }
      if (std::abs(f - t) < 1 || std::min(f, t) > 1 || std::max(f, t) < -1) continue;
      const double where = sf + (st - sf) * (f / (f - t));
      if (where < 1 || where > length - 1) continue;
      if (std::abs(s.from.Z() - beamZ) > 1 || std::abs(s.to.Z() - beamZ) > 1) {
        if (s.attributes.count("low_floor") || std::abs(s.from.Z() - beamZ) < s.section.depth) return why = "高さの違う床梁が、同じ開口の上にあります", false;
        continue;
      }
      deeper(s);
      if (std::abs(f) < 1 || std::abs(t) < 1) continue;  // it ends on the line already
      if (s.role == "rim_beam" || isOut(s)) return why = "跳ね出し梁が、その開口の上を通ります", false;
      if (keptKeys.count(s.key)) return why = "開口の上を通る床梁が、手で直してあります", false;
      for (const gp_Pnt& end : {s.from, s.to}) {
        const gp_Pnt cut = a.Translated(way * where);
        gp_Vec out(cut, end);
        const double left = out.Magnitude();
        if (const double reach = balconyReach(end, out); reach > 300 && left < 2 * reach - 1) return why = "バルコニーの跳ね出し梁の引き込みが、足りなくなります", false;
      }
      across.push_back(s);
    }
    double depth = deepest.section.depth;
    if (const auto own = memberSection("floor_beam", key)) depth = own->depth;
    for (const auto* list : {&openings, &otherOpenings})
      for (const auto& other : *list)
        if (other.storey == 1 && std::abs(off(other.center)) <= 1 && along(other.center) > -other.width / 2 && along(other.center) < length + other.width / 2 &&
            other.top + section("lintel").depth > beamZ - depth + 1e-6)
          return why = "開口の上端（まぐさ）に当たります", false;
    // Made here: from now on all or nothing.
    const auto was = pieces;
    const auto wasKeys = keys;
    const auto wasNotes = supportNotes;
    const std::string ref = levelKey(m.startLevel), stage = "2階床組";
    hungParts.clear();
    const auto part = [&](const Piece& of, const gp_Pnt& from, const gp_Pnt& to, bool first) {
      Piece q = of;
      for (int n = 1; !first && (q.key == of.key || keys.count(q.key)); ++n) q.key = of.key + "/part/" + std::to_string(n);
      q.from = from, q.to = to;
      if (const auto chosen = first ? std::nullopt : memberSection(q.role, q.key)) {  // a section chosen for this part by itself
        if (q.plannedDepth <= 0 && std::abs(chosen->depth - q.section.depth) > 1e-9) q.plannedDepth = q.section.depth;
        q.section = *chosen, q.catalog = chosen->catalog, q.attributes["section_override"] = chosen->catalog;
      }
      const std::string own = q.key;
      add(std::move(q));
      hardware("beam_end_plate", own + "/fitting/start", from, ref, stage);
      hardware("beam_end_plate", own + "/fitting/end", to, ref, stage);
      return own;
    };
    json holds = json::array();
    for (const Piece& s : onLine) {
      dropPiece(s.key);
      const bool forward = along(s.from) < along(s.to);
      bool first = true;
      if (std::min(along(s.from), along(s.to)) < -1) part(s, forward ? s.from : a, forward ? a : s.from, true), first = false;
      if (std::max(along(s.from), along(s.to)) > length + 1) part(s, forward ? b : s.from, forward ? s.to : b, first);
    }
    for (const Piece& s : across) {
      const double f = off(s.from), t = off(s.to), where = along(s.from) + (along(s.to) - along(s.from)) * (f / (f - t));
      const gp_Pnt cut = a.Translated(way * where);
      dropPiece(s.key);
      hungParts.push_back(part(s, s.from, cut, true));
      hungParts.push_back(part(s, cut, s.to, false));
      for (std::size_t n = hungParts.size() - 2; n < hungParts.size(); ++n) pieceByKey(hungParts[n])->attributes["hung_on"] = key;
      holds.push_back(s.key);
    }
    if (holds.empty()) holds.push_back(m.key);
    member("floor_beam", key, a, b, ref, ref, stage, 1, deepest.section);
    const double planned = section("floor_beam").depth;
    double bottom = 0;
    {
      Piece& beam = *pieceByKey(key);
      if (std::abs(beam.section.depth - planned) > 1e-6) beam.plannedDepth = planned;
      beam.attributes["beam_support"] = m.key;
      beam.attributes["opening_beam"] = "one";
      std::string list;
      for (const auto& h : holds) list += (list.empty() ? "" : " ") + h.get<std::string>();
      beam.attributes["holds"] = list;
      bottom = beamZ - beam.section.depth;
    }
    for (auto it = pieces.begin(); it != pieces.end();) {  // the wall's studs under it
      const double low = std::min(it->from.Z(), it->to.Z()), high = std::max(it->from.Z(), it->to.Z());
      const double t = along(it->from);
      if (!it->hardware.empty() || it->role != "stud" || std::hypot(it->from.X() - it->to.X(), it->from.Y() - it->to.Y()) > 1e-6 || std::abs(off(it->from)) > 1 || t < -1 ||
          t > length + 1 || high <= bottom + 1e-6 || low >= beamZ - 1e-6)
        ++it;
      else if (bottom - low > 300)
        (it->from.Z() >= it->to.Z() ? it->from : it->to).SetZ(bottom), ++it;
      else
        keys.erase(it->key), it = pieces.erase(it);
    }
    for (const auto& [u, v] : ends) {
      const gp_Pnt q = at(u, v, beamZ);
      const double head = std::min(bottom, undersideAt(q, beamZ).value_or(bottom));
      if (Piece* there = columnAt(q)) {
        gp_Pnt& top = there->to.Z() >= there->from.Z() ? there->to : there->from;
        if (there->role != "column" || top.Z() <= head + 1e-6) continue;  // (a 通し柱: the beam's end is at its side)
        top.SetZ(head);
        headPlate(*there, head);
      } else if (!supportColumn(1, u, v, height("sill_top"), head, key)) {
        pieces = was, keys = wasKeys, supportNotes = wasNotes;
        hungParts.clear();
        return why = "開口の脇に、柱を足せません", false;
      }
    }
    supportNotes.push_back({{"kind", "beam"}, {"role", "floor_beam"}, {"key", key}, {"at", pointName(ends[0].first, ends[0].second) + "-" + pointName(ends[1].first, ends[1].second)},
                            {"storey", 1}, {"over", o->host}, {"for", m.key}, {"form", "one"}, {"holds", holds}});
    warnings.push_back("開口の上の床梁 " + key + " は、上の床梁（" + std::to_string(across.size()) + " 本）を横に掛けて受ける 1 本の梁にしました。床梁はその梁の所で分かれます。掛ける仕口（羽子板ボルト・梁受け金物）と断面は設計で確かめます。");
    return true;
  }
  bool beamSupport(const Piece& m, int i, int j) {
    const double top = m.from.Z() - m.section.depth;  // the beam's underside (it is level)
    const int storey = storeys == 2 && top > height("second_fl") ? 2 : 1;
    const gp_Pnt p = at(i, j, top);
    if (const auto base = supportBase(storey, p)) {
      if (storey == 1 && onOpenFloorEdge(p)) return false;  // lane houses3: never a new column on the 土間's open edge
      return supportColumn(storey, i, j, *base, top, m.key);
    }
    // In a door or window: a 受け梁 over it along its wall.
    const Opening* o = openingAt(storey, p);
    if (!o) return false;
    const bool alongX = std::abs(o->along.X()) > 0.99, alongY = std::abs(o->along.Y()) > 0.99;
    if (!alongX && !alongY) return false;
    const std::string role = m.role == "roof_beam" ? "eave_beam" : "floor_beam";
    std::string twoWhy;  // lane frameends1: why there are two, one over the other
    if (role == "floor_beam" && openingBeamsHow() == "one" && beamOverOpening(m, i, j, twoWhy)) return true;
    const double depth = section(role).depth, bottom = top - depth;
    std::array<std::pair<int, int>, 2> ends;
    std::array<std::optional<double>, 2> bases;
    std::array<bool, 2> standing{false, false};  // lane framegen: a column there already reaching the 受け梁's top
    // Lane framefix3: where a beam of another depth than m's passes over an end (a section of its own, a 胴差), the 受け梁's top is
    // not at its underside: it hung over the 受け梁 or ran into it. The column there goes up to that beam's underside and the
    // 受け梁 frames into its side, as into a column of the frame. 0: the beams there rest on the 受け梁 as m does.
    std::array<double, 2> through{0, 0};
    for (int side = 0; side < 2; ++side) {
      const int step = side == 0 ? -1 : 1;
      for (int k = 1;; ++k) {
        const int u = alongX ? i + step * k : i, v = alongX ? j : j + step * k;
        if (u < 0 || u > nx || v < 0 || v > ny) break;
        const gp_Pnt q = at(u, v, bottom);
        if (q.Distance(p) > stock) break;
        const auto over = undersideAt(q, m.from.Z());
        const double head = over && std::abs(*over - top) > 1 && *over > bottom + 1 ? *over : 0;
        // A column already there: only one added for another beam at this height can be shortened under it.
        const Piece* there = nullptr;
        for (const auto& s : pieces)
          if (s.hardware.empty() && (s.role == "column" || s.role == "through_column") &&
              std::hypot(s.from.X() - q.X(), s.from.Y() - q.Y()) < 1 && std::max(s.from.Z(), s.to.Z()) > bottom + 1 &&
              std::min(s.from.Z(), s.to.Z()) < top - 1)
            there = &s;
        if (there && head > 0 && there->attributes.count("beam_support") && std::abs(std::max(there->from.Z(), there->to.Z()) - head) <= 1) {
          ends[side] = {u, v};  // lane framefix3: added for that beam before
          bases[side] = std::min(there->from.Z(), there->to.Z());
          standing[side] = true;
          break;
        }
        if (there && (!there->attributes.count("beam_support") || std::abs(std::max(there->from.Z(), there->to.Z()) - top) > 1)) {
          // Lane framegen: a column of the frame standing there from the storey's base up to the 受け梁's top (a brace's
          // end, G-4): the 受け梁 frames into its side there, as a beam into a column; no column is added.
          const double low = std::min(there->from.Z(), there->to.Z()), high = std::max(there->from.Z(), there->to.Z());
          if (!there->attributes.count("beam_support") && high >= top - 1 && supportBase(storey, q) &&
              low <= *supportBase(storey, q) + 1) {
            ends[side] = {u, v};
            bases[side] = low;
            standing[side] = true;
          }
          break;
        }
        if (const auto base = supportBase(storey, q); base && !(storey == 1 && onOpenFloorEdge(q))) {
          ends[side] = {u, v};
          bases[side] = base;
          if (!there) through[side] = head;
          break;
        }
      }
      if (!bases[side]) return false;
    }
    const auto [a, b] = ends;
    if (at(a.first, a.second, 0).Distance(at(b.first, b.second, 0)) > stock + 1e-6) return false;
    // The openings under it stay below it. Lane wallsfirst3: those between its ends, not every one on its line (a tall front
    // door at the other end of the wall kept a window from its 受け梁).
    const auto alongLine = [&](const gp_Pnt& q) { return (q.X() - p.X()) * o->along.X() + (q.Y() - p.Y()) * o->along.Y(); };
    const double lowEnd = std::min(alongLine(at(a.first, a.second, 0)), alongLine(at(b.first, b.second, 0)));
    const double highEnd = std::max(alongLine(at(a.first, a.second, 0)), alongLine(at(b.first, b.second, 0)));
    for (const auto* list : {&openings, &otherOpenings})
      for (const auto& other : *list)
        if (other.storey == storey && std::abs((other.center.X() - p.X()) * o->along.Y() - (other.center.Y() - p.Y()) * o->along.X()) <= 1 &&
            alongLine(other.center) + other.width / 2 > lowEnd && alongLine(other.center) - other.width / 2 < highEnd &&
            other.top + section("lintel").depth > bottom + 1e-6)
          return false;
    const std::string key = spanKey("support/" + std::to_string(storey), a.first, a.second, b.first, b.second);
    if (keys.count(key)) return false;
    const std::string ref = levelKey(m.startLevel), stage = role == "floor_beam" ? "2階床組" : "小屋組";
    member(role, key, at(a.first, a.second, top), at(b.first, b.second, top), ref, ref, stage);
    pieceByKey(key)->attributes["beam_support"] = m.key;
    // Lane drawreview7: one under a 下屋's 小屋梁 is the 下屋's (it was on the 小屋伏図, alone in the open).
    if (const auto zone = m.attributes.find("roof_zone"); zone != m.attributes.end()) pieceByKey(key)->attributes["roof_zone"] = zone->second;
    // Lane wallframe2: a stud of the wall under it (the interior walls' studs, interior_studs) stops at its underside,
    // as every stud stops under the beam over it; a part left too short to stand goes.
    {
      const Piece beam = *pieceByKey(key);
      for (auto it = pieces.begin(); it != pieces.end();) {
        const double low = std::min(it->from.Z(), it->to.Z()), high = std::max(it->from.Z(), it->to.Z());
        if (!it->hardware.empty() || it->role != "stud" || std::hypot(it->from.X() - it->to.X(), it->from.Y() - it->to.Y()) > 1e-6 ||
            !onSegment(beam, it->from) || high <= bottom + 1e-6 || low >= top - 1e-6) {
          ++it;
          continue;
        }
        if (bottom - low > 300) {
          (it->from.Z() >= it->to.Z() ? it->from : it->to).SetZ(bottom);
          ++it;
        } else {
          keys.erase(it->key);
          it = pieces.erase(it);
        }
      }
    }
    supportNotes.push_back({{"kind", "beam"}, {"role", role}, {"key", key}, {"at", pointName(a.first, a.second) + "-" + pointName(b.first, b.second)},
                            {"storey", storey}, {"over", o->host}, {"for", m.key}});
    if (!twoWhy.empty()) {
      pieceByKey(key)->attributes["opening_beam"] = "under";
      pieceByKey(key)->attributes["holds"] = m.key;
      supportNotes.back()["form"] = "under", supportNotes.back()["holds"] = json::array({m.key}), supportNotes.back()["why"] = twoWhy;
      warnings.push_back("要確認：開口の上の受け梁 " + key + " は、床梁 " + m.key + " の下に別の梁として置きました（" + twoWhy +
                         "）。この受け梁が床梁を受け、すぐ上の壁の線の床梁は床だけを受けます。");
    }
    for (int side = 0; side < 2; ++side) {
      const auto [u, v] = ends[side];
      if (standing[side]) continue;  // lane framegen: framed into the column standing there
      if (Piece* there = pieceByKey(columnKey(u, v, storey)); there && there->attributes.count("beam_support")) {
        there->to.SetZ(bottom);  // shortened under the 受け梁 (added for another beam at this height)
        if (Piece* head = pieceByKey("column/" + std::to_string(u) + "/" + std::to_string(v) + (storey == 1 ? "" : "/2") + "/head"))
          head->from.SetZ(bottom), head->to.SetZ(bottom);
        continue;
      }
      if (!supportColumn(storey, u, v, *bases[side], through[side] > 0 ? through[side] : bottom, key)) return false;
    }
    return true;
  }
  // Lane upperfloor1: a beam cut at a lowered floor's outline held the beams of that line up where they ended at its sides.
  // Cut there, nothing ran through: a column (or a 受け梁 over a door) goes under it as for a long beam; else the two beams of
  // the line are made one, which the cut one and the lowered one frame into.
  void holdCutEnds(bool supports) {
    const auto cuts = lowCuts;
    const double beamZ = supportTop("second_fl");
    std::vector<gp_Pnt> seen;
    for (const LowCut& cut : cuts) {
      if (cut.piece.role != "floor_beam" || cut.room.method == "layers") continue;
      const gp_Vec axis(cut.piece.from, cut.piece.to);
      const bool alongX = std::abs(axis.Y()) < 1e-6;
      for (const double t : {cut.from, cut.to}) {
        const gp_Pnt q = cut.piece.from.Translated(axis * t);
        if (std::any_of(seen.begin(), seen.end(), [&](const gp_Pnt& s) { return s.Distance(q) < 1; })) continue;
        seen.push_back(q);
        std::vector<std::size_t> level;
        bool through = false, held = false;
        for (std::size_t n = 0; n < pieces.size(); ++n) {
          const Piece& p = pieces[n];
          if (!p.hardware.empty()) continue;
          if ((p.role == "column" || p.role == "through_column") && std::hypot(p.from.X() - q.X(), p.from.Y() - q.Y()) < 1 &&
              std::min(p.from.Z(), p.to.Z()) < beamZ - 1000 && std::max(p.from.Z(), p.to.Z()) > beamZ - 1000)
            held = true;
          if (p.stage != "2階床組" || (p.role != "floor_beam" && p.role != "rim_beam") || p.attributes.count("low_floor") ||
              std::abs(p.from.Z() - beamZ) > 1e-6 || std::abs(p.to.Z() - beamZ) > 1e-6 || !onSegment(p, q))
            continue;
          level.push_back(n);
          through |= std::hypot(p.from.X() - q.X(), p.from.Y() - q.Y()) > 1 && std::hypot(p.to.X() - q.X(), p.to.Y() - q.Y()) > 1;
          held |= heldBelow(p, q);
        }
        if (through || held || level.empty()) continue;
        const Piece deepest = pieces[*std::max_element(level.begin(), level.end(), [&](std::size_t a, std::size_t b) {
          return pieces[a].section.depth < pieces[b].section.depth;
        })];
        int i = -1, j = -1;
        for (int k = 0; k <= nx; ++k)
          if (std::abs(x(k) - q.X()) < 1) i = k;
        for (int k = 0; k <= ny; ++k)
          if (std::abs(y(k) - q.Y()) < 1) j = k;
        if (supports && i >= 0 && j >= 0 && beamSupport(deepest, i, j)) continue;
        std::vector<std::size_t> line;  // the outline's own two
        for (const std::size_t n : level)
          if ((std::abs(pieces[n].from.Y() - pieces[n].to.Y()) < 1e-6) != alongX) line.push_back(n);
        const std::string place = i >= 0 && j >= 0 ? pointName(i, j) : keyNumber(q.X()) + ", " + keyNumber(q.Y());
        need(line.size() == 2 && pieces[line[0]].from.Distance(pieces[line[0]].to) + pieces[line[1]].from.Distance(pieces[line[1]].to) <= stock + 1e-6,
             "下げた床の外周の " + place + " で、周りの梁を受ける物がなくなります。その下に 1 階の柱を足す（columns）か、室の範囲を変えてから下げます");
        if (!mayMerge(pieces[line[0]].key, pieces[line[1]].key)) {  // lane framefix1
          warnings.push_back("要確認：下げた床の外周の " + place + " で、周りの梁を受ける物がなくなります。手で直した梁があるので、1 本に通していません。受け方を決めます。");
          continue;
        }
        const Piece gone = pieces[line[1]];
        Piece& one = pieces[line[0]];
        mergedInto(one.key, gone.key);
        const auto far = [&](const Piece& p) { return p.from.Distance(q) > p.to.Distance(q) ? p.from : p.to; };
        const bool atStart = one.from.Distance(q) < 1;
        (atStart ? one.from : one.to) = far(gone);
        if (deepest.section.depth > one.section.depth) {  // as deep as the deepest that ends there: it carries them all now
          one.section = deepest.section, one.catalog = deepest.catalog, one.plannedDepth = 0;
          one.attributes.erase("section_override");
          one.attributes.erase("floor_beam_grade");
        }
        const std::string kept = one.key;
        if (Piece* plate = pieceByKey(kept + (atStart ? "/fitting/start" : "/fitting/end"))) {
          const gp_Pnt end = far(gone);
          plate->from.SetX(end.X()), plate->from.SetY(end.Y()), plate->to.SetX(end.X()), plate->to.SetY(end.Y());
        }
        for (auto it = pieces.begin(); it != pieces.end();)
          if (it->key == gone.key || it->key.rfind(gone.key + "/fitting/", 0) == 0) keys.erase(it->key), it = pieces.erase(it);
          else ++it;
        warnings.push_back("下げた床の外周の " + place + " では、下に柱を立てられないので、周りの梁 2 本を 1 本に通しました。通した梁の断面は未照査（要確認）です。");
      }
    }
  }
  // Does a 受け梁 whose key was not in `before` run through a brace? (Then it is not the place for one: told instead.)
  // `ends` (lane wallsfirst3): also within half its width of its ends, where it frames into a column: a brace of the next bay comes
  // to the other side of that column there, and is not in its way.
  bool supportMeetsBrace(const std::set<std::string>& before, bool ends = true) const {
    for (const Piece& s : pieces) {
      if (!s.hardware.empty() || s.role != "floor_beam" || !s.attributes.count("beam_support") || before.count(s.key)) continue;
      const double dx = s.to.X() - s.from.X(), dy = s.to.Y() - s.from.Y(), length = std::hypot(dx, dy), half = s.section.width / 2;
      if (length < 1) continue;
      for (const Piece& b : pieces) {
        if (!b.hardware.empty() || b.role != "brace") continue;
        for (int k = 0; k <= 100; ++k) {
          const gp_Pnt p(b.from.XYZ() + (b.to.XYZ() - b.from.XYZ()) * (k / 100.0));
          const double wx = p.X() - s.from.X(), wy = p.Y() - s.from.Y(), along = (wx * dx + wy * dy) / length;
          const double past = ends ? half : -half;
          if (along > -past && along < length + past && std::abs(cross2(dx, dy, wx, wy)) / length < half && p.Z() > s.from.Z() - s.section.depth + 1 &&
              p.Z() < s.from.Z() - 1)
            return true;
        }
      }
    }
    return false;
  }
  // Lane lowerfix1: an end of a lowered beam that comes out under the beam it frames into, with no column there: a column (or a
  // 受け梁 over a door) under it, as for a long beam. Where none can stand it is told (納まらない所: the depth the beam would need).
  void holdLowEnds() {
    std::vector<Piece> lows;
    for (const Piece& p : pieces)
      if (p.hardware.empty() && p.role == "floor_beam" && p.attributes.count("low_floor") && p.stage == "2階床組") lows.push_back(p);
    for (const Piece& low : lows)
      for (const gp_Pnt& q : {low.from, low.to}) {
        const double underside = low.from.Z() - low.section.depth;
        bool shallow = false, held = heldBelow(low, q);
        for (const Piece& s : pieces) {
          if (!s.hardware.empty()) continue;
          if (s.role == "column" || s.role == "through_column")  // (one whose head is higher goes down to it: lowBeamOverSide)
            held |= std::hypot(s.from.X() - q.X(), s.from.Y() - q.Y()) < 1 && std::min(s.from.Z(), s.to.Z()) < underside - 100 &&
                    std::max(s.from.Z(), s.to.Z()) >= underside - 1;
          if (s.stage != "2階床組" || (s.role != "floor_beam" && s.role != "rim_beam") || s.attributes.count("low_floor") ||
              std::abs(s.from.Z() - s.to.Z()) > 1e-6 || s.from.Z() < low.from.Z() || !onSegment(s, q))
            continue;
          (s.from.Z() - s.section.depth <= underside + 0.5 ? held : shallow) = true;
        }
        if (held || !shallow) continue;
        for (int i = 0; i <= nx; ++i)
          for (int j = 0; j <= ny; ++j)
            if (std::abs(x(i) - q.X()) < 1 && std::abs(y(j) - q.Y()) < 1) {
              const auto was = pieces;
              const auto wasKeys = keys;
              const auto wasNotes = supportNotes;
              if (!beamSupport(low, i, j) || supportMeetsBrace(wasKeys)) pieces = was, keys = wasKeys, supportNotes = wasNotes;
            }
      }
  }
  // Lane wallsfirst3: a 跳ね出し梁 turns on the first storey's wall it runs out over. Where that is a door or a window and the
  // column there is left out, nothing held it: it hung from the next wall inside, metres back (4,095 mm for 455 mm out). A
  // 受け梁 over the opening under it, as for a long beam over a door; where none fits, told.
  void holdCantilevers() {
    std::vector<Piece> out;
    for (const Piece& p : pieces)
      if (const auto o = p.attributes.find("overhang"); p.hardware.empty() && o != p.attributes.end() && o->second == "cantilever" && std::abs(p.from.Z() - p.to.Z()) < 1e-6)
        out.push_back(p);
    std::string open;
    for (const Piece& m : out) {
      const gp_Vec axis(m.from, m.to);
      const double length = axis.Magnitude();
      std::vector<std::pair<double, std::pair<int, int>>> inside;  // its grid points over the first storey
      for (int i = 0; i <= nx; ++i)
        for (int j = 0; j <= ny; ++j) {
          if (!full.contains(i, j)) continue;
          const gp_Vec to(m.from, at(i, j, m.from.Z()));
          const double t = to.Dot(axis) / length;
          if (t > -1 && t < length + 1 && to.Crossed(axis).Magnitude() / length < 1) inside.push_back({t, {i, j}});
        }
      if (inside.empty()) continue;
      const auto [first, last] = std::minmax_element(inside.begin(), inside.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
      for (const auto& turn : {*first, *last}) {
        if (turn.first < 1 || turn.first > length - 1) continue;  // it does not run out at this end
        const auto [i, j] = turn.second;
        if (heldBelow(m, at(i, j, 0))) continue;
        const auto was = pieces;
        const auto wasKeys = keys;
        const auto wasNotes = supportNotes;
        if (beamSupport(m, i, j) && !supportMeetsBrace(wasKeys, false)) continue;
        pieces = was, keys = wasKeys, supportNotes = wasNotes;
        open += (open.empty() ? "" : "・") + pointName(i, j);
      }
    }
    if (!open.empty())
      warnings.push_back("要確認：跳ね出し梁が 1 階の外壁の上（" + open + "）で受けられていません（開口の上で、柱も受け梁も入りません）。1 階の開口をずらすか、上端を下げて受け梁の入る高さを取ります。");
  }
  void beamSupports() {
    const std::string mode = inputs.value("beam_supports", std::string("auto"));
    need(mode == "auto" || mode == "none", "beam_supports must be auto or none");
    const std::string verge = vergeBeamsHow(), over = openingBeamsHow();  // lane frameends1
    need((!inputs.contains("verge_beams") || inputs.at("verge_beams").is_null() || inputs.at("verge_beams").is_string()) && (verge == "through" || verge == "split"),
         "verge_beams must be through or split");
    need((!inputs.contains("opening_beams") || inputs.at("opening_beams").is_null() || inputs.at("opening_beams").is_string()) && (over == "one" || over == "under"),
         "opening_beams must be one or under");
    if (!lowCuts.empty()) holdCutEnds(mode == "auto");  // lane upperfloor1
    if (mode == "none") return;
    if (!lowCuts.empty()) holdLowEnds();  // lane lowerfix1
    holdCantilevers();
    const double offset = jointOffset();
    const auto isLong = [&](const Piece& p) {
      return p.hardware.empty() && (p.role == "floor_beam" || p.role == "roof_beam") &&
             std::abs(p.from.Z() - p.to.Z()) < 1e-6 && jointMode(p.role) == "past_support" && spliced(p.role) &&
             p.from.Distance(p.to) > stock + 1e-6;
    };
    std::vector<std::pair<double, std::string>> members;
    for (const auto& p : pieces)
      if (isLong(p)) members.emplace_back(p.from.Z(), p.key);
    // Lower first: the floor beams get their columns before the roof beams look for one standing over them.
    std::stable_sort(members.begin(), members.end(), [&](const auto& a, const auto& b) { return a.first < b.first - 1e-6; });
    // Lane frameends1: by their keys, for a beam over an opening cuts those across it: the parts still too long come next.
    std::deque<std::string> order;
    for (const auto& [z, key] : members) order.push_back(key);
    while (!order.empty()) {
      const Piece* next_ = pieceByKey(order.front());
      order.pop_front();
      if (!next_ || !isLong(*next_)) continue;
      const Piece m = *next_;  // a copy: supports grow the pieces
      const auto cut = [&] {
        if (hungParts.empty()) return false;
        for (auto it = hungParts.rbegin(); it != hungParts.rend(); ++it)
          if (std::find(order.begin(), order.end(), *it) == order.end()) order.push_front(*it);
        hungParts.clear();
        return true;
      };
      hungParts.clear();
      const double length = m.from.Distance(m.to);
      const double rx = m.to.X() - m.from.X(), ry = m.to.Y() - m.from.Y();
      std::vector<std::pair<double, std::pair<int, int>>> points;  // grid points inside it, farthest first
      for (int i = 0; i <= nx; ++i)
        for (int j = 0; j <= ny; ++j) {
          const double wx = x(i) - m.from.X(), wy = y(j) - m.from.Y();
          if (std::abs(cross2(rx, ry, wx, wy)) / length > 1) continue;
          const double t = (wx * rx + wy * ry) / length;
          if (t > 1 && t < length - 1) points.push_back({t, {i, j}});
        }
      std::sort(points.begin(), points.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
      std::vector<double> held = supportStations(m);
      const auto placeOk = [&](double s) {
        const double place = s + offset;
        return place < length - 1e-6 &&
               std::none_of(held.begin(), held.end(), [&](double h) { return std::abs(h - place) < std::max(offset / 2, 1.0); });
      };
      for (double start = 0; length - start > stock + 1e-6;) {
        double next = -1;
        for (const double h : held)
          if (h > start + 1e-6 && h + offset <= start + stock + 1e-6 && placeOk(h)) next = std::max(next, h + offset);
        if (next > 0) {
          start = next;
          continue;
        }
        for (const auto& [t, ij] : points) {
          if (t <= start + 1e-6 || t + offset > start + stock + 1e-6 || !placeOk(t)) continue;
          if (beamSupport(m, ij.first, ij.second)) {
            if (!hungParts.empty()) break;
            next = t + offset;
            held = supportStations(m);
            break;
          }
        }
        if (next < 0) break;  // nothing found: supportJoints() puts the joint at the stock length and warns
        start = next;
      }
      // Lane examplefix1 (例題H, X6・X7: 2nd-floor beams 120x240 over 7,280 mm with nothing under them): a floor beam still left
      // with a bay longer than the stock gets a support at the point nearest the bay's middle that has a wall to stand in,
      // wherever its joint is. The rule is the same (a column on a sill, a 受け梁 over a door), and so is the telling.
      if (cut()) continue;
      if (m.role != "floor_beam") continue;
      for (int guard = 0; guard < 8; ++guard) {
        std::vector<double> at{0.0, length};
        for (const double h : supportStations(m)) at.push_back(h);
        std::sort(at.begin(), at.end());
        double lo = 0, hi = 0;
        for (std::size_t k = 1; k < at.size(); ++k)
          if (at[k] - at[k - 1] > hi - lo) lo = at[k - 1], hi = at[k];
        if (hi - lo <= stock + 1e-6) break;
        auto inner = points;
        inner.erase(std::remove_if(inner.begin(), inner.end(), [&](const auto& q) { return q.first <= lo + 1 || q.first >= hi - 1; }), inner.end());
        std::stable_sort(inner.begin(), inner.end(), [&](const auto& a, const auto& b) {
          return std::abs(a.first - (lo + hi) / 2) < std::abs(b.first - (lo + hi) / 2);
        });
        if (std::none_of(inner.begin(), inner.end(), [&](const auto& q) { return beamSupport(m, q.second.first, q.second.second); })) break;
        if (cut()) break;
      }
    }
  }
  // Lane opening-columns (A1-11, docs/406 §2 案 A, the owner's decision 2026-12-02): a column on each side of a wide
  // opening, asked for. inputs.opening_side_columns: "none" (the default: as before, docs/343 left only the studs,
  // the lintel and the sill) or "auto". The side columns are designed things (docs/343: 開口の両側の柱・まぐさの
  // 支え方は設計で確かめて), so they are never added unasked, and what is added is told (added_side_columns, the
  // part's attribute opening_side).
  // - Which openings: those of opening_hosts wider than one module (910 on the usual grid: the owner's "幅 910 を
  //   超える"; on a metre grid, 1,000), on a wall along X or Y.
  // - Where: on the wall's line, the first point of the half-module grid (455 on the usual grid; counted from the
  //   first grid line) at which the column (its section) stays clear of the opening, on each side.
  // - Not where a column already stands between the opening's edge and that point (the opening has its side column),
  //   nor in another opening.
  // - On what (as beam_supports, lane struct3): on the first storey on a sill (土台), on the second storey on a
  //   second-floor beam held up there (a column or a beam under it). Under a level beam over it (the column's top at
  //   its underside: a rim beam / floor beam over the first storey, an eave beam over the second). Otherwise not
  //   added, and the result says why (warnings).
  // - A stud (間柱) where the column stands is left out (the column takes its place).
  // No new structural value: the module is the frame's, the column section is the guide's.
  json sideColumnNotes = json::array();
  // The wall of an opening as people read it: its name, else its id.
  std::string hostLabel(const std::string& id) const {
    const auto* wall = modeler.document().find(id);
    return wall && !wall->name.empty() ? "「" + wall->name + "」" : id;
  }
  // A readable place on the grid: the nearest axis' name, with the offset from it ("X3+455").
  std::string axisPlace(const std::vector<GridAxis>& axes, double at) const {
    const GridAxis* best = &axes.front();
    for (const auto& a : axes)
      if (std::abs(a.offset - at) < std::abs(best->offset - at)) best = &a;
    const long long d = std::llround(at - best->offset);
    return best->name + (d == 0 ? "" : (d > 0 ? "+" : "-") + std::to_string(std::llabs(d)));
  }
  // The underside of the lowest level beam over the plan point p above z (rim beam, floor beam, eave beam), if any.
  std::optional<std::pair<double, std::string>> beamOver(const gp_Pnt& p, double z) const {
    std::optional<std::pair<double, std::string>> best;
    for (const auto& s : pieces) {
      // (lane framefix D-4: and a 頭つなぎ)
      if (!s.hardware.empty() ||
          (s.role != "rim_beam" && s.role != "floor_beam" && s.role != "eave_beam" &&
           !(s.role == "roof_beam" && s.attributes.count("head_tie"))) ||
          std::abs(s.from.Z() - s.to.Z()) > 1e-6 || !onSegment(s, p))
        continue;
      const double underside = s.from.Z() - s.section.depth;
      if (underside > z + 100 && (!best || underside < best->first)) best = std::make_pair(underside, s.startLevel);
    }
    return best;
  }
  void openingSideColumns() {
    const std::string mode = inputs.value("opening_side_columns", std::string("none"));
    need(mode == "none" || mode == "auto", "opening_side_columns must be none or auto");
    if (mode == "none") return;
    const double step = module / 2, half = section("column").width / 2;
    std::vector<std::size_t> order(openings.size());
    for (std::size_t n = 0; n < order.size(); ++n) order[n] = n;
    // The first storey first: a second-storey side column stands on one under it.
    std::stable_sort(order.begin(), order.end(),
                     [&](std::size_t a, std::size_t b) { return openings[a].storey < openings[b].storey; });
    for (const auto n : order) {
      const Opening& o = openings[n];
      if (o.inner <= module + 1e-6) continue;
      const bool alongX = std::abs(o.along.X()) > 0.99, alongY = std::abs(o.along.Y()) > 0.99;
      if (!alongX && !alongY) continue;
      const auto& axes = alongX ? grid.x : grid.y;
      const double origin = axes.front().offset, s = alongX ? o.center.X() : o.center.Y(),
                   c = alongX ? o.center.Y() : o.center.X(), lo = s - o.width / 2, hi = s + o.width / 2;
      const auto station = [&](const gp_Pnt& p) { return alongX ? p.X() : p.Y(); };
      const auto onLine = [&](const gp_Pnt& p) { return std::abs((alongX ? p.Y() : p.X()) - c) < 1; };
      const auto plan = [&](double t) { return alongX ? gp_Pnt(t, c, 0) : gp_Pnt(c, t, 0); };
      const std::string what = hostLabel(o.host) + " 開口" + std::to_string(o.index);
      const double storeyBase = height(o.storey == 1 ? "sill_top" : "second_fl"),
                   storeyTop = o.storey == 1 && storeys == 2 ? height("second_fl") : height("eave_top");
      for (int side = 0; side < 2; ++side) {
        const double edge = side == 0 ? lo : hi;
        const double t = side == 0 ? origin + std::floor((lo - half - origin) / step + 1e-9) * step
                                   : origin + std::ceil((hi + half - origin) / step - 1e-9) * step;
        // "X2+455・Y1" (X first, as pointName()).
        const std::string px = axisPlace(grid.x, alongX ? t : c), py = axisPlace(grid.y, alongX ? c : t);
        const std::string place = px + (px.find_first_of("+-") == std::string::npos ? "" : "・") + py;
        const auto where = [&](const std::string& why) {
          warnings.push_back("開口の脇の柱を足せませんでした: " + what + " の" + (side == 0 ? "始め" : "終わり") + "の側（" +
                             place + "）。" + why);
        };
        // Its side column is there already (a grid column between its edge and that point).
        const bool standing = std::any_of(pieces.begin(), pieces.end(), [&](const Piece& p) {
          if (!p.hardware.empty() || (p.role != "column" && p.role != "through_column") || !onLine(p.from)) return false;
          const double at = station(p.from);
          const double low = std::min(p.from.Z(), p.to.Z()), high = std::max(p.from.Z(), p.to.Z());
          return (side == 0 ? at <= edge + 1e-6 && at >= t - 1 : at >= edge - 1e-6 && at <= t + 1) &&
                 low < storeyTop - 1 && high > storeyBase + 1;
        });
        if (standing) continue;
        if (std::any_of(openings.begin(), openings.end(), [&](const Opening& other) {
              if (&other == &o || other.storey != o.storey) return false;
              const double oc = alongX ? other.center.Y() : other.center.X();
              if (std::abs(alongX ? other.along.X() : other.along.Y()) < 0.99 || std::abs(oc - c) > 1) return false;
              return std::abs(t - (alongX ? other.center.X() : other.center.Y())) < other.width / 2 + half - 1e-6;
            })) {
          where("その位置が別の開口に当たります。");
          continue;
        }
        gp_Pnt p = plan(t);
        p.SetZ(height("eave_top"));
        const auto base = supportBase(o.storey, p);
        if (!base) {
          where(o.storey == 1 ? "その位置に土台がありません。" : "その位置で、2階の床梁が下から支えられていません（下に柱がありません）。");
          continue;
        }
        const auto top = beamOver(plan(t), *base);
        if (!top) {
          where("その位置の上に、柱の頭を受ける横架材がありません。");
          continue;
        }
        // The column takes the place of a stud there.
        const double gap = half + section("stud").width / 2;
        for (auto it = pieces.begin(); it != pieces.end();) {
          if (it->hardware.empty() && it->role == "stud" && onLine(it->from) && std::abs(station(it->from) - t) < gap &&
              std::min(it->from.Z(), it->to.Z()) < top->first - 1 && std::max(it->from.Z(), it->to.Z()) > *base + 1) {
            keys.erase(it->key);
            it = pieces.erase(it);
          } else {
            ++it;
          }
        }
        const std::string stem = "opening/" + std::to_string(n) + "/side/" + std::to_string(side);
        const std::string key = stem + "/" + std::to_string(o.storey);
        const std::string connection = o.storey == 1 ? stem : stem + "/2";
        const std::string baseRef = o.storey == 1 ? "sill_top" : "second_fl", topRef = levelKey(top->second),
                          stage = o.storey == 1 ? "1階軸組" : "2階軸組";
        gp_Pnt a = plan(t), b = plan(t);
        a.SetZ(*base);
        b.SetZ(top->first);
        member("column", key, a, b, baseRef, topRef, stage, 0);
        pieces.back().attributes["opening_side"] = what;
        // Lane wallframe2: on the half module, off the grid crossings by design. No law sets where a column stands
        // (令43条 its size, 令45条・告示1460号 its joints); a column at the half module beside an opening is common
        // practice (半間の柱). So check_frame's MOD-01 (柱芯と通り芯) takes it as the designed exception, with this reason,
        // instead of failing what the generator itself made. A column on a grid line's crossing needs none.
        if (std::none_of(axes.begin(), axes.end(), [&](const GridAxis& a) { return std::abs(a.offset - t) < 1; }))
          pieces.back().attributes["module_exception"] =
              "開口の脇の柱（opening_side_columns）：開口の縁から柱の断面が外れる最初の半モジュール（" + mm(step) +
              "）の位置。柱の位置を通り芯の交点に限る法の決まりは無く、半間の柱は慣行";
        hardware("column_connection", connection + "/foot", a, baseRef, stage);
        hardware("column_connection", connection + "/head", b, topRef, stage);
        sideColumnNotes.push_back({{"key", key},
                                   {"at", place},
                                   {"storey", o.storey},
                                   {"opening", o.host},
                                   {"index", o.index},
                                   {"side", side == 0 ? "start" : "end"},
                                   {"width", o.inner}});
      }
    }
  }
  // Lane opening-columns (A1-11, docs/406 §2 案 A): where an opening would sit between two grid-line columns, told
  // (opening_alignment in the result, the status bar on the screen); the opening is never moved. For each opening
  // of opening_hosts on a wall on a grid line: the tightest pair of grid lines it can stand between (the columns'
  // sections clear of it) is found; if it is not between such a pair now, the shift that centres it between the
  // nearest one (not over another opening on the wall, nor over where another is proposed to go) is proposed.
  // Lane shapes3: never past a wall that meets its own, nor past its wall's end: a window or a door stays in its room (a
  // bay that is no 910 had a bathroom's door proposed 1,900 mm away, in another room's wall: move_opening refused it).
  json alignmentNotes = json::array();
  // The stretch of o's wall between the walls that meet it there, along its axis, in the grid's coordinates.
  std::pair<double, double> roomFor(const Opening& o, const std::vector<Modeler::WallLine>& walls) const {
    const bool alongX = std::abs(o.along.X()) > 0.99;
    const double s = alongX ? o.center.X() : o.center.Y(), c = alongX ? o.center.Y() : o.center.X();
    double lo = 1e300, hi = -1e300;
    std::vector<double> meets;
    for (const auto& w : walls) {
      const gp_Pnt a = w.a.Transformed(gridWorld.Inverted()), b = w.b.Transformed(gridWorld.Inverted());
      const double a1 = alongX ? a.X() : a.Y(), a2 = alongX ? a.Y() : a.X(), b1 = alongX ? b.X() : b.Y(), b2 = alongX ? b.Y() : b.X();
      if (w.wall == o.host) {
        lo = std::min({lo, a1, b1}), hi = std::max({hi, a1, b1});
      } else if (std::abs(b2 - a2) > 1 && std::min(a2, b2) < c + 100 && std::max(a2, b2) > c - 100) {
        meets.push_back(a1 + (b1 - a1) * std::clamp((c - a2) / (b2 - a2), 0.0, 1.0));
      }
    }
    if (lo > hi) return {-1e300, 1e300};  // no line of the wall read: as before
    for (const double at : meets) {
      if (at < s) lo = std::max(lo, at);
      else hi = std::min(hi, at);
    }
    return {lo, hi};
  }
  void openingAlignment() {
    const double half = section("column").width / 2;
    std::map<int, std::vector<Modeler::WallLine>> walls;
    std::map<const Opening*, double> moved;  // where those before it are proposed to go
    for (const auto& o : openings) {
      const bool alongX = std::abs(o.along.X()) > 0.99, alongY = std::abs(o.along.Y()) > 0.99;
      if (!alongX && !alongY) continue;
      const auto& axes = alongX ? grid.x : grid.y;
      const auto& across = alongX ? grid.y : grid.x;
      const double s = alongX ? o.center.X() : o.center.Y(), c = alongX ? o.center.Y() : o.center.X(),
                   lo = s - o.inner / 2, hi = s + o.inner / 2;
      const auto line = std::find_if(across.begin(), across.end(), [&](const GridAxis& a) { return std::abs(a.offset - c) < 1; });
      if (line == across.end()) continue;
      // Now: the grid lines it stands between.
      double a0 = -1e300, b0 = 1e300;
      for (const auto& a : axes) {
        if (a.offset + half <= lo + 1) a0 = std::max(a0, a.offset);
        if (a.offset - half >= hi - 1) b0 = std::min(b0, a.offset);
      }
      // Lane wallsfirst3 (F10): a corner column of the second storey (通し柱, 令43条5項) in the opening: the pair of lines
      // either side of it is no place for the opening (it was taken for "aligned", the corner's column in the window).
      const int lineAt = static_cast<int>(line - across.begin());
      const auto cornerBetween = [&](double from, double to) -> std::optional<std::size_t> {
        if (storeys != 2) return std::nullopt;
        for (std::size_t m = 0; m < axes.size(); ++m)
          if (axes[m].offset > from + 1 && axes[m].offset < to - 1 &&
              (alongX ? upperCorner(static_cast<int>(m), lineAt) : upperCorner(lineAt, static_cast<int>(m))))
            return m;
        return std::nullopt;
      };
      const auto corner = cornerBetween(lo - half, hi + half);
      double tightest = 1e300;
      for (std::size_t i = 0; i < axes.size(); ++i)
        for (std::size_t k = i + 1; k < axes.size(); ++k)
          if (axes[k].offset - axes[i].offset - 2 * half >= o.inner - 1)
            tightest = std::min(tightest, axes[k].offset - axes[i].offset);
      if (tightest > 1e299 || (b0 - a0 <= tightest + 1 && !corner)) continue;  // fits nowhere, or already aligned
      std::optional<std::pair<std::size_t, std::size_t>> best;
      double shift = 0;
      if (!walls.count(o.storey))
        walls[o.storey] = Modeler::wallLines(modeler.document(), height(o.storey == 2 ? "second_fl" : "first_fl") + 1000);
      const auto [from, to] = roomFor(o, walls[o.storey]);
      for (std::size_t i = 0; i < axes.size(); ++i)
        for (std::size_t k = i + 1; k < axes.size(); ++k) {
          const double span = axes[k].offset - axes[i].offset;
          if (span - 2 * half < o.inner - 1 || span > tightest + 1 || cornerBetween(axes[i].offset, axes[k].offset)) continue;
          const double d = (axes[i].offset + axes[k].offset) / 2 - s;
          if (lo + d < from + half - 1 || hi + d > to - half + 1) continue;
          const bool clash = std::any_of(openings.begin(), openings.end(), [&](const Opening& other) {
            if (&other == &o || other.storey != o.storey) return false;
            const double oc = alongX ? other.center.Y() : other.center.X();
            if (std::abs(alongX ? other.along.X() : other.along.Y()) < 0.99 || std::abs(oc - c) > 1) return false;
            const double at = alongX ? other.center.X() : other.center.Y();
            const auto gone = moved.find(&other);
            const auto over = [&](double p) { return std::abs(s + d - p) < (other.inner + o.inner) / 2 + 2 * half; };
            return over(at) || (gone != moved.end() && over(at + gone->second));
          });
          if (clash) continue;
          if (!best || std::abs(d) < std::abs(shift) - 1e-6) best = std::make_pair(i, k), shift = d;
        }
      if (!best || std::abs(shift) < 1) continue;
      moved[&o] = shift;
      const std::string dir = alongX ? "X" : "Y";
      const long long mm = std::llround(shift);
      const std::string text = hostLabel(o.host) + " 開口" + std::to_string(o.index) + "（" + std::to_string(o.storey) + "階・" +
                               line->name + " 通り・幅 " + std::to_string(std::llround(o.inner)) + "）：" + dir + " 方向に " +
                               (mm > 0 ? "+" : "-") + std::to_string(std::llabs(mm)) + " mm 動かすと、通り芯 " +
                               axes[best->first].name + "・" + axes[best->second].name + " の柱の間に収まります。" +
                               (corner ? "今の位置は、2 階の隅の通し柱 " + (alongX ? pointName(static_cast<int>(*corner), lineAt) : pointName(lineAt, static_cast<int>(*corner))) +
                                             " が開口の中に来ます（令第43条第5項の隅柱です。柱を省かず、開口を動かす案を先に人に見せます）。"
                                       : std::string());
      const gp_Vec by = gp_Vec(alongX ? shift : 0, alongX ? 0 : shift, 0).Transformed(gridWorld);  // lane wallsfirst2: move_opening's, as it takes it
      alignmentNotes.push_back({{"opening", o.host},
                                {"args", {{"host", o.host}, {"opening", o.index}, {"by", {std::round(by.X()), std::round(by.Y()), 0}}}},
                                {"index", o.index},
                                {"storey", o.storey},
                                {"line", line->name},
                                {"direction", alongX ? "x" : "y"},
                                {"shift_mm", mm},
                                {"between", {axes[best->first].name, axes[best->second].name}},
                                {"text", text}});
      if (corner) alignmentNotes.back()["corner_column"] = alongX ? pointName(static_cast<int>(*corner), lineAt) : pointName(lineAt, static_cast<int>(*corner));
    }
  }
  // Lane framegen (G-1, G-2, G-3; A1-11 案 A; docs/lanes/framerules.md §5.1, the owner's answer 2026-12-11 「法規に沿って、
  // 合理的な対応をして」): the lintel (まぐさ) and the window sill (窓台) of each opening, once the columns in openings
  // are left out and the side columns added.
  // - G-1: both run past the opening's edges to the centre of the upright beside each edge (they bear on it), no longer
  //   the opening's width exactly (which reached nothing: 120 pairs over the examples, framerules §0).
  // - G-2: the upright is a column there (its section reaching the edge, or less than an upright's width from it), else
  //   an upright made for it (まぐさ受け・窓台受け) with its face on the edge, of the stud's section (no new size): under
  //   the sill (窓台受け) from the storey's base, and between the sill and the lintel (まぐさ受け); for a door, one from the
  //   base to the lintel. Inside the house as on the outline. A stud (間柱) where it stands gives way (its part over
  //   the lintel stays).
  // - G-3: a door (its bottom at the storey's floor level, FL; or below) has no window sill.
  // - A1-11 案 A: whether the sides are columns stays the designer's (opening_side_columns; none by default). An opening
  //   wider than one module (910) with a side that is no column is told 要確認 (not evaluated).
  // How the lintel and the sill are joined and what their sections should be is not in the public sources read
  // (framerules §4.3): no value is made; the sections are the roles' (the guide's, as before).
  json openingFramingNotes = json::array();
  json mergedStuds = json::array();  // lane bearingwall: the studs taken into an opening's upright (one each side)
  bool isDoor(const Opening& o) const { return (o.inner > 0 ? o.innerBottom : o.bottom) <= height(o.storey == 2 ? "second_fl" : "first_fl") + 1; }
  // Lane framefix (D-1, docs/453 §4.2; docs/452「窓の脇の縦材は片側 1 本」, docs/406 その 27 の 1): the upright beside an
  // opening's edge where no column stands there is a column of the columns' section (窓柱; beside a door 戸の柱), its face
  // on the edge, from what the wall stands on (the sill on the first storey; on the second a floor beam or the 胴差 under
  // the line) up to the lowest level 横架材 over it above the lintel (胴差・床梁・桁・小屋梁, or a 頭つなぎ), one each side:
  // the lintel and the window sill run from post to post. Before, a 受け of the stud's section (30×105) carried them
  // (例題 E・F・G・N の戸・2 階の窓・掃き出し). Studs (間柱) where it stands, and on the wall's side of it nearer than half
  // their spacing, go (it takes their place). Where no post can stand (nothing under or over it, or another opening
  // where it would be) the 受け of before are made, told 要確認. A post off the grid lines' crossings is the designed
  // exception of check_frame's MOD-01, with its reason (no law sets where a column stands: 令43条 its size, 令45条・告示
  // 1460号 its joints; a 窓柱 is the usual practice). Its section, joints and hardware are the columns' (no new value).
  json postNotes = json::array();
  std::optional<std::pair<double, std::string>> openingPost(std::size_t n, const Opening& o, int side, bool door) {
    const bool alongX = std::abs(o.along.X()) > 0.99;
    const double s = alongX ? o.center.X() : o.center.Y(), c = alongX ? o.center.Y() : o.center.X();
    const double sign = side == 0 ? -1 : 1, edge = side == 0 ? s - o.width / 2 : s + o.width / 2;
    const auto colSec = section("column");
    const double half = colSec.width / 2;
    double t = edge + sign * half;
    const auto station = [&](const gp_Pnt& p) { return alongX ? p.X() : p.Y(); };
    const auto onLine = [&](const gp_Pnt& p) { return std::abs((alongX ? p.Y() : p.X()) - c) < 1; };
    const auto plan = [&](double at, double z) { return alongX ? gp_Pnt(at, c, z) : gp_Pnt(c, at, z); };
    const std::string what = hostLabel(o.host) + " 開口" + std::to_string(o.index);
    const auto refuse = [&](const std::string& why) {
      postNotes.push_back({{"opening", what + "（" + std::to_string(o.storey) + "階・" + (side == 0 ? "始め" : "終わり") + "の側）"}, {"why", why}});
      return std::nullopt;
    };
    // Another opening of the wall where the post would stand.
    for (const auto& other : openings) {
      if (&other == &o || other.storey != o.storey) continue;
      if (std::abs(alongX ? other.along.X() : other.along.Y()) < 0.99 || std::abs((alongX ? other.center.Y() : other.center.X()) - c) > 1) continue;
      const double at = alongX ? other.center.X() : other.center.Y();
      if (std::abs(t - at) >= other.width / 2 + half - 1e-6) continue;
      // Lane roughopen1: between two openings with room for a post but not for both frames, one post stands in the middle
      // (openingFits tells what the frames lack); less than a post between them: none, as before.
      const double gap = std::abs(at - s) - (other.inner + o.inner) / 2;
      if (sign * (at - s) <= 0 || gap < colSec.width - 1e-6) return refuse("その位置が隣の開口に当たります");
      t = s + sign * (o.inner / 2 + gap / 2);
    }
    // What it stands on.
    std::optional<double> base;
    for (const auto& f : pieces) {
      if (!f.hardware.empty() || std::abs(f.from.Z() - f.to.Z()) > 1e-6 || !onSegment(f, plan(t, 0))) continue;
      if (o.storey == 1 ? f.role == "sill"
                        : f.stage == "2階床組" && (f.role == "floor_beam" || f.role == "rim_beam"))
        base = std::max(base.value_or(-1e300), f.from.Z() - (f.anchorUp + 1) * f.section.depth / 2 + f.section.depth);
    }
    if (!base) return refuse(o.storey == 1 ? "下に土台がありません" : "下に床梁・胴差がありません");
    // The lowest level 横架材 over the lintel.
    const double above = o.top + section("lintel").depth;
    std::optional<std::pair<double, std::string>> head;
    for (const auto& h : pieces) {
      if (!h.hardware.empty() || std::abs(h.from.Z() - h.to.Z()) > 1e-6 || !onSegment(h, plan(t, 0))) continue;
      if (h.role != "rim_beam" && h.role != "floor_beam" && h.role != "eave_beam" && h.role != "roof_beam") continue;
      const double underside = h.from.Z() - (h.anchorUp + 1) * h.section.depth / 2;
      if (underside < above - 1) continue;
      if (!head || underside < head->first) head = std::make_pair(underside, h.startLevel);
    }
    if (!head) return refuse("上に横架材がありません");
    // Studs where it stands, and on the wall's side nearer than half their spacing (one each side, docs/452).
    const auto& axes = alongX ? grid.x : grid.y;
    const auto& secondary = alongX ? secondaryX : secondaryY;
    const auto spacingAt = [&](double at) {
      double a = -1e300, b = 1e300;
      for (std::size_t k = 0; k < axes.size(); ++k) {
        if (secondary.count(static_cast<int>(k))) continue;
        if (axes[k].offset < at - 1) a = std::max(a, axes[k].offset);
        if (axes[k].offset > at + 1) b = std::min(b, axes[k].offset);
      }
      return a > -1e299 && b < 1e299 ? (b - a) / 2 : module / 2;
    };
    json merged = json::array();
    for (auto it = pieces.begin(); it != pieces.end();) {
      const Piece& p = *it;
      const bool stud = p.hardware.empty() && p.role == "stud" && onLine(p.from) &&
                        std::abs(p.from.X() - p.to.X()) < 1e-6 && std::abs(p.from.Y() - p.to.Y()) < 1e-6;
      const double low = std::min(p.from.Z(), p.to.Z()), high = std::max(p.from.Z(), p.to.Z());
      const double at = stud ? station(p.from) : 0, d = std::abs(at - t);
      const bool where = d < (p.section.width + colSec.width) / 2 - 1e-6;
      // (the half spacing from where the 受け stood, at the edge: the same studs as before give way)
      const bool wallSide = sign * (at - edge) > 0 && std::abs(at - (edge + sign * section("stud").width / 2)) < spacingAt(at) / 2 - 1e-6;
      if (!stud || high <= *base + 1 || low >= head->first - 1 || (!where && !wallSide)) {
        ++it;
        continue;
      }
      merged.push_back(p.key);
      keys.erase(p.key);
      it = pieces.erase(it);
    }
    if (!merged.empty()) mergedStuds.push_back({{"opening", what}, {"side", side == 0 ? "start" : "end"}, {"studs", merged}});
    const std::string key = "opening/" + std::to_string(n) + "/post/" + std::to_string(side);
    const std::string baseRef = o.storey == 1 ? "sill_top" : "second_fl", topRef = levelKey(head->second),
                      stage = o.storey == 1 ? "1階軸組" : "2階軸組";
    const gp_Pnt a = plan(t, *base), b = plan(t, head->first);
    member("column", key, a, b, baseRef, topRef, stage, 0);
    pieces.back().attributes["opening_post"] = door ? "戸の柱" : "窓柱";
    pieces.back().attributes["opening_post_of"] = what;
    if (std::none_of(axes.begin(), axes.end(), [&](const GridAxis& g) { return std::abs(g.offset - t) < 1; }))
      pieces.back().attributes["module_exception"] =
          std::string("開口の脇の") + (door ? "戸の柱" : "窓柱") +
          "：面を開口の縁にそろえた柱。柱の位置を通り芯の交点に限る法の決まりは無く、開口の脇の柱は慣行";
    hardware("column_connection", key + "/foot", a, baseRef, stage);
    hardware("column_connection", key + "/head", b, topRef, stage);
    return std::make_pair(t, key);
  }
  json openingsCrossed = json::array();  // lane houses6a: the windows a 桁・胴差 runs through
  // Lane roughopen1 (docs/lanes/roughopen1.md): the openings whose frame has less room than it asks for between the timbers as
  // they stand (a column on the grid lines is not moved; a まぐさ goes no higher than the timber over it): the window's size is
  // what is told, not the timbers' (opening_fits).
  json openingFitNotes = json::array();
  void openingFits() {
    std::vector<std::string> narrow, shifted, low;
    for (const Opening& o : openings) {
      const bool alongX = std::abs(o.along.X()) > 0.99;
      if (!o.rough.any() || (!alongX && std::abs(o.along.Y()) < 0.99)) continue;
      const double s = alongX ? o.center.X() : o.center.Y(), c = alongX ? o.center.Y() : o.center.X(), lo = s - o.inner / 2, hi = s + o.inner / 2;
      const double z = (o.innerBottom + o.innerTop) / 2;
      double left = -1e300, right = 1e300;
      for (const auto& p : pieces) {
        if (!p.hardware.empty() || (p.role != "column" && p.role != "through_column") || std::abs((alongX ? p.from.Y() : p.from.X()) - c) > 1) continue;
        if (std::min(p.from.Z(), p.to.Z()) > z || std::max(p.from.Z(), p.to.Z()) < z) continue;
        const double at = alongX ? p.from.X() + p.shiftX : p.from.Y() + p.shiftY, half = p.section.width / 2;
        if (at <= lo + 1) left = std::max(left, at + half);
        if (at >= hi - 1) right = std::min(right, at - half);
      }
      const double a = o.rough.aside() - (lo - left), b = o.rough.aside() - (right - hi);  // what each side lacks
      const std::string what = hostLabel(o.host) + " 開口" + std::to_string(o.index) + "（" + std::to_string(o.storey) + "階・幅 " + mm(o.inner) + "）";
      const double up = o.innerTop + o.rough.above() - (o.top - (o.raked() ? std::abs(o.slope()) * o.rough.aside() : 0)), down = o.bottom - (o.innerBottom - o.rough.below());
      json row = {{"opening", o.host}, {"index", o.index}, {"storey", o.storey}, {"width", o.inner}};
      if (std::max(a, b) > 0.6) {
        if (a + b > 0.6) {
          const double most = std::floor(right - left - 2 * o.rough.aside() + 1e-6);
          row["between_columns"] = right - left, row["lacks_mm"] = a + b, row["max_width"] = most;
          if (const double usual = o.rough.sash ? doc::standardSashWidth(most) : 0; usual > 0) row["standard_width"] = usual;
          row["text"] = what + "：" + doc::widthThatFits(right - left, o.rough);
          narrow.push_back(row["text"]);
        } else {
          const double by = (a > b ? 1 : -1) * std::ceil(std::max(a, b) - 1e-6);
          row["shift_mm"] = by, row["direction"] = alongX ? "x" : "y";
          row["text"] = what + "：" + (alongX ? "X" : "Y") + " 方向に " + (by > 0 ? "+" : "-") + mm(std::abs(by)) + " mm";
          shifted.push_back(row["text"]);
        }
      }
      if (up > 0.6 || (down > 0.6 && !isDoor(o))) {
        row["head_lacks_mm"] = std::max(0.0, up), row["foot_lacks_mm"] = isDoor(o) ? 0.0 : std::max(0.0, down);
        low.push_back(what + "：" + (up > 0.6 ? "上 " + mm(up) : "") + (up > 0.6 && down > 0.6 && !isDoor(o) ? "・" : "") + (down > 0.6 && !isDoor(o) ? "下 " + mm(down) : "") + " mm");
        if (!row.contains("text")) row["text"] = low.back();
      }
      if (row.contains("text")) openingFitNotes.push_back(row);
    }
    const auto all = [](const std::vector<std::string>& list) {
      std::string out;
      for (const auto& t : list) out += (out.empty() ? "" : "、") + t;
      return out;
    };
    if (!narrow.empty())
      warnings.push_back("要確認：窓・戸の枠（外形とすき間）が両脇の柱の間に入りません。柱は動かしていません。窓・戸の幅を選び直します：" + all(narrow) + "。");
    if (!shifted.empty())
      warnings.push_back("要確認：窓・戸の枠（外形とすき間）が片側の柱に掛かります。柱は動かしていません。窓・戸を寄せると入ります：" + all(shifted) + "。");
    if (!low.empty())
      warnings.push_back("要確認：窓・戸の枠（外形とすき間）の分だけまぐさ・窓台を離せませんでした（上か下に横架材があります）。足りない寸法は、" + all(low) + "。窓・戸の高さか取付けの高さを変えます。");
  }
  void openingFraming() {
    const auto lintelSec = section("lintel");
    const double lintelDepth = lintelSec.depth, sillDepth = section("window_sill").depth, jackW = section("stud").width,
                 postW = section("column").width;
    int jacks = 0, posts = 0;
    std::string wide;
    for (std::size_t n = 0; n < openings.size(); ++n) {
      Opening& o = openings[n];
      const std::string ref = o.storey == 2 ? "second_fl" : "first_fl", stage = o.storey == 2 ? "2階軸組" : "1階軸組";
      const std::string head = "opening/" + std::to_string(n) + "/head", sill = "opening/" + std::to_string(n) + "/sill";
      const bool door = isDoor(o);
      const bool alongX = std::abs(o.along.X()) > 0.99, alongY = std::abs(o.along.Y()) > 0.99;
      if (!alongX && !alongY) {
        // A wall at an angle: as before (the opening's width), told.
        const gp_Vec half = gp_Vec(o.along) * (o.width / 2);
        gp_Pnt a = o.center.Translated(-half), b = o.center.Translated(half);
        a.SetZ(o.topAt(a) + o.plumb(lintelDepth));
        b.SetZ(o.topAt(b) + o.plumb(lintelDepth));
        member("lintel", head, a, b, ref, ref, stage, 1, lintelSec);
        if (!door) {
          a.SetZ(o.bottom);
          b.SetZ(o.bottom);
          member("window_sill", sill, a, b, ref, ref, stage);
        }
        warnings.push_back("斜めの壁の " + hostLabel(o.host) + " 開口" + std::to_string(o.index) +
                           " のまぐさ・窓台は、開口の幅のままです（脇の縦材・受けは作っていません。未評価）。");
        continue;
      }
      const double s = alongX ? o.center.X() : o.center.Y(), c = alongX ? o.center.Y() : o.center.X();
      const double lo = s - o.width / 2, hi = s + o.width / 2;
      const auto station = [&](const gp_Pnt& p) { return alongX ? p.X() : p.Y(); };
      const auto onLine = [&](const gp_Pnt& p) { return std::abs((alongX ? p.Y() : p.X()) - c) < 1; };
      const auto plan = [&](double t, double z) { return alongX ? gp_Pnt(t, c, z) : gp_Pnt(c, t, z); };
      const std::string what = hostLabel(o.host) + " 開口" + std::to_string(o.index);
      double base = o.storey == 1 ? height("sill_top") : supportTop("second_fl");
      // Lane houses6a: a window over the 桁 of its wall (a gable's triangle) is framed from the 桁 up, not through it; one the
      // 桁 runs through (the wall's 桁・胴差 between its 窓台 and its まぐさ) is told: the 桁 is not cut for it.
      {
        const double glassTop = std::max(o.topAt(plan(lo, 0)), o.topAt(plan(hi, 0)));
        std::set<std::string> through;
        for (const auto& p : pieces) {
          if (!p.hardware.empty() || (p.role != "eave_beam" && p.role != "rim_beam" && p.role != "floor_beam" && p.role != "roof_beam")) continue;
          if (std::abs(p.from.Z() - p.to.Z()) > 1e-6 || !onLine(p.from) || !onLine(p.to)) continue;
          if (std::max(station(p.from), station(p.to)) < lo + 1 || std::min(station(p.from), station(p.to)) > hi - 1) continue;
          const double z1 = p.from.Z() + (p.anchorUp == 1 ? 0 : p.section.depth / 2), z0 = z1 - p.section.depth;
          if (z1 <= o.innerBottom + 1) base = std::max(base, z1);
          else if (z0 < glassTop - (o.top - o.innerTop) - 1) through.insert(std::string(p.role == "eave_beam" ? "桁" : p.role == "rim_beam" ? "胴差" : p.role == "floor_beam" ? "床梁" : "小屋梁") + "（天端 " + mm(z1) + "・下端 " + mm(z0) + "）");
        }
        if (!through.empty()) {
          std::string names;
          for (const auto& t : through) names += (names.empty() ? "" : "、") + t;
          warnings.push_back("要確認：" + what + "（" + std::to_string(o.storey) + "階）の中を、" + names +
                             "が横切ります。横架材は窓のために切っていません。窓を横架材の下と上に分けるか、高さを変えます。横架材を切る時は、両脇の柱を屋根まで通すなどを設計で決めます。");
          openingsCrossed.push_back({{"opening", what}, {"storey", o.storey}, {"members", through}});
        }
      }
      // Lane roughopen1: less room than the frame asks for under the timber over it, or over the one under it: the まぐさ goes up
      // to the timber (the 窓台 down to it) and no farther; openingFits tells it.
      if (o.rough.any()) {
        const double deep = o.plumb(lintelDepth);
        double under = 1e300;
        for (const auto& p : pieces) {
          if (!p.hardware.empty() || (p.role != "eave_beam" && p.role != "rim_beam" && p.role != "floor_beam" && p.role != "roof_beam")) continue;
          if (std::abs(p.from.Z() - p.to.Z()) > 1e-6 || !onLine(p.from) || !onLine(p.to)) continue;
          if (std::max(station(p.from), station(p.to)) < lo + 1 || std::min(station(p.from), station(p.to)) > hi - 1) continue;
          const double z0 = p.from.Z() - (p.anchorUp + 1) * p.section.depth / 2;
          if (z0 >= o.innerTop + deep - 1) under = std::min(under, z0);
        }
        if (o.top + deep > under) o.lower(std::min(o.top + deep - under, o.top - o.innerTop));
        if (!door && o.bottom - sillDepth < base) o.bottom = std::min(base + sillDepth, o.innerBottom);
      }
      double ends[2] = {lo, hi};
      json sides = json::array();
      bool columnSides = true;
      for (int side = 0; side < 2; ++side) {
        const double sign = side == 0 ? -1 : 1, edge = side == 0 ? lo : hi;
        // A column beside the edge (its section on the edge, or less than an upright's width from it).
        const Piece* beside = nullptr;
        double nearest = 1e300;
        for (const auto& p : pieces) {
          if (!p.hardware.empty() || (p.role != "column" && p.role != "through_column") || !onLine(p.from)) continue;
          if (std::abs(p.from.X() - p.to.X()) > 1e-6 || std::abs(p.from.Y() - p.to.Y()) > 1e-6) continue;
          const double low = std::min(p.from.Z(), p.to.Z()), high = std::max(p.from.Z(), p.to.Z());
          if (low > o.top - 1 || high < o.top + 1) continue;
          // Lane framefix (D-1): beside the edge = its face less than a column's width from it (before: an upright's,
          // 30): a column a little off the edge took a 30 mm 受け next to it, two uprights side by side (例題の「間柱を柱に
          // 添えた二重」).
          // A side column asked for this opening (opening_side_columns: auto, on the half module) is its side whatever
          // its distance (the lintel bears on it; no second column beside it).
          const double w = p.section.width, d = sign * (station(p.from) - edge);
          const auto own = p.attributes.find("opening_side");
          const bool asked = own != p.attributes.end() && own->second == what && d > -w / 2 + 1e-6;
          if (!asked && (d <= -w / 2 + 1e-6 || d - w / 2 >= postW - 1e-6)) continue;
          if (d < nearest) nearest = d, beside = &p;
        }
        if (beside) {
          ends[side] = station(beside->from);
          sides.push_back({{"side", side == 0 ? "start" : "end"}, {"upright", "column"}, {"key", beside->key}});
          continue;
        }
        if (const auto post = openingPost(n, o, side, door)) {
          ends[side] = post->first;
          sides.push_back({{"side", side == 0 ? "start" : "end"}, {"upright", door ? "door_post" : "window_post"}, {"key", post->second}});
          ++posts;
          continue;
        }
        columnSides = false;
        const double t = edge + sign * jackW / 2;
        ends[side] = t;
        // A stud (間柱) where it stands gives way below the lintel's top (its part over the lintel stays).
        // (raked: the まぐさ's underside at the lower of the upright's two edges, lane houses6a)
        const double topHere = std::min(o.topAt(plan(t - jackW / 2, 0)), o.topAt(plan(t + jackW / 2, 0))), clear = topHere + o.plumb(lintelDepth);  // lane slopewin1 (level: o.top)
        for (auto it = pieces.begin(); it != pieces.end();) {
          Piece& p = *it;
          const bool there = p.hardware.empty() && p.role == "stud" && !p.attributes.count("opening_jack") && onLine(p.from) &&
                             std::abs(station(p.from) - t) < (p.section.width + jackW) / 2 - 1e-6;
          const double low = std::min(p.from.Z(), p.to.Z()), high = std::max(p.from.Z(), p.to.Z());
          if (!there || high <= base + 1e-6 || low >= clear - 1e-6) { ++it; continue; }
          if (high > clear + 1) {
            (p.from.Z() <= p.to.Z() ? p.from : p.to).SetZ(clear);
            ++it;
          } else {
            keys.erase(p.key);
            it = pieces.erase(it);
          }
        }
        // Lane bearingwall (owner 2026-12-14, a 施工の慣行 added to docs/452's G-2/G-6: one upright each side of a
        // window, the sash frame fixed to it; 2026-12-14 again: no two uprights side by side under the window either): a
        // stud nearer to the upright than half the studs' spacing is taken into it - its part from the base (土台・床梁の
        // 上, where the 窓台受け stands from) up to the lintel's top goes; its part over the lintel stays, as it always
        // did (no upright stands there). The spacing is the generator's own: one stud in the middle of each grid bay (verticals()), so half
        // the bay the stud stands in (module / 2 on a grid line). A secondary grid line (secondary_axes: no column of its own,
        // a 半間 line drawn for one wall) does not end a bay here: the studs on both sides of it stand a whole bay apart.
        {
          const auto& axes = alongX ? grid.x : grid.y;
          const auto& secondary = alongX ? secondaryX : secondaryY;
          const auto spacingAt = [&](double at) {
            double lo = -1e300, hi = 1e300;
            for (std::size_t k = 0; k < axes.size(); ++k) {
              if (secondary.count(static_cast<int>(k))) continue;
              if (axes[k].offset < at - 1) lo = std::max(lo, axes[k].offset);
              if (axes[k].offset > at + 1) hi = std::min(hi, axes[k].offset);
            }
            return lo > -1e299 && hi < 1e299 ? (hi - lo) / 2 : module / 2;
          };
          const double from = base;
          json merged = json::array();
          std::vector<Piece> kept;
          for (auto it = pieces.begin(); it != pieces.end();) {
            Piece& p = *it;
            const double d = p.hardware.empty() && p.role == "stud" && !p.attributes.count("opening_jack") && onLine(p.from)
                                 ? std::abs(station(p.from) - t)
                                 : 1e300;
            const double low = std::min(p.from.Z(), p.to.Z()), high = std::max(p.from.Z(), p.to.Z());
            if (d >= spacingAt(station(p.from)) / 2 - 1e-6 || high <= from + 1 || low >= clear - 1) {
              ++it;
              continue;
            }
            merged.push_back(p.key);
            if (high > clear + 1) {  // its part over the lintel
              Piece over = p;
              over.key = p.key + "/over";
              (over.from.Z() <= over.to.Z() ? over.from : over.to).SetZ(clear);
              kept.push_back(std::move(over));
            }
            if (low < from - 1) {  // a part under the base (none made so: kept as it was)
              (p.from.Z() >= p.to.Z() ? p.from : p.to).SetZ(from);
              ++it;
            } else {
              keys.erase(p.key);
              it = pieces.erase(it);
            }
          }
          for (auto& q : kept) add(std::move(q));
          if (!merged.empty()) mergedStuds.push_back({{"opening", what}, {"side", side == 0 ? "start" : "end"}, {"studs", merged}});
        }
        const bool twice = std::any_of(pieces.begin(), pieces.end(), [&](const Piece& p) {
          return p.hardware.empty() && p.attributes.count("opening_jack") && onLine(p.from) &&
                 std::abs(station(p.from) - t) < jackW - 1e-6 && std::min(p.from.Z(), p.to.Z()) < o.top - 1 &&
                 std::max(p.from.Z(), p.to.Z()) > base + 1;
        });
        if (twice)
          warnings.push_back(what + " の" + (side == 0 ? "始め" : "終わり") + "の脇の受けが、隣の開口の受けと重なります。開口の間隔を設計で確かめます。");
        const std::string stem = "opening/" + std::to_string(n) + "/jack/" + std::to_string(side);
        const std::string baseRef = o.storey == 1 ? "sill_top" : "second_fl";
        const double roll = alongX ? 0.0 : M_PI / 2;
        json made = json::array();
        const auto jack = [&](const std::string& key, double z0, double z1, const char* name, const std::string& from,
                              const std::string& to) {
          if (z1 - z0 <= 1) return;
          member("stud", key, plan(t, z0), plan(t, z1), from, to, stage, 0, std::nullopt, roll);
          pieces.back().attributes["opening_jack"] = name;
          pieces.back().attributes["opening_jack_of"] = what;  // not opening_side: that marks an opening side column (opening_side_columns)
          made.push_back(key);
          ++jacks;
        };
        if (door) {
          jack(stem + "/head", base, topHere, "まぐさ受け", baseRef, ref);
        } else {
          jack(stem + "/sill", base, o.bottom - sillDepth, "窓台受け", baseRef, ref);
          jack(stem + "/head", o.bottom, topHere, "まぐさ受け", ref, ref);
        }
        sides.push_back({{"side", side == 0 ? "start" : "end"}, {"upright", "jack"}, {"keys", made}});
      }
      const auto overHead = [&](double t) { return plan(t, o.topAt(plan(t, 0)) + o.plumb(lintelDepth)); };
      member("lintel", head, overHead(ends[0]), overHead(ends[1]), ref, ref, stage, 1, lintelSec);
      if (o.raked())  // lane slopewin1
        warnings.push_back(what + " は上の辺が傾いているので、まぐさを傾けて入れました。両端の仕口、上の間柱の斜めの切り口、低い側の納まりは作っていません（未評価。設計で確かめます）。");
      if (!door) member("window_sill", sill, plan(ends[0], o.bottom), plan(ends[1], o.bottom), ref, ref, stage);
      json note = {{"opening", o.host}, {"index", o.index}, {"storey", o.storey}, {"width", o.inner},
                   {"door", door}, {"lintel", head}, {"window_sill", door ? json(nullptr) : json(sill)}, {"sides", sides}};
      if (o.inner > module + 1e-6 && !columnSides) {
        note["side_columns"] = "not_evaluated";
        wide += (wide.empty() ? "" : "、") + what + "（" + std::to_string(o.storey) + "階・幅 " + std::to_string(std::llround(o.inner)) + "）";
      }
      note["rough_width"] = o.width, note["rough_height"] = o.top - o.bottom;  // lane roughopen1
      openingFramingNotes.push_back(note);
    }
    if (!outerBeamsAtFaces()) openingFits();
    if (posts)
      warnings.push_back("開口の脇に柱が無い所に、柱と同じ断面の窓柱・戸の柱を " + std::to_string(posts) +
                         " 本立て（土台・床梁から上の横架材まで）、まぐさ・窓台を柱から柱へ渡しました（片側 1 本。仕口・金物は設計で確かめます：慣行）。");
    if (!postNotes.empty()) {
      std::string list;
      for (const auto& p : postNotes) list += (list.empty() ? "" : "、") + p.at("opening").get<std::string>() + "（" + p.at("why").get<std::string>() + "）";
      warnings.push_back("要確認：窓柱・戸の柱を立てられず、まぐさ受け・窓台受け（間柱の断面）にした所があります：" + list + "。");
    }
    if (jacks)
      warnings.push_back("開口の脇に柱が無い所に、まぐさ受け・窓台受け（間柱の断面）を " + std::to_string(jacks) +
                         " 本立て、まぐさ・窓台をその芯まで伸ばしました。受けの仕口・断面は設計で確かめます（慣行。公的な資料に寸法の値はありません）。");
    if (!wide.empty())
      warnings.push_back("要確認（未評価）：幅 " + std::to_string(std::llround(module)) + " を超える開口 " + wide +
                         " の脇が柱ではありません（受けで受けています）。脇を柱にするかは設計で確かめます（opening_side_columns: auto で柱を足せます）。");
  }
  // Lane framegen (G-7): a brace's head at the underside of the horizontal member that sets the head of the column at
  // that end (the column's top), not at the 胴差's or the floor beam's depth taken for the whole line: a deeper beam
  // over the column (例題F の Y5 X3) left the brace 254 mm into it (framerules §2.3). A through column passing on to the
  // storey over it is left as before (the beam frames into its side there).
  json braceHeadNotes = json::array();
  void braceHeads() {
    for (auto& b : pieces) {
      if (!b.hardware.empty() || b.role != "brace") continue;
      gp_Pnt& head = b.to.Z() >= b.from.Z() ? b.to : b.from;
      const double foot = std::min(b.from.Z(), b.to.Z());
      const double ceiling = b.stage == "1階軸組" && storeys == 2 ? height("second_fl") : height("eave_top");
      const Piece* column = nullptr;
      for (const auto& p : pieces)
        if (p.hardware.empty() && (p.role == "column" || p.role == "through_column") &&
            std::hypot(p.from.X() - head.X(), p.from.Y() - head.Y()) < 1 && std::hypot(p.to.X() - head.X(), p.to.Y() - head.Y()) < 1 &&
            std::min(p.from.Z(), p.to.Z()) <= foot + 1 && std::max(p.from.Z(), p.to.Z()) > foot + 100)
          column = &p;
      if (!column) continue;
      double top = std::max(column->from.Z(), column->to.Z());
      if (const auto seated = seatedHeads.find(column->key); seated != seatedHeads.end()) {  // lane examplefix6: under the 胴差 let into its side
        gp_Vec way(b.from, b.to);
        way.SetZ(0);
        if (way.Magnitude() > 1 && way.Normalized().Crossed(seated->second.along).Magnitude() > 0.1) top = seated->second.ends;
      }
      if (std::abs(top - head.Z()) < 0.5) continue;
      if (top > ceiling + 1) {
        // Lane frame238b: a column rising past the storey's ceiling. Where a 横架材 meets it between the brace's foot
        // and its top (a through column with the 胴差 framed into its side) the head stays as before. With none (a
        // 登り梁's 棟持ち柱: the line under the 棟木・母屋 has no 桁 at the eaves, 例題N's Y=3640), the head goes to the
        // column's top, under the 横架材 that heads it (令45条3項: the end at a 柱と横架材の仕口). With none there either,
        // the brace is left and told (BRC-01 fails: the frame has no 横架材 for it).
        if (horizontalAt(head, foot + 1, top - 1)) continue;
        gp_Pnt columnTop = head;
        columnTop.SetZ(top);
        if (!horizontalAt(columnTop, 0, 0, true)) {
          headlessBraces.push_back(b.key);
          continue;
        }
      }
      braceHeadNotes.push_back({{"brace", b.key}, {"column", column->key}, {"head_before", std::round(head.Z())}, {"head", std::round(top)}});
      head.SetZ(top);
      if (Piece* plate = pieceByKey(b.key + "/head")) {
        plate->from.SetZ(top);
        plate->to.SetZ(top);
      }
    }
    if (!braceHeadNotes.empty())
      warnings.push_back("筋かいの頭 " + std::to_string(braceHeadNotes.size()) +
                         " 本を、その位置の柱の頭（柱の頭を決めた横架材の下端）にそろえました（平12建告1460号 第一号：柱と横架材の仕口に留める）。");
    if (!headlessBraces.empty()) {
      std::string keys;
      for (const auto& k : headlessBraces) keys += (keys.empty() ? "" : "、") + k;
      warnings.push_back("筋かい " + keys +
                         " の頭に横架材がありません（階の高さにも、柱の頭にも）。令45条3項：筋かいの端は柱と横架材の仕口に留めます。その壁の上に横架材を入れるか、筋かいを横架材のある壁へ移します（check_frame BRC-01）。");
    }
  }
  // Lane roughopen1: a まぐさ and a 窓台 are drawn to the middle of the column beside them, and so is a brace that comes to the
  // column from its other side. Where both are at one height they would lie in one place inside the column: the まぐさ (the
  // 窓台) stops at the column's face then. The brace is not touched (令45条3項: its end is at the 柱と横架材の仕口).
  void openingEndsAtBraces() {
    for (auto& p : pieces) {
      if (!p.hardware.empty() || (p.role != "lintel" && p.role != "window_sill") || p.key.rfind("opening/", 0) != 0) continue;
      gp_Vec along(p.from, p.to);
      along.SetZ(0);
      if (along.Magnitude() < 1) continue;
      along.Normalize();
      const double z1 = std::max(p.from.Z(), p.to.Z()) + (1 - p.anchorUp) * p.section.depth / 2, z0 = std::min(p.from.Z(), p.to.Z()) - (1 + p.anchorUp) * p.section.depth / 2;
      for (const bool start : {true, false}) {
        gp_Pnt& end = start ? p.from : p.to;
        const gp_Vec in = start ? along : along.Reversed();  // from this end into the opening
        const auto column = std::find_if(pieces.begin(), pieces.end(), [&](const Piece& c) {
          return c.hardware.empty() && (c.role == "column" || c.role == "through_column") && std::hypot(c.from.X() - end.X(), c.from.Y() - end.Y()) < 1 &&
                 std::hypot(c.to.X() - end.X(), c.to.Y() - end.Y()) < 1 && std::min(c.from.Z(), c.to.Z()) < z1 && std::max(c.from.Z(), c.to.Z()) > z0;
        });
        if (column == pieces.end()) continue;
        const double half = column->section.width / 2;
        for (const auto& b : pieces) {
          if (!b.hardware.empty() || b.role != "brace") continue;
          const bool to = std::hypot(b.to.X() - end.X(), b.to.Y() - end.Y()) < 1;
          if (!to && std::hypot(b.from.X() - end.X(), b.from.Y() - end.Y()) >= 1) continue;
          const gp_Pnt &here = to ? b.to : b.from, &other = to ? b.from : b.to;
          gp_Vec run(here, other);
          const double rise = run.Z();
          run.SetZ(0);
          const double length = run.Magnitude();
          if (length < 1 || run.Dot(in) > -0.99 * length) continue;  // (from the other side only)
          // Its height inside the column: its axis from the far face to the near one, and half its depth both ways.
          const double slope = rise / length, deep = b.section.depth / 2 * std::sqrt(1 + slope * slope);
          const double u = here.Z() + slope * half, v = here.Z() - slope * half;
          if (std::max(u, v) + deep <= z0 || std::min(u, v) - deep >= z1) continue;
          const gp_Vec step = in * half;
          const double lean = (p.to.Z() - p.from.Z()) / std::hypot(p.to.X() - p.from.X(), p.to.Y() - p.from.Y());
          end.Translate(step);
          end.SetZ(end.Z() + (start ? 1 : -1) * lean * half);
          break;
        }
      }
    }
  }
  // Lane frame238b: a level 横架材 of the plan over the point in plan (the point within its section: a beam along the
  // wall line, or one crossing over the column there) whose height range [underside, top] overlaps [low, high], or
  // with `underside`, whose underside is at the point's height (within 1 mm).
  std::vector<std::string> headlessBraces;
  bool horizontalAt(const gp_Pnt& p, double low, double high, bool underside = false) const {
    static const std::set<std::string> roles = {"sill", "floor_girder", "rim_beam", "floor_beam", "eave_beam", "roof_beam",
                                                "purlin", "ridge", "beam", "girder"};
    for (const auto& h : pieces) {
      if (!h.hardware.empty() || !roles.count(h.role) || std::abs(h.from.Z() - h.to.Z()) > 1) continue;
      const double bottom = h.from.Z() - (h.anchorUp + 1) * h.section.depth / 2;
      if (underside ? std::abs(bottom - p.Z()) > 1 : (bottom > high || bottom + h.section.depth < low)) continue;
      const double dx = h.to.X() - h.from.X(), dy = h.to.Y() - h.from.Y(), length = std::hypot(dx, dy);
      if (length < 1) continue;
      const double along = ((p.X() - h.from.X()) * dx + (p.Y() - h.from.Y()) * dy) / length;
      const double across = std::abs((p.X() - h.from.X()) * dy - (p.Y() - h.from.Y()) * dx) / length;
      const double half = h.section.width / 2;
      if (along >= -half - 1 && along <= length + half + 1 && across <= half + 1) return true;
    }
    return false;
  }
  // Lane framegen (G-5, G-6; docs/lanes/framerules.md §5.1): which columns an opening takes, storey by storey.
  // - G-6: an opening whose edge lies within a column's section (wider than the columns' clear span by less than half
  //   a column: 例題G's 924 door between 910 columns) does not take that column: it stays as the opening's side column,
  //   told ("開口の幅が柱の内法を超えます").
  // - G-5: with omit_columns_in_openings, a column at a brace's end in the opening's storey stays (令45条3項), told as a
  //   conflict of the opening and the brace (which to move is the designer's call). A through column (通し柱) loses only
  //   the part in the storey of the opening: in a second-storey opening its first-storey part stays as a 管柱 (as
  //   keepUpperColumns() keeps the upper part of one in a first-storey opening); a corner one is told (令43条5項).
  // No value is made: the column's own section decides "within its section".
  json openingColumnNotes = json::array();
  std::set<std::pair<int, int>> upperDropped;
  bool upperCorner(int i, int j) const {
    return storeys == 2 && (upper.convexCorner(i, j) || upper.concaveCorner(i, j));  // lane upperfree: an L's too
  }
  // A through column whose second-storey part is in an opening: its first-storey part as a 管柱 under the beam over it.
  void lowerPartOnly(Piece& piece, int i, int j, const Opening& opening) {
    const gp_Pnt foot = piece.from.Z() <= piece.to.Z() ? piece.from : piece.to;
    gp_Pnt plan = foot;
    plan.SetZ(0);
    const auto over = beamOver(plan, foot.Z());
    const double top = over ? over->first : supportTop("second_fl") - section("rim_beam").depth;
    piece.role = "column";
    piece.section = section("column");
    piece.catalog = piece.section.catalog;
    piece.from = foot;
    piece.to = foot;
    piece.to.SetZ(top);
    piece.endLevel = over ? over->second : level("second_fl");
    piece.attributes["kept_from_through_column"] = piece.key;
    if (Piece* head = pieceByKey("column/" + std::to_string(i) + "/" + std::to_string(j) + "/head")) {
      head->from.SetZ(top);
      head->to.SetZ(top);
      head->startLevel = head->endLevel = piece.endLevel;
    }
    std::string text = "2階の開口（" + opening.host + " 開口" + std::to_string(opening.index) + "）にかかる通し柱 " + pointName(i, j) +
                       " は、2階の部分だけを省き、1階の部分を管柱 " + piece.key + " として残しました（omit_columns_in_openings）。";
    if (upperCorner(i, j))
      text += "2階の隅の柱です。令第43条第5項（2階建ての隅柱は通し柱。接合部を同等以上に補強した時を除く）に当たるので、開口の位置か補強を設計で確かめます。";
    warnings.push_back(text);
    openingColumnNotes.push_back({{"key", piece.key}, {"at", pointName(i, j)}, {"kind", "through_column_lower_kept"},
                                  {"opening", opening.host}, {"index", opening.index}, {"corner", upperCorner(i, j)}});
  }
  void openingConflicts(const std::set<std::string>& suppressed) {
    const bool omitColumns = inputs.value("omit_columns_in_openings", false);
    std::set<std::string> omitted;
    for (auto& piece : pieces) {
      if (piece.role != "column" && piece.role != "through_column" && piece.role != "brace") continue;
      if (suppressed.count(piece.key)) continue;
      // Lane framegen: a column (by its grid key column/i/j/s), storey by storey.
      int ci = -1, cj = -1, cs = 0;
      const bool gridColumn = (piece.role == "column" || piece.role == "through_column") &&
                              std::sscanf(piece.key.c_str(), "column/%d/%d/%d", &ci, &cj, &cs) == 3 &&
                              piece.key == columnKey(ci, cj, cs);
      if (gridColumn) {
        const Opening* hit[3] = {nullptr, nullptr, nullptr};  // by storey: an opening that takes it
        bool told = false;
        for (const auto& opening : openings) {
          const gp_Vec along(opening.along), start(opening.center, piece.from);
          const double across = start.X() * along.Y() - start.Y() * along.X();
          if (std::abs(across) > 1e-6) continue;
          const double at = start.Dot(along);
          // How far the opening reaches into the column's section along the wall (the stage-3 plan check's 2 mm).
          const double into = opening.inner / 2 - std::abs(at) + piece.section.width / 2;  // (lane roughopen1: of the opening itself; its frame's room: openingFits)
          if (into <= 2.0) continue;
          const double low = std::min(piece.from.Z(), piece.to.Z()), high = std::max(piece.from.Z(), piece.to.Z());
          if (high <= opening.innerBottom + 1e-6 || low >= opening.innerTop - 1e-6) continue;
          // G-6: the opening's edge within the column's section (its centre just inside the opening or just outside).
          if (opening.inner / 2 - std::abs(at) < piece.section.width / 2 - 1e-6) {
            piece.attributes["opening_edge_in_column"] = opening.host + " " + std::to_string(opening.index);
            const long long over = std::llround(into);
            warnings.push_back("開口の幅が柱の内法を超えます: " + hostLabel(opening.host) + " 開口" + std::to_string(opening.index) +
                               "（幅 " + std::to_string(std::llround(opening.inner)) + "）の縁が柱 " + pointName(ci, cj) + " の断面に " +
                               std::to_string(over) + " mm かかります。柱は開口の脇の柱として残しました。開口の幅か位置を設計で確かめます。");
            openingColumnNotes.push_back({{"key", piece.key}, {"at", pointName(ci, cj)}, {"kind", "opening_edge_in_column"},
                                          {"opening", opening.host}, {"index", opening.index}, {"overlap_mm", over}});
            continue;
          }
          if (!hit[opening.storey]) hit[opening.storey] = &opening;
        }
        const bool through = piece.role == "through_column";
        for (int s = 1; s <= 2; ++s) {
          const Opening* o = hit[s];
          if (!o || (!through && s != cs)) continue;
          if (!omitColumns || braceEnds[s].count({ci, cj})) {
            // As before (not asked to leave columns out), or G-5: a brace's end stays.
            piece.attributes["opening_conflict"] = omitColumns ? "brace_end" : "design_axis";
            piece.attributes["opening_host"] = o->host;
            piece.attributes["opening_index"] = std::to_string(o->index);
            if (omitColumns) {
              warnings.push_back("開口と筋かいの競合: 柱 " + pointName(ci, cj) + "（" + std::to_string(s) + "階）は筋かいの端なので、" +
                                 hostLabel(o->host) + " 開口" + std::to_string(o->index) +
                                 " の中でも残しました（令45条3項）。開口か筋かいのどちらを動かすかを設計で決めます。");
              openingColumnNotes.push_back({{"key", piece.key}, {"at", pointName(ci, cj)}, {"kind", "brace_end_in_opening"},
                                            {"storey", s}, {"opening", o->host}, {"index", o->index}});
            } else if (!told) {
              warnings.push_back("開口と柱・筋かいの設計芯が競合: " + piece.key + " / " + o->host + " 開口" + std::to_string(o->index) +
                                 "。支持条件を確認します。部材は自動削除していません。");
            }
            told = true;
          }
        }
        if (!omitColumns) continue;
        const bool drop1 = hit[1] && !braceEnds[1].count({ci, cj}) && (through || cs == 1);
        const bool drop2 = hit[2] && !braceEnds[2].count({ci, cj}) && (through || cs == 2);
        if (!through) {
          if ((cs == 1 && drop1) || (cs == 2 && drop2)) {
            omitted.insert(piece.key);
            const Opening* o = hit[cs];
            warnings.push_back("開口の中の柱を省きました: " + piece.key + " / " + o->host + " 開口" + std::to_string(o->index) +
                               "。開口の両側の柱・まぐさの支え方は設計で確かめます。");
          }
          continue;
        }
        if (drop1) {
          // The whole through column goes; keepUpperColumns() keeps its second-storey part unless that is taken too.
          omitted.insert(piece.key);
          warnings.push_back("開口の中の柱を省きました: " + piece.key + " / " + hit[1]->host + " 開口" + std::to_string(hit[1]->index) +
                             "。開口の両側の柱・まぐさの支え方は設計で確かめます。");
          if (drop2) upperDropped.insert({ci, cj});  // its upper part is in an opening too (G-5: unless a brace's end)
        } else if (drop2) {
          lowerPartOnly(piece, ci, cj, *hit[2]);
        }
        continue;
      }
      for (const auto& opening : openings) {
        const gp_Vec along(opening.along), delta(piece.from, piece.to);
        const gp_Vec start(opening.center, piece.from), endOffset(opening.center, piece.to);
        const auto across = [&](const gp_Vec& v) { return v.X() * along.Y() - v.Y() * along.X(); };
        if (std::abs(across(start)) > 1e-6 || std::abs(across(endOffset)) > 1e-6) continue;
        double first = 0, last = 1;
        const auto clip = [&](double a, double d, double low, double high) {
          low += 1e-6; high -= 1e-6;
          if (std::abs(d) < 1e-12) return a > low && a < high;
          double t0 = (low - a) / d, t1 = (high - a) / d;
          if (t0 > t1) std::swap(t0, t1);
          first = std::max(first, t0); last = std::min(last, t1);
          return first < last;
        };
        if (!clip(start.Dot(along), delta.Dot(along), -opening.inner / 2, opening.inner / 2) ||
            !clip(piece.from.Z(), delta.Z(), opening.innerBottom, opening.innerTop)) continue;
        // docs/343: asked to (omit_columns_in_openings), a column standing in a door or window is left out, with its
        // connections, as a designer would (the opening's lintel spans past it); a brace stays flagged.
        if (omitColumns && (piece.role == "column" || piece.role == "through_column")) {
          omitted.insert(piece.key);
          warnings.push_back("開口の中の柱を省きました: " + piece.key + " / " + opening.host + " 開口" + std::to_string(opening.index) +
                             "。開口の両側の柱・まぐさの支え方は設計で確かめます。");
          break;
        }
        piece.attributes["opening_conflict"] = "design_axis";
        piece.attributes["opening_host"] = opening.host;
        piece.attributes["opening_index"] = std::to_string(opening.index);
        warnings.push_back("開口と柱・筋かいの設計芯が競合: " + piece.key + " / " + opening.host +
                           " 開口" + std::to_string(opening.index) +
                           "。支持条件を確認します。部材は自動削除していません。");
        break;
      }
    }
    // Lane nobori7 (nobori5 §4 B'4): a column raised to a 棟木 and then left out in an opening is no 棟持ち柱: it
    // leaves the 登り梁 zone's raised_columns, is told there (omitted_in_openings), and the 棟木 loses that support.
    for (auto& note : noboriNotes) {
      if (!note.contains("raised_columns")) continue;
      json kept = json::array(), gone = json::array();
      for (const auto& r : note.at("raised_columns")) (omitted.count(r.at("column").get<std::string>()) ? gone : kept).push_back(r);
      if (gone.empty()) continue;
      note["raised_columns"] = kept;
      note["omitted_in_openings"] = gone;
      std::string list;
      for (const auto& r : gone) list += (list.empty() ? "" : "、") + r.at("column").get<std::string>();
      warnings.push_back("棟木まで伸ばした柱 " + list + " は開口の中にあるので省きました（omit_columns_in_openings）。棟木はそこで受けられません"
                         "（check_frame NOB-02 で支点間を確かめます）。");
    }
    if (!omitted.empty())
      pieces.erase(std::remove_if(pieces.begin(), pieces.end(),
                                  [&](const Piece& p) {
                                    for (const auto& key : omitted) {
                                      if (p.key == key || p.key.rfind(key + "/", 0) == 0) return true;
                                      // A first-storey column "column/i/j/1" has its connections at "column/i/j/foot|head".
                                      if (key.size() > 2 && key.compare(key.size() - 2, 2, "/1") == 0) {
                                        const std::string base = key.substr(0, key.size() - 2);
                                        if (p.key == base + "/foot" || p.key == base + "/head") return true;
                                      }
                                    }
                                    return false;
                                  }),
                   pieces.end());
    keepUpperColumns(omitted);
  }
  // Lane opening-columns (docs/406 決まった事・その 2 の 5, the owner's decision 2026-12-02): a through column (通し柱)
  // left out because a first-storey door or window is in it (omit_columns_in_openings) keeps its second-storey part
  // as a 管柱 (column/i/j/2, with its head and foot connections), unless that part is in a second-storey opening too.
  // Held up under it (a column or a beam under the second-floor beam there, as the beam supports of lane struct3), it
  // stands as any 管柱. Held by nothing (the usual case: the first-storey column under it is the one left out), it
  // still stands, on the 胴差 / floor beam over the opening (the owner's decision: the upper part does not vanish;
  // the integrator's call 2026-12-02, 案 B), and is told, never silently: a warning, the part's attribute
  // beam_over_opening (and carries_column on the beam under it), and check_frame TMB-01 not_evaluated
  // (column_on_beam_over_opening) with the column and the beam as targets. The beam's size is not evaluated.
  // inputs.through_column_upper_in_openings: "keep" (the default) or "drop" (as before: the whole through column
  // goes). Listed in kept_upper_columns.
  // Lane facepanel (M-7, docs/lanes/facepanel.md): the 面材 of a bearing wall as frame parts, inputs.panels
  // [{storey, from: [i, j], to: [u, v], wall, item, material, material_name, thickness_mm, nail, edge_spacing_mm,
  //   field_spacing_mm, exterior, grade, side, sheet_width_mm, sheet_height_mm}] (add_bearing_wall writes them):
  // - the sheets (wall_panel), one part each, on the face of the frame (outside on the outline; side positive /
  //   negative across an inner line), from the start of the interval in sheet widths and from the foot in sheet
  //   heights; each carries its material, thickness, nail and spacing (告示1100号 別表第二 (ろ)欄) as attributes;
  // - 告示1100号 第一第二号 (read 2026-12-15): a joint of the sheets lies on a 柱・間柱・はり・けた・胴差 or a 胴つなぎ set
  //   to back it. A vertical joint with no column or stud under it gets a stud of the joint section (both sheets are
  //   nailed to it: 45×105, 慣行・要確認); a sheet with more than field_support_max (500, 慣行) between its supports gets
  //   a stud in the middle (the その他の部分 is nailed to 柱及び間柱); a horizontal joint off the 横架材 gets 受け材
  //   (panel_blocking, 胴つなぎ) between the uprights.
  // - The foot: on the outline the 土台 (or the 胴差 for the second storey, from its middle); over a floor on an inner
  //   line, the floor's top (床勝ち: the frame does not judge it, check_frame PNL-02 says so). The head: the middle of
  //   the 胴差 / 床梁 over the first storey of two (the second storey's sheets start there), the middle of the 桁 at the
  //   top (the rafters' seat cuts the 桁's top edge).
  // Lane refbuild4 (docs/lanes/refbuild4.md): the sheets of two walls meeting in an inside corner (入隅), both on the
  // corner's sides, cannot both reach the column: each stops there, nailed to a 受け材 (a stud 45 thick, as deep as the
  // column) set against the column's side in its own wall. 45 thick is over the 3 cm of the notice's 受け材 (告示1100号
  // 第一第四号); a sheet with one side on a 受け材 and the rest on the frame is in none of its items: made, never counted
  // (check_wall_quantity 未評価). Where the other wall's sheets run on past the column (a T), they stay as they are and
  // the wall ending there stops over them. Two walls both running on through one column (a cross) are left meeting: refused.
  struct PanelFace {
    bool alongX = true;
    int floor = 1;
    double line = 0, lo = 0, hi = 0, sign = 1, t = 9, half = 0;
    std::string wall;
  };
  struct PanelCorner {
    double base = 0;   // the 受け材's near side, from the column's centre
    double start = 0;  // the sheet's edge, from the column's centre
    double thick = 45;
    std::string with;  // the other wall
    bool over = false;  // over the other wall's sheets, which run on past the column
  };
  static std::optional<PanelCorner> panelCorner(const std::vector<PanelFace>& faces, std::size_t n, bool atLow) {
    const PanelFace& e = faces[n];
    const double end = atLow ? e.lo : e.hi, into = atLow ? 1 : -1;
    // the sheets of a wall on that line and face, past `at` both ways
    const auto runsOn = [&](const PanelFace& f, double at) {
      bool below = false, above = false;
      for (const auto& g : faces)
        if (g.floor == f.floor && g.alongX == f.alongX && std::abs(g.line - f.line) < 1 && g.sign * f.sign > 0) {
          below |= g.lo < at - 1 && g.hi > at - 1;
          above |= g.hi > at + 1 && g.lo < at + 1;
        }
      return below && above;
    };
    for (std::size_t k = 0; k < faces.size(); ++k) {
      const PanelFace& o = faces[k];
      if (o.floor != e.floor || o.alongX == e.alongX || std::abs(o.line - end) > 1 || o.sign * into < 0) continue;
      if (e.line < o.lo - 1 || e.line > o.hi + 1 || (e.sign > 0 ? o.hi < e.line + 1 : o.lo > e.line - 1)) continue;
      const bool through = runsOn(o, e.line);
      if (runsOn(e, end)) continue;  // this one runs on: it stays
      PanelCorner c;
      c.with = o.wall;
      c.over = through;
      c.base = o.half + (through ? o.t : 0);
      // In an L the first wall's sheet goes into the corner, the second stops at its face; 2 mm between (慣行・要確認).
      c.start = o.half + (through || k < n ? o.t : 0) + 2;
      if (c.thick - (c.start - c.base) < 22.5) c.thick = 60;  // the sheet's hold on it
      return c;
    }
    return std::nullopt;
  }

  // Lane outerface1 (docs/lanes/outerface1.md): inputs.outer_beams "column_face": the 土台・胴差・桁 on the outline of the plan stand with
  // their outer faces at the columns' (a 120 one round 105 columns: 7.5 in), so that a sheet outside lies on them all; so does a column
  // of the outline of another size than most (a 120 通し柱 at a corner: 7.5 in both ways), which would hold the sheet off the rest. Their
  // lines (from, to) stay on the grid. "centre": their middles on the line, as always.
  json outerBeamNotes = nullptr;
  static double faceAt(const Piece& p, double sign, bool upright, bool alongX) {  // how far its face on that side is from the line
    return sign * (alongX ? p.shiftY : p.shiftX) + (upright ? std::max(p.section.width, p.section.depth) : p.section.width) / 2;
  }
  // Which way is out of the plan for what lies on grid line `at` from a to b, on the first of the outlines it is on: 0 on none, 2 both ways.
  int outOf(const std::vector<const Region*>& outlines, bool alongX, int at, double a, double b) const {
    for (const Region* r : outlines) {
      int sign = 0;
      for (int k = 0; k < (alongX ? nx : ny); ++k) {
        const double s0 = alongX ? x(k) : y(k), s1 = alongX ? x(k + 1) : y(k + 1);
        if (std::min(b, s1) - std::max(a, s0) < 1 || (alongX ? r->bayX(k, at) : r->bayY(at, k)) != 1) continue;
        const int out = (alongX ? r->cell(k, at) : r->cell(at, k)) ? -1 : 1;  // the cell on the + side is inside
        if (sign == -out) return 2;
        sign = out;
      }
      if (sign) return sign;
    }
    return 0;
  }
  std::string outerBeamsHow() const {
    return inputs.contains("outer_beams") && inputs.at("outer_beams").is_string() ? inputs.at("outer_beams").get<std::string>() : std::string(construction::kOuterBeamsDefault);
  }
  bool outerBeamsAtFaces() const { return outerBeamsHow() == "column_face"; }
  static bool upright(const Piece& p) { return p.hardware.empty() && (p.role == "column" || p.role == "through_column"); }
  // The plan's outlines a column is on, and which way is out of them there: along X (on a line along Y), along Y.
  std::pair<int, int> outOfOutlines(const Piece& c) const {
    const auto lineAt = [&](bool alongX, double line) {
      for (int k = 0; k <= (alongX ? ny : nx); ++k)
        if (std::abs((alongX ? y(k) : x(k)) - line) < 0.5) return k;
      return -1;
    };
    std::vector<const Region*> outlines;
    if (storeys == 2 && std::max(c.from.Z(), c.to.Z()) > height("second_fl") + 500) outlines.push_back(&upper);
    if (storeys == 1 || std::min(c.from.Z(), c.to.Z()) < height("second_fl") - 500) outlines.push_back(&full);
    std::pair<int, int> out{0, 0};
    if (const int at = lineAt(true, c.from.Y()); at >= 0) out.second = outOf(outlines, true, at, c.from.X() - 5, c.from.X() + 5);
    if (const int at = lineAt(false, c.from.X()); at >= 0) out.first = outOf(outlines, false, at, c.from.Y() - 5, c.from.Y() + 5);
    return out;
  }
  // The outer face the outline's timbers are set to: what most of its columns have.
  double outlineHalf() const {
    std::map<double, int> halves;
    for (const auto& c : pieces)
      if (upright(c) && outOfOutlines(c) != std::pair{0, 0}) ++halves[std::max(c.section.width, c.section.depth) / 2];
    double half = section("column").depth / 2;
    int most = 0;
    for (const auto& [h, n] : halves)
      if (n > most) most = n, half = h;
    return half;
  }
  // Lane outerdefault1: how far the second storey's wall's outer face is from its line, for what of a lower roof ends at it or is fixed
  // to it (垂木, 垂木掛け): the thickest of its uprights; with the outline's timbers at the columns' faces, that one face.
  double upperWallHalf() const {
    if (outerBeamsAtFaces()) return std::max(section("stud").depth / 2, outlineHalf());
    double half = section("stud").depth / 2;
    for (const char* role : {"column", "through_column"}) half = std::max(half, std::max(section(role).width, section(role).depth) / 2);
    return half;
  }
  void alignOuterBeams() {
    const std::string how = outerBeamsHow();
    need(!inputs.contains("outer_beams") || inputs.at("outer_beams").is_null() || (inputs.at("outer_beams").is_string() && (how == "centre" || how == "column_face")),
         "outer_beams must be centre or column_face");
    if (how == "centre") return;
    outerBeamNotes = {{"outer_beams", how}, {"aligned", json::object()}, {"offsets_mm", json::array()}, {"left", json::array()}};
    static const std::set<std::string> roles = {"sill", "rim_beam", "floor_beam", "eave_beam", "roof_beam"};
    const auto lineAt = [&](bool alongX, double line) {
      for (int k = 0; k <= (alongX ? ny : nx); ++k)
        if (std::abs((alongX ? y(k) : x(k)) - line) < 0.5) return k;
      return -1;
    };
    // The storey's outline it is on: a 土台 the first's; one higher the second's, else (the 下屋) the first's.
    const auto outlinesOf = [&](const Piece& p) {
      std::vector<const Region*> outlines;
      if (p.role != "sill" && storeys == 2) outlines.push_back(&upper);
      if (p.role == "sill" || storeys == 1 || p.from.Z() < height("eave_top") - 1000) outlines.push_back(&full);
      return outlines;
    };
    std::set<double> offsets;
    const auto moved = [&](const Piece& p, double by) {
      outerBeamNotes["aligned"][p.role] = outerBeamNotes["aligned"].value(p.role, 0) + 1;
      offsets.insert(std::round(std::abs(by) * 100) / 100);
    };
    const auto left = [&](const Piece& p) {
      outerBeamNotes["left"].push_back({{"key", p.key}, {"why", "外周の 2 つの辺に、外の向きを逆にして掛かる 1 本の材なので、芯のまま"}});
    };
    // The columns of the outlines: most of them give the face.
    struct Stand { Piece* p; int outX, outY; };  // out along X (on a line along Y), along Y
    std::vector<Stand> stands;
    for (auto& c : pieces) {
      if (!upright(c)) continue;
      const auto [outX, outY] = outOfOutlines(c);
      if (outX || outY) stands.push_back({&c, outX, outY});
    }
    const double half = outlineHalf();
    for (const auto& s : stands) {
      const double by = half - std::max(s.p->section.width, s.p->section.depth) / 2;
      if (std::abs(by) < 0.01) continue;
      if (s.outX == 2 || s.outY == 2) {
        left(*s.p);
        continue;
      }
      s.p->shiftX = s.outX * by, s.p->shiftY = s.outY * by;
      moved(*s.p, by);
    }
    for (auto& p : pieces) {
      if (!p.hardware.empty() || !roles.count(p.role) || std::abs(p.from.Z() - p.to.Z()) > 1e-6 || std::abs(p.roll) > 1e-9) continue;
      const bool alongX = std::abs(p.from.Y() - p.to.Y()) < 0.5;
      if (!alongX && std::abs(p.from.X() - p.to.X()) > 0.5) continue;
      const int at = lineAt(alongX, alongX ? p.from.Y() : p.from.X());
      if (at < 0) continue;
      const double a = alongX ? std::min(p.from.X(), p.to.X()) : std::min(p.from.Y(), p.to.Y()), b = alongX ? std::max(p.from.X(), p.to.X()) : std::max(p.from.Y(), p.to.Y());
      const auto outlines = outlinesOf(p);
      const int sign = outOf(outlines, alongX, at, a, b);
      const double by = half - p.section.width / 2;
      if (!sign || std::abs(by) < 0.01) continue;
      if (sign == 2) {
        left(p);
        continue;
      }
      (alongX ? p.shiftY : p.shiftX) = sign * by;
      moved(p, by);
      for (auto& s : pieces)  // the 登り梁 seated on it
        for (const auto& seat : s.seats) {
          const double to = seat.dx * p.shiftX + seat.dy * p.shiftY;
          if (seat.on != p.key || seat.cut >= s.cuts.size() || std::abs(to) < 1e-9) continue;
          const double run = by * by / to;
          for (auto& point : s.cuts[seat.cut]) point[0] += seat.per[0] * run, point[1] += seat.per[1] * run;
        }
    }
    // Lane outerdefault1: what ends at a face of a timber that moved ends at that face still (a partition's 土台 at the inner one, the
    // other 土台 of a corner at the outer one: it stood 7.5 in, and 7.5 out of the wall's face). Its end is cut; its line stays on the
    // grid, as the foundation under it does.
    for (auto& p : pieces) {
      if (!p.hardware.empty() || (p.role != "sill" && !roles.count(p.role)) || std::abs(p.from.Z() - p.to.Z()) > 1e-6) continue;
      const bool alongX = std::abs(p.from.Y() - p.to.Y()) < 0.5;
      if (!alongX && std::abs(p.from.X() - p.to.X()) > 0.5) continue;
      const double length = p.from.Distance(p.to), up = 4 * p.section.depth;
      for (const gp_Pnt* end : {&p.from, &p.to})
        for (const auto& q : pieces) {
          const double by = alongX ? q.shiftX : q.shiftY;
          if (std::abs(by) < 0.01 || !q.hardware.empty() || !roles.count(q.role) || (alongX ? std::abs(q.from.X() - q.to.X()) : std::abs(q.from.Y() - q.to.Y())) > 0.5) continue;
          const double at = alongX ? end->X() : end->Y(), line = alongX ? q.from.X() : q.from.Y(), along = alongX ? end->Y() : end->X();
          const double lo = alongX ? std::min(q.from.Y(), q.to.Y()) : std::min(q.from.X(), q.to.X()), hi = alongX ? std::max(q.from.Y(), q.to.Y()) : std::max(q.from.X(), q.to.X());
          if (std::abs(std::abs(at - line) - q.section.width / 2) > 0.5 || along < lo - p.section.width || along > hi + p.section.width) continue;
          if (q.from.Z() <= p.from.Z() - p.section.depth || q.from.Z() - q.section.depth >= p.from.Z()) continue;
          const gp_Pnt& other = end == &p.from ? p.to : p.from;
          // Over the other to its far face: only where the outline is, as a 土台 that is on it for a part goes on inside the plan: there
          // the next timber comes to this end from the other side (a 大引: it was left with nothing under it).
          if (((alongX ? other.X() : other.Y()) - line) * (at - line) < 0 && !outOf(outlinesOf(q), !alongX, lineAt(!alongX, line), along - half, along + half)) continue;
          const double in = by * ((alongX ? other.X() : other.Y()) > at ? 1 : -1);  // (the other way it is a little short of it: left)
          if (in > 0 && end == &p.from) p.cuts.push_back({{0, -up}, {in, -up}, {in, up}, {0, up}});
          if (in > 0 && end == &p.to) p.cuts.push_back({{length - in, -up}, {length, -up}, {length, up}, {length - in, up}});
          break;
        }
    }
    outerBeamNotes["offsets_mm"] = offsets;
    outerBeamNotes["column_half_mm"] = half;
    for (const auto& l : outerBeamNotes["left"])
      warnings.push_back("要確認：外周の材 " + l.at("key").get<std::string>() + " は、外の面を柱にそろえられません（" + l.at("why").get<std::string>() + "）");
  }

  // Which side of its line an entry of inputs.panels puts its sheets on.
  struct PanelSide {
    bool inPlan = true, known = true, outline = true, outsideNegative = false;
    double sign = 1;
  };
  static PanelSide panelSign(const json& e, bool alongX, int i, int j, int u, int v, const Region& plan) {
    PanelSide out;
    bool outsideKnown = false;
    for (int k = (alongX ? std::min(i, u) : std::min(j, v)); k < (alongX ? std::max(i, u) : std::max(j, v)); ++k) {
      const int bay = alongX ? plan.bayX(k, j) : plan.bayY(i, k);
      if (bay <= 0) out.inPlan = false;
      if (bay != 1) out.outline = false;
      else if (!outsideKnown) {
        outsideKnown = true;
        out.outsideNegative = alongX ? plan.cell(k, j) : plan.cell(i, k);  // the cell on the + side is inside
      }
    }
    const std::string side = e.contains("side") && e.at("side").is_string() ? e.at("side").get<std::string>() : std::string("outside");
    out.known = side == "outside" || side == "inside" || side == "positive" || side == "negative";
    if (out.outline) out.sign = (side == "inside") == out.outsideNegative ? 1 : -1;
    else out.sign = side == "negative" ? -1 : 1;
    if (out.outline && (side == "positive" || side == "negative")) out.sign = side == "negative" ? -1 : 1;
    if (e.contains("other_face") && e.at("other_face").is_boolean() && e.at("other_face").get<bool>()) out.sign = -out.sign;
    return out;
  }

  json panelNotes = json::array();
  void panels() {
    const json given = inputs.value("panels", json::array());
    need(given.is_array(), "panels must be an array");
    static const std::set<std::string> uprights = {"column", "through_column", "stud"};
    static const std::set<std::string> beams = {"sill", "rim_beam", "floor_beam", "eave_beam", "roof_beam"};
    static const std::set<std::string> floorParts = {"joist", "floor_sheathing", "floor_girder"};
    // Lane refbuild4: where every wall's sheets lie, for the corners (what is wrong in an entry is told below).
    std::vector<PanelFace> faces;
    for (const auto& e : given) {
      PanelFace f;
      const auto pair = [&](const char* k) {
        return e.is_object() && e.contains(k) && e.at(k).is_array() && e.at(k).size() == 2 && e.at(k)[0].is_number_integer() && e.at(k)[1].is_number_integer();
      };
      if (!pair("from") || !pair("to")) {
        faces.push_back(f);
        continue;
      }
      const int i = e.at("from")[0], j = e.at("from")[1], u = e.at("to")[0], v = e.at("to")[1];
      const auto inside = [&](int a, int b) { return a >= 0 && a <= nx && b >= 0 && b <= ny; };
      if ((i != u && j != v) || !inside(i, j) || !inside(u, v)) {
        faces.push_back(f);
        continue;
      }
      f.floor = e.contains("storey") && e.at("storey").is_number_integer() ? e.at("storey").get<int>() : 1;
      f.alongX = j == v;
      f.line = f.alongX ? y(j) : x(i);
      f.lo = f.alongX ? x(std::min(i, u)) : y(std::min(j, v));
      f.hi = f.alongX ? x(std::max(i, u)) : y(std::max(j, v));
      f.wall = e.value("wall", std::string());
      f.t = e.contains("thickness_mm") && e.at("thickness_mm").is_number() ? std::max(3.0, e.at("thickness_mm").get<double>()) : 9;
      f.sign = panelSign(e, f.alongX, i, j, u, v, f.floor == 1 ? full : upper).sign;
      for (const auto& p : pieces) {
        if (!p.hardware.empty() || (!uprights.count(p.role) && !beams.count(p.role))) continue;
        const auto across = [&](const gp_Pnt& q) { return std::abs((f.alongX ? q.Y() : q.X()) - f.line); };
        const auto along = [&](const gp_Pnt& q) { return f.alongX ? q.X() : q.Y(); };
        if (across(p.from) > 1 || across(p.to) > 1) continue;
        if (std::max(along(p.from), along(p.to)) < f.lo - 1 || std::min(along(p.from), along(p.to)) > f.hi + 1) continue;
        f.half = std::max(f.half, faceAt(p, f.sign, uprights.count(p.role) > 0, f.alongX));
      }
      if (f.half <= 0) f.half = section("column").depth / 2;
      faces.push_back(f);
    }
    int n = 0;
    for (const auto& e : given) {
      need(e.is_object() && e.contains("from") && e.contains("to"), "panels needs {storey, from: [i, j], to: [u, v]}");
      const int floor = integer(e, "storey", 1, 1, storeys);
      const json a = e.at("from"), b = e.at("to");
      need(a.is_array() && b.is_array() && a.size() == 2 && b.size() == 2, "panel endpoints need grid index pairs");
      const int i = a[0], j = a[1], u = b[0], v = b[1];
      const Region& reach = floor == 2 ? upper : full;  // lane upperfree: over an overhang too
      need((reach.contains(i, j) || full.contains(i, j)) && (reach.contains(u, v) || full.contains(u, v)) &&
               (i == u || j == v) && (i != u || j != v),
           "panel must be on one grid line");
      const bool alongX = j == v;
      const Region plan = floor == 1 ? full : upper;
      const std::string wall = e.value("wall", "panel" + std::to_string(n));
      // Lane refbuild1: the 面材 of the same wall's other face (両面: 告示1100号 別表第十一(一)), its parts under keys of their own.
      const bool otherFace = e.value("other_face", false);
      const std::string key0 = "panel/" + wall + (otherFace ? "/face2" : "");
      ++n;
      const double line = alongX ? y(j) : x(i);
      const double lo = alongX ? x(std::min(i, u)) : y(std::min(j, v)), hi = alongX ? x(std::max(i, u)) : y(std::max(j, v));
      const auto pt = [&](double s, double off, double z) { return alongX ? gp_Pnt(s, line + off, z) : gp_Pnt(line + off, s, z); };
      const auto alongOf = [&](const gp_Pnt& p) { return alongX ? p.X() : p.Y(); };
      const auto acrossOf = [&](const gp_Pnt& p) { return alongX ? p.Y() - line : p.X() - line; };
      // The side: the outline's outside, or the one asked for.
      const PanelSide where = panelSign(e, alongX, i, j, u, v, plan);
      need(where.inPlan, "panel is outside the plan of storey " + std::to_string(floor));
      need(where.known, "panel side must be outside, inside, positive or negative");
      const bool outline = where.outline, outsideNegative = where.outsideNegative;
      const double sign = where.sign;
      // Lane wallrates: a ラスシート's 角波亜鉛鉄板 is 0.4 mm (告示1100号 別表第二 (十四)): taken as given (the sheet's
      // attributes), drawn 3 mm thick at least (a solid that thin is not a part the checks can read).
      const double given = num(e, "thickness_mm", 9);
      need(given > 0 && given <= 50, "panel thickness_mm must be over 0 and 50 at most");
      const double t = std::max(3.0, given);
      const double width = num(e, "sheet_width_mm", 910), tall = num(e, "sheet_height_mm", 3030);
      need(width >= 300 && width <= 3000 && tall >= 600 && tall <= 4000, "panel sheet size must be 300-3000 x 600-4000 mm");
      // The parts on this line, in this interval (index: pieces grow below).
      const auto onLine = [&](const Piece& p) {
        if (!p.hardware.empty()) return false;
        if (std::abs(acrossOf(p.from)) > 1 || std::abs(acrossOf(p.to)) > 1) return false;
        const double s0 = std::min(alongOf(p.from), alongOf(p.to)), s1 = std::max(alongOf(p.from), alongOf(p.to));
        return s1 >= lo - 1 && s0 <= hi + 1;
      };
      const auto zRange = [&](const Piece& p) {
        if (std::abs(p.from.Z() - p.to.Z()) > 1e-6) return std::make_pair(std::min(p.from.Z(), p.to.Z()), std::max(p.from.Z(), p.to.Z()));
        const double d = p.section.depth;
        return p.anchorUp == 1 ? std::make_pair(p.from.Z() - d, p.from.Z()) : std::make_pair(p.from.Z() - d / 2, p.from.Z() + d / 2);
      };
      const std::string base = floor == 1 ? "sill_top" : "second_fl", top = floor == 1 && storeys == 2 ? "second_fl" : "eave_top";
      const std::string stage = floor == 1 ? "1階軸組" : "2階軸組";
      // The uprights' foot and head (as verticals() makes the studs).
      const double footZ = studFoot(floor), beamFoot = floor == 1 ? height("sill_top") : supportTop("second_fl"), headZ = supportTop(top) - section(top == "second_fl" ? "floor_beam" : "eave_beam").depth;
      // The 横架材 under and over: the beams on the line whose top is at the foot / underside at the head.
      double bottom = 0, topZ = 0, half = 0;
      bool haveBottom = false, haveTop = false;
      // Lane wallrates3 (code review 2026-12-20, 3): where along the interval the 横架材 under the foot runs (one touching
      // the interval's end only runs over none of it): the 床勝ち 受け材 and the sheets standing on them only there.
      std::vector<std::pair<double, double>> under;
      for (const auto& p : pieces) {
        if (!onLine(p) || std::abs(p.from.Z() - p.to.Z()) > 1e-6) continue;
        if (!beams.count(p.role)) continue;
        const auto [z0, z1] = zRange(p);
        half = std::max(half, faceAt(p, sign, false, alongX));
        if (std::abs(z1 - beamFoot) < 5) {
          const double a0 = std::max(lo, std::min(alongOf(p.from), alongOf(p.to))), a1 = std::min(hi, std::max(alongOf(p.from), alongOf(p.to)));
          if (a1 - a0 > 1) under.push_back({a0, a1});
        }
        if (std::abs(z1 - beamFoot) < 5 && !haveBottom) {
          haveBottom = true;
          bottom = floor == 1 ? z0 : (z0 + z1) / 2;
        }
        if (std::abs(z0 - headZ) < 5 && !haveTop) {
          haveTop = true;
          topZ = (z0 + z1) / 2;
        }
      }
      // Lane refbuild2: where a 土台・胴差・梁 across this line runs through and the one along it stops at its sides, the
      // crossing one is the 横架材 there (its own width only).
      for (const auto& p : pieces) {
        if (!p.hardware.empty() || !beams.count(p.role) || std::abs(p.from.Z() - p.to.Z()) > 1e-6) continue;
        if (std::abs(alongOf(p.from) - alongOf(p.to)) > 1 || std::min(acrossOf(p.from), acrossOf(p.to)) > 1 ||
            std::max(acrossOf(p.from), acrossOf(p.to)) < -1 || std::abs(zRange(p).second - beamFoot) >= 5)
          continue;
        const double a0 = std::max(lo, alongOf(p.from) - p.section.width / 2), a1 = std::min(hi, alongOf(p.from) + p.section.width / 2);
        if (a1 - a0 > 1) under.push_back({a0, a1});
      }
      for (const auto& p : pieces)
        if (onLine(p) && uprights.count(p.role)) half = std::max(half, faceAt(p, sign, true, alongX));
      // Lane outerface1: a stud put in for the sheets is as deep as the frame is on both sides of the line; beside 横架材 set to the
      // columns' outer face, as the columns.
      double studDepth = 2 * half;
      for (const auto& p : pieces)
        if (onLine(p) && p.shifted()) studDepth = section("column").depth;
      if (!haveBottom) {
        bottom = floor == 1 ? footZ - section("sill").depth : footZ - section("floor_beam").depth / 2;
        warnings.push_back("面材 " + wall + "：足元の横架材（土台・胴差）が見つかりません。面材の下端は推定です（check_frame PNL-02 で確かめます）");
      }
      if (!haveTop) {
        topZ = headZ + section(top == "second_fl" ? "floor_beam" : "eave_beam").depth / 2;
        warnings.push_back("面材 " + wall + "：頭の横架材（胴差・梁・桁）が見つかりません。面材の上端は推定です（check_frame PNL-02 で確かめます）");
      }
      if (half <= 0) half = section("column").depth / 2;
      const double off = sign * (half + t / 2);
      // Over a floor on that side (an inner line): the sheet stands on the floor (床勝ち).
      bool onFloor = false;
      const double faceLo = sign > 0 ? half : -half - t, faceHi = sign > 0 ? half + t : -half;
      for (const auto& p : pieces) {
        if (!p.hardware.empty() || !floorParts.count(p.role)) continue;
        // its box in plan and height
        const double w = p.section.width / 2;
        const double ax0 = std::min(alongOf(p.from), alongOf(p.to)), ax1 = std::max(alongOf(p.from), alongOf(p.to));
        const double cx0 = std::min(acrossOf(p.from), acrossOf(p.to)), cx1 = std::max(acrossOf(p.from), acrossOf(p.to));
        const bool runsAlong = std::abs(alongOf(p.from) - alongOf(p.to)) > std::abs(acrossOf(p.from) - acrossOf(p.to));
        const double s0 = runsAlong ? ax0 : ax0 - w, s1 = runsAlong ? ax1 : ax1 + w;
        const double c0 = runsAlong ? cx0 - w : cx0, c1 = runsAlong ? cx1 + w : cx1;
        if (s1 <= lo + 1 || s0 >= hi - 1 || c1 <= faceLo + 0.5 || c0 >= faceHi - 0.5) continue;
        const auto [z0, z1] = zRange(p);
        if (z1 <= bottom + 0.5 || z0 >= topZ - 0.5) continue;
        bottom = std::max(bottom, z1);
        onFloor = true;
      }
      need(topZ - bottom > 300, "panel " + wall + " has no height between its 横架材");
      // The sheets: columns along from lo, rows up from the bottom.
      // (lane refbuild4: from the inside corner at an end, the joints where they were)
      const auto cornerLow = panelCorner(faces, static_cast<std::size_t>(n - 1), true), cornerHigh = panelCorner(faces, static_cast<std::size_t>(n - 1), false);
      const double sheetLo = lo + (cornerLow ? cornerLow->start : 0), sheetHi = hi - (cornerHigh ? cornerHigh->start : 0);
      need(sheetHi - sheetLo >= 300, "panel " + wall + " is too short between its inside corners");
      std::vector<double> cols{sheetLo}, rows{bottom};
      for (double next = lo + width; cols.back() < sheetHi - 1; next += width) cols.push_back(std::min(sheetHi, next));
      if (sheetHi - cols[cols.size() - 2] < 1) cols.pop_back();
      while (rows.back() < topZ - 1) rows.push_back(std::min(topZ, rows.back() + tall));
      // Lane blankwalk1: a sheet that reaches the 横架材 over it (15 mm of it at least, as PNL-02 asks) is the last one: what is left to the
      // beam's middle was a strip of a next sheet, lying on the beam only with no post at its sides (10 mm in a wall 3,000 high).
      if (haveTop && rows.size() > 2 && rows[rows.size() - 2] >= headZ + 15) rows.pop_back(), topZ = rows.back();
      // The uprights now on the line (index, along, half width along).
      struct Up { double s, w; };
      const auto uprightsNow = [&]() {
        std::vector<Up> out;
        for (const auto& p : pieces) {
          if (!onLine(p) || !uprights.count(p.role) || std::abs(alongOf(p.from) - alongOf(p.to)) > 1) continue;
          const double z0 = std::min(p.from.Z(), p.to.Z()), z1 = std::max(p.from.Z(), p.to.Z());
          if (std::min(z1, topZ) - std::max(z0, bottom) < 0.5 * (topZ - bottom)) continue;  // a short part (under a window)
          const bool deepAcross = std::abs(p.roll) < 1e-9 ? alongX : !alongX;  // roll 0: width along X
          out.push_back({alongOf(p.from), (deepAcross ? p.section.width : p.section.depth) / 2});
        }
        return out;
      };
      json note = {{"wall", wall}, {"storey", floor}, {"from", pointName(i, j)}, {"to", pointName(u, v)},
                   {"side", outline ? ((sign < 0) == outsideNegative ? "outside" : "inside") : (sign > 0 ? "positive" : "negative")},
                   {"outline", outline}, {"bottom", std::round(bottom)}, {"top", std::round(topZ)},
                   {"sheets", (cols.size() - 1) * (rows.size() - 1)}, {"columns", cols.size() - 1}, {"rows", rows.size() - 1},
                   {"joint_studs", json::array()}, {"field_studs", json::array()}, {"blocking", json::array()}};
      // Lane houses7 (F-3): an opening put in the wall since: the sheets and their studs stand across it.
      for (const auto& o : openings) {
        if (std::abs(alongOf(o.center.Translated(gp_Vec(o.along))) - alongOf(o.center)) < 0.999 || std::abs(acrossOf(o.center)) > 100) continue;
        if (std::min(alongOf(o.center) + o.inner / 2, hi) - std::max(alongOf(o.center) - o.inner / 2, lo) <= 1) continue;
        if (o.innerTop <= bottom + 1 || o.innerBottom >= topZ - 1) continue;
        warnings.push_back("耐力壁 " + wall + "（" + std::to_string(floor) + "階）の区間に開口があります: " + hostLabel(o.host) + " 開口" +
                           std::to_string(o.index) + "。面材と、面材を留める間柱は、開口をふさぐ形のままです（自動では消しません。作り直しても直りません）。"
                           "開口を動かすか、耐力壁を外して別の所に入れ直してから、架構を作り直します。");
        note["opening_in_wall"].push_back({{"opening", o.host}, {"index", o.index}});
      }
      if (onFloor) note["on_floor"] = true;
      if (otherFace) note["other_face"] = true;
      const geom::Section jointSec = construction::section("TIMBER-45x105", patch);
      const auto studAt = [&](double s, const std::string& key, std::optional<geom::Section> sec, const char* support = nullptr) {
        // A stud crossing it gives way (the new one takes its place).
        const double w = (sec ? sec->width : section("stud").width) / 2;
        for (auto it = pieces.begin(); it != pieces.end();)
          if (it->role == "stud" && it->hardware.empty() && onLine(*it) && std::abs(alongOf(it->from) - alongOf(it->to)) < 1 &&
              std::abs(alongOf(it->from) - s) < w + it->section.width / 2 && std::min(it->from.Z(), it->to.Z()) < topZ &&
              std::max(it->from.Z(), it->to.Z()) > bottom) {
            note["studs_replaced"].push_back(it->key);
            keys.erase(it->key);
            it = pieces.erase(it);
          } else
            ++it;
        member("stud", key, pt(s, 0, footZ), pt(s, 0, headZ), base, top, stage, 0, sec, alongX ? 0.0 : M_PI / 2);
        pieces.back().attributes["bearing_wall"] = wall;
        pieces.back().attributes["panel_support"] = support ? support : sec ? "joint" : "field";
      };
      // Lane refbuild4: the 受け材 in the inside corners (one for both faces of the wall).
      for (const bool low : {true, false}) {
        const auto& c = low ? cornerLow : cornerHigh;
        if (!c) continue;
        const double s = low ? lo + c->base + c->thick / 2 : hi - c->base - c->thick / 2;
        bool there = false;
        for (const auto& p : pieces) {
          const auto a = p.attributes.find("panel_support");
          there |= a != p.attributes.end() && a->second == "corner" && onLine(p) && std::abs(alongOf(p.from) - s) < 1 &&
                   std::min(p.from.Z(), p.to.Z()) < topZ && std::max(p.from.Z(), p.to.Z()) > bottom;
        }
        const std::string key = "stud/" + std::to_string(floor) + "/" + key0 + "/corner/" + (low ? "low" : "high");
        const std::string at = pointName(alongX ? (low ? std::min(i, u) : std::max(i, u)) : i, alongX ? j : (low ? std::min(j, v) : std::max(j, v)));
        if (!there) {
          geom::Section sec = jointSec;
          if (std::abs(c->thick - sec.width) > 0.1 || std::abs(studDepth - sec.depth) > 0.1) {
            sec = geom::Section();
            sec.width = c->thick;
            sec.depth = studDepth;
          }
          studAt(s, key, sec, "corner");
          // 告示1100号 第一第四号's 受け材: N75 / NZ75, 12 / 20 / 30 cm apart by the material (別表第三)
          const std::string item = e.value("item", std::string());
          pieces.back().attributes["receiver_nail"] = "N75";
          pieces.back().attributes["receiver_nail_spacing_mm"] = item == "1" ? "120" : item == "2" || item == "3" ? "200" : "300";
          pieces.back().attributes["receiver_thickness_mm"] = keyNumber(c->thick);
          pieces.back().attributes["corner_with"] = c->with;
          pieces.back().attributes["corner_at"] = (storeys == 1 ? std::string() : std::to_string(floor) + "階 ") + at;
        }
        note["corners"].push_back({{"at", at}, {"with", c->with}, {"over_the_other", c->over}, {"stud", key},
                                   {"thickness_mm", c->thick}, {"status", "not_evaluated"}});
        warnings.push_back("要確認：耐力壁 " + wall + " の面材は、" + at + " の入隅で耐力壁 " + c->with + " の面材" +
                           (c->over ? "（柱を越えて続く）の上から当てた" : "と当たるので手前で止め、柱の脇に入れた") + "受け材（見付 " + mm(c->thick) +
                           "）に留めます。周の 1 辺だけ受け材にする壁は、告示1100号に当てはまる号が無いので壁量に数えません（未評価）。");
      }
      // Joints between the columns of sheets.
      for (std::size_t k = 1; k + 1 < cols.size(); ++k) {
        bool held = false;
        for (const auto& up : uprightsNow()) held |= std::abs(up.s - cols[k]) <= up.w - 1;
        if (held) continue;
        const std::string key = "stud/" + std::to_string(floor) + "/" + key0 + "/joint/" + std::to_string(k);
        studAt(cols[k], key, jointSec);
        note["joint_studs"].push_back(key);
      }
      // A support in each sheet's field at most field_support_max apart.
      const double fieldMax = 500;
      for (std::size_t k = 0; k + 1 < cols.size(); ++k)
        for (int guard = 0; guard < 8; ++guard) {
          std::vector<double> at{cols[k], cols[k + 1]};
          for (const auto& up : uprightsNow())
            if (up.s > cols[k] + 1 && up.s < cols[k + 1] - 1) at.push_back(up.s);
          std::sort(at.begin(), at.end());
          double gap = 0, mid = 0;
          for (std::size_t q = 0; q + 1 < at.size(); ++q)
            if (at[q + 1] - at[q] > gap) gap = at[q + 1] - at[q], mid = (at[q] + at[q + 1]) / 2;
          if (gap <= fieldMax + 1) break;
          const std::string key = "stud/" + std::to_string(floor) + "/" + key0 + "/field/" + std::to_string(k) + "/" + std::to_string(guard);
          studAt(mid, key, std::nullopt);
          note["field_studs"].push_back(key);
        }
      // Horizontal joints off a 横架材: 受け材 between the uprights.
      for (std::size_t r = 1; r + 1 < rows.size(); ++r) {
        bool onBeam = false;
        for (const auto& p : pieces)
          if (onLine(p) && beams.count(p.role) && std::abs(p.from.Z() - p.to.Z()) < 1e-6) {
            const auto [z0, z1] = zRange(p);
            onBeam |= rows[r] >= z0 + 15 && rows[r] <= z1 - 15;
          }
        // The other face's joint at the same height is on the 受け材 made for the first face (lane refbuild1).
        if (otherFace)
          for (const auto& p : pieces)
            if (onLine(p) && p.role == "panel_blocking" && std::abs(p.from.Z() - p.to.Z()) < 1e-6) {
              const auto [z0, z1] = zRange(p);
              onBeam |= rows[r] >= z0 - 1 && rows[r] <= z1 + 1;
            }
        if (onBeam) continue;
        auto ups = uprightsNow();
        std::sort(ups.begin(), ups.end(), [](const Up& p, const Up& q) { return p.s < q.s; });
        for (std::size_t q = 0; q + 1 < ups.size(); ++q) {
          const double s0 = ups[q].s + ups[q].w, s1 = ups[q + 1].s - ups[q + 1].w;
          if (s1 - s0 < 10 || ups[q + 1].s < lo - 1 || ups[q].s > hi + 1) continue;
          const std::string key = "blocking/" + std::to_string(floor) + "/" + key0 + "/" + std::to_string(r) + "/" + std::to_string(q);
          member("panel_blocking", key, pt(s0, 0, rows[r]), pt(s1, 0, rows[r]), base, top, stage, 0, std::nullopt, M_PI / 2);
          pieces.back().attributes["bearing_wall"] = wall;
          note["blocking"].push_back(key);
        }
      }
      // Lane wallrates2: a sheet standing on the floor (床勝ち) is 告示1100号 第一第六号 (447号 新旧対照表 p.5, 別表第四
      // pp.24-27, read 2026-12-18): 受け材 of 3 cm × 4 cm at least (6 cm wide for 別表第四 (一)〜(三)) nailed from over the floor
      // board into the 横架材 under it with N75 / NZ75 (12 / 20 / 30 cm apart at most). Made between the uprights on the floor,
      // its 30 upright, its width across the wall flush with the uprights' face on the sheet's side (慣行・要確認); only for a
      // material 別表第四 has and with a 横架材 under the line (else none, told: the wall is not counted).
      std::sort(under.begin(), under.end());
      const auto overBeam = [&](double a, double b) {  // [a, b] has the 横架材 under it all along (joints 2 mm apart at most)
        double reach = a;
        for (const auto& [s0, s1] : under)
          if (s0 <= reach + 2) reach = std::max(reach, s1);
        return reach >= b - 2;
      };
      bool received = false;
      if (onFloor) {
        const json& fr = construction::panelData().at("floor_receiver");
        const std::string item = e.value("item", std::string());
        if (!fr.at("items").contains(item)) {
          note["floor_receiver"] = "none: 告示1100号 別表第四に無い材料（別表第二 " + item + "）";
        } else if (!haveBottom) {
          note["floor_receiver"] = "none: 床の下に横架材（土台・胴差・梁）が無い";
        } else {
          const json& rw = fr.at("items").at(item);
          geom::Section rs;
          rs.width = rw.at("receiver_width_min_mm").get<double>();
          rs.depth = fr.at("layout").at("thickness_mm").get<double>();
          const double across = sign * (half - rs.width / 2), zc = bottom + rs.depth / 2;
          auto ups = uprightsNow();
          std::sort(ups.begin(), ups.end(), [](const Up& p, const Up& q) { return p.s < q.s; });
          json made = json::array();
          for (std::size_t q = 0; q + 1 < ups.size(); ++q) {
            const double s0 = ups[q].s + ups[q].w, s1 = ups[q + 1].s - ups[q + 1].w;
            if (s1 - s0 < 10 || ups[q + 1].s < lo - 1 || ups[q].s > hi + 1) continue;
            if ((cornerLow && s0 < lo + cornerLow->base) || (cornerHigh && s1 > hi - cornerHigh->base)) continue;  // beside the corner's 受け材
            if (!overBeam(std::max(s0, lo), std::min(s1, hi))) {  // lane wallrates3: no 横架材 under this bay
              note["floor_receiver_gaps"].push_back({std::round(s0), std::round(s1)});
              continue;
            }
            const std::string key = "receiver/" + std::to_string(floor) + "/" + key0 + "/" + std::to_string(q);
            member("panel_blocking", key, pt(s0, across, zc), pt(s1, across, zc), base, top, stage, 0, rs, 0.0);
            Piece& rec = pieces.back();
            rec.attributes["bearing_wall"] = wall;
            rec.attributes["panel_support"] = "floor_receiver";
            if (otherFace) rec.attributes["panel_face"] = "2";
            rec.attributes["receiver_row"] = "告示1100号 別表第四" + rw.at("row").get<std::string>();
            rec.attributes["receiver_nail"] = fr.at("nails").at(0).get<std::string>();
            rec.attributes["receiver_nail_spacing_mm"] = keyNumber(rw.at("nail_spacing_max_mm").get<double>());
            made.push_back(key);
          }
          received = !made.empty();
          note["floor_receivers"] = made;
        }
      }
      // Lane refbuild2: the まぐさ・窓台 of a wall across this one, ending at a column of this line from the sheets' side: the
      // sheet is cut around their ends (checks.json panel_notch_opening). The notice's nails go on at its spacing past the
      // cut only when the cut is shorter than it (15 mm of board kept over and under, 慣行): told by each sheet
      // (panel_notch: the gap it leaves in the nails; "hole" when the cut is inside the sheet), judged by the wall quantity.
      struct Cut { double s0, s1, z0, z1; std::string key; std::optional<double> edgeGap = std::nullopt; bool brace = false; };
      std::vector<Cut> cutsBy;
      for (const auto& p : pieces) {
        if (!p.hardware.empty() || (p.role != "lintel" && p.role != "window_sill") || std::abs(p.from.Z() - p.to.Z()) > 1e-6) continue;
        if (std::abs(alongOf(p.from) - alongOf(p.to)) > 1) continue;  // across this line
        const double c0 = std::min(acrossOf(p.from), acrossOf(p.to)), c1 = std::max(acrossOf(p.from), acrossOf(p.to));
        if (c1 <= faceLo + 0.5 || c0 >= faceHi - 0.5) continue;
        const double s = alongOf(p.from), w = p.section.width / 2;
        const auto [z0, z1] = zRange(p);
        if (s + w > lo + 1 && s - w < hi - 1 && z1 > bottom + 0.5 && z0 < topZ - 0.5) cutsBy.push_back({s - w, s + w, z0, z1, p.key});
      }
      // Lane houses6a: the roof's own members that come into the wall through the sheets, level or sloping, square or not
      // (checks.json panel_notch_roof): cut the same, by where each is within the sheets' thickness.
      // Lane houses6fix: and the 火打 at a corner, let through askew by the check (panel_notch) but not told on the sheet: the wall
      // was counted with nothing said of the nails there.
      static const std::set<std::string> roofIn = {"ridge", "hip_rafter", "valley_rafter", "purlin", "sloped_beam", "eave_arm", "blocking", "horizontal_brace"};
      for (const auto& p : pieces) {
        if (!p.hardware.empty() || !roofIn.count(p.role)) continue;
        const double c0 = acrossOf(p.from), c1 = acrossOf(p.to), run = std::hypot(p.to.X() - p.from.X(), p.to.Y() - p.from.Y());
        if (run < 1 || std::abs(c1 - c0) < run / 2) continue;  // along the wall: no notch
        double ta = (faceLo - c0) / (c1 - c0), tb = (faceHi - c0) / (c1 - c0);
        if (ta > tb) std::swap(ta, tb);
        ta = std::max(ta, 0.0), tb = std::min(tb, 1.0);
        if ((tb - ta) * std::abs(c1 - c0) < 0.5) continue;
        const double rise = (p.to.Z() - p.from.Z()) / run, high = p.section.depth * std::sqrt(1 + rise * rise);
        const double w = p.section.width / 2 * run / std::abs(c1 - c0);
        const auto s = [&](double at) { return alongOf(p.from) + (alongOf(p.to) - alongOf(p.from)) * at; };
        const auto z = [&](double at) { return p.from.Z() + (p.to.Z() - p.from.Z()) * at + (p.anchorUp == 1 ? 0 : high / 2); };
        const double s0 = std::min(s(ta), s(tb)) - w, s1 = std::max(s(ta), s(tb)) + w;
        const double z1 = std::min(topZ, std::max(z(ta), z(tb))), z0 = std::max(bottom, std::min(z(ta), z(tb)) - high);
        if (s1 <= lo + 1 || s0 >= hi - 1 || z1 - z0 <= 0.5) continue;
        cutsBy.push_back({s0, s1, z0, z1, p.key});
        // Lane houses6fix: a 火打 comes in at the 横架材 the sheet's top or foot is nailed to: a notch in that edge, not a hole. The
        // edge's nails go on past it, 15 mm clear, where the 横架材 has 15 mm of wood left there too; else its width is without nails.
        cutsBy.back().brace = p.role == "horizontal_brace";
        if (p.role != "horizontal_brace" || (z1 < topZ - 0.5 && z0 > bottom + 0.5)) continue;
        double gap = s1 - s0 + 30;
        for (const auto& b : pieces) {
          if (!onLine(b) || !beams.count(b.role) || std::abs(b.from.Z() - b.to.Z()) > 1e-6) continue;
          if (std::min(alongOf(b.from), alongOf(b.to)) > s0 || std::max(alongOf(b.from), alongOf(b.to)) < s1) continue;
          const auto [b0, b1] = zRange(b);
          const double edge = z1 >= topZ - 0.5 ? topZ : bottom;  // the 横架材 that edge is nailed to
          if (b0 > edge + 0.5 || b1 < edge - 0.5) continue;
          if (z1 >= topZ - 0.5 ? z0 - b0 >= 30 : b1 - z1 >= 30) gap = 30;
        }
        cutsBy.back().edgeGap = gap;
      }
      // The sheets.
      for (std::size_t r = 0; r + 1 < rows.size(); ++r)
        for (std::size_t k = 0; k + 1 < cols.size(); ++k) {
          geom::Section s;
          s.width = cols[k + 1] - cols[k];
          s.depth = t;
          const double mid = (cols[k] + cols[k + 1]) / 2;
          const std::string key = key0 + "/" + std::to_string(floor) + "/" + std::to_string(r) + "/" + std::to_string(k);
          member("wall_panel", key, pt(mid, off, rows[r]), pt(mid, off, rows[r + 1]), base, top, stage, 0, s,
                 alongX ? 0.0 : M_PI / 2);
          Piece& sheet = pieces.back();
          sheet.attributes["bearing_wall"] = wall;
          sheet.attributes["panel_sheet"] = std::to_string(r) + "," + std::to_string(k);
          if (otherFace) sheet.attributes["panel_face"] = "2";
          for (const char* k2 : {"item", "material", "material_name", "nail", "grade", "row", "class"})  // class: lane wallrates
            if (e.contains(k2) && e.at(k2).is_string()) sheet.attributes[std::string("panel_") + k2] = e.at(k2).get<std::string>();
          for (const char* k2 : {"thickness_mm", "edge_spacing_mm", "field_spacing_mm", "lath_thickness_mm"})
            if (e.contains(k2) && e.at(k2).is_number()) sheet.attributes[std::string("panel_") + k2] = keyNumber(e.at(k2).get<double>());
          sheet.attributes["panel_exterior"] = e.value("exterior", outline) ? "true" : "false";
          if (onFloor) sheet.attributes["panel_on_floor"] = "true";
          // lane wallrates2; lane wallrates3: each sheet by the 横架材 (so the 受け材) under it
          if (received && overBeam(std::max(cols[k], lo), std::min(cols[k + 1], hi))) sheet.attributes["panel_floor_receiver"] = "true";
          double gap = 0;
          bool hole = false, brace = false;
          for (const auto& c : cutsBy) {
            if (c.s1 <= cols[k] + 1 || c.s0 >= cols[k + 1] - 1 || c.z1 <= rows[r] + 0.5 || c.z0 >= rows[r + 1] - 0.5) continue;
            const bool within = c.s0 > cols[k] + 1 && c.s1 < cols[k + 1] - 1;
            hole |= within && !c.edgeGap;
            const double open = c.edgeGap ? std::max(*c.edgeGap, within ? 0.0 : c.z1 - c.z0 + 30) : c.z1 - c.z0 + 30;
            gap = std::max(gap, open);
            brace |= c.brace;
            note["notches"].push_back({{"sheet", key}, {"around", c.key}, {"gap_mm", std::round(open)}});
          }
          if ((cornerLow && k == 0) || (cornerHigh && k + 2 == cols.size())) sheet.attributes["panel_corner"] = "true";  // lane refbuild4
          if (gap > 0) sheet.attributes["panel_notch"] = hole ? "hole" : keyNumber(std::round(gap));
          if (gap > 0 && brace) sheet.attributes["panel_notch_brace"] = "true";  // a 火打 among them: the wall quantity says what to do
          // The sheet's face line on the grid line (its two lower and upper corners), in world mm for the checker.
          sheet.marks["panel_start"] = pt(cols[k], 0, rows[r]);
          sheet.marks["panel_end"] = pt(cols[k + 1], 0, rows[r + 1]);
          // Nails (an estimate: the perimeter at the edge spacing, the inner uprights at the field spacing).
          const double edge = num(e, "edge_spacing_mm", 150), field = num(e, "field_spacing_mm", 150);
          int inner = 0;
          for (const auto& up : uprightsNow())
            if (up.s > cols[k] + 1 && up.s < cols[k + 1] - 1) ++inner;
          const double h = rows[r + 1] - rows[r];
          const long nails = std::lround(std::ceil(2 * (s.width + h) / edge) + inner * std::ceil(h / field));
          sheet.attributes["panel_nails_estimate"] = std::to_string(nails);
        }
      panelNotes.push_back(note);
    }
  }
  json upperNotes = json::array();
  void keepUpperColumns(const std::set<std::string>& omitted) {
    const std::string mode = inputs.value("through_column_upper_in_openings", std::string("keep"));
    need(mode == "keep" || mode == "drop", "through_column_upper_in_openings must be keep or drop");
    if (mode == "drop" || storeys != 2) return;
    for (const auto& key : omitted) {
      int i = -1, j = -1;
      if (std::sscanf(key.c_str(), "column/%d/%d/1", &i, &j) != 2 || !throughPoints.count({i, j})) continue;
      const gp_Pnt p = at(i, j, height("eave_top"));
      if (upperDropped.count({i, j})) continue;  // its upper part is in an opening too: left out (lane framegen: by openingConflicts' rule)
      const std::string upper = columnKey(i, j, 2);
      if (keys.count(upper)) continue;
      std::optional<double> base = supportBase(2, p);
      const bool held = base.has_value();
      std::vector<std::size_t> under;  // the second-floor beams (胴差・床梁) at that point (indices: pieces grow)
      for (std::size_t n = 0; n < pieces.size(); ++n) {
        const Piece& f = pieces[n];
        if (f.hardware.empty() && f.stage == "2階床組" && (f.role == "floor_beam" || f.role == "rim_beam") &&
            std::abs(f.from.Z() - f.to.Z()) < 1e-6 && f.from.Z() <= p.Z() && onSegment(f, p)) {
          under.push_back(n);
          if (!held) base = base ? std::max(*base, f.from.Z()) : f.from.Z();
        }
      }
      if (!base) {
        warnings.push_back("1階の開口の中で省いた通し柱 " + pointName(i, j) + " の2階の部分は、受ける2階の床梁・胴差が"
                           "無いため、残していません。");
        upperNotes.push_back({{"key", upper}, {"at", pointName(i, j)}, {"kept", false}, {"why", "no_beam"}});
        continue;
      }
      const double top = height("eave_top") - section("eave_beam").depth;
      member("column", upper, at(i, j, *base), at(i, j, top), "second_fl", "eave_top", "2階軸組", 0);
      pieces.back().attributes["kept_from_through_column"] = key;
      const std::string stem = "column/" + std::to_string(i) + "/" + std::to_string(j) + "/2";
      json note = {{"key", upper}, {"at", pointName(i, j)}, {"kept", true}, {"held", held}};
      if (!held) {
        const std::string told = "胴差が開口の上で2階の柱を受けます（梁の大きさは未評価）";
        pieces.back().attributes["beam_over_opening"] = told;
        json beams = json::array();
        for (const auto n : under) {
          pieces[n].attributes["carries_column"] = upper;
          beams.push_back(pieces[n].key);
        }
        note["beams"] = beams;
        warnings.push_back("1階の開口の中で省いた通し柱 " + pointName(i, j) + " の2階の部分を、管柱 " + upper +
                           " として残しました。" + told + "。下で支えられていない所に立つので、梁の大きさ・開口の両側の柱は"
                           "設計で確かめます。");
      }
      hardware("column_connection", stem + "/foot", at(i, j, *base), "second_fl", "2階軸組");
      hardware("column_connection", stem + "/head", at(i, j, top), "eave_top", "2階軸組");
      upperNotes.push_back(note);
    }
  }
  // ---- Lane posts (docs/lanes/posts.md, docs/453 §4.2 D-5・D-16) -------------------------------------------------
  // The grid point's name at a plan point (grid coordinates), else its coordinates.
  std::string placeName(const gp_Pnt& p) const {
    for (int i = 0; i <= nx; ++i)
      for (int j = 0; j <= ny; ++j)
        if (std::abs(x(i) - p.X()) < 1 && std::abs(y(j) - p.Y()) < 1) return pointName(i, j);
    return "(" + mm(p.X()) + ", " + mm(p.Y()) + ")";
  }
  // D-5: a second-storey column with no first-storey column (管柱・通し柱) under it stands on a beam (胴差・床梁): over an
  // opening of the first storey (the column there was left out, or none stands under a 半間 one), over a room with no wall
  // under it (no_first_storey_columns), or out on an overhang. Each is told (upper_columns_on_beams), marked on the column
  // (upper_column_on_beam: why) and on the beams under it (carries_column: the column's key, when no other column is told
  // there; carries_columns: all), so the 2階床伏図 and the 軸組図 draw 上階柱 and 受け梁 (DrawingPosts.cpp). Over an
  // opening it is also beam_over_opening (check_frame TMB-01 要確認, as the kept upper part of a through column: lane
  // opening-columns). The beam's size is the reference check's (check_upper_column_beams), not evaluated here. A column
  // not moved: the owner's rule keeps the second storey's columns where its walls put them (docs/406 その 2 の 5).
  json upperOnBeamNotes = json::array();
  void upperColumnsOnBeams() {
    if (storeys != 2) return;
    const double floor2 = height("second_fl");
    const auto vertical = [](const Piece& p) {
      return p.hardware.empty() && std::abs(p.from.X() - p.to.X()) < 1e-6 && std::abs(p.from.Y() - p.to.Y()) < 1e-6;
    };
    int overOpening = 0, overRoom = 0, overOverhang = 0;
    for (std::size_t n = 0; n < pieces.size(); ++n) {
      Piece& c = pieces[n];
      if (c.role != "column" || !vertical(c)) continue;
      // Lane bugfix1 (the owner's rule, decided by the usual practice): the uprights beside an opening (D-1's 窓柱・戸の柱)
      // stand on the 胴差 as such posts usually do: no 上階柱 / 受け梁 marks. The marks are the structural 管柱's (corners,
      // a bearing wall's ends, a column carrying the storey above) with no first-storey column under them. The beams'
      // reference check (check_upper_column_beams) still counts every column on a beam, these too.
      if (c.attributes.count("opening_post")) continue;
      const double foot = std::min(c.from.Z(), c.to.Z());
      if (foot < floor2 - 800) continue;  // a first-storey column
      const gp_Pnt at(c.from.X(), c.from.Y(), foot);
      bool held = false;
      for (const auto& d : pieces) {
        if (&d == &c || !vertical(d) || (d.role != "column" && d.role != "through_column")) continue;
        if (std::abs(d.from.X() - at.X()) > 1 || std::abs(d.from.Y() - at.Y()) > 1) continue;
        const double top = std::max(d.from.Z(), d.to.Z());
        if (top <= foot + 1 && top >= foot - 800) held = true;
      }
      if (held) continue;
      std::vector<std::size_t> under;
      for (std::size_t k = 0; k < pieces.size(); ++k) {
        const Piece& b = pieces[k];
        if (!b.hardware.empty() || (b.role != "rim_beam" && b.role != "floor_beam") || std::abs(b.from.Z() - b.to.Z()) > 1e-6 ||
            std::abs(b.from.Z() - foot) > 1 || !onSegment(b, at))
          continue;
        under.push_back(k);
      }
      if (under.empty()) continue;  // on nothing: check_frame TMB-01 says so
      std::string why = "1階の室の上（下に1階の壁・柱がありません）";
      bool opening = false;
      for (const auto& o : openings) {
        if (o.storey != 1) continue;
        const gp_Vec d(gp_Pnt(o.center.X(), o.center.Y(), 0), gp_Pnt(at.X(), at.Y(), 0));
        const gp_Vec along(o.along);
        if (std::abs(d.X() * along.Y() - d.Y() * along.X()) > 1 || std::abs(d.Dot(along)) > o.width / 2 + c.section.width / 2) continue;
        opening = true;
        why = "1階の開口の上（" + o.host + " 開口" + std::to_string(o.index) + "）";
      }
      bool out = false;
      if (!opening) {
        out = true;
        for (int i = full.x0; i < full.x1 && out; ++i)
          for (int j = full.y0; j < full.y1 && out; ++j)
            if (full.cell(i, j) && at.X() >= x(i) - 1 && at.X() <= x(i + 1) + 1 && at.Y() >= y(j) - 1 && at.Y() <= y(j + 1) + 1)
              out = false;
        if (out) why = "跳ね出しの上（下に1階がありません）";
      }
      (opening ? overOpening : out ? overOverhang : overRoom)++;
      c.attributes["upper_column_on_beam"] = why;
      if (opening && !c.attributes.count("beam_over_opening"))
        c.attributes["beam_over_opening"] = "2階の柱が1階の開口の上で胴差・床梁（受け梁）に立ちます（梁の大きさは、申請図の工程 8「上の階の柱を受ける梁（参考）」で見ます）";
      json beams = json::array();
      for (const auto k : under) {
        Piece& b = pieces[k];
        if (!b.attributes.count("carries_column")) b.attributes["carries_column"] = c.key;
        std::string& all = b.attributes["carries_columns"];
        all += (all.empty() ? "" : ",") + c.key;
        beams.push_back(b.key);
      }
      upperOnBeamNotes.push_back({{"column", c.key}, {"at", placeName(at)}, {"why", why}, {"beams", beams}});
    }
    if (!upperOnBeamNotes.empty())
      warnings.push_back("2階の柱 " + std::to_string(upperOnBeamNotes.size()) + " 本は、下に1階の柱が無く、胴差・床梁（受け梁）の上に立ちます（1階の開口の上 " +
                         std::to_string(overOpening) + "・1階の室の上 " + std::to_string(overRoom) + "・跳ね出しの上 " +
                         std::to_string(overOverhang) + "）。2階床伏図と軸組図に「上階柱」と「受け梁」を描きます。受け梁の大きさは、"
                         "申請図の工程 8「上の階の柱を受ける梁（参考）」（AI は check_upper_column_beams）で確かめ、足りなければ梁を大きくする・1階に柱を足す（開口を動かす）を設計で決めます。");
  }

  // Lane houses7 (E-1): the balcony (its name) whose floor, near the second floor, covers a plan point of the grid; "" none.
  std::string roofBalconyAt(double px, double py) const {
    if (storeys != 2) return {};
    const double floor2 = height("second_fl");
    const gp_Pnt at = gp_Pnt(px, py, 0).Transformed(gridWorld);
    for (const auto& o : modeler.document().objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "balcony") continue;
      const auto spec = modeler.balconySpec(o.id);
      const auto parts = modeler.balconyParts(o.id);
      if (!spec || !parts || parts->floor.IsNull() || spec->top < floor2 - 600 || spec->top > floor2 + 100) continue;
      Bnd_Box box;
      BRepBndLib::Add(parts->floor, box);
      if (box.IsVoid()) continue;
      const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
      if (at.X() > lo.X() && at.X() < hi.X() && at.Y() > lo.Y() && at.Y() < hi.Y()) return o.name;
    }
    return {};
  }

  // D-16: the members carrying a balcony and a bay window, read from the model's parts (kind balcony, bay windows).
  // - A balcony (Modeler::createBalcony) on the second storey's outline, its floor near the second floor (from 600 under
  //   the second FL to 100 over it): the second floor's beams across that wall, at the grid lines within its width, run on
  //   out past the 胴差 to its front (跳ね出し梁, attribute overhang cantilever), the 胴差 cut at them (it frames into their
  //   sides, as an overhang's: lane upperfree), and a beam along its front from the first to the last (鼻先の梁, carried).
  //   How far back a cantilever reaches into the house (引き込み): at least twice its reach out (慣行の目安・要確認; no law
  //   value, roles.json has no table): told, and 要確認 when shorter. On posts (posts > 0) the front beam is held by them
  //   (the beams are held at both ends, not cantilevers). Fewer than two beams to run out: told (要確認), nothing made.
  // - A bay window (出窓) on a wall of this frame: a 持ち出し材 (腕木, role bracket) under its base at each side of the
  //   opening, from the wall's centre line (framing into the upright beside the opening, the window post of D-1) out to
  //   the bay's outer face, its top at the base's underside (慣行・要確認: the 出窓's 台 on brackets from the posts).
  // inputs.overhang_members: "auto" (the default) or "off" (none of these).
  json overhangMemberNotes = json::array();
  void overhangMembers() {
    const std::string mode = inputs.value("overhang_members", std::string("auto"));
    need(mode == "auto" || mode == "off", "overhang_members must be auto or off");
    if (mode == "off") return;
    const gp_Trsf toGrid = gridWorld.Inverted();
    const bool turned = std::abs(gridWorld.Value(1, 2)) > 1e-9 || std::abs(gridWorld.Value(2, 1)) > 1e-9;
    const Document& d = modeler.document();
    // ---- balconies
    if (storeys == 2) {
      const double floor2 = height("second_fl");
      double beamZ = -1e300;
      for (const auto& p : pieces)
        if (p.hardware.empty() && p.role == "rim_beam" && p.stage == "2階床組") beamZ = std::max(beamZ, p.from.Z());
      for (const auto& o : d.objects()) {
        const auto kind = o.attributes.find("kind");
        if (kind == o.attributes.end() || kind->second != "balcony") continue;
        const auto spec = modeler.balconySpec(o.id);
        const auto parts = modeler.balconyParts(o.id);
        json note = {{"part", o.id}, {"name", o.name}, {"kind", "balcony"}};
        if (!spec || !parts || parts->floor.IsNull()) continue;
        if (spec->top < floor2 - 600 || spec->top > floor2 + 100) continue;  // not on the second floor
        if (turned || !spec->wrap.empty()) {
          note["status"] = "要確認";
          note["why"] = turned ? "通り芯が回っている架構には、バルコニーの跳ね出し梁を作っていません" : "角を回るバルコニーには、跳ね出し梁を作っていません";
          overhangMemberNotes.push_back(note);
          continue;
        }
        Bnd_Box box;
        BRepBndLib::Add(parts->floor, box);
        if (box.IsVoid()) continue;
        const gp_Pnt lo = box.CornerMin().Transformed(toGrid), hi = box.CornerMax().Transformed(toGrid);
        const double bx0 = std::min(lo.X(), hi.X()), bx1 = std::max(lo.X(), hi.X()), by0 = std::min(lo.Y(), hi.Y()),
                     by1 = std::max(lo.Y(), hi.Y());
        // which side of the house: the grid line its inner edge is at (within 300: the wall's half and its finish)
        struct Side {
          bool alongX;  // the wall runs along X (the balcony out along Y)
          int line;
          double inner, outer, s0, s1;
          int out;  // +1: out toward +, -1: toward -
        };
        // Lane bugfix1 (review 2): a line is the balcony's wall only when the balcony is out past the outline there: along
        // its width some bay of the line has the second floor on its inward side and none on its outward side. (A
        // balcony on the east wall whose width starts at a Y line within 300 was read as on that Y line before.)
        const auto outside = [&](const Side& s) {
          const int inward = s.out > 0 ? s.line - 1 : s.line, outward = s.out > 0 ? s.line : s.line - 1;
          const int count = s.alongX ? nx : ny;
          for (int k = 0; k < count; ++k) {
            const double a = s.alongX ? x(k) : y(k), b = s.alongX ? x(k + 1) : y(k + 1);
            if (b <= s.s0 + 1 || a >= s.s1 - 1) continue;
            const bool in = s.alongX ? upper.cell(k, inward) : upper.cell(inward, k);
            const bool out = s.alongX ? upper.cell(k, outward) : upper.cell(outward, k);
            if (in && !out) return true;
          }
          return false;
        };
        std::optional<Side> side;
        const auto consider = [&](const Side& s) {
          if (!side && outside(s)) side = s;
        };
        for (int j = upper.y0; j <= upper.y1 && !side; ++j) {
          if (std::abs(y(j) - by1) <= 300 && by0 < y(j)) consider(Side{true, j, by1, by0, bx0, bx1, -1});
          if (std::abs(y(j) - by0) <= 300 && by1 > y(j)) consider(Side{true, j, by0, by1, bx0, bx1, 1});
        }
        for (int i = upper.x0; i <= upper.x1 && !side; ++i) {
          if (std::abs(x(i) - bx1) <= 300 && bx0 < x(i)) consider(Side{false, i, bx1, bx0, by0, by1, -1});
          if (std::abs(x(i) - bx0) <= 300 && bx1 > x(i)) consider(Side{false, i, bx0, bx1, by0, by1, 1});
        }
        if (!side) continue;  // not on this frame's walls
        const double wallAt = side->alongX ? y(side->line) : x(side->line);
        const double reach = std::abs(side->outer - wallAt);
        // Lane houses7 (E-1): a balcony over the first storey's rooms (ルーフバルコニー) stands on that storey's 桁 and 小屋梁 (the
        // lower zone's, made already): no cantilevers. They ran out through the lower storey's outer wall before, the
        // 鼻先の梁 inside its panels. Over the first storey only in part: 要確認, nothing made.
        int over = 0, open = 0;
        for (int i = full.x0 - 1; i <= full.x1; ++i)
          for (int j = full.y0 - 1; j <= full.y1; ++j) {
            const int c0 = std::clamp(i, 0, nx - 1), r0 = std::clamp(j, 0, ny - 1);
            // a bay past the grid: as wide as the grid's own last one
            const double cx0 = i < 0 ? x(0) - (x(1) - x(0)) : i >= nx ? x(nx) : x(c0);
            const double cx1 = i < 0 ? x(0) : i >= nx ? x(nx) + (x(nx) - x(nx - 1)) : x(c0 + 1);
            const double cy0 = j < 0 ? y(0) - (y(1) - y(0)) : j >= ny ? y(ny) : y(r0);
            const double cy1 = j < 0 ? y(0) : j >= ny ? y(ny) + (y(ny) - y(ny - 1)) : y(r0 + 1);
            const double w = std::min(cx1, bx1) - std::max(cx0, bx0), h = std::min(cy1, by1) - std::max(cy0, by0);
            if (w < 200 || h < 200) continue;  // a wall's half and its finish is no bay
            (i >= 0 && i < nx && j >= 0 && j < ny && full.cell(i, j) ? over : open)++;
          }
        if (over > 0) {
          note["over_rooms"] = true;
          note["status"] = "要確認";
          note["why"] = open > 0 ? "バルコニーの一部だけが 1 階の室の上にあります。跳ね出し梁は作っていません（室の上と外とで、バルコニーを分けるか、受け方を設計で決めます）"
                                 : "1 階の室の上のバルコニーです。跳ね出し梁は作らず、1 階の桁と小屋梁で受けます。床の下地（根太・水勾配）、梁の断面、梁を下げて床との段差を取る事は、設計で決めます";
          warnings.push_back("要確認：" + o.name + "：" + note["why"].get<std::string>() + "。");
          overhangMemberNotes.push_back(note);
          continue;
        }
        // the beams across the wall within its width: on each grid line in it, the second floor's beam on that line ending
        // at the wall runs on out (extended); a line with none gets a beam of its own from a row inside at least twice the
        // reach back (else the plan's far side) out to the front, the beams it crosses (the 胴差, the 小梁) cut at it.
        struct Run {
          std::optional<std::size_t> index;  // an existing beam extended
          bool atFrom = true;
          double along = 0, back = 0;
          gp_Pnt inner, tip;                 // a new beam's ends
        };
        std::vector<Run> runs;
        const auto& skip = side->alongX ? secondaryX : secondaryY;
        const int lineCount = side->alongX ? nx : ny;
        const double tipAxis = side->outer - side->out * section("floor_beam").width / 2;
        for (int k = 0; k <= lineCount; ++k) {
          const double along = side->alongX ? x(k) : y(k);
          if (skip.count(k) || along < side->s0 - 1 || along > side->s1 + 1) continue;
          // only a line running into the house there (both sides of its first bay inward are the second floor): on the
          // outline (the balcony reaching the house's corner) the 胴差 of the side wall is there, a cantilever would run
          // through the corner's column
          {
            const int j = side->line, inward = side->out < 0 ? j : j - 1;
            const int bay = side->alongX ? upper.bayY(k, inward) : upper.bayX(inward, k);
            if (bay != 2) continue;
          }
          Run r;
          r.along = along;
          for (std::size_t n = 0; n < pieces.size() && !r.index; ++n) {
            const Piece& p = pieces[n];
            if (!p.hardware.empty() || p.role != "floor_beam" || p.stage != "2階床組" || std::abs(p.from.Z() - beamZ) > 1e-6 ||
                std::abs(p.to.Z() - beamZ) > 1e-6)
              continue;
            const bool across = side->alongX ? std::abs(p.from.X() - along) < 1 && std::abs(p.to.X() - along) < 1
                                             : std::abs(p.from.Y() - along) < 1 && std::abs(p.to.Y() - along) < 1;
            if (!across) continue;
            const double f = side->alongX ? p.from.Y() : p.from.X(), t = side->alongX ? p.to.Y() : p.to.X();
            if (std::abs(f - wallAt) < 1) r.index = n, r.atFrom = true, r.back = std::abs(t - f);
            else if (std::abs(t - wallAt) < 1) r.index = n, r.atFrom = false, r.back = std::abs(t - f);
          }
          if (!r.index) {
            // the row inside it ends on: the nearest at least twice the reach back, else the plan's far side
            // Lane bugfix1 (the coordinator's 例題H, 2026-12-17): its inner end on a row that carries it, a 大梁 or the rim
            // crossing the line there (not a 小梁: the 2nd floor's 大梁 laid by distance (R7) may leave the line without
            // one, and a cantilever's back end on a 小梁's side had nothing under it: COM-02/TMB-02 long_cantilever with
            // no support). None such: the plan's far side as before.
            const auto carried = [&](double v) {
              for (const auto& p : pieces) {
                if (!p.hardware.empty() || p.stage != "2階床組" || std::abs(p.from.Z() - beamZ) > 1e-6 || std::abs(p.to.Z() - beamZ) > 1e-6)
                  continue;
                if (p.role != "rim_beam" && p.role != "floor_beam") continue;
                if (const auto g = p.attributes.find("floor_beam_grade"); g != p.attributes.end() && g->second == "小梁") continue;
                const double line0 = side->alongX ? p.from.Y() : p.from.X(), line1 = side->alongX ? p.to.Y() : p.to.X();
                if (std::abs(line0 - v) > 1 || std::abs(line1 - v) > 1) continue;  // not along the row there
                const double a = side->alongX ? p.from.X() : p.from.Y(), b = side->alongX ? p.to.X() : p.to.Y();
                if (along >= std::min(a, b) - 1 && along <= std::max(a, b) + 1) return true;
              }
              return false;
            };
            const int rows = side->alongX ? ny : nx;
            std::optional<double> best;
            double far = wallAt;
            for (int j = 0; j <= rows; ++j) {
              const double v = side->alongX ? y(j) : x(j);
              const double back = (wallAt - v) * side->out;  // inward is against `out`
              const bool inPlan = side->alongX ? upper.contains(k, j) : upper.contains(j, k);
              if (back <= 1 || !inPlan || !carried(v)) continue;
              if (back > std::abs(far - wallAt)) far = v;
              if (back >= 2 * reach - 1 && (!best || back < std::abs(*best - wallAt))) best = v;
            }
            double innerAt = best ? *best : far;
            // a beam of the line already there inside (one that does not reach the wall): the new one ends at its end
            // (butted on the line: the two make one run back), not alongside it
            double extra = 0;
            for (const auto& p : pieces) {
              if (!p.hardware.empty() || (p.role != "floor_beam" && p.role != "rim_beam") || p.stage != "2階床組" ||
                  std::abs(p.from.Z() - beamZ) > 1e-6 || std::abs(p.to.Z() - beamZ) > 1e-6)
                continue;
              const bool onLine = side->alongX ? std::abs(p.from.X() - along) < 1 && std::abs(p.to.X() - along) < 1
                                               : std::abs(p.from.Y() - along) < 1 && std::abs(p.to.Y() - along) < 1;
              if (!onLine) continue;
              const double f = side->alongX ? p.from.Y() : p.from.X(), t = side->alongX ? p.to.Y() : p.to.X();
              const double bf = (wallAt - f) * side->out, bt = (wallAt - t) * side->out;  // how far back each end is
              const double nearBack = std::min(bf, bt), farBack = std::max(bf, bt);
              if (farBack <= 1 || nearBack >= std::abs(innerAt - wallAt) - 1) continue;  // not between the wall and the row
              if (nearBack <= 1) continue;
              if (nearBack < std::abs(innerAt - wallAt)) {
                innerAt = wallAt - side->out * nearBack;
                extra = farBack - nearBack;
              }
            }
            if (std::abs(innerAt - wallAt) < 1) continue;
            r.back = std::abs(innerAt - wallAt) + extra;
            r.inner = side->alongX ? gp_Pnt(along, innerAt, beamZ) : gp_Pnt(innerAt, along, beamZ);
            r.tip = side->alongX ? gp_Pnt(along, tipAxis, beamZ) : gp_Pnt(tipAxis, along, beamZ);
          }
          runs.push_back(r);
        }
        note["reach_mm"] = std::round(reach);
        const bool posts = spec->posts > 0;
        // a column of the storey below at the wall on that line: what a cantilever turns on
        const auto columnAtWall = [&](double along) {
          const double wx = side->alongX ? along : wallAt, wy = side->alongX ? wallAt : along;
          return std::any_of(pieces.begin(), pieces.end(), [&](const Piece& p) {
            return p.hardware.empty() && (p.role == "column" || p.role == "through_column") && std::hypot(p.from.X() - wx, p.from.Y() - wy) < 1 &&
                   std::min(p.from.Z(), p.to.Z()) < beamZ - 1;
          });
        };
        // Lane examplefix1 (例題E): a line over a window (no column to turn on) between two cantilevers that have theirs, no more
        // than two modules apart: none there, the front beam spans it. One at the end, or with a wider gap, stays and is told.
        if (!posts) {
          json left = json::array();
          for (std::size_t k = 1; k + 1 < runs.size();) {
            const double before = runs[k - 1].along, after = runs[k + 1].along;
            if (!columnAtWall(runs[k].along) && columnAtWall(before) && columnAtWall(after) && std::abs(after - before) <= 2 * std::max(910.0, module) + 1) {
              left.push_back(std::round(runs[k].along));
              runs.erase(runs.begin() + static_cast<std::ptrdiff_t>(k));
            } else {
              ++k;
            }
          }
          if (!left.empty()) {
            note["left_out_mm"] = left;
            warnings.push_back(o.name + "：壁に沿った位置 " + left.dump() +
                               "（mm）の通りは、外壁の所に下の階の柱が無い（開口の上など）ので、跳ね出し梁を入れず、両隣の跳ね出し梁（柱の上）の間を鼻先の梁で渡しました。"
                               "鼻先の梁の断面は設計で確かめます。");
          }
        }
        if (runs.size() < 2) {
          note["status"] = "要確認";
          note["why"] = "バルコニーの幅の中に通り芯が 2 本ありません。跳ね出し梁は作っていません（受け柱 posts にするか、跳ね出し梁を設計で決めます）";
          warnings.push_back("要確認：" + o.name + "：" + note["why"].get<std::string>() + "。");
          overhangMemberNotes.push_back(note);
          continue;
        }
        json made = json::array();
        json rootless = json::array();  // lane houses2
        bool shortBack = false;
        std::vector<std::pair<gp_Pnt, gp_Pnt>> spans;  // each cantilever's part from its inner end to the wall (cuts there)
        std::vector<Piece> newBeams;
        std::vector<gp_Pnt> tips;
        for (const auto& r : runs) {
          std::string key;
          double over = 0;
          if (r.index) {
            Piece& p = pieces[*r.index];
            // Lane bugfix1 (review 3): a 小梁 (D-17, the beams' width × 150) run out is a cantilever: it takes the floor
            // beams' (大梁) section and is no 小梁 any more (its mark, its name and the take-off follow).
            if (const auto grade = p.attributes.find("floor_beam_grade"); grade != p.attributes.end() && grade->second == "小梁") {
              p.attributes.erase(grade);
              p.section = section("floor_beam");
              ++beamLayoutCount.first;
              --beamLayoutCount.second;
            }
            gp_Pnt& end = r.atFrom ? p.from : p.to;
            const gp_Pnt was = end;
            if (side->alongX) end.SetY(tipAxis);
            else end.SetX(tipAxis);
            for (auto& h : pieces)  // its fitting at that end goes with it
              if (h.hardware == "beam_end_plate" && h.key == p.key + (r.atFrom ? "/fitting/start" : "/fitting/end")) h.from = h.to = end;
            if (!posts) p.attributes["cantilever_run"] = "balcony";  // lane houses2: for its joints (supportJoints)
            spans.push_back({was, was});  // the 胴差 at the wall only
            over = was.Distance(end);
            key = p.key;
            tips.push_back(end);
          } else {
            key = "balcony/" + o.id + "/beam/" + keyNumber(r.along);
            const gp_Pnt wall = side->alongX ? gp_Pnt(r.along, wallAt, beamZ) : gp_Pnt(wallAt, r.along, beamZ);
            spans.push_back({r.inner, wall});
            over = wall.Distance(r.tip);
            Piece q;
            q.key = key;
            q.from = r.inner;
            q.to = r.tip;
            newBeams.push_back(q);
            tips.push_back(r.tip);
          }
          // Lane houses2 (例題K): the wall's place it turns on: with no column under it there (a window's middle), told.
          if (!posts) {
            if (!columnAtWall(r.along)) {
              rootless.push_back(std::round(r.along));
              warnings.push_back("要確認：" + o.name + "：跳ね出し梁（" + (side->alongX ? "X " : "Y ") + std::to_string(std::lround(r.along)) +
                                 " mm の通り）が外壁を越える所に、下の階の柱がありません（開口の上など）。柱を足すか、受ける梁を設計で決めます。");
            }
          }
          const bool enough = posts || r.back >= 2 * reach - 1;
          shortBack |= !enough;
          made.push_back({{"key", key}, {"along_mm", std::round(r.along)}, {"over_mm", std::round(over)}, {"new", !r.index},
                          {"back_mm", std::round(r.back)}, {"back_needed_mm", posts ? json(nullptr) : json(std::round(2 * reach))},
                          {"status", enough ? "目安を満たす" : "要確認（引き込みが目安より短い）"}});
        }
        // the beams along the wall crossed by them (the 胴差 on the wall's line, the 小梁 inside) cut there: they frame
        // into the cantilevers' sides (an overhang's way: lane upperfree)
        std::vector<gp_Pnt> cuts;
        for (const auto& [a, b] : spans) {
          const double lo = side->alongX ? std::min(a.Y(), b.Y()) : std::min(a.X(), b.X());
          const double hi = side->alongX ? std::max(a.Y(), b.Y()) : std::max(a.X(), b.X());
          const double along = side->alongX ? a.X() : a.Y();
          for (const auto& p : pieces) {
            if (!p.hardware.empty() || (p.role != "rim_beam" && p.role != "floor_beam") || p.stage != "2階床組" ||
                std::abs(p.from.Z() - beamZ) > 1e-6 || std::abs(p.to.Z() - beamZ) > 1e-6)
              continue;
            const bool parallelToWall = side->alongX ? std::abs(p.from.Y() - p.to.Y()) < 1 : std::abs(p.from.X() - p.to.X()) < 1;
            if (!parallelToWall) continue;
            const double v = side->alongX ? p.from.Y() : p.from.X();
            // at the wall (lo == hi) or strictly inside the new beam's run (its inner end: the beam it frames into goes on)
            const bool there = std::abs(hi - lo) < 1 ? std::abs(v - lo) < 1 : (v > lo + 1 && v < hi - 1) || std::abs(v - wallAt) < 1;
            if (!there) continue;
            cuts.push_back(side->alongX ? gp_Pnt(along, v, beamZ) : gp_Pnt(v, along, beamZ));
          }
        }
        std::vector<Piece> added;
        const std::size_t count = pieces.size();
        for (std::size_t n = 0; n < count; ++n) {
          Piece& p = pieces[n];
          if (!p.hardware.empty() || (p.role != "rim_beam" && p.role != "floor_beam") || p.stage != "2階床組" ||
              std::abs(p.from.Z() - beamZ) > 1e-6 || std::abs(p.to.Z() - beamZ) > 1e-6)
            continue;
          const bool parallelToWall = side->alongX ? std::abs(p.from.Y() - p.to.Y()) < 1 : std::abs(p.from.X() - p.to.X()) < 1;
          if (!parallelToWall) continue;
          std::vector<gp_Pnt> here;
          for (const auto& c : cuts) {
            const double line = side->alongX ? p.from.Y() : p.from.X(), cv = side->alongX ? c.Y() : c.X();
            const double a = side->alongX ? p.from.X() : p.from.Y(), b = side->alongX ? p.to.X() : p.to.Y(),
                         v = side->alongX ? c.X() : c.Y();
            if (std::abs(line - cv) < 1 && v > std::min(a, b) + 1 && v < std::max(a, b) - 1) here.push_back(c);
          }
          if (here.empty()) continue;
          std::sort(here.begin(), here.end(), [&](const gp_Pnt& a, const gp_Pnt& b) { return a.Distance(p.from) < b.Distance(p.from); });
          here.erase(std::unique(here.begin(), here.end(), [](const gp_Pnt& a, const gp_Pnt& b) { return a.Distance(b) < 1; }), here.end());
          const gp_Pnt last = p.to;
          for (auto& h : pieces)
            if (h.hardware == "beam_end_plate" && h.key == p.key + "/fitting/end") h.from = h.to = here.front();
          p.to = here.front();
          std::size_t number = 0;
          for (std::size_t k = 0; k < here.size(); ++k) {
            Piece q = p;
            do q.key = p.key + "/balcony" + std::to_string(++number);
            while (keys.count(q.key));  // lane fuzz1: a second balcony on the same beam: its pieces go on from the first's
            q.from = here[k];
            q.to = k + 1 < here.size() ? here[k + 1] : last;
            q.attributes.erase("carries_column");
            added.push_back(q);
          }
        }
        for (auto& q : added) {
          const std::string key = q.key;
          const gp_Pnt a = q.from, b = q.to;
          const std::string stage = q.stage;
          add(std::move(q));
          hardware("beam_end_plate", key + "/fitting/start", a, "second_fl", stage);
          hardware("beam_end_plate", key + "/fitting/end", b, "second_fl", stage);
        }
        // (member() adds the beam's fittings after it: the beam is found by its key)
        const auto named = [&](const std::string& key) -> Piece& {
          for (auto& p : pieces)
            if (p.key == key && p.hardware.empty()) return p;
          throw std::runtime_error("lane posts: no piece " + key);
        };
        for (const auto& q : newBeams) {
          member("floor_beam", q.key, q.from, q.to, "second_fl", "second_fl", "2階床組");
          Piece& made = named(q.key);
          made.attributes["overhang"] = posts ? "supported" : "cantilever";
          made.attributes["overhang_of"] = o.id;
          made.attributes["overhang_member"] = posts ? "バルコニーの床梁（受け柱で受ける）" : "跳ね出し梁（バルコニー）";
        }
        // the front beam (鼻先の梁) from the first to the last
        // and on out past them to the balcony's own ends where no cantilever could be (持ち出し): the floor's edge there had no
        // beam at all (例題H A-74, X8 to X9). Its section is the design's: told below (要確認).
        gp_Pnt f0 = tips.front(), f1 = tips.back();
        if (!posts)
          for (gp_Pnt* end : {&f0, &f1}) {
            const gp_Pnt& other = end == &f0 ? f1 : f0;
            const double at = side->alongX ? end->X() : end->Y();
            const bool low = at < (side->alongX ? other.X() : other.Y());
            const double edge = low ? side->s0 : side->s1;
            if (std::abs(edge - at) <= 100 || (low ? edge > at : edge < at)) continue;
            const double to = edge + (low ? 1 : -1) * section("floor_beam").width / 2;
            side->alongX ? end->SetX(to) : end->SetY(to);
          }
        member("floor_beam", "balcony/" + o.id + "/front", f0, f1, "second_fl", "second_fl", "2階床組");
        Piece& front = named("balcony/" + o.id + "/front");
        front.attributes["overhang"] = "carried";
        front.attributes["overhang_of"] = o.id;
        front.attributes["overhang_member"] = posts ? "バルコニーの受け梁（受け柱の上）" : "鼻先の梁（バルコニー）";
        note["beams"] = made;
        if (!rootless.empty()) note["no_column_at_wall_mm"] = rootless;
        note["front_beam"] = "balcony/" + o.id + "/front";
        // Lane persona1a (K-12, ペルソナ点検 工務店): the balcony's ends past the first / last cantilever (the line at an end on
        // the house's outline gets none: the side wall's 胴差 and the corner's column are there) are carried by nothing:
        // told, never 「目安を満たす」. How to carry them (a post, a beam out from the corner column) is the design's.
        json bare = json::array();
        if (!posts) {
          const double first = std::min(runs.front().along, runs.back().along), last = std::max(runs.front().along, runs.back().along);
          if (first - side->s0 > 100) bare.push_back({{"from_mm", std::round(side->s0)}, {"to_mm", std::round(first)}});
          if (side->s1 - last > 100) bare.push_back({{"from_mm", std::round(last)}, {"to_mm", std::round(side->s1)}});
        }
        if (!bare.empty()) note["unsupported_ends"] = bare;
        note["status"] = posts ? "受け柱" : (shortBack || !bare.empty()) ? "要確認" : "目安を満たす";
        note["rule"] = "跳ね出し梁の引き込み（家の中へ入る長さ）は、跳ね出しの長さの 2 倍以上（慣行の目安・要確認。法の値はありません）";
        overhangMemberNotes.push_back(note);
        if (!bare.empty())
          warnings.push_back("要確認：" + o.name + "：バルコニーの端 " + bare.dump() +
                             "（mm、壁に沿った位置）は、鼻先の梁を跳ね出し梁の先から持ち出しています（端の通りが家の外周で、側の胴差と隅の柱があり、跳ね出し梁を通せない所です）。"
                             "持ち出しで足りるか、受け柱（posts）や隅の柱から持ち出す梁にするかを設計で決めます");
        warnings.push_back(std::string(posts ? "" : "要確認：") + o.name + "：2階の床梁 " + std::to_string(runs.size()) + " 本を外へ " +
                           mm(reach) + " 延ばし" + (posts ? "、先の梁を受け柱で受けました" : "て跳ね出し梁にし、先に鼻先の梁を渡しました") +
                           "（胴差は跳ね出し梁で切りました）。" +
                           (posts ? std::string() : "引き込みは跳ね出しの 2 倍以上を目安にしました（慣行・要確認）" +
                                                        std::string(shortBack ? "。目安より短い梁があります" : "") + "。") +
                           "梁の断面は表で決まらないので、元の断面のまま設計で決めます。");
      }
    }
    // ---- bay windows
    for (const auto& b : bayWindowsIn(d)) {
      if (turned) break;
      // on a wall this frame frames (its openings)
      bool ours = false;
      for (const auto& h : inputs.value("opening_hosts", json::array()))
        ours |= h.is_string() && h.get<std::string>() == b.spec.host;
      if (!ours) continue;
      const int floor = storeys == 2 && b.bottomZ >= height("second_fl") - 1e-6 ? 2 : 1;
      const gp_Vec out(b.out), along(b.along);
      const double w = section("window_sill").width;
      json note = {{"part", b.id}, {"name", b.name}, {"kind", "bay_window"}, {"storey", floor}};
      json made = json::array();
      for (int k = 0; k < 2; ++k) {
        // at the uprights beside its opening (their centre: the opening's edge and half the upright)
        const double s = (k == 0 ? -1 : 1) * (b.openingWidth / 2 + w / 2);
        const gp_Pnt wall = b.face.Translated(along * s - out * b.behind);
        const gp_Pnt tip = b.face.Translated(along * s + out * (b.spec.depth - 15));
        gp_Pnt a = gp_Pnt(wall.X(), wall.Y(), b.bottomZ).Transformed(toGrid), e = gp_Pnt(tip.X(), tip.Y(), b.bottomZ).Transformed(toGrid);
        a.SetZ(b.bottomZ);
        e.SetZ(b.bottomZ);
        const std::string key = "bay/" + b.id + "/bracket/" + std::to_string(k);
        geom::Section sec = section("window_sill");
        member("bracket", key, a, e, floor == 2 ? "second_fl" : "sill_top", floor == 2 ? "second_fl" : "sill_top",
               floor == 2 ? "2階床組" : "1階床組", 1, sec);
        for (auto& p : pieces)
          if (p.key == key && p.hardware.empty()) {
            p.attributes["overhang"] = "cantilever";
            p.attributes["overhang_of"] = b.id;
            p.attributes["overhang_member"] = "持ち出し材（出窓）";
          }
        made.push_back({{"key", key}, {"over_mm", std::round(a.Distance(e))}});
      }
      note["brackets"] = made;
      note["status"] = "要確認";
      note["rule"] = "出窓の台は、開口の両脇の柱（窓柱）から持ち出した持ち出し材（腕木）で受ける（慣行・要確認。断面・仕口・金物は設計で）";
      overhangMemberNotes.push_back(note);
    }
    int bays = 0;
    for (const auto& n : overhangMemberNotes) bays += n.value("kind", std::string()) == "bay_window";
    if (bays)
      warnings.push_back("要確認：出窓 " + std::to_string(bays) + " か所の台の下に、開口の両脇の柱から持ち出し材（腕木）を 2 本ずつ入れました"
                         "（慣行。断面・柱への仕口・金物は設計で確かめます）。");
  }
};

// Lane sameid1: what the model keeps by a part's frame_key ("<key>", "member:<key>", "member:<key>@...") when the keys count
// other lines: the key the same part has now; "" = the part is gone and another has its key: left out (counted in `dropped`).
// Lane jointdraw2: the shared solid of a fitting that is a round rod, by what it is.
ComponentDefinition rodDefinition(const json& identity) {
  const auto stable = [](const std::string& hash) {
    return hash.substr(0, 8) + "-" + hash.substr(8, 4) + "-" + hash.substr(12, 4) + "-" + hash.substr(16, 4) + "-" + hash.substr(20, 12);
  };
  const std::string digest = codec::sha256Hex(identity.dump());
  ComponentDefinition def;
  def.id = stable(digest), def.name = identity.at("name").get<std::string>();
  geom::Section s;
  s.kind = geom::Section::Kind::Circle;
  s.width = s.depth = identity.at("diameter");
  Object o;
  o.id = stable(codec::sha256Hex(digest + "0")), o.name = def.name;
  o.recipe.base = LinearMember{gp::Origin(), gp_Pnt(0, 0, identity.at("length").get<double>()), gp::DY(), 0, s, {}, {}};
  def.objects.push_back(std::move(o));
  return def;
}
// The anchor bolts' entry as the structural specifications have them; how far they stand over the sill. Another diameter than M12
// with no embedment given has no length of its own (the drawings say 未入力): the entry's stays.
double fitAnchorEntry(json& entry, const StructuralSpecs& specs, double seat, bool sunk = false) {
  const double dia = entry.at("diameter").get<double>();
  if (specs.anchorEmbedMm <= 0 && std::abs(dia - 12) >= 1.5) return sunk ? 0 : 60;
  const AnchorRod rod = sillAnchorRod(anchorSpecOf(specs, 0), seat, dia, sunk);
  entry["length"] = rod.length;
  return rod.over;
}
// Lane anchorseat1: whether something stands or lies where a bolt's washer, nut and end would be over the sill.
constexpr double kNutReach = 20;  // half the washer
class OverSill {
 public:
  void add(const TopoDS_Shape& shape) {
    if (shape.IsNull()) return;
    for (TopExp_Explorer e(shape, TopAbs_SOLID); e.More(); e.Next()) {
      Bnd_Box b;
      BRepBndLib::Add(e.Current(), b);
      if (!b.IsVoid()) solids_.push_back({b, e.Current()});
    }
  }
  bool taken(const gp_Pnt& top, double over) const {
    for (const auto& [box, solid] : solids_) {
      Bnd_Box wide = box;
      wide.Enlarge(kNutReach);
      if (wide.IsOut(top) && wide.IsOut(gp_Pnt(top.X(), top.Y(), top.Z() + over))) continue;
      BRepClass3d_SolidClassifier at(solid);
      for (double z = 2; z < over; z += 8)
        for (const auto& [x, y] : {std::pair{0.0, 0.0}, {kNutReach, 0.0}, {-kNutReach, 0.0}, {0.0, kNutReach}, {0.0, -kNutReach}}) {
          at.Perform(gp_Pnt(top.X() + x, top.Y() + y, top.Z() + z), 1e-4);
          if (at.State() == TopAbs_IN) return true;
        }
    }
    return false;
  }

 private:
  std::vector<std::pair<Bnd_Box, TopoDS_Shape>> solids_;
};
void addFloors(const Document& document, OverSill& over) {
  for (const Object& o : document.objects())
    if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "slab" && !o.shape.IsNull()) over.add(document.worldShape(o));
}
using KeyMoves = std::map<std::string, std::string>;
std::optional<std::string> keyNow(const std::string& said, const KeyMoves& moves) {
  const std::string head = said.rfind("member:", 0) == 0 ? "member:" : "";
  const std::string whole = said.substr(head.size());
  if (const auto it = moves.find(whole); it != moves.end()) return it->second.empty() ? std::nullopt : std::optional<std::string>(head + it->second);
  const auto at = whole.rfind('@');
  if (at == std::string::npos) return said;
  const auto it = moves.find(whole.substr(0, at));
  if (it == moves.end()) return said;
  return it->second.empty() ? std::nullopt : std::optional<std::string>(head + it->second + whole.substr(at));
}
json keysNow(const json& j, const KeyMoves& moves, int& dropped) {
  if (j.is_object()) {
    json out = json::object();
    for (const auto& [k, v] : j.items()) {
      if (const auto now = keyNow(k, moves)) out[*now] = keysNow(v, moves, dropped);
      else ++dropped;
    }
    return out;
  }
  if (j.is_array()) {
    json out = json::array();
    for (const auto& v : j) {
      if (!v.is_string()) out.push_back(keysNow(v, moves, dropped));
      else if (const auto now = keyNow(v.get<std::string>(), moves)) out.push_back(*now);
      else ++dropped;
    }
    return out;
  }
  return j;
}
// The inputs that name places by the lines' numbers, and them by the lines' numbers now. An entry of a list with a line that is
// gone is left out (`gone`); lines only taken away at the far end: nothing is counted anew, all as it was.
constexpr const char* kLineNumbered[] = {"braces", "panels", "columns", "through_columns", "no_first_storey_columns", "interior_sills", "interior_studs",
                                         "upper_wall_beams", "floor_openings", "floor_zones", "low_floors", "earth_floors", "bath_floors", "first_floor", "second_floor"};
json linesNow(const json& given, const construction::AxisMoves& x, const construction::AxisMoves& y, int& gone) {
  const auto shifted = [](const construction::AxisMoves& m) {
    for (std::size_t i = 0; i < m.to.size(); ++i)
      if (m.to[i] >= 0 && m.to[i] != static_cast<int>(i)) return true;
    return false;
  };
  if (!shifted(x) && !shifted(y)) return given;
  bool lost = false;
  const auto number = [&](const json& n, const construction::AxisMoves& m) -> json {
    const auto i = n.get<long long>();
    if (i < 0 || i >= static_cast<long long>(m.to.size())) return n;
    if (m.to[static_cast<std::size_t>(i)] < 0) lost = true;
    return m.to[static_cast<std::size_t>(i)];
  };
  const auto pair = [](const json& j) { return j.is_array() && j.size() == 2 && j[0].is_number_integer() && j[1].is_number_integer(); };
  const std::function<json(const json&, const std::string&)> walk = [&](const json& j, const std::string& key) -> json {
    if (pair(j)) {
      if (key == "x") return json::array({number(j[0], x), number(j[1], x)});
      if (key == "y") return json::array({number(j[0], y), number(j[1], y)});
      if (key.empty() || key == "from" || key == "to" || key == "at" || key == "outline") return json::array({number(j[0], x), number(j[1], y)});
      return j;
    }
    if (j.is_array()) {
      json out = json::array();
      for (const auto& v : j) out.push_back(walk(v, key));
      return out;
    }
    if (j.is_object()) {
      json out = json::object();
      for (const auto& [k, v] : j.items()) out[k] = v.is_structured() ? walk(v, k) : v;
      return out;
    }
    return j;
  };
  if (!given.is_array()) {
    json out = walk(given, "");
    gone += lost;
    return out;
  }
  json out = json::array();
  for (const auto& e : given) {
    lost = false;
    json now = walk(e, "");
    if (lost) ++gone;
    else out.push_back(std::move(now));
  }
  return out;
}
// Lane framefix1: where a part was planned, seen from the grid lines ([line] on it, or [line, mm past it, mm to the next]), kept in
// the frame's record by its key (part_places): a part edited or deleted by hand is remembered by its key alone, which another part
// has once a line is added or taken away. [role, stage, x0, y0, z0, x1, y1, z1].
json placeOnLines(double v, const std::vector<GridAxis>& axes) {
  int i = 0;
  while (i + 1 < static_cast<int>(axes.size()) && axes[static_cast<std::size_t>(i + 1)].offset <= v + 1) ++i;
  const double past = v - axes[static_cast<std::size_t>(i)].offset;
  if (std::abs(past) <= 1) return json::array({i});
  const double rest = i + 1 < static_cast<int>(axes.size()) ? axes[static_cast<std::size_t>(i + 1)].offset - v : 0;
  return json::array({i, std::llround(past), std::llround(rest)});
}
std::optional<double> placeNow(const json& at, const construction::AxisMoves& m) {
  const auto line = [&](int i) -> std::optional<double> {
    if (i < 0 || i >= static_cast<int>(m.to.size()) || m.to[static_cast<std::size_t>(i)] < 0) return std::nullopt;
    return m.now[static_cast<std::size_t>(m.to[static_cast<std::size_t>(i)])];
  };
  const int i = at[0];
  const auto low = line(i);
  if (at.size() == 1) return low;
  const double past = at[1], rest = at[2];
  const auto high = past > 0 && rest > 0 ? line(i + 1) : std::nullopt;
  if (low && high) return *low + past * (*high - *low) / (past + rest);
  if (low) return *low + past;
  if (high) return *high - rest;
  return std::nullopt;
}
json partPlace(const Piece& p, const GridSpec& grid) {
  const auto x = [&](double v) { return placeOnLines(v, grid.x); };
  const auto y = [&](double v) { return placeOnLines(v, grid.y); };
  json out = json::array({p.role, p.stage, x(p.from.X()), y(p.from.Y()), std::llround(p.from.Z()), x(p.to.X()), y(p.to.Y()), std::llround(p.to.Z())});
  if (p.role == "floor_sheathing" && p.key.find("/opening/") != std::string::npos) out.push_back(std::llround(p.section.width));  // lane framefix2
  return out;
}
thread_local bool tSectionsPlaced = false;  // generateFrame() called by itself with member_sections under the parts' keys now
}  // namespace

// Lane jointdraw2: the bolts of the frames there are, as the specifications now say. A bolt stays where it is on the plan and keeps its
// id; one edited by hand is left as it is.
void Modeler::refitAnchorBolts(const StructuralSpecs& specs, Command& command) const {
  const auto levelAt = [&](const json& levels, const char* key) -> std::optional<double> {
    if (!levels.is_object() || !levels.contains(key) || !levels.at(key).is_string()) return std::nullopt;
    for (const FloorLevel& l : document_.settings().levels)
      if (l.id == levels.at(key).get<std::string>()) return l.elevation;
    return std::nullopt;
  };
  const StructuralSpecs before = structuralSpecsOf(document_);
  for (const Object& root : document_.objects()) {
    const auto* group = std::get_if<GroupNode>(&root.recipe.base);
    if (!group || group->constructionFrame.empty()) continue;
    json manifest = json::parse(group->constructionFrame, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("objects") || !manifest.contains("definitions")) continue;
    const auto top = levelAt(manifest.value("levels", json::object()), "sill_top"), under = levelAt(manifest.value("levels", json::object()), "foundation_top");
    if (!top || !under || *top <= *under) continue;
    const auto& patches = document_.settings().constructionOverrides;
    const auto patch = patches.find("timber");
    json entry = json::parse(construction::guideData("timber", patch == patches.end() ? "{}" : patch->second)).at("hardware").at("entries").at("anchor_bolt");
    json was = entry;
    const double overWas = fitAnchorEntry(was, before, *top - *under);
    // Lane anchorseat1: the rod where the sill's top is free, and the one where something lies on it.
    struct Rod {
      json entry;
      double over = 0;
      ComponentDefinition def;
      bool stored = false, used = false;
    };
    std::array<Rod, 2> rods;
    for (const bool sunk : {false, true}) {
      Rod& r = rods[sunk];
      r.entry = entry, r.over = fitAnchorEntry(r.entry, specs, *top - *under, sunk), r.def = rodDefinition(r.entry);
      for (Object& o : r.def.objects)
        if (!rebuild(o)) return;
      const auto shape = buildDefinitionShape(r.def);
      if (!shape) return;
      r.def.shape = *shape;
      const auto* stored = document_.findDefinition(r.def.id);
      r.stored = stored && construction::frameDefinitionFingerprint(*stored) == construction::frameDefinitionFingerprint(r.def);
      if (stored && !r.stored) r.def.id = generateObjectId();
    }
    OverSill things;
    addFloors(document_, things);
    for (const ObjectId& id : document_.subtree(root.id)) {
      const Object* o = document_.find(id);
      const auto kind = o->attributes.find("kind"), made = o->attributes.find("material_class");
      if (kind != o->attributes.end() && made != o->attributes.end() && made->second == "timber" && kind->second != "sill" && kind->second != "joint" && !o->shape.IsNull())
        things.add(document_.worldShape(*o));
    }
    std::set<ObjectId> left;  // the solids they had
    bool any = false;
    for (const ObjectId& id : document_.subtree(root.id)) {
      const Object* o = document_.find(id);
      const auto kind = o->attributes.find("kind");
      const auto* ref = std::get_if<ComponentInstance>(&o->recipe.base);
      if (!ref || kind == o->attributes.end() || kind->second != "anchor_bolt") continue;
      if (!manifest["objects"].contains(id) || manifest["objects"].at(id) != construction::frameFingerprint(*o)) continue;
      const ComponentDefinition* old = document_.findDefinition(ref->definitionId);
      const auto* rod = old && old->objects.size() == 1 ? std::get_if<LinearMember>(&old->objects[0].recipe.base) : nullptr;
      if (!rod || !manifest["definitions"].contains(old->id) || manifest["definitions"].at(old->id) != construction::frameDefinitionFingerprint(*old)) continue;
      const double length = rod->start.Distance(rod->end);
      // (a frame made before had one rod for all, 60 over the sill)
      const auto seat = o->attributes.find(kAnchorSeat);
      const bool wasSunk = seat != o->attributes.end() && seat->second == kAnchorSunk;
      const double end = wasSunk ? 0 : std::abs(length - was.at("length").get<double>()) < 0.01 ? overWas : 60;
      const gp_Pnt sillTop = gp_Pnt(0, 0, length - end).Transformed(document_.worldTransform(*o));
      const bool sunk = things.taken(sillTop, std::max(rods[0].over, 1.0));
      const Rod& r = rods[sunk];
      const ComponentDefinition& def = r.def;
      const double down = (length - end) - (r.entry.at("length").get<double>() - r.over);
      if (old->id == def.id && std::abs(down) < 1e-6 && sunk == wasSunk) continue;
      rods[sunk].used = true;
      Object now = *o;
      if (sunk) now.attributes[kAnchorSeat] = kAnchorSunk;
      else now.attributes.erase(kAnchorSeat);
      gp_Trsf shift;
      shift.SetTranslation(gp_Vec(0, 0, down));
      now.transform = now.transform * shift;
      now.recipe.base = ComponentInstance{def.id, {}, false};
      now.shape = def.shape;
      left.insert(old->id), any = true;
      manifest["objects"][id] = construction::frameFingerprint(now);
      command.deltas.push_back({id, *o, now, document_.indexOf(id)});
    }
    if (!any) continue;
    for (const Rod& r : rods) {
      if (!r.used) continue;
      const ComponentDefinition& def = r.def;
      left.erase(def.id);
      const bool known = r.stored || std::any_of(command.definitionDeltas.begin(), command.definitionDeltas.end(), [&](const auto& d) { return d.id == def.id && d.after; });
      if (!known) command.definitionDeltas.push_back({def.id, std::nullopt, def});
      manifest["definitions"][def.id] = construction::frameDefinitionFingerprint(def);
    }
    for (const ObjectId& id : left) {
      bool used = false;
      for (const Object& o : document_.objects()) {
        const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
        used = used || (ref && ref->definitionId == id && std::none_of(command.deltas.begin(), command.deltas.end(), [&](const auto& d) { return d.id == o.id; }));
      }
      if (used) continue;
      manifest["definitions"].erase(id);
      command.definitionDeltas.push_back({id, *document_.findDefinition(id), std::nullopt});
    }
    Object frame = root;
    std::get<GroupNode>(frame.recipe.base).constructionFrame = manifest.dump();
    // (the root's stamp is of its state without this record: it holds)
    command.deltas.push_back({root.id, root, frame, document_.indexOf(root.id)});
  }
}

Result<std::string> Modeler::generateFrame(const std::string& text) {
  using R = Result<std::string>;
  const auto began = std::chrono::steady_clock::now();
  try {
    json args = json::parse(text);
    need(args.is_object(), "Frame arguments must be an object");
    need(args.value("system", std::string("timber")) == "timber", "Only the timber recipe is implemented");
    need(args.value("recipe", std::string("post_beam_2storey")) == "post_beam_2storey",
         "Unknown timber recipe");
    if (args.contains("expected_revision"))
      need(args.at("expected_revision") == history_.revision(), "The model changed; preview the frame again");
    const std::string replacing = args.value("replace", std::string());
    const Object* oldRoot = replacing.empty() ? nullptr : document_.find(replacing);
    json previous = json::object();
    std::set<ObjectId> dirty, keep, oldIds;
    std::set<std::string> skipKeys;
    std::map<std::string, std::string> keptKinds;
    json askedSections = json::object();
    const bool preserve = args.value("on_modified", std::string("ask")) == "preserve";
    need(!args.contains("on_modified") || args.at("on_modified") == "ask" ||
             args.at("on_modified") == "preserve",
         "on_modified must be ask or preserve");
    if (!replacing.empty()) {
      need(oldRoot != nullptr, "Frame to replace was not found");
      const auto* group = std::get_if<GroupNode>(&oldRoot->recipe.base);
      need(group && !group->constructionFrame.empty(), "replace must name a generated frame group");
      previous = json::parse(group->constructionFrame);
      if (previous.contains("root_world")) {
        Object worldRoot = *oldRoot;
        worldRoot.transform = document_.worldTransform(*oldRoot);
        if (construction::frameFingerprint(worldRoot) != previous.at("root_world")) dirty.insert(replacing);
      } else if (!oldRoot->parent.empty()) {
        // Older nested-frame records did not retain the parent's world pose.
        // Without that evidence, preserve the existing frame rather than reset it.
        dirty.insert(replacing);
      }
      for (const auto& key : previous.value("suppressed_keys", json::array()))
        skipKeys.insert(key.get<std::string>());
      if (!skipKeys.empty() && !preserve)
        return R::failure(
            "requires_decision: 以前に保持・削除した生成物があります。保持を続けるなら on_modified: preserve "
            "を指定します。");
      for (const auto& id : document_.subtree(replacing)) oldIds.insert(id);
      const auto& snapshots = previous.at("objects");
      for (const auto& [id, stamp] : snapshots.items()) {
        const auto* current = document_.find(id);
        if (!current || construction::frameFingerprint(*current) != stamp) dirty.insert(id);
      }
      for (const auto& id : oldIds)
        if (!snapshots.contains(id)) dirty.insert(id);
      for (const auto& [id, stamp] : previous.at("definitions").items()) {
        const auto* d = document_.findDefinition(id);
        if (!d || construction::frameDefinitionFingerprint(*d) != stamp) {
          for (const auto& oid : oldIds)
            if (const auto* o = document_.find(oid)) {
              const auto* instance = std::get_if<ComponentInstance>(&o->recipe.base);
              if (instance && instance->definitionId == id) dirty.insert(oid);
            }
        }
      }
      need(!dirty.count(replacing),
           "requires_decision: 架構全体のコンテナーが編集されています。元の架構を保持して、replace "
           "を省略し別に生成します。");
      if (!dirty.empty() && !preserve) {
        json list = json::array();
        for (const auto& id : dirty) list.push_back(id);
        return R::failure(
            "requires_decision: 手で編集・追加・削除された生成物があります。保持するなら on_modified: "
            "preserve、別に作るなら replace を省略します。対象=" +
            list.dump());
      }
      for (const auto& id : dirty) {
        const Object* o = document_.find(id);
        if (o)
          for (const auto& child : document_.subtree(id)) keep.insert(child);
        if (previous.value("keys", json::object()).contains(id))
          skipKeys.insert(previous.at("keys").at(id).get<std::string>());
      }
      for (const auto& id : keep) {
        const auto* o = document_.find(id);
        const auto it = o->attributes.find("frame_key");
        if (it != o->attributes.end()) {
          skipKeys.insert(it->second);
          const auto kind = o->attributes.find("kind");
          if (kind != o->attributes.end()) keptKinds[it->second] = kind->second;
        }
      }
      json inputs = previous.at("inputs");
      if (args.contains("inputs")) {
        auto elevation = [&](const char* key) {
          const std::string id = previous.at("levels").at(key);
          for (const auto& l : document_.settings().levels)
            if (l.id == id) return l.elevation;
          throw std::runtime_error("A frame level is missing: " + std::string(key));
        };
        const auto& requested = args.at("inputs");
        for (const auto& [key, base, top] :
             {std::tuple<const char*, const char*, const char*>{"foundation_top", "gl", "foundation_top"},
              {"storey_height", "first_fl", "second_fl"},
              {"eave_height", previous.at("levels").contains("second_fl") ? "second_fl" : "first_fl",
               "eave_top"}}) {
          if (requested.contains(key) && previous.at("levels").contains(top))
            need(std::abs(num(requested, key, 0) - (elevation(top) - elevation(base))) < 1e-6,
                 "Existing frame heights follow levels. Change them with set_levels / レベル編集 before "
                 "regeneration");
        }
      }
      if (args.contains("inputs")) {
        // Lane structbase2: only the sections of some pieces asked for (set_frame_member_sections, the screen's 断面, the proposals).
        // Not the frame's own second pass, which carries the sections chosen before to the keys now: a piece kept by hand among them is no request.
        const json& given = args.at("inputs");
        if (!tSectionsPlaced && given.is_object() && given.size() == 1 && given.contains("member_sections") && given.at("member_sections").is_object())
          askedSections = given.at("member_sections");
        inputs.merge_patch(args.at("inputs"));
        // Lane frame5b (N3-02, seen again on the persona's copy): a plan is one whole shape ({x,y} or {outline} or
        // {rectangles}), not a set of keys to mix. Merged key by key, the old frame's {outline} stayed beside the walls'
        // new {rectangles} and, read first, kept the old plan: the lean-to drawn beyond it got no columns and no roof
        // framing. A plan that is given replaces the old one whole.
        for (const char* plan : {"first_floor", "second_floor"})
          if (args.at("inputs").contains(plan) && args.at("inputs").at(plan).is_object()) inputs[plan] = args.at("inputs").at(plan);
      }
      // Existing level edits remain the planning heights on regeneration.
      // Existing heights are edited through setLevels, which also moves any
      // other objects attached to them; generation does not bypass that path.
      json bindings = previous.at("levels");
      if (inputs.contains("levels")) bindings.merge_patch(inputs.at("levels"));
      inputs["levels"] = bindings;
      args["inputs"] = inputs;
    }
    // Lane outerdefault1: always said in what the frame keeps: a new one by the default, one made before without it as it stands.
    if (!args.contains("inputs")) args["inputs"] = json::object();
    if (json& inputs = args["inputs"]; inputs.is_object() && (!inputs.contains("outer_beams") || inputs.at("outer_beams").is_null()))
      inputs["outer_beams"] = oldRoot ? construction::kOuterBeamsUnsaid : construction::kOuterBeamsDefault;
    if (json& inputs = args["inputs"]; inputs.is_object()) {  // lane frameends1
      if (!inputs.contains("verge_beams") || inputs.at("verge_beams").is_null()) inputs["verge_beams"] = oldRoot ? construction::kVergeBeamsUnsaid : construction::kVergeBeamsDefault;
      if (!inputs.contains("opening_beams") || inputs.at("opening_beams").is_null()) inputs["opening_beams"] = oldRoot ? construction::kOpeningBeamsUnsaid : construction::kOpeningBeamsDefault;
    }
    if (json& inputs = args["inputs"]; inputs.is_object() && (!inputs.contains("edge_joists") || inputs.at("edge_joists").is_null()))  // lane subfloor1
      inputs["edge_joists"] = oldRoot ? construction::kEdgeJoistsUnsaid : construction::kEdgeJoistsDefault;
    std::string name = oldRoot ? oldRoot->name : args.value("name", std::string());
    if (name.empty()) {
      int n = 1;
      do {
        name = "木造架構 " + std::to_string(n++);
      } while (std::any_of(document_.objects().begin(), document_.objects().end(),
                           [&](const Object& o) { return o.name == name; }) ||
               // a level of this frame name still used by something: pick the next name
               std::any_of(document_.settings().levels.begin(), document_.settings().levels.end(),
                           [&](const FloorLevel& l) {
                             return l.name.rfind(name + " ", 0) == 0 && levelInUse(document_, l.id);
                           }));
    }
    Plan plan(*this, args, name, oldRoot != nullptr);
    // Lane framefix1: a beam kept (or deleted) by hand that was made of several stands for them all: none of them comes back beside it.
    const json mergedWere = previous.value("merged_beams", json::object());
    for (const auto& [key, others] : mergedWere.items())
      for (const auto& other : others) plan.mergedBefore[key].insert(other.get<std::string>());
    for (const auto& [key, others] : plan.mergedBefore)
      if (skipKeys.count(key)) skipKeys.insert(others.begin(), others.end()), plan.mergedBeams[key] = others;
    plan.keptKeys = skipKeys;
    plan.keptKinds = keptKinds;
    // Lane sameid1: the lines before and now, in the plan system of the grid now (a grid of the person's own: its lines by their ids,
    // and what stood on a line moved has gone with it already). What the inputs kept say by a line's number (a brace from [6, 0] to
    // [8, 0]) goes to that line's number now: it stood a bay beside without a word.
    construction::AxisMoves movesX, movesY;
    std::map<std::string, std::string> keptMoves;  // lane framefix1: the keys of the parts kept or deleted by hand, before -> now
    std::set<std::string> unplaced;                // of those, the ones with no place now (a line gone)
    bool keptByPlace = false;
    json handPlaces = json::object();  // lane framefix2: where those at the floor openings were planned, by the keys they have now
    json handLevels = json::object();  // lane lowerfix2: the height (world mm) the plan has now for the parts by hand of a floor let down
    plan.gridKnown = [&] {
      const ObjectId was = previous.contains("grid") && previous["grid"].is_string() ? previous["grid"].get<std::string>() : ObjectId();
      if (!was.empty() && was == plan.gridId) {
        const json lines = previous.value("grid_lines", json::object());
        const auto byId = [&](const char* family, const std::vector<GridAxis>& now) {
          construction::AxisMoves m;
          const json before = lines.value(family, json::array());
          for (const auto& a : now) m.now.push_back(a.offset);
          for (const auto& id : before) {
            const auto it = std::find_if(now.begin(), now.end(), [&](const GridAxis& a) { return id == a.id; });
            m.to.push_back(it == now.end() ? -1 : static_cast<int>(it - now.begin()));
            m.was.push_back(it == now.end() ? 0 : it->offset);
          }
          return m;
        };
        if (lines.contains("x") && lines.contains("y")) movesX = byId("x", plan.grid.x), movesY = byId("y", plan.grid.y);
      } else if (const auto* spec = was.empty() ? nullptr : gridSpec(was)) {
        const gp_Trsf at = plan.gridWorld.Inverted() * document_.worldTransform(*document_.find(was));
        if (std::abs(at.Value(1, 1) - 1) < 1e-9 && std::abs(at.Value(2, 2) - 1) < 1e-9) {
          const auto places = [](const std::vector<GridAxis>& axes, double from) {
            std::vector<double> out;
            for (const auto& a : axes) out.push_back(a.offset + from);
            std::sort(out.begin(), out.end());
            return out;
          };
          movesX = construction::axisMoves(places(spec->x, at.Value(1, 4)), places(plan.grid.x, 0));
          movesY = construction::axisMoves(places(spec->y, at.Value(2, 4)), places(plan.grid.y, 0));
        }
      }
      int lostHoles = 0;  // lane framefix1: the bays opened for each stair, by the lines now
      const json holesWere = linesNow(previous.value("stair_holes", json::array()), movesX, movesY, lostHoles);
      for (const auto& h : holesWere)
        plan.stairHolesBefore[h.at("stair").get<std::string>()] = {{h.at("x")[0].get<int>(), h.at("x")[1].get<int>(), h.at("y")[0].get<int>(), h.at("y")[1].get<int>()}, h.value("whole", false)};
      const json asked = json::parse(text).value("inputs", json::object());
      std::string without;
      for (const char* key : kLineNumbered) {
        if (!plan.inputs.contains(key) || (asked.is_object() && asked.contains(key))) continue;
        int gone = 0;
        json now = linesNow(plan.inputs[key], movesX, movesY, gone);
        if (gone && !now.is_array()) continue;  // a plan's outline with a line gone: as it was given
        plan.inputs[key] = std::move(now);
        if (gone) without += (without.empty() ? "" : "、") + construction::frameInputPartName(key) + " " + std::to_string(gone) + " か所";
      }
      if (!without.empty())
        plan.warnings.push_back("要確認：通り芯が無くなったので、その通り芯で入れてあった " + without + "を外しました（ほかの通り芯には移していません）。");
      // Lane framefix1: the parts edited or deleted by hand, by the keys those places have now: a plan with nothing kept says them.
      // Lane framefix2: with the lines as they were, those at the floor openings alone: their keys count the pieces an opening leaves
      // ("/opening/<n>"), and a stair moved or an opening more makes those others. Lane lowerfix2: those of a floor let down too
      // ("/low/<mm>"): the floor put back, such a piece has its old key again, or no place.
      const json places = previous.value("part_places", json::object());
      const bool same = movesX.sameLines() && movesY.sameLines();
      const auto atOpening = [&](const std::string& key) {
        const auto has = [](const std::string& k) { return k.find("/opening/") != std::string::npos || Plan::lowKey(k); };
        const auto of = plan.mergedBeams.find(key);
        return has(key) || (of != plan.mergedBeams.end() && std::any_of(of->second.begin(), of->second.end(), has));
      };
      if (same ? std::none_of(skipKeys.begin(), skipKeys.end(), atOpening) : places.empty() || movesX.was.empty() || movesY.was.empty()) return;
      const auto kept = [&](const std::string& key) { return keptKinds.count(key) > 0; };  // else deleted
      // A fitting has no place of its own in the record: it goes with its member (its key begins with the member's).
      std::map<std::string, std::string> ownerOf;
      std::map<std::string, Plan::Hand> stoodAt;
      std::vector<construction::PartPlace> stood, stands;
      for (const auto& key : skipKeys) {
        if (same && !atOpening(key)) continue;
        std::string owner = key;
        while (!places.contains(owner) && owner.find('/') != std::string::npos) owner.resize(owner.rfind('/'));
        if (!places.contains(owner)) {
          if (same) ownerOf[key] = key.substr(0, std::min(key.find("/fitting/"), key.find("/joint/")));  // a frame of before: by the key
          continue;
        }
        ownerOf[key] = owner;
        if (stoodAt.count(owner)) continue;
        const json& at = places.at(owner);
        const auto x0 = placeNow(at[2], movesX), y0 = placeNow(at[3], movesY), x1 = placeNow(at[5], movesX), y1 = placeNow(at[6], movesY);
        if (!x0 || !y0 || !x1 || !y1) continue;
        const Plan::Hand h{at[0].get<std::string>(), at[1].get<std::string>(), owner, gp_Pnt(*x0, *y0, at[4].get<double>()), gp_Pnt(*x1, *y1, at[7].get<double>()), at.size() > 8 ? at[8].get<double>() : 0.0};
        stoodAt.emplace(owner, h);
        if (h.width <= 0) stood.push_back({h.role, h.stage, h.key, h.a, h.b});
      }
      // "floor/opening/2/<n>/..." of a stair's hole as it is said now, by the stair: the one whose hole it stood at.
      const std::string second = "floor/opening/2/";
      const auto byStair = [&](const std::string& key, const Plan* made) -> std::string {
        if (key.rfind(second, 0) != 0) return {};
        const std::string rest = key.substr(second.size()), number = rest.substr(0, rest.find('/'));
        if (number.empty() || number.find_first_not_of("0123456789") != std::string::npos) return key;
        if (const auto at = stoodAt.find(key); at != stoodAt.end()) {
          const double mx = (at->second.a.X() + at->second.b.X()) / 2, my = (at->second.a.Y() + at->second.b.Y()) / 2;
          for (const auto& h : holesWere)
            if (mx > plan.x(h.at("x")[0].get<int>()) - 1 && mx < plan.x(h.at("x")[1].get<int>()) + 1 && my > plan.y(h.at("y")[0].get<int>()) - 1 && my < plan.y(h.at("y")[1].get<int>()) + 1)
              return second + h.at("stair").get<std::string>() + rest.substr(number.size());
          return {};
        }
        if (!made || number.size() > 4) return {};
        const auto of = made->stairOfHole.find(std::stoi(number));
        return of == made->stairOfHole.end() ? std::string() : second + of->second + rest.substr(number.size());
      };
      for (const auto& [owner, h] : stoodAt)  // (one deleted at a stair's hole goes with the stair, wherever that is)
        if (skipKeys.count(owner) && atOpening(owner) && (kept(owner) || byStair(owner, nullptr).empty())) plan.hands.push_back(h);
      Plan bare(*this, args, name, oldRoot != nullptr);
      bare.gridKnown = [&] { bare.inputs = plan.inputs; };
      bare.stairHolesBefore = plan.stairHolesBefore;
      bare.hands = plan.hands;
      bare.mergeNone = true;
      bare.build();
      std::set<std::string> keysNowHere;
      for (const auto& p : bare.pieces) {
        keysNowHere.insert(p.key);
        stands.push_back({p.role, p.stage, p.key, p.from, p.to});
      }
      auto found = construction::sameParts(stood, stands, construction::AxisMoves(), construction::AxisMoves());
      // Lane lowerfix2: a part planned in a floor let down is none of the floor at the storey's height, whatever lies over it.
      const auto sameFloor = [](const std::string& key, double z, const std::string& now, double zNow) {
        return !Plan::lowKey(key) || Plan::lowKey(now) || std::abs(z - zNow) <= 5;
      };
      for (std::size_t j = 0; j < stands.size(); ++j)
        if (found[j] >= 0)
          if (const auto& w = stood[static_cast<std::size_t>(found[j])]; !sameFloor(w.key, w.a.Z(), stands[j].key, stands[j].a.Z())) found[j] = -1;
      std::map<std::string, std::vector<std::string>> standsFor;  // the key before -> the keys now, its own first
      for (std::size_t j = 0; j < stands.size(); ++j)
        if (found[j] >= 0) standsFor[stood[static_cast<std::size_t>(found[j])].key].push_back(stands[j].key);
      for (std::size_t j = 0; j < stands.size(); ++j) {  // one cut in two by a new line: both
        if (found[j] >= 0) continue;
        for (const auto& w : stood) {
          const auto flat = [&](const gp_Pnt& p) { return same ? gp_Pnt(p.X(), p.Y(), 0) : p; };  // (the floor's height may be another now)
          const gp_Pnt a = flat(w.a), b = flat(w.b), c = flat(stands[j].a), d = flat(stands[j].b);
          const auto on = [&](const gp_Pnt& p) { return std::abs(a.Distance(p) + p.Distance(b) - a.Distance(b)) < 0.5; };
          if (w.role != stands[j].role || w.stage != stands[j].stage || a.Distance(b) < 50 || c.Distance(d) < 50 || !on(c) || !on(d)) continue;
          if (!sameFloor(w.key, w.a.Z(), stands[j].key, stands[j].a.Z())) continue;
          standsFor[w.key].push_back(stands[j].key);
          break;
        }
      }
      // Lane framefix2: the floor boards at an opening: what lies in the one there was.
      for (const auto& [owner, h] : stoodAt) {
        if (h.width <= 0) continue;
        for (const auto& p : bare.pieces) {
          if (p.role != h.role || p.stage != h.stage || !p.hardware.empty() || !sameFloor(owner, h.a.Z(), p.key, p.from.Z())) continue;
          const double half = p.section.width / 2, x = h.a.X(), y0 = std::min(h.a.Y(), h.b.Y()), y1 = std::max(h.a.Y(), h.b.Y());
          if (p.from.X() - half > x - h.width / 2 - 5 && p.from.X() + half < x + h.width / 2 + 5 && std::min(p.from.Y(), p.to.Y()) > y0 - 5 && std::max(p.from.Y(), p.to.Y()) < y1 + 5)
            standsFor[owner].push_back(p.key);
        }
      }
      std::set<std::string> asSaid;  // found by the key alone
      if (same || !stoodAt.empty())
        for (const auto& [key, owner] : ownerOf) {
          if (standsFor.count(owner) || !atOpening(owner)) continue;
          const auto at = stoodAt.find(owner);
          std::string to = byStair(owner, &bare);
          if (to.empty() && at == stoodAt.end() && same) to = owner;
          const auto j = std::find_if(stands.begin(), stands.end(), [&](const construction::PartPlace& p) { return p.key == to; });
          if (to.empty() || j == stands.end()) continue;
          if (at != stoodAt.end() && kept(owner)) {  // a beam beside the one kept is another; one in it is not
            const gp_Pnt a0(at->second.a.X(), at->second.a.Y(), 0), b0(at->second.b.X(), at->second.b.Y(), 0), a1(j->a.X(), j->a.Y(), 0), b1(j->b.X(), j->b.Y(), 0);
            if (std::max(a0.Distance(a1), b0.Distance(b1)) > 100) continue;
          }
          standsFor[owner].push_back(to);
          asSaid.insert(owner);
        }
      std::set<std::string> skipNow;
      std::map<std::string, std::string> kindsNow;
      std::map<std::string, std::set<std::string>> mergedNow;
      std::map<std::string, std::string> parked;
      const auto alone = [&](const std::string& key) {  // no place now: not to stand in the way of the part that has its key
        if (const auto it = parked.find(key); it != parked.end()) return it->second;
        std::string own = key;
        if (keysNowHere.count(key) || (atOpening(key) && key.find("/kept") == std::string::npos)) {
          own += "/kept";
          while (keysNowHere.count(own) || skipKeys.count(own) || skipNow.count(own)) own += "+";
        }
        return parked[key] = own;
      };
      const auto record = [&](const std::string& owner, const std::string& to) {
        const auto at = stoodAt.find(owner);
        if (at == stoodAt.end() || !atOpening(owner) || asSaid.count(owner)) return;
        Piece p;
        p.role = at->second.role, p.stage = at->second.stage, p.key = at->second.key, p.from = at->second.a, p.to = at->second.b;
        json place = partPlace(p, plan.grid);
        if (place.size() > 8) place.erase(8);
        if (at->second.width > 0) place.push_back(std::llround(at->second.width));
        handPlaces[to] = place;
      };
      std::set<std::string> within;  // in a beam made of several, whose place is all of it
      for (const auto& [key, others] : plan.mergedBeams)
        for (const auto& other : others)
          if (!places.contains(other)) within.insert(other);
      const auto asWas = [&](const std::string& key) { return same && !atOpening(key); };
      for (const auto& key : skipKeys) {
        if (asWas(key)) {
          skipNow.insert(key);
          if (const auto kind = keptKinds.find(key); kind != keptKinds.end()) kindsNow[key] = kind->second;
          continue;
        }
        if (within.count(key)) continue;
        const auto owner = ownerOf.find(key);
        if (owner != ownerOf.end() && owner->second != key) {
          const auto of = standsFor.find(owner->second);
          const std::string suffix = key.substr(owner->second.size()), to = (of == standsFor.end() ? alone(owner->second) : of->second.front()) + suffix;
          if (of == standsFor.end()) {
            if (!same || kept(key)) unplaced.insert(key);
            record(owner->second, alone(owner->second));
          } else if (!kept(key) && skipKeys.count(owner->second)) {
            for (const auto& each : of->second) skipNow.insert(each + suffix);
          }
          if (to != key) keptMoves[key] = to;
          skipNow.insert(to);
          if (const auto kind = keptKinds.find(key); kind != keptKinds.end()) kindsNow[to] = kind->second;
          continue;
        }
        const auto it = standsFor.find(key);
        const std::string first = it == standsFor.end() ? alone(key) : it->second.front();
        if (it == standsFor.end() && (!same || kept(key))) unplaced.insert(key);
        record(key, first);
        if (first != key) keptMoves[key] = first;
        skipNow.insert(first);
        if (it != standsFor.end()) {
          skipNow.insert(it->second.begin(), it->second.end());
          if (it->second.size() > 1) mergedNow[first].insert(it->second.begin() + 1, it->second.end());
        }
        if (const auto kind = keptKinds.find(key); kind != keptKinds.end()) kindsNow[first] = kind->second;
      }
      const auto moved = [&](const std::string& key) { const auto it = keptMoves.find(key); return it == keptMoves.end() ? key : it->second; };
      for (const auto& [key, others] : plan.mergedBeams)
        for (const auto& other : others) {
          if (within.count(other) && !asWas(key)) continue;
          mergedNow[moved(key)].insert(moved(other));
          if (const auto rest = mergedNow.find(moved(other)); rest != mergedNow.end() && moved(other) != moved(key)) {
            mergedNow[moved(key)].insert(rest->second.begin(), rest->second.end());
            mergedNow.erase(moved(other));
          }
        }
      for (const auto& [owner, now] : standsFor) {  // lane lowerfix2
        if (!kept(owner)) continue;
        const auto j = std::find_if(stands.begin(), stands.end(), [&](const construction::PartPlace& p) { return p.key == now.front(); });
        if (j != stands.end() && (Plan::lowKey(owner) || Plan::lowKey(j->key) || previous.value("hand_levels", json::object()).contains(owner)))
          handLevels[j->key] = (j->a.Z() >= j->b.Z() ? j->a : j->b).Transformed(plan.gridWorld).Z();
      }
      keptByPlace = true;
      skipKeys = std::move(skipNow);
      keptKinds = std::move(kindsNow);
      plan.keptKeys = skipKeys;
      plan.keptKinds = keptKinds;
      plan.mergedBeams = plan.mergedBefore = std::move(mergedNow);
    };
    plan.build();
    plan.openingConflicts(skipKeys);
    // Lane opening-columns (A1-11): the side columns of the wide openings (asked for), before the beam supports and
    // the joints look for columns; the alignment proposals (told only).
    plan.openingSideColumns();
    plan.openingAlignment();
    // Lane struct3: a column (or a 受け梁 over a door) for a long floor / roof beam with nowhere to be joined, once
    // the columns in openings are gone, before the joints are placed.
    plan.beamSupports();
    // Lane framegen (G-1〜G-3): the lintels and the sills on the uprights beside the openings, once every column is
    // known (the side columns, and those beamSupports() adds: a まぐさ受け made before one would stand in its place).
    plan.openingFraming();
    plan.fitBolts();  // docs/406 その 30: from the middles of the columns that stand now
    // Lane posts (D-16): the 跳ね出し梁 under a balcony and the 持ち出し材 under a bay window (on the window posts), before
    // the joints are placed (a beam run out is longer).
    plan.overhangMembers();
    // After the columns left out in openings are gone: they are no support, and a beam framing in where one was
    // lands between columns (lane rim-eave-runs).
    plan.supportJoints();
    // Lane frameinputs (抜-2): the posts under a beam of its own section follow its underside.
    plan.followRimSection();  // lane guidefix1: before the members of their own section
    plan.followMemberSections();
    // Lane structbase2: a section asked for one piece and not taken by it is refused: it was answered as done, with nothing changed.
    for (const auto& [key, section] : askedSections.items()) {
      const std::string whole = key.substr(0, key.find("/opening/"));
      need(!skipKeys.count(key) && !skipKeys.count(whole),
           "断面が効きません：「" + key + "」は手で編集した部材なので、架構を作り直しても今の形のままです。部材の断面を変更（change_member）で変えます");
      need(section.is_null() || plan.usedMemberSections.count(key),
           "断面が効きません：「" + key + "」は架構が断面を決める部材で、1 本だけの断面を持てません。「木造架構」の窓（inputs.sections）で、同じ役の部材の断面を変えます");
    }
    plan.followUpperLow();  // lane upperfloor1
    plan.seatCantilevers();  // lane examplefix6: after every other rule for the columns' heads
    // Lane framegen (G-7): the braces' heads at their columns' tops, once every post has its final height.
    plan.braceHeads();
    plan.openingEndsAtBraces();  // lane roughopen1
    // Lane facepanel (M-7): the 面材 of the bearing walls, once every upright is final (the joints find them).
    plan.alignOuterBeams();  // lane outerface1
    if (plan.outerBeamsAtFaces()) plan.openingFits();  // lane outerface2: by the corners' columns where they stand then
    plan.panels();
    // Lane posts (D-5): every second-storey column with no column under it told and marked 上階柱 on its 受け梁.
    plan.upperColumnsOnBeams();
    plan.askedColumnsWithoutSill();  // lane houses5
    if (!plan.handsCutAt.empty()) {  // lane framefix2
      std::string names;
      for (const auto& key : plan.handsCutAt) names += (names.empty() ? "" : "、") + key;
      plan.warnings.push_back("要確認：床の開口が変わって、手で直した・消した部材（" + names + "）の続きにも部材が要るので、その端で分けて作りました。継ぎ目の下の受け方を決めます。");
    }
    if (!keep.empty() && !plan.openings.empty())
      plan.warnings.push_back("保持した手編集部材と開口の関係は未評価です。生成計画の競合警告とは別に確認します。");
    if (!keep.empty()) {  // lane roughopen1: but whether the windows' frames have their room by them
      std::string list;
      for (const auto& f : doc::shortOpenings(document_, &keep)) {
        const Object* host = document_.find(f.host);
        std::string what;
        const auto say = [&](const std::string& t) { what += (what.empty() ? "" : "・") + t; };
        if (f.head > 0) say("まぐさまで " + std::to_string(std::llround(f.head)) + " mm");
        if (f.foot > 0) say("窓台まで " + std::to_string(std::llround(f.foot)) + " mm");
        if (f.sides > 0 || f.shift != 0) say("脇の柱まで " + std::to_string(std::llround(f.sides > 0 ? f.sides : std::abs(f.shift))) + " mm");
        list += (list.empty() ? "" : "、") + (host ? host->name : f.host) + " 開口" + std::to_string(f.index) + "（" + what + " 足りない）";
      }
      if (!list.empty()) plan.warnings.push_back("要確認：手で決めた材は動かしていません。窓・戸の枠の外形とすき間に対して足りない所があります：" + list + "。その材を動かすか、窓・戸の大きさを変えます。");
    }
    Object root;
    if (oldRoot)
      root = *oldRoot;
    else {
      root.id = generateObjectId();
      root.parent = activeGroup_;
      root.name = name;
      root.recipe.base = GroupNode{};
      if (!activeGroup_.empty())
        root.transform = document_.worldTransform(*document_.find(activeGroup_)).Inverted();
    }
    // Lane lshape: an L's first-floor outline on the frame's group, in world mm ([[x, y], ...]), for what reads the
    // plan's corners from the frame (the N value's 出隅 when no walls are drawn). None on a rectangle.
    if (const json note = plan.planNote(); !note.is_null()) {
      json outline = json::array();
      for (const auto& p : note.at("outline")) {
        const gp_Pnt w = plan.world(plan.at(p[0].get<int>(), p[1].get<int>(), 0));
        outline.push_back({std::round(w.X() * 1000) / 1000, std::round(w.Y() * 1000) / 1000});
      }
      root.attributes["first_floor_outline"] = outline.dump();
    } else {
      root.attributes.erase("first_floor_outline");
    }
    const gp_Trsf rootWorld = oldRoot ? document_.worldTransform(*oldRoot) : gp_Trsf();
    const gp_Trsf intoRoot = rootWorld.Inverted();
    std::vector<Object> created;
    std::set<ObjectId> reusedGrid;
    std::vector<ComponentDefinition> addedDefinitions;
    std::map<std::string, ComponentDefinition> definitions;
    std::map<std::string, ObjectId> stages;
    // Lane fuzz1: a part made again at the same place in the frame (lane sameid1: FrameSameParts.h; a stage's group by its name) is the same
    // object: what names it by its id (a saved selection, a thing that follows it, a dimension) was lost without a word.
    std::set<ObjectId> reused;
    std::map<std::string, ObjectId> stagesWere;
    std::vector<ObjectId> partsWere;
    for (const auto& id : oldIds) {
      if (id == root.id || keep.count(id) || !previous.at("objects").contains(id)) continue;
      const Object* o = document_.find(id);
      if (const auto it = o->attributes.find("frame_key"); it != o->attributes.end()) {
        if (it->second.rfind("grid/", 0) != 0) partsWere.push_back(id);
      }
      else if (o->isContainer() && o->parent == root.id) stagesWere.emplace(o->name, id);
    }
    const auto sameId = [&](const std::map<std::string, ObjectId>& were, const std::string& key) {
      const auto it = were.find(key);
      return it != were.end() && reused.insert(it->second).second ? it->second : generateObjectId();
    };
    auto group = [&](const std::string& title) {
      Object g;
      g.id = sameId(stagesWere, title);
      g.parent = root.id;
      g.name = title;
      g.layer = title;
      g.recipe.base = GroupNode{};
      created.push_back(g);
      return g.id;
    };
    for (const char* title : {"基礎・土台", "1階床組", "1階軸組", "2階床組", "2階軸組", "小屋組"}) {
      if (plan.storeys == 1 && std::string(title).rfind("2階", 0) == 0) continue;
      stages[title] = group(title);
    }
    if (!plan.gridId.empty() && oldIds.count(plan.gridId) && !keep.count(plan.gridId)) {
      for (const auto& id : document_.subtree(plan.gridId)) {
        reusedGrid.insert(id);
        created.push_back(*document_.find(id));
      }
    }
    if (!keep.empty()) {
      const ObjectId retained = group("手編集（保持）");
      for (const auto& id : keep) {
        Object o = *document_.find(id);
        if (const auto key = o.attributes.find("frame_key"); key != o.attributes.end())  // lane framefix1: the key its place has now
          if (const auto to = keptMoves.find(key->second); to != keptMoves.end()) key->second = to->second;
        if (!keep.count(o.parent)) {
          o.transform = intoRoot * document_.worldTransform(o);
          o.parent = retained;
        }
        created.push_back(std::move(o));
      }
    }
    if (plan.gridId.empty()) {
      Modeler scratch;
      std::vector<double> xs, ys;
      for (int i = 1; i <= plan.nx; ++i) xs.push_back(plan.x(i) - plan.x(i - 1));
      for (int j = 1; j <= plan.ny; ++j) ys.push_back(plan.y(j) - plan.y(j - 1));
      const auto grid = scratch.createGridLines(plan.gridWorld.TranslationPart(), xs, ys);
      need(grid.ok(), grid.error());
      plan.gridId = grid->grid;
      plan.grid = *scratch.gridSpec(grid->grid);
      // Lane fuzz1: with the same lines as before it is the grid it was: walls and members a person pinned to it stay pinned.
      const auto partOf = [](const Object& o, std::map<std::string, int>& seen) {
        const auto said = [&](const char* k) { const auto it = o.attributes.find(k); return it == o.attributes.end() ? std::string() : it->second; };
        const std::string part = o.isContainer() ? "grid" : said("grid_part") + "/" + said("grid_axis");
        return part + "/" + std::to_string(seen[part]++);
      };
      const ObjectId gridWas = previous.is_object() && previous.contains("grid") && previous["grid"].is_string() ? previous["grid"].get<std::string>() : ObjectId();
      std::map<ObjectId, ObjectId> gridIds;  // the scratch model's id -> the one it has here
      if (const auto* was = oldIds.count(gridWas) && !keep.count(gridWas) ? document_.find(gridWas) : nullptr) {
        const auto* spec = gridSpec(gridWas);
        const auto same = [](const std::vector<GridAxis>& a, const std::vector<GridAxis>& b) {
          return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const GridAxis& l, const GridAxis& r) { return l.id == r.id; });
        };
        if (spec && same(spec->x, plan.grid.x) && same(spec->y, plan.grid.y) && movesX.sameLines() && movesY.sameLines()) {
          std::map<std::string, int> seen, seenHere;
          std::map<std::string, ObjectId> were;
          were.emplace(partOf(*was, seenHere), gridWas);
          for (const auto& id : document_.children(gridWas))
            if (!keep.count(id)) were.emplace(partOf(*document_.find(id), seenHere), id);
          for (const auto& o : scratch.document().objects())
            if (const auto it = were.find(partOf(o, seen)); it != were.end() && reused.insert(it->second).second) gridIds[o.id] = it->second;
        } else {
          const auto pinned = std::count_if(document_.objects().begin(), document_.objects().end(), [&](const Object& o) {
            const auto wall = o.attributes.find("wall_grid_pin");
            return !oldIds.count(o.id) && ((o.gridPin && o.gridPin->grid == gridWas) || (wall != o.attributes.end() && wall->second.find(gridWas) != std::string::npos));
          });
          if (pinned > 0) tellBeside("通り芯が増えたか減ったので、前の通り芯に付けてあった " + std::to_string(pinned) + " 個は、もう通り芯について動きません。付け直します");
        }
      }
      const auto here = [&](const ObjectId& id) { const auto it = gridIds.find(id); return it == gridIds.end() ? id : it->second; };
      const ObjectId scratchGrid = plan.gridId;
      plan.gridId = here(scratchGrid);
      for (const auto& o : scratch.document().objects()) {
        Object copy = o;
        copy.id = here(o.id);
        if (copy.parent == scratchGrid) copy.parent = plan.gridId;
        if (copy.id == plan.gridId) {
          copy.parent = root.id;
          copy.transform = intoRoot * copy.transform;
          copy.name = name + " 通り芯";
        }
        copy.attributes["frame_key"] = "grid/" + copy.id;
        created.push_back(std::move(copy));
      }
    }
    const double boltOver = fitAnchorEntry(plan.data.at("hardware").at("entries").at("anchor_bolt"), structuralSpecsOf(document_),
                                           plan.height("sill_top") - plan.height("foundation_top"));  // lane jointdraw2
    // Lane anchorseat1: the bolts with a joist, a board or a floor on the sill where their nut would be: their nut goes into the sill.
    json sunkBolt = plan.data.at("hardware").at("entries").at("anchor_bolt");
    fitAnchorEntry(sunkBolt, structuralSpecsOf(document_), plan.height("sill_top") - plan.height("foundation_top"), true);
    std::set<std::string> sunkBolts;
    {
      OverSill floors;
      addFloors(document_, floors);
      struct Over {
        gp_Trsf into;  // to the member's own axes, its middle line along Z
        double w, d, length;
      };
      std::vector<Over> members;
      const double sillTop = plan.world(gp_Pnt(0, 0, plan.height("sill_top"))).Z();
      for (const auto& p : plan.pieces) {
        if (!p.hardware.empty() || p.role == "sill") continue;
        const gp_Pnt a = plan.world(p.from), b = plan.world(p.to);
        const double around = p.section.width + p.section.depth, length = a.Distance(b);
        if (length < 1e-6 || std::min(a.Z(), b.Z()) - around > sillTop + boltOver || std::max(a.Z(), b.Z()) + around < sillTop) continue;
        const auto up = geom::memberUp(gp_Dir(gp_Vec(a, b)));
        const auto frame = up ? geom::memberFrame(a, b, *up, p.roll) : Result<gp_Ax3>::failure("");
        if (!frame) continue;
        gp_Ax3 middle = *frame;
        middle.SetLocation(a.Translated(gp_Vec(frame->YDirection()) * (-p.anchorUp * p.section.depth / 2)).Translated(gp_Vec(p.shiftX, p.shiftY, 0).Transformed(plan.gridWorld)));
        gp_Trsf into;
        into.SetTransformation(middle);
        members.push_back({into, p.section.width / 2, p.section.depth / 2, length});
      }
      for (const auto& p : plan.pieces) {
        if (p.hardware != "anchor_bolt") continue;
        const gp_Pnt top = plan.world(p.from);
        bool taken = floors.taken(top, boltOver);
        for (std::size_t k = 0; k < members.size() && !taken; ++k)
          for (double z = 2; z < boltOver && !taken; z += 8)
            for (const auto& [x, y] : {std::pair{0.0, 0.0}, {kNutReach, 0.0}, {-kNutReach, 0.0}, {0.0, kNutReach}, {0.0, -kNutReach}}) {
              const gp_Pnt q = gp_Pnt(top.X() + x, top.Y() + y, top.Z() + z).Transformed(members[k].into);
              taken = taken || (std::abs(q.X()) < members[k].w && std::abs(q.Y()) < members[k].d && q.Z() > 0 && q.Z() < members[k].length);
            }
        if (taken) sunkBolts.insert(p.key);
      }
    }
    // Definitions use stable content ids and are reused across roles/frames.
    // If a user edited a shared definition, never overwrite that definition.
    auto definition = [&](const Piece& p) -> const ComponentDefinition& {
      json identity;
      if (p.hardware.empty())
        identity = {{"section", {p.section.width, p.section.depth}},
                    {"kind", geom::toString(p.section.kind)},
                    {"catalog", p.catalog},
                    {"length", keyNumber(p.from.Distance(p.to))}};
      else
        identity = sunkBolts.count(p.key) ? sunkBolt : plan.data.at("hardware").at("entries").at(p.hardware);
      // Lane nobori1: a cut member is its own shape (to 0.01 mm), not the plain one of its length.
      if (p.hardware.empty() && !p.cuts.empty()) {
        json cuts = json::array();
        for (const auto& cut : p.cuts) {
          json c = json::array();
          for (const auto& [a, u] : cut) c.push_back({std::llround(a * 100), std::llround(u * 100)});
          cuts.push_back(c);
        }
        identity["cuts"] = cuts;
      }
      // Lane roofparts1: a 野地板 is its own outline (to 0.01 mm), not the plain box round it.
      if (p.hardware.empty() && p.section.outline && p.section.catalog.empty()) {
        json loops = json::array();
        for (const auto& loop : p.section.outline->loops) {
          json l = json::array();
          for (const auto& q : loop) l.push_back({std::llround(q[0] * 100), std::llround(q[1] * 100)});
          loops.push_back(l);
        }
        identity["outline"] = loops;
      }
      const std::string digest = codec::sha256Hex(identity.dump());
      const auto known = definitions.find(digest);
      if (known != definitions.end()) return known->second;
      const auto stable = [](const std::string& hash) {
        return hash.substr(0, 8) + "-" + hash.substr(8, 4) + "-" + hash.substr(12, 4) + "-" +
               hash.substr(16, 4) + "-" + hash.substr(20, 12);
      };
      ComponentDefinition def;
      def.id = stable(digest);
      def.name = p.hardware.empty() ? "木材 " + keyNumber(p.section.width) + "×" +
                                          keyNumber(p.section.depth) + " L" + keyNumber(p.from.Distance(p.to))
                                    : identity.at("name").get<std::string>();
      auto addPart = [&](BaseFeature feature) {
        Object o;
        o.id = stable(codec::sha256Hex(digest + std::to_string(def.objects.size())));
        o.name = def.name;
        o.recipe.base = std::move(feature);
        def.objects.push_back(std::move(o));
      };
      if (p.hardware.empty()) {
        geom::Section s = p.section;
        s.label.clear();
        LinearMember m{gp::Origin(), gp_Pnt(0, 0, p.from.Distance(p.to)), gp::DY(), 0, s, {}, s.catalog};
        m.cuts = p.cuts;  // lane nobori1
        addPart(std::move(m));
      } else {
        const std::string shape = identity.at("shape");
        if (shape == "bolt") {
          def = rodDefinition(identity);
        } else if (shape == "marker") {
          const double h = identity.at("size").get<double>() / 2;
          addPart(PolylineCurve{{gp_Pnt(-h, 0, 0), gp_Pnt(h, 0, 0)}});
          addPart(PolylineCurve{{gp_Pnt(0, -h, 0), gp_Pnt(0, h, 0)}});
          addPart(PolylineCurve{{gp_Pnt(0, 0, -h), gp_Pnt(0, 0, h)}});
        } else {
          geom::Section s;
          s.width = identity.at("width");
          s.depth = identity.at("thickness");
          const double length = identity.at("height");
          addPart(LinearMember{gp::Origin(), gp_Pnt(0, 0, length), gp::DY(), 0, s, {}, {}});
        }
      }
      const auto* stored = document_.findDefinition(def.id);
      if (stored && construction::frameDefinitionFingerprint(*stored) ==
                        construction::frameDefinitionFingerprint(def)) {
        return definitions.emplace(digest, *stored).first->second;
      }
      if (stored) def.id = generateObjectId();
      for (auto& o : def.objects) {
        const Status built = rebuild(o);
        need(built.ok(), built.message());
      }
      const auto shape = buildDefinitionShape(def);
      need(shape.ok(), shape.error());
      def.shape = *shape;
      addedDefinitions.push_back(def);
      return definitions.emplace(digest, std::move(def)).first->second;
    };
    json allocation = json::object();
    if (previous.is_object() && previous.contains("allocation"))
      for (const auto& id : keep)
        if (previous.at("allocation").contains(id)) allocation[id] = previous.at("allocation").at(id);
    json counts = json::object();
    std::size_t hardwareCount = 0;
    // Lane sameid1: a part's ends (world): of a member its axis, of a fitting its place.
    struct Stand { gp_Pnt a, b; bool member = false; };
    const auto standOf = [](const Object& o, const ComponentDefinition* def, const gp_Trsf& world) {
      Stand s;
      double length = 0;
      const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
      const auto wood = o.attributes.find("material_class");
      if (ref && def && !def->objects.empty() && wood != o.attributes.end() && wood->second == "timber")
        if (const auto* m = std::get_if<LinearMember>(&def->objects[0].recipe.base)) {
          length = m->start.Distance(m->end);
          for (const auto& own : ref->overrides)
            if (own.object == def->objects[0].id && own.key == "length") length = own.value;
          s.member = true;
        }
      s.a = gp_Pnt(0, 0, 0).Transformed(world), s.b = gp_Pnt(0, 0, length).Transformed(world);
      if (const auto side = o.attributes.find("member_anchor_side"); side != o.attributes.end()) {  // lane outerface1: told by its line
        double across = 0, up = 0;
        std::sscanf(side->second.c_str(), "%lf,%lf", &across, &up);
        const gp_Vec back = gp_Vec(-across, -up, 0).Transformed(world);
        s.a.Translate(back), s.b.Translate(back);
      }
      return s;
    };
    std::vector<Stand> stands;  // of the parts made, by created[firstPart + n]
    std::map<std::size_t, json> allocated;
    const std::size_t firstPart = created.size();
    for (const auto& p : plan.pieces) {
      if (skipKeys.count(p.key)) continue;
      const auto split = p.key.find("/opening/");
      if (split != std::string::npos && skipKeys.count(p.key.substr(0, split))) continue;
      const auto& def = definition(p);
      Object o;
      o.parent = stages.at(p.stage);
      o.name = p.hardware.empty() ? (p.role + " " + p.key) : def.name;
      o.layer = p.layer;
      o.attributes = p.attributes;
      o.attributes["kind"] = p.role;
      o.attributes["material_class"] = p.hardware.empty()      ? "timber"
                                       : p.hardware == "joint" ? "timber"
                                                               : "steel";
      o.attributes["frame_key"] = p.key;
      if (p.hardware.empty()) o.attributes["member_anchor_up"] = std::to_string(p.anchorUp);
      // Lane nobori1: a 登り梁 is seen as one in 3D (a warm colour; the other frame parts keep the plain one).
      if (p.role == "sloped_beam") o.color = Color{0.86, 0.52, 0.22};
      if (p.role == "eave_arm") o.color = Color{0.93, 0.70, 0.42};  // lane refbuild5: beside it, a lighter one
      if (p.role == "verge_arm") o.color = Color{0.93, 0.70, 0.42};  // lane roofparts1: as the 軒の腕木
      for (const auto& [mark, point] : p.marks) {
        const gp_Pnt w = plan.world(point);
        std::ostringstream text;
        text << std::round(w.X() * 10) / 10 << "," << std::round(w.Y() * 10) / 10 << "," << std::round(w.Z() * 10) / 10;
        o.attributes[mark] = text.str();
      }
      o.recipe.base = ComponentInstance{def.id, {}, false};
      o.shape = def.shape;
      const gp_Pnt start = plan.world(p.from), end = plan.world(p.to);
      gp_Trsf placement;
      if (p.hardware.empty()) {
        const auto up = geom::memberUp(gp_Dir(gp_Vec(start, end)));
        need(up.ok(), up.error());
        const auto frame = geom::memberFrame(start, end, *up, p.roll);
        need(frame.ok(), frame.error());
        gp_Ax3 centered = *frame;
        centered.SetLocation(
            start.Translated(gp_Vec(frame->YDirection()) * (-p.anchorUp * p.section.depth / 2)));
        if (p.shifted()) {  // lane outerface1
          const gp_Vec by = gp_Vec(p.shiftX, p.shiftY, 0).Transformed(plan.gridWorld);
          centered.SetLocation(centered.Location().Translated(by));
          std::ostringstream text;
          text << std::round(by.Dot(gp_Vec(frame->XDirection())) * 1000) / 1000 << "," << std::round(by.Dot(gp_Vec(frame->YDirection())) * 1000) / 1000;
          o.attributes["member_anchor_side"] = text.str();
        }
        placement.SetDisplacement(gp_Ax3(), centered);
      } else {
        gp_Pnt location = start;
        const auto& h = plan.data.at("hardware").at("entries").at(p.hardware);
        if (p.hardware == "anchor_bolt" && sunkBolts.count(p.key)) location.SetZ(start.Z() - sunkBolt.at("length").get<double>()), o.attributes[kAnchorSeat] = kAnchorSunk;
        else if (p.hardware == "anchor_bolt") location.SetZ(start.Z() - h.at("length").get<double>() + boltOver);
        if (p.hardware == "beam_end_plate") location.SetZ(start.Z() - h.at("height").get<double>());
        placement.SetTranslation(gp_Vec(location.XYZ()));
        ++hardwareCount;
      }
      o.transform = intoRoot * placement;
      GridPin pin;
      pin.grid = plan.gridId;
      pin.startLevel = p.startLevel;
      pin.endLevel = p.endLevel;
      auto closest = [](const std::vector<GridAxis>& axes, double value) {
        return std::min_element(axes.begin(), axes.end(),
                                [&](const GridAxis& a, const GridAxis& b) {
                                  return std::abs(a.offset - value) < std::abs(b.offset - value);
                                })
            ->id;
      };
      pin.startX = closest(plan.grid.x, p.from.X());
      pin.endX = closest(plan.grid.x, p.to.X());
      pin.startY = closest(plan.grid.y, p.from.Y());
      pin.endY = closest(plan.grid.y, p.to.Y());
      o.gridPin = pin;
      if (p.role == "joist" || p.role == "rafter")
        allocated[stands.size()] = {
            {"start", {p.from.X(), p.from.Y()}}, {"end", {p.to.X(), p.to.Y()}}, {"kind", p.role}};
      counts[p.role] = counts.value(p.role, 0) + 1;
      stands.push_back(standOf(o, &def, rootWorld * o.transform));
      created.push_back(std::move(o));
    }
    // Lane sameid1: which of them is which part there was.
    std::vector<Object> followers;  // the person's own things, gone along with their part
    KeyMoves keyMoves;
    json lost = json::object(), resultParts;
    std::map<std::string, std::vector<ObjectId>> mergedGone;  // lane framefix1
    {
      const gp_Trsf toPlan = plan.gridWorld.Inverted();
      std::map<ObjectId, std::string> stageNames;
      for (const auto& [title, id] : stages) stageNames[id] = title;
      const auto place = [&](const Object& o, const Stand& s, const std::string& stage) {
        const auto said = [&](const char* k) { const auto it = o.attributes.find(k); return it == o.attributes.end() ? std::string() : it->second; };
        return construction::PartPlace{said("kind"), stage, said("frame_key"), s.a.Transformed(toPlan), s.b.Transformed(toPlan)};
      };
      std::vector<Stand> stood;
      std::vector<construction::PartPlace> was, now;
      for (const auto& id : partsWere) {
        const Object& o = *document_.find(id);
        const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
        stood.push_back(standOf(o, ref ? document_.findDefinition(ref->definitionId) : nullptr, document_.worldTransform(o)));
        const Object* stage = document_.find(o.parent);
        was.push_back(place(o, stood.back(), stage ? stage->name : std::string()));
      }
      for (std::size_t n = 0; n < stands.size(); ++n) now.push_back(place(created[firstPart + n], stands[n], stageNames[created[firstPart + n].parent]));
      const std::vector<int> found = construction::sameParts(was, now, movesX, movesY);
      std::set<std::string> keysHere;
      for (const auto& p : now) keysHere.insert(p.key);
      std::vector<bool> kept(was.size(), false);
      std::map<ObjectId, std::size_t> hosts;  // a part there still -> its n
      const auto endedIn = [&] {  // lane framefix1: the parts gone that lie in a beam made of several
        for (std::size_t n = 0; n < now.size(); ++n) {
          if (!plan.mergedBeams.count(now[n].key)) continue;
          for (std::size_t i = 0; i < was.size(); ++i) {
            if (kept[i] || was[i].role != now[n].role) continue;
            const auto inside = [&](const gp_Pnt& p) {
              return std::abs(p.Distance(stands[n].a) + p.Distance(stands[n].b) - stands[n].a.Distance(stands[n].b)) < 0.5;
            };
            if (inside(stood[i].a) && inside(stood[i].b)) mergedGone[now[n].key].push_back(partsWere[i]);
          }
        }
      };
      for (std::size_t n = 0; n < found.size(); ++n) {
        Object& o = created[firstPart + n];
        if (found[n] < 0) {
          o.id = generateObjectId();
          continue;
        }
        const auto i = static_cast<std::size_t>(found[n]);
        kept[i] = true;
        o.id = partsWere[i];
        reused.insert(o.id);
        hosts[o.id] = n;
        if (was[i].key != now[n].key) keyMoves[was[i].key] = now[n].key;
      }
      for (const auto& [before, after] : keptMoves) keyMoves[before] = after;  // lane framefix1
      endedIn();
      for (const auto& [n, row] : allocated) allocation[created[firstPart + n].id] = row;
      std::set<ObjectId> gone;
      for (std::size_t i = 0; i < was.size(); ++i)
        if (!kept[i]) {
          gone.insert(partsWere[i]);
          // Lane framefix2: a piece left by an opening: its number may be another piece's the next time.
          // Lane frameends1: a beam cut at the one over an opening (or whole again) is the same one: its section stays.
          if (previous.value("inputs", json::object()).value("opening_beams", std::string(construction::kOpeningBeamsUnsaid)) != plan.openingBeamsHow() &&
              std::any_of(now.begin(), now.end(), [&](const construction::PartPlace& p) {
                if (p.key != was[i].key || p.role != was[i].role) return false;
                const gp_Vec way(p.a, p.b), a(p.a, was[i].a), b(p.a, was[i].b);
                const double length = way.Magnitude();
                if (length < 1 || way.Crossed(a).Magnitude() / length > 1 || way.Crossed(b).Magnitude() / length > 1) return false;
                const double s = a.Dot(way) / length, t = b.Dot(way) / length;
                return std::min(std::max(s, t), length) - std::max(std::min(s, t), 0.0) > 1;
              }))
            continue;
          if (keysHere.count(was[i].key) || was[i].key.find("/opening/") != std::string::npos) keyMoves[was[i].key] = "";
        }
      // A section chosen for one part (inputs.member_sections, by its key) goes with the part: planned again under the keys now.
      const json chosen = previous.value("inputs", json::object()).value("member_sections", json::object());
      if (!tSectionsPlaced && chosen.is_object() && !keyMoves.empty()) {
        json asked = json::parse(text);
        json given = asked.value("inputs", json::object()).value("member_sections", json::object());
        if (!given.is_object()) given = json::object();
        json moved = json::object(), sections = json::object();
        int without = 0;
        bool any = false;
        for (const auto& [key, value] : chosen.items()) {
          const auto it = keyMoves.find(key);
          if (it == keyMoves.end() || given.contains(key) || value.is_null()) continue;
          any = true;
          if (!moved.contains(key)) moved[key] = nullptr;
          if (it->second.empty()) ++without;
          else moved[it->second] = value;
        }
        if (any) {
          for (const auto& [key, value] : moved.items()) sections[key] = value;
          for (const auto& [key, value] : given.items()) sections[key] = value;
          if (!asked.contains("inputs") || !asked.at("inputs").is_object()) asked["inputs"] = json::object();
          asked["inputs"]["member_sections"] = sections;
          struct Placed {
            Placed() { tSectionsPlaced = true; }
            ~Placed() { tSectionsPlaced = false; }
          } placed;
          if (without) tellBeside("部材ごとに選んだ断面のうち " + std::to_string(without) + " 本は、その部材が無くなったので外しました");
          return generateFrame(asked.dump());
        }
      }
      // What follows a part (docs/42) goes where the part went; a part only longer or shorter takes nothing along its length.
      std::map<ObjectId, gp_Vec> went;
      std::vector<std::string> loose;
      for (const Object& o : document_.objects()) {
        if (!o.follow || oldIds.count(o.id)) continue;
        if (gone.count(o.follow->host)) loose.push_back(o.name);
        const auto host = hosts.find(o.follow->host);
        if (host == hosts.end()) continue;
        const auto i = static_cast<std::size_t>(found[host->second]);
        const gp_Trsf before = document_.worldTransform(*document_.find(o.follow->host)), after = rootWorld * created[firstPart + host->second].transform;
        bool same = true;
        for (int r = 1; r <= 3; ++r)
          for (int c = 1; c <= 4; ++c) same = same && std::abs(before.Value(r, c) - after.Value(r, c)) <= 1e-6;
        if (same || o.locked) continue;
        const Stand &from = stood[i], &to = stands[host->second];
        const bool turned = from.a.Distance(to.b) + from.b.Distance(to.a) < from.a.Distance(to.a) + from.b.Distance(to.b) - 1;
        gp_Vec d(from.a, turned ? to.b : to.a);
        if (to.member && std::abs(from.a.Distance(from.b) - to.a.Distance(to.b)) > 1e-6 && to.a.Distance(to.b) > 1) {
          const gp_Vec u(gp_Dir(gp_Vec(to.a, to.b)));
          d -= u * d.Dot(u);
        }
        if (d.Magnitude() < 1e-6) d = gp_Vec(0, 0, 0);
        gp_Trsf shift;
        shift.SetTranslation(d);
        const gp_Trsf world = shift * document_.worldTransform(o);
        Object f = o;
        f.transform = document_.parentTransform(o).Inverted() * world;
        f.follow->offset = after.Inverted() * world;
        f.follow->rebase = false;
        went[o.id] = d;
        followers.push_back(std::move(f));
      }
      for (std::size_t n = 0; n < followers.size(); ++n)  // and what follows those
        for (const Object& o : document_.objects())
          if (o.follow && !o.locked && !oldIds.count(o.id) && !went.count(o.id) && o.follow->host == followers[n].id) {
            const gp_Vec d = went.at(followers[n].id);
            if (d.Magnitude() < 1e-6) continue;
            gp_Trsf shift;
            shift.SetTranslation(d);
            Object f = o;
            f.transform = document_.parentTransform(o).Inverted() * shift * document_.worldTransform(o);
            went[o.id] = d;
            followers.push_back(std::move(f));
          }
      // Told: what a saved selection or a follower named and is no more.
      json selections = json::array();
      std::string words;
      for (const auto& s : savedSelections(document_)) {
        const auto n = std::count_if(s.ids.begin(), s.ids.end(), [&](const ObjectId& id) { return gone.count(id) > 0; });
        if (n == 0) continue;
        selections.push_back({{"name", s.name}, {"parts", n}});
        words += (words.empty() ? "" : "、") + std::string("保存した選択「") + s.name + "」の " + std::to_string(n) + " 個";
      }
      if (!loose.empty()) {
        words += (words.empty() ? "" : "、") + std::string("部材に付けてあった ") + std::to_string(loose.size()) + " 個（";
        for (std::size_t n = 0; n < loose.size() && n < 5; ++n) words += (n ? "・" : "") + std::string("「") + loose[n] + "」";
        words += std::string(loose.size() > 5 ? " ほか" : "") + "）";
      }
      if (!words.empty()) {
        lost = {{"selections", selections}, {"followers", loose}};
        plan.warnings.push_back("作り直しで無くなった部材があるので、" + words + "が部材から外れました（ほかの部材には移していません）。選び直し・付け直しをします。");
      }
      if (keptByPlace && !unplaced.empty()) {
        std::string names;
        for (const auto& key : unplaced) names += (names.empty() ? "" : "、") + key;
        const bool low = std::any_of(unplaced.begin(), unplaced.end(), Plan::lowKey);  // lane lowerfix2
        plan.warnings.push_back(std::string(movesX.sameLines() && movesY.sameLines() ? low ? "要確認：階段・床の開口か、下げた床が変わって" : "要確認：階段か床の開口が変わって" : "要確認：通り芯が増えたか減ったかして") + "、手で直した・消した部材のうち " + std::to_string(unplaced.size()) + " 個（" + names +
                                "）は、元の場所が今の計画にありません。直した部材はそのまま残し、周りの部材は計画どおりに作りました。重なりを確かめます。");
      }
      if (!keptByPlace && !skipKeys.empty() && !(movesX.sameLines() && movesY.sameLines()) && !movesX.was.empty())
        plan.warnings.push_back("要確認：通り芯が増えたか減ったかしました。手で直した・消した部材 " + std::to_string(skipKeys.size()) +
                                " 個は、前の通り芯の番号で覚えているので、近くの部材と重なるか、部材が抜けていないかを確かめます。");
      resultParts = {{"kept", hosts.size()}, {"new", stands.size() - hosts.size()}, {"gone", gone.size()}};
    }
    Object worldRoot = root;
    worldRoot.transform = rootWorld;
    json gridLines = {{"x", json::array()}, {"y", json::array()}};
    for (const auto& a : plan.grid.x) gridLines["x"].push_back(a.id);
    for (const auto& a : plan.grid.y) gridLines["y"].push_back(a.id);
    json manifest = {{"version", 3},
                     {"defaults_version", kFrameDefaultsVersion},  // lane bugfix1: the defaults it was made with
                     {"allocation", allocation},
                     {"spacing", plan.spacing},
                     {"root_world", construction::frameFingerprint(worldRoot)},
                     {"recipe", "post_beam_2storey"},
                     {"inputs", plan.inputs},
                     {"levels", plan.levelIds},
                     {"grid", plan.gridId},
                     {"grid_lines", gridLines},  // lane sameid1
                     {"objects", json::object()},
                     {"definitions", json::object()},
                     {"keys", json::object()},
                     {"suppressed_keys", skipKeys}};
    if (!plan.framedRoofs.empty()) {  // lane roofux1fix: the roofs it follows, to tell when they change
      std::vector<construction::RoofFollowed> followed;
      for (const auto& r : plan.framedRoofs) {
        const char* level = r.lower ? "second_fl" : "eave_top";
        followed.push_back({r.fit, level, plan.height(level), r.nobori});
      }
      manifest["roofs_followed"] = construction::roofsFollowed(document_, followed, plan.roofPartsChoice(), intoRoot * plan.gridWorld);
    }
    {  // lane framefix1: where each part was planned, those kept or deleted by hand too
      json places = json::object();
      const json before = previous.value("part_places", json::object());
      for (const auto& p : plan.pieces)
        if (p.hardware.empty()) places[p.key] = partPlace(p, plan.grid);
      if (movesX.sameLines() && movesY.sameLines())
        for (const auto& key : skipKeys)
          if (!places.contains(key) && before.contains(key)) places[key] = before.at(key);
      for (const auto& [key, place] : handPlaces.items()) places[key] = place;  // lane framefix2: all of it, however little is planned there now
      manifest["part_places"] = places;
    }
    // Lane lowerfix2: the parts by hand of a floor that is or was let down, and the height the plan has for them now (LoweredFloor.cpp tells
    // the ones that lie elsewhere). One of the storey's own height too: put down with the room, it has to come up with it again.
    const auto lowAsked = [](const json& in) { return in.contains("low_floors") && in.at("low_floors").is_array() && !in.at("low_floors").empty(); };
    if (lowAsked(plan.inputs) || lowAsked(previous.value("inputs", json::object())) || previous.contains("hand_levels")) {
      const json& places = manifest.at("part_places");
      for (const auto& [key, role] : keptKinds) {
        if (handLevels.contains(key) || Plan::lowKey(key) || !places.contains(key) || places.at(key).size() < 8) continue;
        const double was = places.at(key)[4].get<double>();
        const auto p = std::find_if(plan.pieces.begin(), plan.pieces.end(), [&](const Piece& q) {
          return q.role == role && q.stage == places.at(key)[1] && q.hardware.empty() && !Plan::lowKey(q.key) && std::abs(q.from.Z() - q.to.Z()) < 1e-6 && std::abs(q.from.Z() - was) <= 1;
        });
        if (p != plan.pieces.end()) handLevels[key] = p->from.Transformed(plan.gridWorld).Z();
      }
      if (!handLevels.empty()) manifest["hand_levels"] = handLevels;
    }
    if (!plan.stairHoles.empty()) manifest["stair_holes"] = plan.stairHolesNote();  // lane framefix1
    if (!plan.mergedBeams.empty()) manifest["merged_beams"] = plan.mergedBeams;  // lane framefix1
    if (!plan.voidOpenings.empty()) manifest["void_openings"] = plan.voidOpenings;  // lane houses7: the framing plan, the ceilings
    if (!plan.noboriCorners.empty()) manifest["nobori_corners"] = plan.noboriCorners;  // lane nobori2: check_frame NOB-03
    // Lane gui2 (docs/453 §2.3): what a member was made with that asks to be looked at, by frame key, so that clicking
    // the member shows why (frame_member_notes, the properties panel's 「この部材の知らせ」).
    {
      json notes = json::object();
      for (const auto& n : plan.interiorStudNotes.value("no_head", json::array()))
        if (n.contains("key"))
          notes[n.at("key").get<std::string>()].push_back(
              {{"code", "no_head"},
               {"status", "要確認"},
               {"text", "内部の壁の間柱で、頭に横架材がありません（" + std::to_string(n.value("storey", 1)) + " 階 " +
                            n.value("bay", std::string()) +
                            "。階の上の横架材の高さで止めました）。頭つなぎ・梁を設計で確かめます"}});
      if (!notes.empty()) manifest["member_notes"] = notes;
    }
    manifest["objects"][root.id] = construction::frameFingerprint(root);
    for (const auto& o : created) {
      // Preserved edits stay foreign to this generation, so another rebuild
      // asks again instead of silently accepting them as fresh generated parts.
      if (!keep.count(o.id)) manifest["objects"][o.id] = construction::frameFingerprint(o);
      const auto key = o.attributes.find("frame_key");
      if (key != o.attributes.end()) manifest["keys"][o.id] = key->second;
      if (const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base)) {
        const ComponentDefinition* d = nullptr;
        for (const auto& [key, def] : definitions)
          if (def.id == ref->definitionId) {
            d = &def;
            break;
          }
        if (!d) d = document_.findDefinition(ref->definitionId);
        if (d) manifest["definitions"][d->id] = construction::frameDefinitionFingerprint(*d);
      }
    }
    std::get<GroupNode>(root.recipe.base).constructionFrame = manifest.dump();
    Command command;
    command.name = "Generate Timber Frame";
    // Removals descending: undo re-inserts the old hierarchy in ascending order.
    std::vector<ObjectId> removed;
    for (const auto& id : oldIds)
      if (id != root.id && !keep.count(id) && !reusedGrid.count(id) && !reused.count(id)) removed.push_back(id);
    std::sort(removed.begin(), removed.end(),
              [&](const auto& a, const auto& b) { return document_.indexOf(a) > document_.indexOf(b); });
    for (const auto& id : removed)
      command.deltas.push_back({id, *document_.find(id), std::nullopt, document_.indexOf(id)});
    command.deltas.push_back({root.id, oldRoot ? std::optional<Object>(*oldRoot) : std::nullopt, root,
                              oldRoot ? document_.indexOf(root.id) : std::nullopt});
    for (const auto& o : created) {
      const auto* beforeObject = document_.find(o.id);
      command.deltas.push_back({o.id, beforeObject ? std::optional<Object>(*beforeObject) : std::nullopt, o,
                                beforeObject ? document_.indexOf(o.id) : std::nullopt});
    }
    for (const auto& o : followers) command.deltas.push_back({o.id, *document_.find(o.id), o, document_.indexOf(o.id)});  // lane sameid1
    for (const auto& d : addedDefinitions) command.definitionDeltas.push_back({d.id, std::nullopt, d});
    // Remove only unused generated definitions; copies elsewhere keep theirs.
    if (!previous.empty())
      for (const auto& [id, stamp] : previous.at("definitions").items()) {
        (void)stamp;
        bool used = false;
        auto references = [&](const Object& o) {
          const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
          return ref && ref->definitionId == id;
        };
        for (const auto& o : created) used |= references(o);
        for (const auto& o : document_.objects())
          if (!oldIds.count(o.id)) used |= references(o);
        if (!used)
          if (const auto* d = document_.findDefinition(id))
            command.definitionDeltas.push_back({id, *d, std::nullopt});
      }
    const auto before = PersistentSettings::of(document_.settings());
    auto after = before;
    after.levels = plan.levels;
    std::stable_sort(after.levels.begin(), after.levels.end(),
                     [](const FloorLevel& a, const FloorLevel& b) { return a.elevation < b.elevation; });
    // Lane guidefix1 (docs/lanes/guide2.md 不具合 18): a ground given before there was a building stayed 「建物未関連」 for good.
    // The model's first frame, standing over that perimeter, is what it is of: related in this same step.
    if (!oldRoot && after.siteBoundary && after.siteBoundary->ground && !after.siteBoundary->ground->placement &&
        std::none_of(document_.objects().begin(), document_.objects().end(), [](const Object& o) {
          const auto* g = std::get_if<GroupNode>(&o.recipe.base);
          return g && !g->constructionFrame.empty();
        })) {
      Bnd_Box posts;
      for (const auto& p : plan.pieces)
        if (p.hardware.empty() && (p.role == "column" || p.role == "through_column")) posts.Add(plan.world(p.from));
      const auto perimeter = document_.siteBoundaryGeometry(after.siteBoundary->ground->outline);
      if (perimeter && !posts.IsVoid()) {
        double x0, y0, z0, x1, y1, z1;
        posts.Get(x0, y0, z0, x1, y1, z1);
        if (overSitePerimeter(perimeter->vertices, (x0 + x1) / 2, (y0 + y1) / 2)) {
          SiteGroundPlacement placement{root.id};
          std::size_t k = 0;
          for (int row = 1; row <= 3; ++row)
            for (int col = 1; col <= 4; ++col) placement.worldTransform[k++] = rootWorld.Value(row, col);
          after.siteBoundary->ground->placement = placement;
          plan.warnings.push_back("接地外周・高さを、この架構に関連付けました（建物を動かした時に、測点の照合をやり直すよう知らせます）。");
        }
      }
    }
    // Lane sameid1: what is kept by a part's key goes with the part (one frame only: with two the key names no one part).
    if (!keyMoves.empty() && std::count_if(document_.objects().begin(), document_.objects().end(), [](const Object& o) {
          const auto* g = std::get_if<GroupNode>(&o.recipe.base);
          return g && !g->constructionFrame.empty();
        }) == 1) {
      int dropped = 0;
      const auto again = [&](std::string& kept, const char* within) {
        json all = json::parse(kept, nullptr, false);
        if (!all.is_object() || (within && !all.contains(within))) return;
        json& part = within ? all[within] : all;
        const json now = keysNow(part, keyMoves, dropped);
        if (now == part) return;
        part = now;
        kept = all.dump();
      };
      again(after.floorPostProducts, "posts");
      again(after.frameJoints, "members");
      again(after.memberCheck, nullptr);
      again(after.columnJoints, nullptr);  // the 金物 put on a column's end, by the end's hardware
      // Lane jointsize1: how a single splice is cut, by its mark's key: the mark's own, else its member's with the mark's place in it.
      if (json all = json::parse(after.projectOutline, nullptr, false); all.is_object() && all.contains("wood_joints") && all.at("wood_joints").is_object() && all.at("wood_joints").contains("places")) {
        json& places = all.at("wood_joints").at("places");
        json now = json::object();
        for (const auto& [key, v] : places.items()) {
          const auto cut = key.find("/joint/");
          std::optional<std::string> to = keyNow(key, keyMoves);
          if (to && *to == key && cut != std::string::npos)
            if ((to = keyNow(key.substr(0, cut), keyMoves))) *to += key.substr(cut);
          if (to) now[*to] = v;
          else ++dropped;
        }
        if (now != places) places = std::move(now), after.projectOutline = all.dump();
      }
      if (dropped)
        plan.warnings.push_back("部材ごとに入れてあった仕口・柱の端の金物・鋼製束の製品・部材の検定の値のうち " + std::to_string(dropped) + " 件は、その部材が無くなったので外しました。");
    }
    if (after != before) command.settings = SettingsDelta{before, after};
    json resultJson =
        json{{"frame", root.id},
             {"grid", plan.gridId},
             {"levels", plan.levelIds},
             {"counts", counts},
             {"parts", plan.pieces.size()},
             {"shared_definitions", definitions.size()},
             {"new_definitions", addedDefinitions.size()},
             {"hardware", hardwareCount},
             {"same_parts", resultParts},  // lane sameid1: the parts that are the ones there were
             {"let_go", lost},             // lane sameid1: saved selections and followers whose part is gone
             {"preserved", keep.size()},
             {"warnings", plan.warnings},
             {"added_supports", plan.supportNotes},  // lane struct3: beam_supports
             {"added_side_columns", plan.sideColumnNotes},  // lane opening-columns: opening_side_columns
             {"opening_alignment", plan.alignmentNotes},    // lane opening-columns: told only
             {"kept_upper_columns", plan.upperNotes},       // lane opening-columns: through_column_upper_in_openings
             {"opening_framing", plan.openingFramingNotes},      // lane framegen (G-1〜G-3): lintels, sills, their uprights
             {"merged_studs", plan.mergedStuds},                 // lane bearingwall: studs taken into an opening's upright
             {"opening_columns", plan.openingColumnNotes},       // lane framegen (G-5, G-6): columns kept in / beside openings
             {"opening_fits", plan.openingFitNotes},             // lane roughopen1: the frames with less room than they ask for
             {"interior_brace_columns", plan.interiorBraceColumns},  // lane framegen (G-4)
             {"brace_heads", plan.braceHeadNotes},               // lane framegen (G-7)
             {"roof_fit", plan.roofFitNotes},               // lane frame-roof: what each roof zone followed
             {"column_free_bays", plan.columnFreeBays},     // lane gridframe: long braced bays, the columns left out
             {"secondary_axis_points", plan.secondaryNotes},  // lane gridframe: outline points with no column of their own
             {"spacing", plan.spacing},
             {"sill_packing", plan.packing},                     // lane frameinputs (抜-1)
             {"member_sections", plan.memberSectionNotes},       // lane frameinputs (抜-2): the posts that followed
             {"noboribari", plan.noboriNotes},                   // lane nobori1: the 登り梁 zones
             {"outer_beams", plan.outerBeamNotes},                // lane outerface1: the 横架材 of the outline set to the columns' faces
             {"verge_beams", plan.vergeBeamsHow()}, {"opening_beams", plan.openingBeamsHow()},  // lane frameends1
             {"edge_joists", {{"edge_joists", plan.edgeJoistsHow()}, {"beside_walls", plan.edgeJoistCount}, {"ledgers", plan.edgeLedgerCount}}},  // lane subfloor1
             {"panels", plan.panelNotes},                        // lane facepanel (M-7): the 面材 sheets, joint studs, 受け材
             {"interior_studs", plan.interiorStudNotes},         // lane wallframe2: the studs of the interior walls
             {"head_ties", plan.headTieNotes},                    // lane framefix (D-4): the 頭つなぎ under a 登り梁 roof
             {"opening_posts_not_made", plan.postNotes},          // lane framefix (D-1): where a 窓柱 could not stand
             {"roof_braces", plan.roofBraceNotes},                // lane roofframe (D-6): the 小屋ばり組's corner 火打梁
             {"roof_sway", plan.swayNotes},                       // lane sway1: the 小屋貫・桁行筋かい between the 小屋束
             {"roof_parts", plan.roofPartNotes},                  // lane roofparts1: 野地板・鼻隠し・けらばの腕木, per roof
             {"rafter_hangers", plan.hangerNotes},                // lane roofframe (D-7): the 垂木掛け on the upper walls
             {"openings_crossed", plan.openingsCrossed},          // lane houses6a: a 桁・胴差 runs through the window
             {"gable_walls", plan.gableNotes},                    // lane roofframe (D-23): the 妻小屋束・間柱 of the gable walls
             {"verges", plan.vergeNotes},                         // lane roofframe (D-23): a 登り梁 roof's verge not carried
             {"overhang", plan.overhangNotes},                   // lane upperfree: the beams reaching out past the 1st storey
             {"upper_columns_on_beams", plan.upperOnBeamNotes},  // lane posts (D-5): 上階柱 and their 受け梁
             {"overhang_members", plan.overhangMemberNotes},     // lane posts (D-16): balconies' 跳ね出し梁, bay windows' 持ち出し材
             {"generation_ms",
              std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count()}};
    if (const json note = plan.planNote(); !note.is_null()) resultJson["first_floor"] = note;  // lane lshape
    const json floorFound = plan.floorFoundNotes();  // lane floorfound (kept in a local: items() of a temporary dangles)
    for (const auto& [key, value] : floorFound.items()) resultJson[key] = value;
    // Lane frame5 (G-09): the openings made over the stairs. (N1-01): a 基礎天端 under GL+300, said in the warnings
    // (the preview's count) with the source and the way out; (N3-01): the parts made by hand that a frame made again keeps.
    resultJson["stair_openings"] = plan.stairOpeningNotes;
    if (!plan.voidOpeningNotes.empty()) resultJson["void_openings"] = plan.voidOpeningNotes;  // lane houses7
    // Lane framefix1: the beams made one: the ids that end here (told: what named them by id). By lane sameid1's rule the one that was
    // more than half of it goes on as it; none of them so long: a new id.
    for (const auto& [key, others] : plan.mergedBeams) {
      json row = {{"key", key}, {"of", others}, {"gone_ids", json::array()}};
      if (const auto it = mergedGone.find(key); it != mergedGone.end()) row["gone_ids"] = it->second;
      resultJson["merged_beams"].push_back(row);
    }
    if (resultJson.contains("floor_buildup") && resultJson.at("floor_buildup").contains("foundation_rise_mm")) {
      const double rise = resultJson.at("floor_buildup").at("foundation_rise_mm").get<double>();
      if (rise < construction::kFoundationRiseMm - 1e-6) {
        const construction::FoundationRiseIssue issue{"", "木造架構", std::string(), rise, construction::kFoundationRiseMm - rise, 0.0};
        resultJson["foundation_rise"] = {{"rise_mm", rise}, {"required_mm", construction::kFoundationRiseMm}, {"shortfall_mm", construction::kFoundationRiseMm - rise},
                                         {"raise_first_fl_by_mm", construction::kFoundationRiseMm - rise},
                                         {"source", "平成12年建設省告示第1347号 第一 第3項三号（布基礎は第4項一号）"}, {"text", construction::foundationRiseText(issue)}};
        resultJson["warnings"].push_back(construction::foundationRiseText(issue));
      }
    }
    {
      json edited = json::array();
      for (const auto& id : dirty)
        if (id != replacing)
          if (const Object* o = document_.find(id)) {
            const auto kind = o->attributes.find("kind");
            edited.push_back({{"id", id}, {"name", o->name}, {"kind", kind == o->attributes.end() ? std::string() : kind->second}});
          }
      resultJson["hand_edited"] = edited;
    }
    // Lane bugfix1 (the owner's rule, decided by the usual practice): a frame made before the defaults of the week of
    // 2026-12-14 changed (its record has no defaults_version) and made again keeps the new defaults, but is told which
    // of them it took (its saved inputs did not name them) and the inputs that give the layout it had: never silently.
    if (oldRoot && previous.value("defaults_version", 1) < kFrameDefaultsVersion) {
      const json given = previous.value("inputs", json::object()), asked = args.value("inputs", json::object());
      json items = json::array(), back = json::object();
      std::string names;
      const int madeWith = previous.value("defaults_version", 1);
      for (const auto& d : frameDefaultChanges()) {
        if (d.since <= madeWith) continue;                                // made with this default already
        if (given.contains(d.key) || asked.contains(d.key)) continue;  // named by the person: as named
        const json before = json::parse(d.before), now = json::parse(d.now);
        items.push_back({{"key", d.key}, {"name", d.name}, {"before", before}, {"now", now}});
        back[d.key] = before;
        names += (names.empty() ? "" : "・") + std::string(d.name);
      }
      if (!items.empty()) {
        // Lane persona4 (U-05): the way back in the items' own words (each 「前 → 今」: the one before the arrow), not as
        // the JSON of the inputs (the status bar showed 「{"sills_under_braces":false}」); the inputs are in restore_inputs.
        const std::string text = "前の版から既定が変わった項目 " + std::to_string(items.size()) + " 件（" + names +
                                 "）を新しい既定で作り直しました。前の並びに戻すには、架構の入力でその項目を矢印の前の選び方にして作り直します";
        resultJson["defaults_changed"] = {{"items", items}, {"restore_inputs", back}, {"text", text}};
        resultJson["warnings"].push_back(text + "。");
      }
    }
    // Lane outerdefault1: the boards round a lowered floor stand against the timbers made here: with them, in the same step.
    const auto lowered = oldRoot ? loweredFloorsStanding(document_) : std::vector<LoweredFloorStood>();
    if (lowered.empty()) {
      history_.execute(std::move(command));
      return resultJson.dump();
    }
    const int openBefore = history_.groupDepth();
    history_.beginGroup(command.name);
    try {
      history_.execute(std::move(command));
      for (const std::string& note : refitLoweredFloors(*this, lowered)) resultJson["warnings"].push_back(note);
    } catch (...) {
      history_.abortTo(openBefore);
      throw;
    }
    history_.endGroup();
    return resultJson.dump();
  } catch (const std::exception& e) {
    return R::failure(e.what());
  } catch (const Standard_Failure& e) {
    return R::failure(kernelMessage(e));
  }
}
}  // namespace sbr::doc

namespace sbr::construction {
nlohmann::json frameStartFromModel(const doc::Modeler& modeler, const std::string& pickedGrid) {
  using json = nlohmann::json;
  const doc::Document& d = modeler.document();
  json out = {{"opening_hosts", json::array()}, {"notes", json::array()}};
  std::string grid = pickedGrid;
  if (grid.empty()) {
    std::vector<std::string> grids;
    for (const doc::Object& o : d.objects())
      if (modeler.gridSpec(o.id)) grids.push_back(o.id);
    if (grids.size() == 1) {
      grid = grids.front();
      out["notes"].push_back("モデルの通り芯（1 つ）を使います");
    } else if (grids.size() > 1) {
      out["notes"].push_back("通り芯が " + std::to_string(grids.size()) + " つあります。使う通り芯を選んでから開きます");
    }
  }
  if (const auto* g = grid.empty() ? nullptr : modeler.gridSpec(grid)) {
    out["grid"] = grid;
    out["x_bays"] = static_cast<int>(g->x.size()) - 1;
    out["y_bays"] = static_cast<int>(g->y.size()) - 1;
  }
  // The model's own floor levels (a frame's are named "<frame> 1FL": with a space). Lane wallrates3 (code review
  // 2026-12-20, 19): a storey by its number + FL once (floorLevelStorey: not RFL nor B1FL; lane bugfix4: 「1F」「1階」 too);
  // two levels of one storey: the lower, told.
  std::map<int, std::vector<const doc::FloorLevel*>> byStorey;
  for (const doc::FloorLevel& l : d.settings().levels)
    if (const int n = doc::floorLevelStorey(l.name); l.name.find(' ') == std::string::npos && n > 0 && l.basement != "yes")
      byStorey[n].push_back(&l);
  std::vector<const doc::FloorLevel*> floors;
  for (auto& [n, list] : byStorey) {
    std::sort(list.begin(), list.end(), [](const auto* a, const auto* b) { return a->elevation < b->elevation; });
    floors.push_back(list.front());
    if (list.size() > 1)
      out["notes"].push_back("レベル「" + std::to_string(n) + "FL」が " + std::to_string(list.size()) + " つあります。低い方（" +
                             std::to_string(std::lround(list.front()->elevation)) + " mm）を階の床として数えました");
  }
  std::sort(floors.begin(), floors.end(), [](const auto* a, const auto* b) { return a->elevation < b->elevation; });
  if (floors.size() == 1 || floors.size() == 2) {
    out["storeys"] = static_cast<int>(floors.size());
    const double top = floors.back()->elevation;
    for (const doc::FloorLevel& l : d.settings().levels)
      if (l.name.find(' ') == std::string::npos && (l.name.find("軒高") != std::string::npos || l.name.find("桁天端") != std::string::npos) &&
          l.elevation > top + 100) {
        out["eave_height"] = l.elevation - top;
        out["notes"].push_back("最上階FL→桁天端 は、レベル「" + l.name + "」と「" + floors.back()->name + "」の差");
        break;
      }
  }
  for (const doc::Object& o : d.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall") continue;
    const auto list = modeler.openings(o.id);
    if (list.ok() && !list->empty()) out["opening_hosts"].push_back(o.id);
  }
  // docs/lanes/uxreview1.md: 2FL is in the levels window from the start, so a one-storey house was framed as two, through
  // its own roof. Said when walls stand and none of them reaches the second floor's storey.
  if (floors.size() == 2) {
    int walls = 0;
    bool upper = false;
    for (const doc::Object& o : d.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "wall" || o.shape.IsNull()) continue;
      ++walls;
      Bnd_Box box;
      BRepBndLib::Add(d.worldShape(o), box);
      upper = upper || (!box.IsVoid() && box.CornerMax().Z() > floors.back()->elevation + 1000);
    }
    if (walls > 0 && !upper)
      out["notes"].push_back("レベルに 2FL がありますが、2 階の壁がまだありません。平屋なら、下の「階数」を平屋にします（レベルの 2FL も削除します）");
  }
  // as frame_from_walls: a column standing in a door or window is left out (G-6; one at a brace's end stays, G-5)
  if (!out.at("opening_hosts").empty()) out["omit_columns_in_openings"] = true;
  return out;
}
}  // namespace sbr::construction
