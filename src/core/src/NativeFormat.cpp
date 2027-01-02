#include "sbr/doc/NativeFormat.h"
#include "ReadApart.h"  // lane importfuzz1
#include "sbr/doc/WorkGrid.h"  // C9-1 (docs/lanes/ux4.md)
#include "sbr/doc/SelectionTools.h"  // lane smalltools
#include "sbr/ConstructionWall.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <set>
#include <unordered_map>
#include <chrono>
#include <vector>
#include <sstream>

#include <nlohmann/json.hpp>
#include <BRepGProp.hxx>
#include <BRep_Tool.hxx>
#include <GProp_GProps.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>

#include <Standard_Failure.hxx>

#include "sbr/Codec.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Progress.h"
#include "sbr/geom/ShapeIO.h"
#include "sbr/InputGuard.h"
#include "SideBySide.h"  // lane guispeed2
#include "sbr/KernelError.h"
#include "sbr/Probe.h"

namespace sbr::doc {
namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

template <class... Ts>
struct Overloaded : Ts... {
  using Ts::operator()...;
};
template <class... Ts>
Overloaded(Ts...) -> Overloaded<Ts...>;

// --- primitive helpers ------------------------------------------------------
json toJson(const gp_Pnt& p) { return json::array({p.X(), p.Y(), p.Z()}); }
json toJson(const gp_Dir& d) { return json::array({d.X(), d.Y(), d.Z()}); }

// Lane robust1: a whole number of the file as an int. A broken file's 1e300 or 2^40 is not cut to some other number.
int intFrom(const json& j) {
  const double v = j.get<double>();
  if (!(v >= -2147483648.0 && v <= 2147483647.0)) throw std::runtime_error("a whole number out of range");
  return static_cast<int>(v);
}
int intOr(const json& j, const char* key, int fallback) { return j.contains(key) ? intFrom(j.at(key)) : fallback; }

gp_Pnt pointFrom(const json& j) {
  return gp_Pnt(j.at(0).get<double>(), j.at(1).get<double>(), j.at(2).get<double>());
}
gp_Dir dirFrom(const json& j) {
  return gp_Dir(j.at(0).get<double>(), j.at(1).get<double>(), j.at(2).get<double>());
}

json faceRefToJson(const geom::FaceRef& f) {
  json j = {{"normal", toJson(f.normal)}, {"centroid", toJson(f.centroid)}, {"area", f.area}};
  if (f.inside) j["inside"] = toJson(*f.inside);
  if (f.extent) j["extent"] = json::array({toJson(f.extent->first), toJson(f.extent->second)});
  return j;
}

geom::FaceRef faceRefFrom(const json& f) {
  geom::FaceRef ref;
  ref.normal = dirFrom(f.at("normal"));
  ref.centroid = pointFrom(f.at("centroid"));
  ref.area = f.value("area", 0.0);
  if (f.contains("inside")) ref.inside = pointFrom(f.at("inside"));
  if (f.contains("extent")) ref.extent = std::make_pair(pointFrom(f.at("extent").at(0)), pointFrom(f.at("extent").at(1)));
  return ref;
}

json surfaceRefToJson(const geom::SurfaceRef& f) {
  return {{"point", toJson(f.point)}, {"normal", toJson(f.normal)}, {"surfaceType", f.surfaceType}};
}

geom::SurfaceRef surfaceRefFrom(const json& f) {
  geom::SurfaceRef ref;
  ref.point = pointFrom(f.at("point"));
  ref.normal = dirFrom(f.at("normal"));
  ref.surfaceType = intOr(f, "surfaceType", 0);
  return ref;
}


json toJson(const gp_Trsf& t) {
  json m = json::array();
  for (int r = 1; r <= 3; ++r) {
    for (int c = 1; c <= 4; ++c) m.push_back(t.Value(r, c));
  }
  return m;
}

gp_Trsf trsfFrom(const json& j) {
  gp_Trsf t;
  if (j.size() != 12) throw std::runtime_error("transform must have 12 values");
  auto v = [&](int i) { return j.at(static_cast<std::size_t>(i)).get<double>(); };
  t.SetValues(v(0), v(1), v(2), v(3), v(4), v(5), v(6), v(7), v(8), v(9), v(10), v(11));
  return t;
}

json pointsToJson(const std::vector<gp_Pnt>& points) {
  json arr = json::array();
  for (const gp_Pnt& p : points) arr.push_back(toJson(p));
  return arr;
}

std::vector<gp_Pnt> pointsFrom(const json& j) {
  std::vector<gp_Pnt> out;
  for (const json& p : j) out.push_back(pointFrom(p));
  return out;
}

BooleanKind booleanKindFrom(const std::string& s) {
  if (s == "Union") return BooleanKind::Union;
  if (s == "Subtract") return BooleanKind::Subtract;
  if (s == "Intersect") return BooleanKind::Intersect;
  throw std::runtime_error("unknown boolean kind: " + s);
}

// --- recipe ----------------------------------------------------------------
json recipeToJson(const Recipe& recipe);
Recipe recipeFrom(const json& j);

// Recipes are shared by the features using them (a part copied and joined
// with itself, again and again): one used in more than one place is written
// once in the file's "recipes" table and referred to by index, so the file
// does not grow with every path through the shared inputs (it doubled on
// each copy-and-join). Read back once and shared again on load.
struct RecipeWriter {
  bool counting = true;  // first pass: how often each recipe is used
  std::unordered_map<const Recipe*, int> uses;
  std::unordered_map<const Recipe*, std::size_t> index;
  json entries = json::array();
};
thread_local RecipeWriter* recipeWriter = nullptr;

struct RecipeReader {
  const json* entries = nullptr;
  std::vector<std::shared_ptr<const Recipe>> parsed;
  std::set<std::size_t> open;  // being read: one of them asked for again is made from itself (a broken file)
};
thread_local RecipeReader* recipeReader = nullptr;

// The ["recipe", inline] or ["ref", index] member of an operand.
json sharedRecipe(const std::shared_ptr<const Recipe>& recipe) {
  RecipeWriter* w = recipeWriter;
  if (!w) return json::array({"recipe", recipeToJson(*recipe)});
  const Recipe* key = recipe.get();
  if (w->counting) {
    if (++w->uses[key] == 1) (void)recipeToJson(*recipe);  // its inputs, once
    return json::array({"recipe", nullptr});
  }
  if (w->uses[key] < 2) return json::array({"recipe", recipeToJson(*recipe)});
  auto it = w->index.find(key);
  if (it == w->index.end()) {
    it = w->index.emplace(key, w->entries.size()).first;
    w->entries.push_back(nullptr);  // the place, before its own inputs
    json written = recipeToJson(*recipe);
    w->entries[it->second] = std::move(written);
  }
  return json::array({"ref", it->second});
}

std::shared_ptr<const Recipe> sharedRecipeFrom(const json& operand) {
  if (!operand.contains("ref")) return std::make_shared<const Recipe>(recipeFrom(operand.at("recipe")));
  const std::size_t i = operand.at("ref").get<std::size_t>();
  RecipeReader* r = recipeReader;
  if (!r || !r->entries || i >= r->entries->size()) throw std::runtime_error("missing shared recipe");
  if (r->parsed.size() < r->entries->size()) r->parsed.resize(r->entries->size());
  if (!r->parsed[i]) {
    if (!r->open.insert(i).second) throw std::runtime_error("a shared recipe is made from itself");
    r->parsed[i] = std::make_shared<const Recipe>(recipeFrom((*r->entries)[i]));
    r->open.erase(i);
  }
  return r->parsed[i];
}

json overridesToJson(const std::vector<ParameterOverride>& overrides) {
  json list = json::array();
  for (const ParameterOverride& p : overrides) list.push_back({{"object", p.object}, {"key", p.key}, {"value", p.value}});
  return list;
}

std::vector<ParameterOverride> overridesFrom(const json& j) {
  std::vector<ParameterOverride> out;
  for (const json& p : j) {
    out.push_back({p.at("object").get<std::string>(), p.at("key").get<std::string>(), p.at("value").get<double>()});
  }
  return out;
}

json baseToJson(const BaseFeature& base) {
  return std::visit(
      Overloaded{
          [](const RectangleProfile& r) {
            json j{{"type", "rectangle"},
                   {"plane",
                    {{"origin", toJson(r.plane.origin)},
                     {"normal", toJson(r.plane.normal)},
                     {"xDir", toJson(r.plane.xDir)}}},
                   {"width", r.width},
                   {"height", r.height}};
            if (r.raked()) j["drop"] = {r.dropStart, r.dropEnd};  // lane slopewin1: only then, so other files stay as they were
            return j;
          },
          [](const CircleProfile& c) {
            return json{{"type", "circle"},
                        {"plane",
                         {{"origin", toJson(c.plane.origin)},
                          {"normal", toJson(c.plane.normal)},
                          {"xDir", toJson(c.plane.xDir)}}},
                        {"radius", c.radius}};
          },
          [](const RegularPolygonProfile& p) {
            return json{{"type", "regular_polygon"},
                        {"plane",
                         {{"origin", toJson(p.plane.origin)},
                          {"normal", toJson(p.plane.normal)},
                          {"xDir", toJson(p.plane.xDir)}}},
                        {"radius", p.radius},
                        {"sides", p.sides}};
          },
          [](const PolygonProfile& p) {
            return json{{"type", "polygon"}, {"points", pointsToJson(p.points)}};
          },
          [](const PolylineCurve& p) {
            return json{{"type", "polyline"}, {"points", pointsToJson(p.points)}};
          },
          [](const InterpolatedCurve& c) {
            return json{{"type", "curve"}, {"points", pointsToJson(c.points)}, {"closed", c.closed}};
          },
          [](const ArcCurve& a) {
            return json{{"type", "arc"},       {"start", toJson(a.start)}, {"end", toJson(a.end)},
                        {"normal", toJson(a.normal)}, {"bulge", a.bulge},  {"closed", a.closed}};
          },
          [](const LinearDimension& d) {
            return json{{"type", "dimension"}, {"start", toJson(d.start)}, {"end", toJson(d.end)},
                        {"offset", json::array({d.offset.X(), d.offset.Y(), d.offset.Z()})}, {"text", d.text}};
          },
          [](const GuideLine& g) {
            return json{{"type", "guide"}, {"point", toJson(g.point)}, {"direction", toJson(g.direction)}};
          },
          [](const ImageUnderlay& u) {
            return json{{"type", "image"},
                        {"image", u.image},
                        {"plane",
                         {{"origin", toJson(u.plane.origin)},
                          {"normal", toJson(u.plane.normal)},
                          {"xDir", toJson(u.plane.xDir)}}},
                        {"width", u.width},
                        {"height", u.height},
                        {"opacity", u.opacity}};
          },
          [](const TextNote& t) {
            json j = {{"type", "text"}, {"position", toJson(t.position)}, {"text", t.text}};
            if (t.target) j["target"] = toJson(*t.target);
            return j;
          },
          [](const ImportedShape& s) {
            if (recipeWriter && recipeWriter->counting) return json();  // nothing to count inside
            return json{{"type", "imported"},
                        {"source", s.source},
                        {"brep", geom::shapeToBRepString(s.shape)}};
          },
          [](const BooleanFeature& b) {
            json operands = json::array();
            for (const BooleanOperand& o : b.operands) {
              operands.push_back({{"name", o.name},
                                  {"placement", toJson(o.placement)},
                                  sharedRecipe(o.recipe)});
              if (!o.id.empty()) operands.back()["id"] = o.id;
            }
            return json{{"type", "boolean"}, {"kind", toString(b.kind)}, {"operands", operands}};
          },
          [](const SewnFeature& s) {
            json faces = json::array();
            for (const BooleanOperand& o : s.faces) {
              faces.push_back({{"name", o.name}, {"placement", toJson(o.placement)}, sharedRecipe(o.recipe)});
            }
            return json{{"type", "sewn"}, {"faces", faces}};
          },
          [](const LoftFeature& l) {
            json sections = json::array();
            for (const BooleanOperand& o : l.sections) {
              sections.push_back({{"name", o.name},
                                  {"placement", toJson(o.placement)},
                                  sharedRecipe(o.recipe)});
            }
            return json{{"type", "loft"}, {"solid", l.solid}, {"sections", sections}};
          },
          [](const LoopProfile& l) {
            json curves = json::array();
            for (const BooleanOperand& o : l.curves) {
              curves.push_back({{"name", o.name}, {"placement", toJson(o.placement)}, sharedRecipe(o.recipe)});
            }
            json j = {{"type", "loop"}, {"curves", curves}};
            if (l.reversed) j["reversed"] = true;
            return j;
          },
          [](const FacePart& f) {
            json source = json::array();
            for (const BooleanOperand& o : f.source) {
              source.push_back({{"name", o.name}, {"placement", toJson(o.placement)}, sharedRecipe(o.recipe)});
            }
            return json{{"type", "facepart"}, {"source", source}, {"line", pointsToJson(f.line)}, {"inside", toJson(f.inside)}};
          },
          [](const SweepFeature& f) {
            json inputs = json::array();
            for (const BooleanOperand& o : f.inputs) {
              inputs.push_back({{"name", o.name},
                                {"placement", toJson(o.placement)},
                                sharedRecipe(o.recipe)});
            }
            return json{{"type", "sweep"}, {"inputs", inputs}};
          },
          [](const Sweep2Feature& f) {
            json inputs = json::array();
            for (const BooleanOperand& o : f.inputs) {
              inputs.push_back({{"name", o.name}, {"placement", toJson(o.placement)}, sharedRecipe(o.recipe)});
            }
            return json{{"type", "sweep2"}, {"inputs", inputs}};
          },
          [](const FillSurfaceFeature& f) {
            json curves = json::array();
            for (const BooleanOperand& o : f.curves) {
              curves.push_back({{"name", o.name}, {"placement", toJson(o.placement)}, sharedRecipe(o.recipe)});
            }
            return json{{"type", f.patch ? "patch" : "edgesurface"}, {"curves", curves}};
          },
          [](const GroupNode& g) {
            json j = {{"type", "group"}};
            if (!g.editingDefinition.empty()) {
              j["editing"] = {{"definition", g.editingDefinition},
                              {"instance", g.editingInstance},
                              {"instanceName", g.editingInstanceName}};
              if (!g.editingOverrides.empty()) j["editing"]["overrides"] = overridesToJson(g.editingOverrides);
              if (g.editingMirrored) j["editing"]["mirrored"] = true;
            }
            if (!g.constructionFrame.empty()) j["constructionFrame"] = g.constructionFrame;
            if (g.grid) {
              auto axes = [](const std::vector<GridAxis>& list) {
                json out = json::array();
                for (const GridAxis& a : list) out.push_back({{"id", a.id}, {"name", a.name}, {"offset", a.offset}});
                return out;
              };
              j["grid"] = {{"x", axes(g.grid->x)}, {"y", axes(g.grid->y)}, {"labelOffset", g.grid->labelOffset},
                           {"nextId", g.grid->nextId}};
            }
            return j;
          },
          [](const LinearMember& m) {
            json section{{"kind", geom::toString(m.section.kind)}, {"width", m.section.width},
                         {"depth", m.section.depth}};
            if (m.section.kind == geom::Section::Kind::H) {
              section["web"] = m.section.web;
              section["flange"] = m.section.flange;
              section["radius"] = m.section.radius;
            }
            if (m.section.kind == geom::Section::Kind::Profile) {
              // The outline itself: the file needs no catalog to open.
              section["loops"] = m.section.outline->loops;
              section["label"] = m.section.label;
            }
            if (!m.section.catalog.empty()) section["catalog"] = m.section.catalog;
            json member{{"type", "member"},
                        {"start", toJson(m.start)},
                        {"end", toJson(m.end)},
                        {"up", toJson(m.up)},
                        {"roll", m.roll},
                        {"section", section},
                        {"anchor", {m.anchor.across, m.anchor.up}},
                        {"origin", m.origin}};
            // Lane nobori1: the cuts (a 登り梁's 水平切り・鉛直切り), only when there are any (older files have none).
            if (!m.cuts.empty()) member["cuts"] = m.cuts;
            return member;
          },
          [](const ComponentInstance& c) {
            json j = {{"type", "instance"}, {"definition", c.definitionId}};
            if (!c.overrides.empty()) j["overrides"] = overridesToJson(c.overrides);
            if (c.mirrored) j["mirrored"] = true;
            if (!c.stretches.empty()) {
              json list = json::array();
              for (const StretchOp& op : c.stretches) {
                list.push_back({{"center", toJson(op.center)}, {"x", toJson(op.xDir)}, {"y", toJson(op.yDir)},
                                {"factors", {op.fx, op.fy, op.fz}}});
              }
              j["stretches"] = list;
            }
            return j;
          },
      },
      base);
}

BaseFeature baseFrom(const json& j) {
  const std::string type = j.at("type").get<std::string>();
  if (type == "rectangle") {
    RectangleProfile r;
    const json& plane = j.at("plane");
    r.plane.origin = pointFrom(plane.at("origin"));
    r.plane.normal = dirFrom(plane.at("normal"));
    r.plane.xDir = dirFrom(plane.at("xDir"));
    r.width = j.at("width").get<double>();
    r.height = j.at("height").get<double>();
    if (j.contains("drop")) {  // lane slopewin1
      r.dropStart = j.at("drop").at(0).get<double>();
      r.dropEnd = j.at("drop").at(1).get<double>();
    }
    return r;
  }
  if (type == "circle") {
    CircleProfile c;
    const json& plane = j.at("plane");
    c.plane.origin = pointFrom(plane.at("origin"));
    c.plane.normal = dirFrom(plane.at("normal"));
    c.plane.xDir = dirFrom(plane.at("xDir"));
    c.radius = j.at("radius").get<double>();
    return c;
  }
  if (type == "regular_polygon") {
    RegularPolygonProfile p;
    const json& plane = j.at("plane");
    p.plane.origin = pointFrom(plane.at("origin"));
    p.plane.normal = dirFrom(plane.at("normal"));
    p.plane.xDir = dirFrom(plane.at("xDir"));
    p.radius = j.at("radius").get<double>();
    p.sides = intFrom(j.at("sides"));
    return p;
  }
  if (type == "polygon") return PolygonProfile{pointsFrom(j.at("points"))};
  if (type == "polyline") return PolylineCurve{pointsFrom(j.at("points"))};
  if (type == "curve") return InterpolatedCurve{pointsFrom(j.at("points")), j.value("closed", false)};
  if (type == "arc") {
    return ArcCurve{pointFrom(j.at("start")), pointFrom(j.at("end")), dirFrom(j.at("normal")),
                    j.at("bulge").get<double>(), j.value("closed", false)};
  }
  if (type == "dimension") {
    const gp_Pnt offset = pointFrom(j.at("offset"));
    return LinearDimension{pointFrom(j.at("start")), pointFrom(j.at("end")), gp_Vec(offset.XYZ()),
                           j.value("text", std::string())};
  }
  if (type == "guide") return GuideLine{pointFrom(j.at("point")), dirFrom(j.at("direction"))};
  if (type == "image") {
    ImageUnderlay u;
    u.image = j.at("image").get<std::string>();
    const json& plane = j.at("plane");
    u.plane.origin = pointFrom(plane.at("origin"));
    u.plane.normal = dirFrom(plane.at("normal"));
    u.plane.xDir = dirFrom(plane.at("xDir"));
    u.width = j.at("width").get<double>();
    u.height = j.at("height").get<double>();
    u.opacity = j.value("opacity", 1.0);
    return u;
  }
  if (type == "text") {
    TextNote t{pointFrom(j.at("position")), std::nullopt, j.value("text", std::string())};
    if (j.contains("target")) t.target = pointFrom(j.at("target"));
    return t;
  }
  if (type == "imported") {
    auto shape = geom::shapeFromBRepString(j.at("brep").get<std::string>());
    if (!shape) throw std::runtime_error(shape.error());
    return ImportedShape{shape.value(), j.value("source", std::string())};
  }
  if (type == "boolean") {
    BooleanFeature b;
    b.kind = booleanKindFrom(j.at("kind").get<std::string>());
    for (const json& o : j.at("operands")) {
      b.operands.push_back(BooleanOperand{sharedRecipeFrom(o),
                                          trsfFrom(o.at("placement")),
                                          o.value("name", std::string()),
                                          o.value("id", std::string())});
    }
    return b;
  }
  if (type == "loft") {
    LoftFeature l;
    l.solid = j.value("solid", true);
    for (const json& o : j.at("sections")) {
      l.sections.push_back(BooleanOperand{sharedRecipeFrom(o),
                                          trsfFrom(o.at("placement")),
                                          o.value("name", std::string())});
    }
    return l;
  }
  if (type == "member") {
    LinearMember m;
    m.start = pointFrom(j.at("start"));
    m.end = pointFrom(j.at("end"));
    m.up = dirFrom(j.at("up"));
    m.roll = j.value("roll", 0.0);
    const json& s = j.at("section");
    const std::string kind = s.at("kind").get<std::string>();
    if (kind == "h") m.section.kind = geom::Section::Kind::H;
    else if (kind == "circle") m.section.kind = geom::Section::Kind::Circle;
    else if (kind == "profile") m.section.kind = geom::Section::Kind::Profile;
    else if (kind != "rectangle") throw std::runtime_error("unknown section kind: " + kind);
    m.section.width = s.at("width").get<double>();
    m.section.depth = s.at("depth").get<double>();
    m.section.web = s.value("web", 0.0);
    m.section.flange = s.value("flange", 0.0);
    m.section.radius = s.value("radius", 0.0);
    m.section.catalog = s.value("catalog", std::string());
    m.section.label = s.value("label", std::string());
    if (m.section.kind == geom::Section::Kind::Profile) {
      auto outline = std::make_shared<geom::SectionOutline>();
      outline->loops = s.at("loops").get<std::vector<std::vector<std::array<double, 3>>>>();
      // The same as the catalog's: share it (one outline for many members).
      const geom::CatalogSection* entry = m.section.catalog.empty() ? nullptr : geom::findSection(m.section.catalog);
      if (entry && entry->section.outline && entry->section.outline->loops == outline->loops) {
        m.section.outline = entry->section.outline;
      } else {
        // Not (or no longer) the catalog's outline: the member's own.
        if (entry) m.section.catalog.clear();
        m.section.outline = std::move(outline);
      }
    }
    const json& a = j.at("anchor");
    m.anchor = {intFrom(a.at(0)), intFrom(a.at(1))};
    m.origin = j.value("origin", std::string());
    if (j.contains("cuts")) m.cuts = j.at("cuts").get<std::vector<geom::MemberCut>>();
    return m;
  }
  if (type == "sewn") {
    SewnFeature s;
    for (const json& o : j.at("faces")) {
      s.faces.push_back(BooleanOperand{sharedRecipeFrom(o),
                                       trsfFrom(o.at("placement")), o.value("name", std::string())});
    }
    return s;
  }
  if (type == "loop") {
    LoopProfile l;
    l.reversed = j.value("reversed", false);
    for (const json& o : j.at("curves")) {
      l.curves.push_back(BooleanOperand{sharedRecipeFrom(o),
                                        trsfFrom(o.at("placement")), o.value("name", std::string())});
    }
    return l;
  }
  if (type == "facepart") {
    FacePart f;
    for (const json& o : j.at("source")) {
      f.source.push_back(BooleanOperand{sharedRecipeFrom(o),
                                        trsfFrom(o.at("placement")), o.value("name", std::string())});
    }
    f.line = pointsFrom(j.at("line"));
    f.inside = pointFrom(j.at("inside"));
    return f;
  }
  if (type == "sweep2") {
    Sweep2Feature f;
    for (const json& o : j.at("inputs")) {
      f.inputs.push_back(BooleanOperand{sharedRecipeFrom(o), trsfFrom(o.at("placement")), o.value("name", std::string())});
    }
    return f;
  }
  if (type == "patch" || type == "edgesurface") {
    FillSurfaceFeature f;
    f.patch = type == "patch";
    for (const json& o : j.at("curves")) {
      f.curves.push_back(BooleanOperand{sharedRecipeFrom(o), trsfFrom(o.at("placement")), o.value("name", std::string())});
    }
    return f;
  }
  if (type == "sweep") {
    SweepFeature f;
    for (const json& o : j.at("inputs")) {
      f.inputs.push_back(BooleanOperand{sharedRecipeFrom(o),
                                        trsfFrom(o.at("placement")),
                                        o.value("name", std::string())});
    }
    return f;
  }
  if (type == "group") {
    GroupNode g;
    g.constructionFrame = j.value("constructionFrame", std::string());
    if (j.contains("editing")) {
      const json& e = j.at("editing");
      g.editingDefinition = e.value("definition", std::string());
      g.editingInstance = e.value("instance", std::string());
      g.editingInstanceName = e.value("instanceName", std::string());
      if (e.contains("overrides")) g.editingOverrides = overridesFrom(e.at("overrides"));
      g.editingMirrored = e.value("mirrored", false);
    }
    if (j.contains("grid")) {
      const json& gj = j.at("grid");
      GridSpec spec;
      auto axes = [](const json& list) {
        std::vector<GridAxis> out;
        for (const json& a : list) {
          out.push_back({a.at("id").get<std::string>(), a.value("name", std::string()), a.at("offset").get<double>()});
        }
        return out;
      };
      spec.x = axes(gj.at("x"));
      spec.y = axes(gj.at("y"));
      spec.labelOffset = gj.value("labelOffset", 1500.0);
      spec.nextId = intOr(gj, "nextId", 1);
      g.grid = spec;
    }
    return g;
  }
  if (type == "instance") {
    ComponentInstance c;
    c.definitionId = j.at("definition").get<std::string>();
    if (j.contains("overrides")) c.overrides = overridesFrom(j.at("overrides"));
    c.mirrored = j.value("mirrored", false);
    if (j.contains("stretches")) {
      for (const json& item : j.at("stretches")) {
        StretchOp op;
        op.center = pointFrom(item.at("center"));
        op.xDir = dirFrom(item.at("x"));
        op.yDir = dirFrom(item.at("y"));
        const json& f = item.at("factors");
        op.fx = f.at(0).get<double>();
        op.fy = f.at(1).get<double>();
        op.fz = f.at(2).get<double>();
        c.stretches.push_back(op);
      }
    }
    return c;
  }
  throw std::runtime_error("unknown base feature type: " + type);
}

json modifierToJson(const Modifier& m) {
  return std::visit(
      Overloaded{
          [](const ExtrudeOp& op) { return json{{"type", "extrude"}, {"distance", op.distance}}; },
          [](const OffsetOp& op) { return json{{"type", "offset"}, {"distance", op.distance}}; },
          [](const RevolveOp& op) {
            return json{{"type", "revolve"},
                        {"origin", toJson(op.axis.Location())},
                        {"direction", toJson(op.axis.Direction())},
                        {"angle", op.angle}};
          },
          [](const HoleOp& op) {
            return json{{"type", "hole"},
                        {"name", op.outline.name},
                        {"placement", toJson(op.outline.placement)},
                        sharedRecipe(op.outline.recipe)};
          },
          [](const OffsetFaceOp& op) {
            json j{{"type", "offsetface"},
                   {"distance", op.distance},
                   {"face",
                    {{"point", toJson(op.face.point)},
                     {"normal", toJson(op.face.normal)},
                     {"surfaceType", op.face.surfaceType}}}};
            if (op.part) j["part"] = true;
            return j;
          },
          [](const FilletOp& op) {
            json edges = json::array();
            for (const EdgeRef& e : op.edges) edges.push_back({{"point", toJson(e.point)}, {"direction", toJson(e.direction)}});
            json j{{"type", op.chamfer ? "chamfer" : "fillet"}, {"distance", op.distance}, {"edges", edges}};
            if (!op.corners.empty()) {
              json corners = json::array();
              for (const gp_Pnt& c : op.corners) corners.push_back(toJson(c));
              j["corners"] = corners;
            }
            return j;
          },
          [](const ShellOp& op) {
            json faces = json::array();
            for (const geom::SurfaceRef& f : op.faces) faces.push_back(surfaceRefToJson(f));
            return json{{"type", "shell"}, {"distance", op.distance}, {"faces", faces}};
          },
          [](const InsetOp& op) {
            return json{{"type", "inset"}, {"distance", op.distance}, {"face", faceRefToJson(op.face)}};
          },
          [](const SplitOp& op) {
            json j{{"type", "split"}, {"points", pointsToJson(op.points)}, {"face", faceRefToJson(op.face)}};
            if(op.curve)j["curve"]={{"name",op.curve->name},{"placement",toJson(op.curve->placement)},sharedRecipe(op.curve->recipe)};
            return j;
          },
          [](const StretchOp& op) {
            return json{{"type", "stretch"}, {"center", toJson(op.center)}, {"x", toJson(op.xDir)},
                        {"y", toJson(op.yDir)}, {"factors", {op.fx, op.fy, op.fz}}};
          },
          [](const ScaleOp& op) {
            return json{{"type", "scale"}, {"center", toJson(op.center)}, {"factor", op.factor}};
          },
          [](const MirrorOp& op) {  // lane mirror (G-E)
            return json{{"type", "mirror"}, {"point", toJson(op.point)}, {"normal", toJson(op.normal)}};
          },
          [](const RemoveFaceOp& op) {
            json j = {{"type", "removeface"}};
            if (op.plane) j["face"] = faceRefToJson(*op.plane);
            if (op.surface) j["surface"] = surfaceRefToJson(*op.surface);
            return j;
          },
          [](const CapHolesOp&) { return json{{"type", "capholes"}}; },
          [](const MergeAcrossOp& op) {
            return json{{"type", "mergeacross"}, {"point", toJson(op.point)}, {"direction", toJson(op.direction)}};
          },
          [](const ImprintOp& op) {
            json j{{"type", "imprint"},
                   {"edges", {{"name", op.edges.name}, {"placement", toJson(op.edges.placement)}, sharedRecipe(op.edges.recipe)}}};
            if (op.anyFace) j["any_face"] = true;  // lane intersect
            return j;
          },
          [](const CurveIntervalOp& op) {
            return json{{"type", "curveinterval"}, {"edge", op.edge}, {"edge_count", op.edgeCount},
                        {"first", op.first}, {"last", op.last}, {"start", toJson(op.start)}, {"end", toJson(op.end)}};
          },
          [](const ReverseOp&) { return json{{"type", "reverse"}}; },
          [](const MoveVerticesOp& op) {
            json j{{"type", "movevertices"},
                   {"points", pointsToJson(op.points)},
                   {"direction", toJson(op.direction)},
                   {"distance", op.distance}};
            if (op.autofold) j["autofold"] = true;
            return j;
          },
          [](const PushPullOp& op) {
            return json{{"type", "pushpull"},
                        {"distance", op.distance},
                        {"face", faceRefToJson(op.face)}};
          },
      },
      m);
}

Modifier modifierFrom(const json& j) {
  const std::string type = j.at("type").get<std::string>();
  if (type == "extrude") return ExtrudeOp{j.at("distance").get<double>()};
  if (type == "offset") return OffsetOp{j.at("distance").get<double>()};
  if (type == "revolve") {
    return RevolveOp{gp_Ax1(pointFrom(j.at("origin")), dirFrom(j.at("direction"))),
                     j.at("angle").get<double>()};
  }
  if (type == "pushpull") {
    PushPullOp op;
    op.distance = j.at("distance").get<double>();
    const json& f = j.at("face");
    op.face = faceRefFrom(f);
    return op;
  }
  if (type == "hole") {
    return HoleOp{BooleanOperand{sharedRecipeFrom(j),
                                 trsfFrom(j.at("placement")), j.value("name", std::string())}};
  }
  if (type == "fillet" || type == "chamfer") {
    FilletOp op;
    op.chamfer = type == "chamfer";
    op.distance = j.at("distance").get<double>();
    for (const json& e : j.at("edges")) op.edges.push_back({pointFrom(e.at("point")), dirFrom(e.at("direction"))});
    if (j.contains("corners")) {
      for (const json& c : j.at("corners")) op.corners.push_back(pointFrom(c));
    }
    return op;
  }
  if (type == "shell") {
    ShellOp op;
    op.distance = j.at("distance").get<double>();
    for (const json& f : j.at("faces")) op.faces.push_back(surfaceRefFrom(f));
    return op;
  }
  if (type == "offsetface") {
    OffsetFaceOp op;
    op.distance = j.at("distance").get<double>();
    const json& f = j.at("face");
    op.face.point = pointFrom(f.at("point"));
    op.face.normal = dirFrom(f.at("normal"));
    op.face.surfaceType = intOr(f, "surfaceType", 0);
    op.part = j.value("part", false);
    return op;
  }
  if (type == "scale") return ScaleOp{pointFrom(j.at("center")), j.at("factor").get<double>()};
  if (type == "mirror") return MirrorOp{pointFrom(j.at("point")), dirFrom(j.at("normal"))};  // lane mirror
  if (type == "stretch") {
    StretchOp op;
    op.center = pointFrom(j.at("center"));
    op.xDir = dirFrom(j.at("x"));
    op.yDir = dirFrom(j.at("y"));
    const json& f = j.at("factors");
    op.fx = f.at(0).get<double>();
    op.fy = f.at(1).get<double>();
    op.fz = f.at(2).get<double>();
    return op;
  }
  if (type == "removeface") {
    RemoveFaceOp op;
    if (j.contains("face")) op.plane = faceRefFrom(j.at("face"));
    if (j.contains("surface")) op.surface = surfaceRefFrom(j.at("surface"));
    return op;
  }
  if (type == "capholes") return CapHolesOp{};
  if (type == "mergeacross") return MergeAcrossOp{pointFrom(j.at("point")), dirFrom(j.at("direction"))};
  if (type == "curveinterval") return CurveIntervalOp{intFrom(j.at("edge")), intFrom(j.at("edge_count")),
                                                       j.at("first").get<double>(), j.at("last").get<double>(),
                                                       pointFrom(j.at("start")), pointFrom(j.at("end"))};
  if (type == "reverse") return ReverseOp{};
  if (type == "movevertices") {
    MoveVerticesOp op;
    for (const json& p : j.at("points")) op.points.push_back(pointFrom(p));
    op.direction = dirFrom(j.at("direction"));
    op.distance = j.at("distance").get<double>();
    op.autofold = j.value("autofold", false);
    return op;
  }
  if (type == "inset") {
    InsetOp op;
    op.distance = j.at("distance").get<double>();
    op.face = faceRefFrom(j.at("face"));
    return op;
  }
  if (type == "split") {
    SplitOp op;
    op.points = pointsFrom(j.at("points"));
    const json& f = j.at("face");
    op.face = faceRefFrom(f);
    if(j.contains("curve")) {
      const auto& c=j.at("curve");
      op.curve=BooleanOperand{sharedRecipeFrom(c),trsfFrom(c.at("placement")),c.value("name",std::string())};
    }
    return op;
  }
  if (type == "imprint") {
    const json& e = j.at("edges");
    return ImprintOp{BooleanOperand{sharedRecipeFrom(e), trsfFrom(e.at("placement")), e.value("name", std::string())},
                     j.value("any_face", false)};
  }
  throw std::runtime_error("unknown modifier type: " + type);
}

json recipeToJson(const Recipe& recipe) {
  json mods = json::array();
  for (const Modifier& m : recipe.modifiers) mods.push_back(modifierToJson(m));
  return json{{"base", baseToJson(recipe.base)}, {"modifiers", mods}};
}

// Lane robust1: a joined part made of a joined part ... in the text or from shared recipe to shared recipe. A chain
// without end (a broken file) would run out of the stack, which nothing can catch: kMostRecipeDepth (Recipe.h).

Recipe recipeFrom(const json& j) {
  thread_local int depth = 0;
  struct Deeper {
    Deeper() { ++depth; }
    ~Deeper() { --depth; }
  } deeper;
  if (depth > kMostRecipeDepth) throw std::runtime_error("a part is made of parts nested too deep");
  Recipe recipe;
  recipe.base = baseFrom(j.at("base"));
  for (const json& m : j.at("modifiers")) recipe.modifiers.push_back(modifierFrom(m));
  return recipe;
}

// The same corners, edges and faces in the same places: what a recipe
// regenerated as it was saved gives. Cheap (no integration), so a large
// model opens quickly; anything else is compared by volume below.
bool sameCorners(const TopoDS_Shape& a, const TopoDS_Shape& b) {
  for (const TopAbs_ShapeEnum kind : {TopAbs_FACE, TopAbs_EDGE}) {
    TopTools_IndexedMapOfShape ma, mb;
    TopExp::MapShapes(a, kind, ma);
    TopExp::MapShapes(b, kind, mb);
    if (ma.Extent() != mb.Extent()) return false;
  }
  TopTools_IndexedMapOfShape va, vb;
  TopExp::MapShapes(a, TopAbs_VERTEX, va);
  TopExp::MapShapes(b, TopAbs_VERTEX, vb);
  if (va.Extent() != vb.Extent()) return false;
  for (int i = 1; i <= va.Extent(); ++i) {
    if (BRep_Tool::Pnt(TopoDS::Vertex(va(i))).Distance(BRep_Tool::Pnt(TopoDS::Vertex(vb(i)))) > 1e-6) return false;
  }
  return true;
}

bool sameGeometry(const TopoDS_Shape& a, const TopoDS_Shape& b) try {
  if (a.IsNull() || b.IsNull()) return a.IsNull() == b.IsNull();
  if (sameCorners(a, b)) return true;
  const double va = geom::volume(a);
  const double vb = geom::volume(b);
  if (std::abs(va - vb) > 1e-6 * std::max(1.0, std::abs(va))) return false;
  const Bnd_Box ba = geom::exactBounds(a);
  const Bnd_Box bb = geom::exactBounds(b);
  if (ba.IsVoid() != bb.IsVoid()) return false;
  if (ba.IsVoid()) return true;
  return ba.CornerMin().Distance(bb.CornerMin()) < 1e-3 &&
         ba.CornerMax().Distance(bb.CornerMax()) < 1e-3;
} catch (const Standard_Failure&) {
  return false;  // lane robust1: cannot be compared: the saved shape is kept, and said (checkRecipe)
}

json cameraToJson(const CameraState& c) {
  return json{{"eye", c.eye}, {"target", c.target}, {"up", c.up},
              {"perspective", c.perspective}, {"scale", c.scale}};
}

CameraState cameraFrom(const json& j) {
  CameraState c;
  c.eye = j.at("eye").get<std::array<double, 3>>();
  c.target = j.at("target").get<std::array<double, 3>>();
  c.up = j.at("up").get<std::array<double, 3>>();
  c.perspective = j.value("perspective", true);
  c.scale = j.value("scale", 0.0);
  // Lane fuzz2: a view that is none (a damaged file) is set right: it is not worth losing the project for.
  if (std::hypot(c.up[0], c.up[1], c.up[2]) < 1e-9) c.up = CameraState{}.up;
  if (!(c.scale >= 0)) c.scale = 0;
  return c;
}

thread_local int filesAlone = 0;  // lane guispeed2: FilesAlone
std::size_t fileHands() { return filesAlone > 0 ? 1 : 4; }

// Geometry written once per distinct shape (placements of a component share
// theirs), referenced by index; read back once and shared again on load.
struct ShapeTable {
  json entries = json::array();
  std::map<std::pair<const void*, int>, std::size_t> index;

  // Volume for a reader's information; only solids have one (computing it
  // for each of thousands of faces took a good part of saving).
  // Gauss integration (no adaptive refinement): exact for flat faces, a
  // quarter of the time on curved ones, and only for reading.
  static double volumeOf(const TopoDS_Shape& shape) {
    if (!TopExp_Explorer(shape, TopAbs_SOLID).More()) return 0.0;
    try {
      GProp_GProps props;
      BRepGProp::VolumeProperties(shape, props);
      return std::isfinite(props.Mass()) ? props.Mass() : 0.0;
    } catch (const Standard_Failure&) {
      return 0.0;  // lane robust1: a note for a reader; one odd shape must not stop the save of all the others
    }
  }

  // Lane guispeed2: the text and the volume of each distinct shape, worked out on several threads before they are asked for (two
  // thirds of a save). Only who works them out changes: the order, and so the file, is that of the asking below.
  struct Written {
    const TopoDS_Shape* shape = nullptr;
    std::string brep;
    double volume = 0;
  };
  std::map<std::pair<const void*, int>, Written> written;
  void writeAhead(const Document& document) {
    std::vector<Written*> todo;
    const auto add = [&](const std::vector<Object>& objects) {
      for (const Object& o : objects) {
        if (o.shape.IsNull() || !o.shape.Location().IsIdentity()) continue;
        const auto [it, isNew] = written.try_emplace({static_cast<const void*>(o.shape.TShape().get()), static_cast<int>(o.shape.Orientation())});
        if (!isNew) continue;
        it->second.shape = &o.shape;
        todo.push_back(&it->second);
      }
    };
    for (const ComponentDefinition& d : document.definitions()) add(d.objects);
    add(document.objects());
    construction::sideBySide(todo.size(), [&](std::size_t i) {
      todo[i]->brep = geom::shapeToBRepString(*todo[i]->shape);
      todo[i]->volume = volumeOf(*todo[i]->shape);
    }, fileHands());
  }

  json reference(const TopoDS_Shape& shape) {
    if (!shape.Location().IsIdentity()) {
      return {{"brep", geom::shapeToBRepString(shape)}, {"volume", volumeOf(shape)}};
    }
    const auto key = std::make_pair(static_cast<const void*>(shape.TShape().get()),
                                    static_cast<int>(shape.Orientation()));
    auto it = index.find(key);
    if (it == index.end()) {
      it = index.emplace(key, entries.size()).first;
      if (const auto made = written.find(key); made != written.end()) {
        json entry = {{"volume", made->second.volume}};
        entry["brep"] = std::move(made->second.brep);
        entries.push_back(std::move(entry));
        written.erase(made);
      } else {
        entries.push_back({{"brep", geom::shapeToBRepString(shape)}, {"volume", volumeOf(shape)}});
      }
    }
    return {{"shape", it->second}, {"volume", entries[it->second]["volume"]}};
  }
};

// Lane perfprobe: the parts of reading the objects, under SBR_PROBE.
probe::Tally shapesRead("shapes read (BRep text)"), recipesRead("recipes read"), recipesChecked("recipes made to check the stored shapes");

struct ShapeReader {
  const json* entries = nullptr;
  std::vector<std::optional<Result<TopoDS_Shape>>> parsed;
  // Placements compare the same pair of shapes: once is enough.
  std::map<std::pair<const void*, const void*>, bool> same;

  bool sameAs(const TopoDS_Shape& regenerated, const TopoDS_Shape& stored) {
    if (regenerated.IsNull() || stored.IsNull()) return sameGeometry(regenerated, stored);
    const auto key = std::make_pair(static_cast<const void*>(regenerated.TShape().get()),
                                    static_cast<const void*>(stored.TShape().get()));
    const auto it = same.find(key);
    if (it != same.end()) return it->second;
    return same[key] = sameGeometry(regenerated, stored);
  }

  // Lane guispeed2: the shared shapes read on several threads before they are asked for (each text makes shapes of its own). One
  // that is not as it should be is left to `read`, which says so if anything uses it.
  void readAhead() {
    if (!entries || !entries->is_array()) return;
    parsed.resize(entries->size());
    construction::sideBySide(entries->size(), [&](std::size_t i) {
      const json& entry = (*entries)[i];
      if (!entry.is_object()) return;
      if (const auto text = entry.find("brep"); text != entry.end() && text->is_string()) parsed[i] = geom::shapeFromBRepString(text->get_ref<const std::string&>());
    }, fileHands());
  }

  Result<TopoDS_Shape> read(const json& geometry) {
    if (geometry.contains("brep")) return geom::shapeFromBRepString(geometry.at("brep").get<std::string>());
    const std::size_t i = geometry.at("shape").get<std::size_t>();
    if (!entries || i >= entries->size()) return Result<TopoDS_Shape>::failure("missing shared shape");
    if (parsed.size() < entries->size()) parsed.resize(entries->size());
    if (!parsed[i]) parsed[i] = geom::shapeFromBRepString((*entries)[i].at("brep").get<std::string>());
    return *parsed[i];
  }
};

json colorToJson(const Color& c) { return json::array({c.r, c.g, c.b}); }

double unitFrom(double v) { return std::clamp(v, 0.0, 1.0); }  // lane fuzz2: beyond it, the screen cannot show it

Color colorFrom(const json& c) {
  return Color{unitFrom(c.at(0).get<double>()), unitFrom(c.at(1).get<double>()), unitFrom(c.at(2).get<double>())};
}

// Lane worksafe1: the items this version reads, by where they are. An item another version added is told before a save loses
// it (the one that reads a new item puts it here, and raises kNativeFormatContents).
const std::map<std::string, std::set<std::string>>& knownItems() {
  static const std::map<std::string, std::set<std::string>> all = {
      {"",
       {"app", "atticStorages", "beamTimber", "camera", "columnJoints", "constructionOverrides", "definitions", "districtPlan",
        "drawingStyle", "elementTypes", "equipment", "exteriorWorks", "floorPostProducts", "format", "foundationGround",
        "frameJoints", "groundStress", "heightStudy", "hiddenTags", "images", "interiorMaterials", "jointProducts",
        "labelPlacements", "levels", "linearTolerance", "loadInputs", "materials", "memberCheck", "objects",
        "permitConfirmations", "plumbing", "projectOutline", "recipes", "savedSelections", "scenes", "sectionDisplay",
        "sections", "seismicInputs", "shapes", "sheetScales", "siteBoundary", "siteDrainage", "siteFences", "siteMarkers", "sillCheck",
        "siteNorth", "sitePassage", "structuralMaterials", "structuralSpecs", "sun", "units", "version", "vicinityMap", "wallLineInputs",
        "wallCalculation", "workGrid"}},
      {"object",
       {"attributes", "color", "faceMaterials", "follow", "geometry", "gridPin", "hiddenEdges", "id", "layer", "locked", "material",
        "name", "ownColor", "parent", "recipe", "transform", "visible"}},
      {"definition", {"id", "name", "objects"}},
      {"material", {"color", "id", "name", "opacity", "pbr", "texture"}},
      {"scene", {"camera", "name", "realistic"}},
      {"section", {"active", "drawing", "name", "normal", "origin", "visible"}},
      {"level", {"basement", "elevation", "ground_zone", "id", "name"}},
      {"site", {"ground", "otherRoads", "outline", "road", "source"}},
      {"siteRoad", {"edge", "frontageMm", "kind", "source", "surfaceZ", "widthMm"}},
      {"siteGround", {"datum", "datumZ", "outline", "placement", "samples", "source", "zones"}},
  };
  return all;
}

// Gathers what is not known, each name once with how many times.
class UnknownItems {
 public:
  void look(const char* kind, const char* said, const json& j) {
    if (!j.is_object()) return;
    const auto& known = knownItems().at(kind);
    for (const auto& item : j.items())
      if (!known.count(item.key())) ++found_[{said, item.key()}];
  }
  void each(const char* kind, const char* said, const json& parent, const char* key) {
    const auto it = parent.find(key);
    if (it != parent.end() && it->is_array())
      for (const json& one : *it) look(kind, said, one);
  }
  void tell(std::vector<std::string>& warnings) const {
    for (const auto& [what, count] : found_)
      warnings.push_back("この版では読めない項目「" + what.second + "」が" + what.first + "あります" + (count > 1 ? "（" + std::to_string(count) + " か所）" : std::string()) +
                         "。上書き保存すると消えます。アプリを新しくしてから開きます");
  }

 private:
  std::map<std::pair<std::string, std::string>, int> found_;
};

json objectToJson(const Object& o, const Color& shown, ShapeTable& shapes) {
  json j = {
      {"id", o.id},
      {"name", o.name},
      {"layer", o.layer},
      {"visible", o.visible},
      {"color", colorToJson(shown)},  // what older versions show
      {"transform", toJson(o.transform)},
      {"recipe", recipeToJson(o.recipe)},
  };
  if (!o.parent.empty()) j["parent"] = o.parent;
  if (!o.material.empty()) j["material"] = o.material;
  // Lane fuzz2: "color" is what shows (its material's); its own, when it has one, comes back with the material taken off.
  if (o.color != Color{} && o.color != shown) j["ownColor"] = colorToJson(o.color);
  if (o.locked) j["locked"] = true;
  if (!o.faceMaterials.empty()) {
    json faces = json::array();
    for (const FaceMaterial& fm : o.faceMaterials) {
      json f = {{"material", fm.material}};
      if (fm.plane) f["face"] = faceRefToJson(*fm.plane);
      if (fm.surface) f["surface"] = surfaceRefToJson(*fm.surface);
      faces.push_back(f);
    }
    j["faceMaterials"] = faces;
  }
  if (!o.hiddenEdges.empty()) {
    json edges = json::array();
    for (const EdgeMark& e : o.hiddenEdges) {
      json mark{{"point", toJson(e.point)}, {"direction", toJson(e.direction)}};
      if (e.soft) mark["soft"] = true;  // lane intersect
      edges.push_back(std::move(mark));
    }
    j["hiddenEdges"] = edges;
  }
  if (!o.attributes.empty()) j["attributes"] = o.attributes;
  if (o.follow) {
    j["follow"] = {{"host", o.follow->host}, {"offset", toJson(o.follow->offset)}};
    if (o.follow->rebase) j["follow"]["rebase"] = true;
  }
  if (o.gridPin) {
    j["gridPin"] = {{"grid", o.gridPin->grid},
                    {"start", {o.gridPin->startX, o.gridPin->startY}},
                    {"end", {o.gridPin->endX, o.gridPin->endY}}};
    if (!o.gridPin->startLevel.empty() || !o.gridPin->endLevel.empty()) {
      j["gridPin"]["levels"] = {o.gridPin->startLevel, o.gridPin->endLevel};
    }
  }
  if (!o.shape.IsNull()) j["geometry"] = shapes.reference(o.shape);
  return j;
}

// `shownColor` gives the colour each object shows (written for older
// versions, which only know colours).
json objectsToJson(const std::vector<Object>& objects, ShapeTable& shapes,
                   const std::function<Color(const Object&)>& shownColor) {
  json arr = json::array();
  for (const Object& o : objects) arr.push_back(objectToJson(o, shownColor(o), shapes));
  return arr;
}

// Parses an object and resolves its geometry: the recipe is regenerated and
// compared with the stored BRep; stored geometry wins on any doubt.
Object objectFrom(const json& j, const RegenContext& context, std::vector<std::string>* warnings,
                  ShapeReader& shapes, bool regenerate) {
  Object o;
  o.id = j.at("id").get<std::string>();
  o.parent = j.value("parent", std::string());
  o.name = j.value("name", std::string());
  o.layer = j.value("layer", std::string("Default"));
  o.visible = j.value("visible", true);
  if (j.contains("ownColor")) o.color = colorFrom(j.at("ownColor"));
  else if (j.contains("color")) o.color = colorFrom(j.at("color"));
  o.material = j.value("material", std::string());
  o.locked = j.value("locked", false);
  if (j.contains("faceMaterials")) {
    for (const json& f : j.at("faceMaterials")) {
      FaceMaterial fm;
      fm.material = f.at("material").get<std::string>();
      if (f.contains("face")) fm.plane = faceRefFrom(f.at("face"));
      if (f.contains("surface")) fm.surface = surfaceRefFrom(f.at("surface"));
      o.faceMaterials.push_back(std::move(fm));
    }
  }
  if (j.contains("hiddenEdges")) {
    for (const json& e : j.at("hiddenEdges"))
      o.hiddenEdges.push_back({pointFrom(e.at("point")), dirFrom(e.at("direction")), e.value("soft", false)});
  }
  if (j.contains("transform")) o.transform = trsfFrom(j.at("transform"));
  if (j.contains("attributes")) o.attributes = j.at("attributes").get<std::map<std::string, std::string>>();
  if (j.contains("follow")) {
    const json& f = j.at("follow");
    o.follow = Follow{f.at("host").get<std::string>(), trsfFrom(f.at("offset")), f.value("rebase", false)};
  }
  if (j.contains("gridPin")) {
    const json& p = j.at("gridPin");
    o.gridPin = GridPin{p.at("grid").get<std::string>(), p.at("start").at(0).get<std::string>(),
                        p.at("start").at(1).get<std::string>(), p.at("end").at(0).get<std::string>(),
                        p.at("end").at(1).get<std::string>()};
    if (p.contains("levels")) {
      o.gridPin->startLevel = p.at("levels").at(0).get<std::string>();
      o.gridPin->endLevel = p.at("levels").at(1).get<std::string>();
    }
  }
  {
    probe::Tally::Timed timed(recipesRead);
    o.recipe = recipeFrom(j.at("recipe"));
  }

  Result<TopoDS_Shape> stored = Result<TopoDS_Shape>::failure("no stored geometry");
  if (j.contains("geometry")) {
    probe::Tally::Timed timed(shapesRead);
    stored = shapes.read(j.at("geometry"));
  }
  if (!regenerate && stored) {
    o.shape = stored.value();
    return o;
  }
  std::optional<Result<TopoDS_Shape>> made;
  {
    probe::Tally::Timed timed(recipesChecked);
    made = doc::regenerate(o.recipe, context);
  }
  const Result<TopoDS_Shape>& regenerated = *made;

  auto warn = [&](const std::string& message) {
    if (warnings) warnings->push_back("'" + o.name + "': " + message);
  };
  if (regenerated && stored) {
    o.shape = stored.value();
    if (!shapes.sameAs(regenerated.value(), stored.value())) {
      warn("regenerated geometry differs from saved geometry; saved geometry kept");
    }
  } else if (stored) {
    o.shape = stored.value();
    warn("recipe could not be regenerated (" + regenerated.error() + "); saved geometry kept");
  } else if (regenerated) {
    o.shape = regenerated.value();
    if (!o.shape.IsNull()) {
      warn("saved geometry unreadable (" + stored.error() + "); regenerated from recipe");
    }
  } else {
    throw std::runtime_error("Object '" + o.name + "' has no usable geometry: " +
                             regenerated.error());
  }
  return o;
}

// Lane robust1: the first object whose parents come round to it (nullptr: none). Every walk up the parents, and down
// the children, would go on without end.
const Object* inItself(const std::vector<Object>& objects, const std::function<const Object*(const ObjectId&)>& find) {
  std::set<ObjectId> sound;
  for (const Object& o : objects) {
    std::set<ObjectId> way;
    for (const Object* at = &o; at && !sound.count(at->id); at = at->parent.empty() ? nullptr : find(at->parent))
      if (!way.insert(at->id).second) return &o;
    sound.insert(way.begin(), way.end());
  }
  return nullptr;
}

// The name of a component placed in itself, directly or through others.
std::optional<std::string> definitionInItself(const Document& document) {
  std::map<std::string, std::vector<std::string>> uses;
  for (const ComponentDefinition& d : document.definitions())
    for (const Object& o : d.objects)
      if (const auto* c = std::get_if<ComponentInstance>(&o.recipe.base)) uses[d.id].push_back(c->definitionId);
  std::set<std::string> done;
  for (const auto& start : uses) {
    // Depth first without recursion: `way` is the path from the start, each with the next of its uses to follow.
    std::vector<std::pair<std::string, std::size_t>> way{{start.first, 0}};
    std::set<std::string> on{start.first};
    while (!way.empty()) {
      const std::string id = way.back().first;
      const auto it = uses.find(id);
      if (it == uses.end() || way.back().second >= it->second.size()) {
        done.insert(id);
        on.erase(id);
        way.pop_back();
        continue;
      }
      const std::string next = it->second[way.back().second++];
      if (on.count(next)) {
        const ComponentDefinition* d = document.findDefinition(next);
        return d ? d->name : next;
      }
      if (done.count(next)) continue;
      on.insert(next);
      way.emplace_back(next, 0);
    }
  }
  return std::nullopt;
}

// Brackets in brackets of a project file: a part joined to a joined part ... writes about five levels each.
constexpr std::size_t kMostFileNesting = 2000;

}  // namespace

std::string objectStateJson(const Object& object) {
  Object copy = object;
  copy.shape.Nullify();
  if (auto* group = std::get_if<GroupNode>(&copy.recipe.base)) group->constructionFrame.clear();
  ShapeTable shapes;
  return objectToJson(copy, copy.color, shapes).dump(-1, ' ', false, json::error_handler_t::replace);
}

std::string nativeFormatItems() {
  std::string out;
  for (const auto& [kind, names] : knownItems())
    for (const auto& name : names) out += (kind.empty() ? name : kind + "." + name) + "\n";
  return out;
}

FilesAlone::FilesAlone() { ++filesAlone; }
FilesAlone::~FilesAlone() { --filesAlone; }

std::string serializeDocument(const Document& document) {
  RecipeWriter recipes;
  struct Scope {
    explicit Scope(RecipeWriter* w) { recipeWriter = w; }
    ~Scope() { recipeWriter = nullptr; }
  } scope(&recipes);
  for (const ComponentDefinition& d : document.definitions()) {
    for (const Object& o : d.objects) (void)recipeToJson(o.recipe);
  }
  for (const Object& o : document.objects()) (void)recipeToJson(o.recipe);
  recipes.counting = false;
  ShapeTable shapes;
  shapes.writeAhead(document);
  json definitions = json::array();
  for (const ComponentDefinition& d : document.definitions()) {
    definitions.push_back({{"id", d.id},
                           {"name", d.name},
                           {"objects", objectsToJson(d.objects, shapes, [&](const Object& o) {
                              return document.materialColor(o.material, o.color);
                            })}});
  }
  json objects =
      objectsToJson(document.objects(), shapes, [&](const Object& o) { return document.displayColor(o); });
  // Embedded images that something still shows (by content hash), so
  // the file carries them wherever it is copied.
  std::set<std::string> used;
  auto collect = [&](const Object& o) {
    if (const auto* u = std::get_if<ImageUnderlay>(&o.recipe.base)) used.insert(u->image);
  };
  for (const Object& o : document.objects()) collect(o);
  for (const ComponentDefinition& d : document.definitions()) {
    for (const Object& o : d.objects) collect(o);
  }
  for (const Material& m : document.materials()) {
    if (m.texture) used.insert(m.texture->image);
  }
  json images = json::object();
  for (const std::string& hash : used) {
    if (const Document::Image* image = document.findImage(hash)) {
      images[hash] = {{"name", image->name}, {"data", codec::base64Encode(image->bytes)}};
    }
  }
  json materials = json::array();
  for (const Material& m : document.materials()) {
    json j = {{"id", m.id}, {"name", m.name}, {"color", colorToJson(m.color)}};
    if (m.opacity != 1.0) j["opacity"] = m.opacity;
    if (m.texture) {
      j["texture"] = {{"image", m.texture->image},
                      {"width", m.texture->width},
                      {"height", m.texture->height},
                      {"colorize", m.texture->colorize}};
    }
    j["pbr"] = {{"metallic", m.metallic}, {"roughness", m.roughness}, {"reflectance", m.reflectance}};
    materials.push_back(j);
  }
  const DocumentSettings& s = document.settings();
  json scenes = json::array();
  for (const Scene& scene : s.scenes) {
    json entry = {{"name", scene.name}, {"camera", cameraToJson(scene.camera)}};
    if (scene.realistic) entry["realistic"] = *scene.realistic;
    scenes.push_back(entry);
  }
  json sections = json::array();
  for (const SectionPlane& p : s.sections) {
    sections.push_back({{"name", p.name}, {"origin", p.origin}, {"normal", p.normal}, {"active", p.active}, {"visible", p.visible}});
    if (p.drawing) sections.back()["drawing"] = true;  // lane hdraw (written only when set: older files stay as they are)
  }
  json levelsJson = json::array();
  for (const FloorLevel& l : s.levels) {
    json level = {{"id", l.id}, {"name", l.name}, {"elevation", l.elevation}};
    if (!l.basement.empty()) level["basement"] = l.basement;        // A4-4
    if (!l.groundZone.empty()) level["ground_zone"] = l.groundZone;  // A4-4
    levelsJson.push_back(std::move(level));
  }
  json root = {
      {"format", kNativeFormatMagic},
      {"app", {{"version", SBR_VERSION}, {"contents", kNativeFormatContents}}},
      // Files without shared recipes stay readable by the version before.
      {"version", recipes.entries.empty() ? 3 : kNativeFormatVersion},
      {"units", s.units},
      {"linearTolerance", s.linearTolerance},
      {"camera", cameraToJson(s.camera)},
      {"scenes", scenes},
      {"sections", sections},
      {"sectionDisplay",
       {{"planes", s.sectionDisplay.planes},
        {"cuts", s.sectionDisplay.cuts},
        {"fill", s.sectionDisplay.fill}}},
      {"hiddenTags", s.hiddenTags},
      {"levels", levelsJson},
      {"constructionOverrides", s.constructionOverrides},
      {"wallCalculation", s.wallCalculation},
      {"elementTypes", s.elementTypes},
      {"permitConfirmations", s.permitConfirmations},
      {"projectOutline", s.projectOutline},
      {"equipment", s.equipment},  // docs/224
      {"structuralMaterials", s.structuralMaterials},  // docs/291
      {"interiorMaterials", s.interiorMaterials},  // docs/292
      {"foundationGround", s.foundationGround},  // docs/308
      {"structuralSpecs", s.structuralSpecs},  // docs/311
      {"heightStudy", s.heightStudy},  // docs/318
      {"vicinityMap", s.vicinityMap},  // docs/233
      {"labelPlacements", s.labelPlacements},  // docs/365
      {"siteDrainage", s.siteDrainage},  // docs/369
      {"jointProducts", s.jointProducts},  // docs/382
      {"floorPostProducts", s.floorPostProducts},  // docs/lanes/permit-gaps.md
      {"loadInputs", s.loadInputs},  // docs/lanes/loads.md
      {"beamTimber", s.beamTimber},  // docs/lanes/beamcheck.md
      {"wallLineInputs", s.wallLineInputs},  // docs/lanes/structurecalc.md
      {"seismicInputs", s.seismicInputs},  // docs/lanes/seismic1.md
      {"atticStorages", s.atticStorages},  // docs/lanes/rebarloft.md
      {"sun",
       {{"month", s.sun.month},
        {"day", s.sun.day},
        {"hour", s.sun.hour},
        {"latitude", s.sun.latitude},
        {"longitude", s.sun.longitude},
        {"timeZone", s.sun.timeZone},
        {"northAngle", s.sun.northAngle}}},
      {"shapes", shapes.entries},
      {"recipes", recipes.entries},
      {"materials", materials},
      {"images", images},
      {"definitions", definitions},
      {"objects", objects},
  };
  // A6-2 (docs/lanes/drawsmall.md): the drawings' pens, only when the person set some (other files stay as they were).
  if (s.drawingStyle != "{}") root["drawingStyle"] = s.drawingStyle;
  if (s.workGrid != "{}") root["workGrid"] = s.workGrid;  // C9-1 (docs/lanes/ux4.md)
  if (s.siteFences != "{}") root["siteFences"] = s.siteFences;  // docs/lanes/fence.md (other files stay as they were)
  if (s.exteriorWorks != "{}") root["exteriorWorks"] = s.exteriorWorks;  // lane exterior1 (other files stay as they were)
  if (s.siteMarkers != "{}") root["siteMarkers"] = s.siteMarkers;  // lane refcompare2
  if (s.sitePassage != "{}") root["sitePassage"] = s.sitePassage;  // lane refcompare1 (other files stay as they were)
  if (s.sheetScales != "{}") root["sheetScales"] = s.sheetScales;  // lane hfinish (other files stay as they were)
  if (s.districtPlan != "{}") root["districtPlan"] = s.districtPlan;  // lane district (other files stay as they were)
  if (s.frameJoints != "{}") root["frameJoints"] = s.frameJoints;  // lane frame238 (other files stay as they were)
  if (s.savedSelections != "{}") root["savedSelections"] = s.savedSelections;
  if (s.columnJoints != "{}") root["columnJoints"] = s.columnJoints;  // lane fix2 (likewise)
  if (s.memberCheck != "{}") root["memberCheck"] = s.memberCheck;  // lane member1 (likewise)
  if (s.groundStress != "{}") root["groundStress"] = s.groundStress;  // lane ground2 (likewise)
  if (s.sillCheck != "{}") root["sillCheck"] = s.sillCheck;  // lane sill1 (likewise)
  if (s.plumbing != "{}") root["plumbing"] = s.plumbing;  // lane mep1 (likewise)  // lane smalltools (likewise)
  if (s.siteNorth) {
    root["siteNorth"] = {{"angle", s.siteNorth->angle}, {"source", s.siteNorth->source},
                         {"checkedOn", s.siteNorth->checkedOn}};
  }
  if (s.siteBoundary) {
    root["siteBoundary"] = {{"outline", s.siteBoundary->outline}, {"source", s.siteBoundary->source}};
    if (const auto& road = s.siteBoundary->road)
      root["siteBoundary"]["road"] = {{"edge", road->localEdge}, {"kind", road->kind},
                                      {"source", road->source}, {"widthMm", road->widthMm},
                                      {"frontageMm", road->frontageMm}};
    if (const auto& road = s.siteBoundary->road; road && road->surfaceZ)  // lane auditfix1: written only when entered
      root["siteBoundary"]["road"]["surfaceZ"] = *road->surfaceZ;
    // docs/369: the other roads of a corner site (written only when there are some: other files stay as they were).
    for (const auto& road : s.siteBoundary->otherRoads) {
      root["siteBoundary"]["otherRoads"].push_back({{"edge", road.localEdge}, {"kind", road.kind}, {"source", road.source},
                                                    {"widthMm", road.widthMm}, {"frontageMm", road.frontageMm}});
      if (road.surfaceZ) root["siteBoundary"]["otherRoads"].back()["surfaceZ"] = *road.surfaceZ;
    }
    if (const auto& ground = s.siteBoundary->ground) {
      root["siteBoundary"]["ground"] = {{"outline", ground->outline}, {"datum", ground->datum},
                                        {"source", ground->source}, {"samples", ground->samples}};
      if (ground->datumZ) root["siteBoundary"]["ground"]["datumZ"] = *ground->datumZ;  // docs/293
      for (const auto& zone : ground->zones)  // A4-1
        root["siteBoundary"]["ground"]["zones"].push_back({{"name", zone.name}, {"spans", zone.spans}});
      if (const auto& placement = ground->placement)
        root["siteBoundary"]["ground"]["placement"] = {
            {"building", placement->building}, {"worldTransform", placement->worldTransform}};
    }
  }
  // Broken UTF-8 in some name (from another program's file) is written as U+FFFD: the work is saved all the same.
  return root.dump(1, ' ', false, json::error_handler_t::replace);
}

Status deserializeDocument(const std::string& text, Document& document,
                           std::vector<std::string>* warnings, bool regenerate) {
  try {
    probe::Laps laps("deserializeDocument");
    if (text.find_first_not_of(" \t\r\n") == std::string::npos) return Status::failure("Corrupt project file: ファイルの中身が空です");
    if (!jsonNestingWithin(text, kMostFileNesting)) return Status::failure("Corrupt project file: nested too deep");
    const json root = json::parse(text, nullptr, false);
    if (root.is_discarded()) return Status::failure("Corrupt project file: 途中で切れているか、壊れています");
    if (!root.is_object()) return Status::failure("Not a SketchBRep file");
    laps("json parsed");
    if (root.value("format", std::string()) != kNativeFormatMagic) {
      return Status::failure("Not a SketchBRep file");
    }
    const int version = intOr(root, "version", 0);
    if (version > kNativeFormatVersion)
      return Status::failure("新しい版の SketchBRep で保存したファイルです（形式 " + std::to_string(version) + "）。アプリを新しくしてから開きます");
    if (version < 1 || version > kNativeFormatVersion) {
      return Status::failure("Unsupported file version " + std::to_string(version));
    }

    // Lane fuzz2: what a newer build added (the version does not move for each setting) would go at the next save: said.
    // Lane worksafe1: in the objects, the levels and the site too; and a newer version's file as such.
    std::string newer;
    if (const auto app = root.find("app"); app != root.end() && app->is_object()) {
      const int contents = intOr(*app, "contents", 0);
      const auto version = app->find("version");
      if (contents > kNativeFormatContents) newer = (version != app->end() && version->is_string() ? version->get<std::string>() : std::string("?")) + "・" + std::to_string(contents);
    }
    if (warnings) {
      if (!newer.empty())
        warnings->push_back("新しい版の SketchBRep（" + newer + "）で保存したファイルです（この版は " SBR_VERSION "・" + std::to_string(kNativeFormatContents) +
                            "）。この版で上書き保存すると、この版の知らない項目が消えます。別の名前で保存するか、アプリを新しくします");
      UnknownItems unknown;
      unknown.look("", "", root);
      unknown.each("object", "物の中に", root, "objects");
      unknown.each("definition", "部品の中に", root, "definitions");
      if (const auto parts = root.find("definitions"); parts != root.end() && parts->is_array())
        for (const json& d : *parts)
          if (d.is_object()) unknown.each("object", "部品の物の中に", d, "objects");
      unknown.each("material", "材料の中に", root, "materials");
      unknown.each("scene", "シーンの中に", root, "scenes");
      unknown.each("section", "断面の中に", root, "sections");
      unknown.each("level", "レベルの中に", root, "levels");
      if (const auto site = root.find("siteBoundary"); site != root.end() && site->is_object()) {
        unknown.look("site", "敷地の中に", *site);
        if (site->contains("road")) unknown.look("siteRoad", "敷地の道路の中に", site->at("road"));
        unknown.each("siteRoad", "敷地の道路の中に", *site, "otherRoads");
        if (site->contains("ground")) unknown.look("siteGround", "敷地の地盤の中に", site->at("ground"));
      }
      unknown.tell(*warnings);
    }

    Document loaded;
    DocumentSettings& s = loaded.settings();
    s.units = root.value("units", std::string("mm"));
    if (s.units != "mm") return Status::failure("Unsupported units: " + s.units);
    s.linearTolerance = root.value("linearTolerance", tolerance::kLinear);
    if (root.contains("camera")) s.camera = cameraFrom(root.at("camera"));
    if (root.contains("sectionDisplay")) {
      const auto& display = root.at("sectionDisplay");
      s.sectionDisplay.planes = display.value("planes", true);
      s.sectionDisplay.cuts = display.value("cuts", true);
      s.sectionDisplay.fill = display.value("fill", true);
    }
    if (root.contains("sections")) {
      for (const json& p : root.at("sections")) {
        SectionPlane plane;
        plane.name = p.value("name", std::string());
        plane.origin = p.at("origin").get<std::array<double, 3>>();
        plane.normal = p.at("normal").get<std::array<double, 3>>();
        plane.active = p.value("active", true);
        plane.visible = p.value("visible", true);
        plane.drawing = p.value("drawing", false);  // lane hdraw
        if (std::hypot(plane.normal[0], plane.normal[1], plane.normal[2]) < 1e-9) {  // lane fuzz2
          if (warnings) warnings->push_back("断面「" + plane.name + "」は向きが無いので外しました");
          continue;
        }
        s.sections.push_back(plane);
      }
    }
    if (root.contains("hiddenTags")) s.hiddenTags = root.at("hiddenTags").get<std::set<std::string>>();
    if (root.contains("levels")) {
      for (const json& l : root.at("levels")) {
        s.levels.push_back({l.at("id").get<std::string>(), l.value("name", std::string()), l.at("elevation").get<double>(),
                            l.value("basement", std::string()), l.value("ground_zone", std::string())});
      }
    }
    if (root.contains("sun")) {
      const json& j = root.at("sun");
      geom::SunSettings sun;
      sun.month = intOr(j, "month", sun.month);
      sun.day = intOr(j, "day", sun.day);
      sun.hour = j.value("hour", sun.hour);
      sun.latitude = j.value("latitude", sun.latitude);
      sun.longitude = j.value("longitude", sun.longitude);
      sun.timeZone = j.value("timeZone", sun.timeZone);
      sun.northAngle = j.value("northAngle", sun.northAngle);
      if (*geom::sunSettingsError(sun)) throw std::runtime_error(std::string("sun: ") + geom::sunSettingsError(sun));
      s.sun = sun;
    }
    if (root.contains("siteNorth")) {
      const json& j = root.at("siteNorth");
      SiteNorth north{j.at("angle").get<double>(), j.at("source").get<std::string>(),
                      j.at("checkedOn").get<std::string>()};
      if (!std::isfinite(north.angle) || north.source.empty() || north.checkedOn.empty())
        throw std::runtime_error("Invalid site north");
      north.angle = std::remainder(north.angle, 360.0);
      s.sun.northAngle = north.angle;
      s.siteNorth = std::move(north);
    }
    if (root.contains("wallCalculation")) {
      const auto value = root.at("wallCalculation").get<std::string>();
      s.wallCalculation = value == "{}" ? value : construction::normalizeWallInputs(value);
    }
    if (root.contains("siteBoundary")) {
      const json& j = root.at("siteBoundary");
      SiteBoundary boundary{j.at("outline").get<ObjectId>(), j.at("source").get<std::string>()};
      if (boundary.outline.empty() || boundary.source.empty()) throw std::runtime_error("Invalid site boundary");
      if (j.contains("otherRoads")) {  // docs/369
        for (const auto& r : j.at("otherRoads")) {
          SiteRoad road;
          road.localEdge = r.at("edge").get<decltype(road.localEdge)>();
          road.kind = r.value("kind", std::string());
          road.source = r.at("source").get<std::string>();
          road.widthMm = r.value("widthMm", 0.0);
          road.frontageMm = r.value("frontageMm", 0.0);
          if (r.contains("surfaceZ")) road.surfaceZ = r.at("surfaceZ").get<double>();
          for (const auto& p : road.localEdge)
            for (double x : p)
              if (!std::isfinite(x)) throw std::runtime_error("Invalid site road edge");
          if (road.source.empty() || (road.surfaceZ && !std::isfinite(*road.surfaceZ)) || !std::isfinite(road.widthMm) || !std::isfinite(road.frontageMm) ||
              road.widthMm < 0 || road.frontageMm < 0) throw std::runtime_error("Invalid site road data");
          boundary.otherRoads.push_back(std::move(road));
        }
      }
      if (j.contains("road")) {
        const auto& r = j.at("road");
        SiteRoad road;
        road.localEdge = r.at("edge").get<decltype(road.localEdge)>();
        road.kind = r.value("kind", std::string());
        road.source = r.at("source").get<std::string>();
        road.widthMm = r.value("widthMm", 0.0);
        road.frontageMm = r.value("frontageMm", 0.0);
        if (r.contains("surfaceZ")) road.surfaceZ = r.at("surfaceZ").get<double>();
        for (const auto& p : road.localEdge)
          for (double x : p)
            if (!std::isfinite(x)) throw std::runtime_error("Invalid site road edge");
        if (road.source.empty() || (road.surfaceZ && !std::isfinite(*road.surfaceZ)) || !std::isfinite(road.widthMm) || !std::isfinite(road.frontageMm) ||
            road.widthMm < 0 || road.frontageMm < 0) throw std::runtime_error("Invalid site road data");
        boundary.road = std::move(road);
      }
      if (j.contains("ground")) {
        const auto& g = j.at("ground");
        SiteGround ground{g.at("outline").get<ObjectId>(), g.at("datum").get<std::string>(),
                          g.at("source").get<std::string>(), {}};
        if (g.contains("datumZ")) {  // docs/293
          const double z = g.at("datumZ").get<double>();
          if (!std::isfinite(z)) throw std::runtime_error("Invalid site ground datum height");
          ground.datumZ = z;
        }
        for (const auto& row : g.at("samples")) {
          if (!row.is_array() || row.size() != 3) throw std::runtime_error("Invalid site ground sample");
          const auto sample = row.get<std::array<double, 3>>();
          for (double value : sample)
            if (!std::isfinite(value)) throw std::runtime_error("Invalid site ground sample");
          ground.samples.push_back(sample);
        }
        if (ground.outline.empty() || ground.outline == boundary.outline || ground.datum.empty() ||
            ground.source.empty() || ground.samples.size() < 3) throw std::runtime_error("Invalid site ground data");
        if (g.contains("zones")) {  // A4-1: checked against the perimeter when the ground level is worked out
          for (const auto& z : g.at("zones")) {
            SiteGroundZone zone{z.at("name").get<std::string>(), {}};
            for (const auto& span : z.at("spans")) {
              if (!span.is_array() || span.size() != 4) throw std::runtime_error("Invalid site ground zone");
              const auto values = span.get<std::array<double, 4>>();
              for (double value : values)
                if (!std::isfinite(value)) throw std::runtime_error("Invalid site ground zone");
              zone.spans.push_back(values);
            }
            ground.zones.push_back(std::move(zone));
          }
        }
        if (g.contains("placement")) {
          const auto& p = g.at("placement");
          SiteGroundPlacement placement{p.at("building").get<ObjectId>()};
          const auto& matrix = p.at("worldTransform");
          if (placement.building.empty() || !matrix.is_array() || matrix.size() != placement.worldTransform.size())
            throw std::runtime_error("Invalid site ground placement");
          placement.worldTransform = matrix.get<decltype(placement.worldTransform)>();
          for (double value : placement.worldTransform)
            if (!std::isfinite(value)) throw std::runtime_error("Invalid site ground placement");
          ground.placement = std::move(placement);
        }
        boundary.ground = std::move(ground);
      }
      s.siteBoundary = std::move(boundary);
    }
    if (root.contains("elementTypes")) {
      const auto value = root.at("elementTypes").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("elementTypes: not an object");
      s.elementTypes = value;
    }
    if (root.contains("permitConfirmations")) {  // docs/212
      const auto value = root.at("permitConfirmations").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("permitConfirmations: not an object");
      s.permitConfirmations = value;
    }
    if (root.contains("projectOutline")) {  // docs/214
      const auto value = root.at("projectOutline").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("projectOutline: not an object");
      s.projectOutline = value;
    }
    if (root.contains("heightStudy")) {  // docs/318
      const auto value = root.at("heightStudy").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("heightStudy: not an object");
      s.heightStudy = value;
    }
    if (root.contains("structuralSpecs")) {  // docs/311
      const auto value = root.at("structuralSpecs").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("structuralSpecs: not an object");
      s.structuralSpecs = value;
    }
    if (root.contains("foundationGround")) {  // docs/308
      const auto value = root.at("foundationGround").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("foundationGround: not an object");
      s.foundationGround = value;
    }
    if (root.contains("interiorMaterials")) {  // docs/292
      const auto value = root.at("interiorMaterials").get<std::string>();
      if (!json::parse(value, nullptr, false).is_array()) throw std::runtime_error("interiorMaterials: not an array");
      s.interiorMaterials = value;
    }
    if (root.contains("drawingStyle")) {  // A6-2 (docs/lanes/drawsmall.md)
      const auto value = root.at("drawingStyle").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("drawingStyle: not an object");
      s.drawingStyle = value;
    }
    if (root.contains("workGrid")) {  // C9-1 (docs/lanes/ux4.md)
      const auto value = root.at("workGrid").get<std::string>();
      parseWorkGrid(value);  // throws on a value out of range
      s.workGrid = value;
    }
    if (root.contains("frameJoints")) {  // lane frame238
      const auto value = root.at("frameJoints").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("frameJoints: not an object");
      s.frameJoints = value;
    }
    if (root.contains("savedSelections")) {  // lane smalltools
      const auto value = root.at("savedSelections").get<std::string>();
      if (!savedSelectionsTextValid(value)) throw std::runtime_error("savedSelections: not a list of selections");
      s.savedSelections = value;
    }
    if (root.contains("groundStress")) {  // lane ground2
      const auto value = root.at("groundStress").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("groundStress: not an object");
      s.groundStress = value;
    }
    if (root.contains("columnJoints")) {  // lane fix2
      const auto value = root.at("columnJoints").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("columnJoints: not an object");
      s.columnJoints = value;
    }
    if (root.contains("memberCheck")) {  // lane member1
      const auto value = root.at("memberCheck").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("memberCheck: not an object");
      s.memberCheck = value;
    }
    if (root.contains("sillCheck")) {  // lane sill1
      const auto value = root.at("sillCheck").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("sillCheck: not an object");
      s.sillCheck = value;
    }
    if (root.contains("plumbing")) {  // lane mep1
      const auto value = root.at("plumbing").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("plumbing: not an object");
      s.plumbing = value;
    }
    if (root.contains("districtPlan")) {  // lane district
      const auto value = root.at("districtPlan").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("districtPlan: not an object");
      s.districtPlan = value;
    }
    if (root.contains("sheetScales")) {  // lane hfinish
      const auto value = root.at("sheetScales").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("sheetScales: not an object");
      s.sheetScales = value;
    }
    if (root.contains("atticStorages")) {  // docs/lanes/rebarloft.md
      const auto value = root.at("atticStorages").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("atticStorages: not an object");
      s.atticStorages = value;
    }
    if (root.contains("wallLineInputs")) {  // docs/lanes/structurecalc.md
      const auto value = root.at("wallLineInputs").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("wallLineInputs: not an object");
      s.wallLineInputs = value;
    }
    if (root.contains("beamTimber")) {  // docs/lanes/beamcheck.md
      const auto value = root.at("beamTimber").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("beamTimber: not an object");
      s.beamTimber = value;
    }
    if (root.contains("seismicInputs")) {  // docs/lanes/seismic1.md
      const auto value = root.at("seismicInputs").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("seismicInputs: not an object");
      s.seismicInputs = value;
    }
    if (root.contains("loadInputs")) {  // docs/lanes/loads.md
      const auto value = root.at("loadInputs").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("loadInputs: not an object");
      s.loadInputs = value;
    }
    if (root.contains("floorPostProducts")) {  // docs/lanes/permit-gaps.md
      const auto value = root.at("floorPostProducts").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("floorPostProducts: not an object");
      s.floorPostProducts = value;
    }
    if (root.contains("jointProducts")) {  // docs/382
      const auto value = root.at("jointProducts").get<std::string>();
      if (!json::parse(value, nullptr, false).is_array()) throw std::runtime_error("jointProducts: not an array");
      s.jointProducts = value;
    }
    if (root.contains("structuralMaterials")) {  // docs/291
      const auto value = root.at("structuralMaterials").get<std::string>();
      if (!json::parse(value, nullptr, false).is_array()) throw std::runtime_error("structuralMaterials: not an array");
      s.structuralMaterials = value;
    }
    if (root.contains("equipment")) {  // docs/224
      const auto value = root.at("equipment").get<std::string>();
      if (!json::parse(value, nullptr, false).is_array()) throw std::runtime_error("equipment: not an array");
      s.equipment = value;
    }
    if (root.contains("siteFences")) {  // docs/lanes/fence.md
      const auto value = root.at("siteFences").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("siteFences: not an object");
      s.siteFences = value;
    }
    if (root.contains("exteriorWorks")) {  // lane exterior1
      const auto value = root.at("exteriorWorks").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("exteriorWorks: not an object");
      s.exteriorWorks = value;
    }
    if (root.contains("siteMarkers")) {  // lane refcompare2
      const auto value = root.at("siteMarkers").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("siteMarkers: not an object");
      s.siteMarkers = value;
    }
    if (root.contains("sitePassage")) {  // lane refcompare1
      const auto value = root.at("sitePassage").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("sitePassage: not an object");
      s.sitePassage = value;
    }
    if (root.contains("siteDrainage")) {  // docs/369
      const auto value = root.at("siteDrainage").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("siteDrainage: not an object");
      s.siteDrainage = value;
    }
    if (root.contains("labelPlacements")) {  // docs/365
      const auto value = root.at("labelPlacements").get<std::string>();
      const auto parsed = json::parse(value, nullptr, false);
      if (!parsed.is_object()) throw std::runtime_error("labelPlacements: not an object");
      // Lane f6: [dx, dy], or an object (the place "o" and the line breaks, the leader, the order).
      for (const auto& [key, at] : parsed.items()) {
        const auto pair = [](const json& v) { return v.is_array() && v.size() == 2 && v[0].is_number() && v[1].is_number(); };
        if (!(pair(at) || (at.is_object() && (!at.contains("o") || pair(at.at("o"))))))
          throw std::runtime_error("labelPlacements: " + key + " is not [dx, dy]");
      }
      s.labelPlacements = value;
    }
    if (root.contains("vicinityMap")) {  // docs/233
      const auto value = root.at("vicinityMap").get<std::string>();
      if (!json::parse(value, nullptr, false).is_object()) throw std::runtime_error("vicinityMap: not an object");
      s.vicinityMap = value;
    }
    if (root.contains("constructionOverrides")) {
      s.constructionOverrides = root.at("constructionOverrides").get<std::map<std::string, std::string>>();
      for (const auto& [system, patch] : s.constructionOverrides) construction::validateOverrides(system, patch);
    }
    if (root.contains("scenes")) {
      for (const json& scene : root.at("scenes")) {
        Scene read{scene.value("name", std::string()), cameraFrom(scene.at("camera")), std::nullopt};
        if (scene.contains("realistic")) read.realistic = scene.at("realistic").get<bool>();
        s.scenes.push_back(read);
      }
    }

    laps("settings");
    ShapeReader shapes;
    if (root.contains("shapes")) shapes.entries = &root.at("shapes");
    shapes.readAhead();
    RecipeReader recipes;
    if (root.contains("recipes")) recipes.entries = &root.at("recipes");
    struct Scope {
      explicit Scope(RecipeReader* r) { recipeReader = r; }
      ~Scope() { recipeReader = nullptr; }
    } scope(&recipes);
    // Definitions first: instances regenerate from their shapes.
    if (root.contains("definitions")) {
      for (const json& d : root.at("definitions")) {
        ComponentDefinition definition;
        definition.id = d.at("id").get<std::string>();
        definition.name = d.value("name", std::string());
        for (const json& o : d.at("objects")) {
          definition.objects.push_back(objectFrom(o, loaded.regenContext(), warnings, shapes, regenerate));
        }
        auto shape = buildDefinitionShape(definition);
        if (!shape) return Status::failure("Component '" + definition.name + "': " + shape.error());
        definition.shape = shape.value();
        if (loaded.findDefinition(definition.id)) return Status::failure("Corrupt project file: component '" + definition.name + "' is there twice");
        loaded.putDefinition(definition);
      }
      if (const auto loop = definitionInItself(loaded)) return Status::failure("Corrupt project file: component '" + *loop + "' is placed in itself");
    }
    laps("definitions");
    for (const json& j : root.at("objects")) {
      loaded.insert(objectFrom(j, loaded.regenContext(), warnings, shapes, regenerate));
    }
    laps("objects");
    shapesRead.flush();
    recipesRead.flush();
    recipesChecked.flush();
    {
      // Lane robust1: two objects of one id hide each other (edits, undo and the next save would lose one).
      std::set<ObjectId> ids;
      for (const Object& o : loaded.objects())
        if (o.id.empty() || !ids.insert(o.id).second) return Status::failure("Corrupt project file: object '" + o.name + "' has no id of its own");
    }
    for (const Object& o : loaded.objects()) {
      if (!o.parent.empty() && !loaded.find(o.parent)) {
        return Status::failure("Object '" + o.name + "' refers to a missing parent");
      }
    }
    if (const Object* o = inItself(loaded.objects(), [&](const ObjectId& id) { return loaded.find(id); }))
      return Status::failure("Corrupt project file: object '" + o->name + "' is in a group that is in it");

    // Materials. Files from before materials only have colours: each colour
    // other than the default becomes the material made from it (same
    // colour, same material), assigned to the object.
    std::vector<Material> library;
    if (root.contains("materials")) {
      for (const json& m : root.at("materials")) {
        Material mat;
        mat.id = m.at("id").get<std::string>();
        mat.name = m.value("name", std::string());
        mat.color = colorFrom(m.at("color"));
        mat.opacity = unitFrom(m.value("opacity", 1.0));
        if (m.contains("texture")) {
          const json& t = m.at("texture");
          mat.texture = MaterialTexture{t.at("image").get<std::string>(), t.value("width", 1000.0),
                                        t.value("height", 1000.0), t.value("colorize", false)};
        }
        if (m.contains("pbr")) {
          const json& p = m.at("pbr");
          mat.metallic = unitFrom(p.value("metallic", 0.0));
          mat.roughness = unitFrom(p.value("roughness", 0.5));
          mat.reflectance = unitFrom(p.value("reflectance", 0.5));
        }
        library.push_back(mat);
      }
      // Lane fuzz2: "color" of a painted object is its material's, not its own.
      std::map<std::string, Color> painted;
      for (const Material& mat : library) painted[mat.id] = mat.color;
      const auto notItsOwn = [&](Object& o, const std::string& material) {
        const auto at = painted.find(material);
        if (at == painted.end() || o.color == Color{} || o.color != at->second) return false;
        o.color = Color{};
        return true;
      };
      std::vector<ComponentDefinition> definitions = loaded.definitions();
      for (ComponentDefinition& d : definitions) {
        bool any = false;
        for (Object& o : d.objects) any = notItsOwn(o, o.material) || any;
        if (any) loaded.putDefinition(d);
      }
      const std::vector<Object> read = loaded.objects();
      for (Object o : read)
        if (notItsOwn(o, loaded.inheritedMaterial(o))) loaded.replace(o);
    } else {
      std::set<std::string> known;
      auto adopt = [&](Object& o) {
        if (o.color == Color{} || o.isContainer()) return;
        const Material m = colorMaterial(o.color);
        o.material = m.id;
        if (known.insert(m.id).second) library.push_back(m);
      };
      std::vector<ComponentDefinition> definitions = loaded.definitions();
      for (ComponentDefinition& d : definitions) {
        for (Object& o : d.objects) adopt(o);
        loaded.putDefinition(d);
      }
      std::vector<Object> objects = loaded.objects();
      for (Object& o : objects) {
        adopt(o);
        loaded.replace(o);
      }
    }

    std::vector<std::pair<std::string, Document::Image>> images;
    if (root.contains("images")) {
      for (auto it = root.at("images").begin(); it != root.at("images").end(); ++it) {
        Document::Image image{it.value().value("name", std::string()),
                              codec::base64Decode(it.value().at("data").get<std::string>())};
        if (codec::sha256Hex(image.bytes) != it.key()) {
          if (warnings) warnings->push_back("embedded image '" + image.name + "' is damaged");
          continue;
        }
        images.emplace_back(it.key(), std::move(image));
      }
    }

    // A texture whose picture did not come through: the material keeps its colour.
    for (Material& m : library) {
      if (!m.texture) continue;
      const bool present = std::any_of(images.begin(), images.end(), [&](const auto& i) { return i.first == m.texture->image; });
      if (!present) {
        if (warnings) warnings->push_back("material '" + m.name + "': texture picture missing; colour only");
        m.texture.reset();
      }
    }
    laps("materials and images");
    document.clear();
    document.settings() = loaded.settings();
    document.setNewerApp(newer);
    for (const Material& m : library) document.putMaterial(m);
    for (const auto& [hash, image] : images) document.addImage(image.bytes, image.name);
    for (const ComponentDefinition& d : loaded.definitions()) document.putDefinition(d);
    for (const Object& o : loaded.objects()) document.insert(o);
    laps("into the document");
    return Status::success();
  } catch (const Standard_Failure& e) {
    // A direction of no length, a placement of no size...: the kernel's failures are not all std::exception.
    return Status::failure("Corrupt project file: " + kernelMessage(e));
  } catch (const json::out_of_range&) {  // (lane fuzz2: not in the library's words)
    return Status::failure("Corrupt project file: 必要な項目が抜けています");
  } catch (const json::exception&) {
    return Status::failure("Corrupt project file: 項目の値の種類が違います");
  } catch (const std::exception& e) {
    return Status::failure(std::string("Corrupt project file: ") + e.what());
  }
}

// Lane robust1: what the file cannot say. JSON has no NaN or infinity (written as null, and the file could not be opened
// again), so the object is named instead of a file that does not open.
std::string notWritable(const Document& document) {
  const auto finite = [](const gp_Trsf& t) {
    for (int r = 1; r <= 3; ++r)
      for (int c = 1; c <= 4; ++c)
        if (!std::isfinite(t.Value(r, c))) return false;
    return true;
  };
  for (const Object& o : document.objects())
    if (!finite(o.transform)) return "'" + o.name + "' has no place (its position is not a number): undo the last move, or delete it";
  return {};
}

// .bak1 -> .bak2 ..., the oldest goes: .bak1 is free.
void shiftBackups(const std::string& path, int generations) {
  std::error_code ec;
  fs::remove(fs::u8path(backupPath(path, generations)), ec);
  for (int k = generations - 1; k >= 1; --k) {
    const fs::path from = fs::u8path(backupPath(path, k));
    if (fs::exists(from, ec)) fs::rename(from, fs::u8path(backupPath(path, k + 1)), ec);
  }
}

// What a program ended in the middle of a save left beside the file ("house.sbr.1a2b3c4d-1.tmp"): gone with a later save. Not
// a young one: another window may be writing it now.
void removeHalfWritten(const fs::path& target) {
  std::error_code ec;
  const std::string name = target.filename().u8string() + ".";
  std::vector<fs::path> old;
  for (fs::directory_iterator it(target.has_parent_path() ? target.parent_path() : fs::path("."), ec), end; !ec && it != end; it.increment(ec)) {
    const std::string file = it->path().filename().u8string();
    const bool half = file.size() > name.size() + 4 && file.compare(0, name.size(), name) == 0 &&
                      (file.compare(file.size() - 4, 4, ".tmp") == 0 || file.find(".tmp.bak", name.size()) != std::string::npos);
    std::error_code time;
    if (half && fs::file_time_type::clock::now() - fs::last_write_time(it->path(), time) > std::chrono::hours(1) && !time) old.push_back(it->path());
  }
  for (const fs::path& p : old) fs::remove(p, ec);
}

// --- lane importfuzz1: whether the file is as it was saved ---------------------------------------------------------------
// The file carries a sum of its own bytes, a line of "app": a byte changed on its way (a disk, a cloud's half copy) still
// reads as a number, and a house with one wall elsewhere opened without a word. An older build passes the line over.
std::string sumOf(std::string_view bytes) {
  std::uint64_t h = 1469598103934665603ull;
  for (const char c : bytes) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ull;
  static const char* const digits = "0123456789abcdef";
  std::string out(16, '0');
  for (int i = 15; i >= 0; --i, h >>= 4) out[static_cast<std::size_t>(i)] = digits[h & 15];
  return out;
}
const std::string& sumKey() {
  static const std::string key = "\"sum\": \"";
  return key;
}
// After the line of "contents", which is among the first of the file.
std::size_t sumPlace(const std::string& text) {
  const std::size_t contents = text.substr(0, 400).find("\"contents\": ");
  const std::size_t line = contents == std::string::npos ? contents : text.find('\n', contents);
  return line == std::string::npos ? line : line + 1;
}
void addSum(std::string& text) {
  const std::size_t at = sumPlace(text);
  if (at == std::string::npos) return;
  std::size_t from = text.rfind('\n', at - 2);
  from = from == std::string::npos ? 0 : from + 1;
  const std::size_t key = text.find('"', from);
  text.insert(at, text.substr(from, key - from) + sumKey() + sumOf(text) + "\",\n");
}
enum class Kept { NoSum, AsSaved, Changed };
Kept asSaved(const std::string& text) {
  const std::size_t from = text.substr(0, 400).find(sumKey());
  if (from == std::string::npos) return Kept::NoSum;
  const std::size_t line = text.rfind('\n', from), end = text.find('\n', from);
  if (line == std::string::npos || end == std::string::npos) return Kept::Changed;
  const std::string said = text.substr(from + sumKey().size(), 16);
  std::string rest = text.substr(0, line + 1);
  rest.append(text, end + 1, std::string::npos);
  return sumOf(rest) == said && end == from + sumKey().size() + 16 + 2 ? Kept::AsSaved : Kept::Changed;
}

Status saveDocument(const Document& document, const std::string& path, int backups, std::string* backupProblem, FileStamp* stamp) {
  // Whatever goes wrong before the last step, the file that is there stays, and nothing half-written beside it (NewFile).
  // Its name is this save's own: two windows saving one file wrote into the same "<path>.tmp".
  NewFile file(path);
  const std::string temp = file.temp();
  std::string text;
  try {
    if (const std::string why = notWritable(document); !why.empty()) return Status::failure(why);
    if (const Status s = file.ready(); !s) return s;
    text = serializeDocument(document);
    addSum(text);
    if (const Status s = file.write(text); !s) return s;
    // On the disk before it takes the old file's place: a power cut must not leave the new name on an empty file.
    if (!flushToDisk(temp)) return file.failed(1);
    // Verify what actually reached the disk before replacing the old file.
    // One copy of the file read back at a time (a stream buffer and copies
    // of it held the text up to four times over while checking).
    std::string written;
    {
      std::ifstream in(fs::u8path(temp), std::ios::binary | std::ios::ate);
      const std::streamoff size = in ? static_cast<std::streamoff>(in.tellg()) : -1;
      if (size >= 0) {
        written.resize(static_cast<std::size_t>(size));
        in.seekg(0);
        in.read(written.data(), size);
        if (!in) written.clear();
      }
    }
    const bool same = written == text;
    std::string().swap(text);  // not needed any more
    if (!same) return Status::failure("「" + path + "」に書いた中身が、読み直すと違います。元のファイルはそのままです。別の場所に保存します");
    // Structure and stored geometry read back; recipes are not re-run here
    // (that is what loading does), so saving a large model stays quick.
    Document check;
    const Status parsed = deserializeDocument(written, check, nullptr, false);
    if (!parsed) return Status::failure("Verification of saved data failed: " + parsed.message());
    if (stamp) *stamp = stampOf(temp, written);
  } catch (const Standard_Failure& e) {
    return Status::failure("Cannot write " + path + ": " + kernelMessage(e));
  } catch (const std::exception& e) {  // no memory left, ...
    return Status::failure("Cannot write " + path + ": " + e.what());
  }
  // The versions before only move on once the new one is in its place (lane fuzz2: also when the replacing itself fails,
  // a file held open or read-only): saves that fail one after another would push every older version out.
  const fs::path target = file.target();
  std::error_code ec;
  fs::path before;
  if (backups > 0 && fs::is_regular_file(target, ec)) {
    before = fs::u8path(temp + ".bak");
    std::error_code copied;
    fs::copy_file(target, before, fs::copy_options::overwrite_existing, copied);
    if (copied) {
      if (backupProblem) *backupProblem = "保存はしましたが、前の版（.bak1）を残せませんでした：" + fileTrouble(copied);
      fs::remove(before, ec);
      before.clear();
    }
  }
  if (const Status placed = file.commit(); !placed) {
    if (!before.empty()) fs::remove(before, ec);
    if (backupProblem) backupProblem->clear();  // nothing was saved: one reason is enough
    return placed;
  }
  if (!before.empty()) {
    const std::string name = target.u8string();
    shiftBackups(name, backups);
    fs::rename(before, fs::u8path(backupPath(name, 1)), ec);
    if (ec && backupProblem) *backupProblem = "保存はしましたが、前の版（.bak1）を残せませんでした：" + fileTrouble(ec);
    if (ec) fs::remove(before, ec);
  }
  removeHalfWritten(target);
  return Status::success();
}

std::string backupPath(const std::string& path, int generation) {
  return path + ".bak" + std::to_string(generation);
}

Status rotateBackups(const std::string& path, int generations) {
  const fs::path current = fs::u8path(path);
  std::error_code ec;
  if (generations <= 0 || !fs::exists(current, ec)) return Status::success();
  shiftBackups(path, generations);
  fs::copy_file(current, fs::u8path(backupPath(path, 1)), fs::copy_options::overwrite_existing, ec);
  if (ec) {
    const std::string why = fileTrouble(ec);
    fs::remove(fs::u8path(backupPath(path, 1)), ec);  // a half copy (a full disk) is not a version to go back to
    return Status::failure("Cannot keep a backup of " + path + ": " + why);
  }
  return Status::success();
}

std::optional<std::string> checkRecipe(const Object& object, const RegenContext& context) {
  const Result<TopoDS_Shape> regenerated = regenerate(object.recipe, context);
  if (!regenerated) {
    return "'" + object.name + "': recipe could not be regenerated (" + regenerated.error() +
           "); saved geometry kept";
  }
  if (!sameGeometry(regenerated.value(), object.shape)) {
    return "'" + object.name + "': regenerated geometry differs from saved geometry; saved geometry kept";
  }
  return std::nullopt;
}

Status loadDocument(Document& document, const std::string& path,
                    std::vector<std::string>* warnings, bool regenerate, FileStamp* stamp) {
  std::error_code ec;
  const fs::path file = fs::u8path(path);
  if (fs::is_directory(file, ec)) return Status::failure("「" + path + "」はフォルダです");
  if (fs::exists(file, ec))  // (a device, a pipe, no bytes, too many)
    if (const std::string why = whyNotRead(path); !why.empty())
      return Status::failure(why + (fs::exists(fs::u8path(backupPath(path, 1)), ec) ? "\n前に保存した版が残っています: " + backupPath(path, 1) + "（名前の終わりを .sbr にして写すと開けます）" : ""));
  std::ifstream in(file, std::ios::binary);
  if (!in)
    return Status::failure(fs::exists(file, ec) ? "「" + path + "」を開けません。ほかのアプリが使っているか、読む許可がありません"
                                                : "「" + path + "」がありません。移したか、名前を変えたか、消したファイルでないか確かめます");
  std::stringstream buffer;
  buffer << in.rdbuf();
  const std::string text = buffer.str();
  if (const auto size = fs::file_size(file, ec); !ec && text.size() < size)  // a drive gone, a file of the cloud not here yet
    return Status::failure("「" + path + "」を終わりまで読めませんでした。ドライブやネットワークのつながりを確かめて、もう一度開きます");
  if (stamp) *stamp = stampOf(path, text);
  // Lane importfuzz1: as it was saved: opened. Changed since: a shape in it may end the program, so it is opened once where
  // no work is open. A file from before the sum (an example, an older version's): the same, but with more patience.
  const Kept kept = asSaved(text);
  Status read = kept == Kept::AsSaved ? Status::success() : geom::apart::projectOpens(path, regenerate, kept == Kept::Changed);
  if (read) read = deserializeDocument(text, document, warnings, regenerate);
  if (read && kept == Kept::Changed && warnings)
    warnings->insert(warnings->begin(), "このファイルは、保存した後に中身が変わっています（ディスクや転送で壊れたか、ほかの道具で書き直したか）。形や数が合っているか確かめてから使います"
        + std::string(fs::exists(fs::u8path(backupPath(path, 1)), ec) ? "。前に保存した版が残っています: " + backupPath(path, 1) : ""));
  // (lane codereview21: told once: the worker that opened it has told it already)
  if (!read && read.message() != geom::kCancelledMessage && read.message().find(backupPath(path, 1)) == std::string::npos &&
      fs::exists(fs::u8path(backupPath(path, 1)), ec))  // lane robust1: the way back
    return Status::failure(read.message() + "\n前に保存した版が残っています: " + backupPath(path, 1) + "（名前の終わりを .sbr にして写すと開けます）");
  return read;
}

}  // namespace sbr::doc
