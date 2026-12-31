#include "sbr/doc/RegionalRules.h"
#include "sbr/ConstructionRoofParts.h"  // lane roofux1fix
#include "sbr/doc/IfcExport.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <sstream>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <BRep_Builder.hxx>
#include <Poly_Triangulation.hxx>
#include <TopExp_Explorer.hxx>
#include <TopLoc_Location.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <gp_Ax3.hxx>
#include <gp_Pln.hxx>
#include <nlohmann/json.hpp>

#include "sbr/BearingWall.h"
#include "sbr/FileWrite.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/FittingExtras.h"  // lane fittings1
#include "sbr/OpeningSymbols.h"
#include "sbr/WallTypes.h"
#include "sbr/doc/EnvelopePerformance.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofBoards.h"  // lane panelfix2
#include "sbr/doc/Schedules.h"
#include "sbr/doc/VicinityMap.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Profile.h"
#include "sbr/geom/Section.h"

namespace sbr::doc {
namespace {

// --- text ------------------------------------------------------------------------------------
std::string real(double v) {
  if (!std::isfinite(v)) v = 0.0;
  if (std::abs(v) < 5e-7) v = 0.0;
  char buffer[64];
  std::snprintf(buffer, sizeof buffer, "%.6f", v);
  std::string s = buffer;
  while (s.size() > 1 && s.back() == '0') s.pop_back();  // "12.500000" -> "12.5", "3.000000" -> "3."
  return s;
}

// A STEP string: apostrophes and backslashes doubled, everything outside ASCII as \X2\....\X0\.
std::string text(const std::string& utf8) {
  std::string out = "'";
  std::string wide;  // pending UTF-16 code units, as hex
  auto flush = [&] {
    if (wide.empty()) return;
    out += "\\X2\\" + wide + "\\X0\\";
    wide.clear();
  };
  auto hex4 = [](unsigned v) {
    char b[8];
    std::snprintf(b, sizeof b, "%04X", v & 0xFFFFu);
    return std::string(b);
  };
  for (std::size_t i = 0; i < utf8.size();) {
    const unsigned char c = static_cast<unsigned char>(utf8[i]);
    std::uint32_t cp = c;
    std::size_t n = 1;
    if (c >= 0xF0 && i + 3 < utf8.size()) {
      cp = (c & 0x07u) << 18 | (utf8[i + 1] & 0x3Fu) << 12 | (utf8[i + 2] & 0x3Fu) << 6 | (utf8[i + 3] & 0x3Fu);
      n = 4;
    } else if (c >= 0xE0 && i + 2 < utf8.size()) {
      cp = (c & 0x0Fu) << 12 | (utf8[i + 1] & 0x3Fu) << 6 | (utf8[i + 2] & 0x3Fu);
      n = 3;
    } else if (c >= 0xC0 && i + 1 < utf8.size()) {
      cp = (c & 0x1Fu) << 6 | (utf8[i + 1] & 0x3Fu);
      n = 2;
    }
    i += n;
    if (cp < 0x80 && cp >= 0x20) {
      flush();
      if (cp == '\'') out += "''";
      else if (cp == '\\') out += "\\\\";
      else out += static_cast<char>(cp);
    } else if (cp < 0x20) {
      flush();
      out += ' ';
    } else if (cp >= 0x10000) {
      cp -= 0x10000;
      wide += hex4(0xD800 + (cp >> 10)) + hex4(0xDC00 + (cp & 0x3FF));
    } else {
      wide += hex4(cp);
    }
  }
  flush();
  return out + "'";
}

// An IFC GlobalId (22 characters) for a thing, always the same for the same key: other
// software recognises the element again when the model is exported again.
std::string guid(const std::string& key) {
  auto fnv = [&](std::uint64_t h) {
    for (unsigned char c : key) {
      h ^= c;
      h *= 1099511628211ull;
    }
    return h;
  };
  const std::uint64_t a = fnv(14695981039346656037ull), b = fnv(0x9E3779B97F4A7C15ull ^ key.size());
  unsigned char bytes[16];
  for (int i = 0; i < 8; ++i) {
    bytes[i] = static_cast<unsigned char>(a >> (56 - 8 * i));
    bytes[8 + i] = static_cast<unsigned char>(b >> (56 - 8 * i));
  }
  static const char* digits = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_$";
  std::string out;
  out += digits[bytes[0] >> 6];
  out += digits[bytes[0] & 0x3F];
  for (int i = 1; i < 16; i += 3) {
    const std::uint32_t v = static_cast<std::uint32_t>(bytes[i]) << 16 | static_cast<std::uint32_t>(bytes[i + 1]) << 8 | bytes[i + 2];
    out += digits[(v >> 18) & 0x3F];
    out += digits[(v >> 12) & 0x3F];
    out += digits[(v >> 6) & 0x3F];
    out += digits[v & 0x3F];
  }
  return "'" + out + "'";
}

std::string ref(int id) { return "#" + std::to_string(id); }

std::string refs(const std::vector<int>& ids) {
  std::string out = "(";
  for (std::size_t i = 0; i < ids.size(); ++i) out += (i ? "," : "") + ref(ids[i]);
  return out + ")";
}

// --- the file being written ------------------------------------------------------------------
struct File {
  std::vector<std::string> lines;
  std::map<std::string, int> points;
  std::map<std::string, int> directions;

  int add(const std::string& body) {
    lines.push_back(body);
    return static_cast<int>(lines.size());
  }
  int point(double x, double y, double z) {
    const std::string key = real(x) + "," + real(y) + "," + real(z);
    const auto it = points.find(key);
    if (it != points.end()) return it->second;
    return points[key] = add("IFCCARTESIANPOINT((" + key + "))");
  }
  int point2(double x, double y) { return add("IFCCARTESIANPOINT((" + real(x) + "," + real(y) + "))"); }
  int direction(double x, double y, double z) {
    const std::string key = real(x) + "," + real(y) + "," + real(z);
    const auto it = directions.find(key);
    if (it != directions.end()) return it->second;
    return directions[key] = add("IFCDIRECTION((" + key + "))");
  }
  // A placement relative to `relTo` (0: the world), with a horizontal X axis.
  int placement(int relTo, double x, double y, double z, const gp_Dir& along = gp::DX()) {
    const int axis = add("IFCAXIS2PLACEMENT3D(" + ref(point(x, y, z)) + "," + ref(direction(0, 0, 1)) + "," +
                         ref(direction(along.X(), along.Y(), 0)) + ")");
    return add("IFCLOCALPLACEMENT(" + (relTo ? ref(relTo) : std::string("$")) + "," + ref(axis) + ")");
  }
  // The same with any axes (a member along its own axis).
  int placement(int relTo, const gp_Pnt& p, const gp_Dir& z, const gp_Dir& x) {
    const int axis = add("IFCAXIS2PLACEMENT3D(" + ref(point(p.X(), p.Y(), p.Z())) + "," + ref(direction(z.X(), z.Y(), z.Z())) + "," +
                         ref(direction(x.X(), x.Y(), x.Z())) + ")");
    return add("IFCLOCALPLACEMENT(" + (relTo ? ref(relTo) : std::string("$")) + "," + ref(axis) + ")");
  }
};

struct Loop {
  std::vector<gp_Pnt> points;
};

gp_Vec newell(const std::vector<gp_Pnt>& p) {
  gp_Vec n(0, 0, 0);
  for (std::size_t i = 0; i < p.size(); ++i) {
    const gp_Pnt& a = p[i];
    const gp_Pnt& b = p[(i + 1) % p.size()];
    n += gp_Vec((a.Y() - b.Y()) * (a.Z() + b.Z()), (a.Z() - b.Z()) * (a.X() + b.X()), (a.X() - b.X()) * (a.Y() + b.Y()));
  }
  return n;
}

// One solid as an IfcFacetedBrep, in the coordinates it is given in. Flat faces with straight sides go as
// they are (outline and holes); others as triangles.
int brep(File& f, const TopoDS_Shape& solid, bool& meshed) {
  std::vector<int> faces;
  bool triangulated = false;
  auto loopOf = [&](std::vector<gp_Pnt> points, bool reversed) {
    if (reversed) std::reverse(points.begin(), points.end());
    std::vector<int> ids;
    for (const gp_Pnt& p : points) {
      const int id = f.point(p.X(), p.Y(), p.Z());
      if (ids.empty() || ids.back() != id) ids.push_back(id);  // no side of no length
    }
    if (ids.size() > 1 && ids.front() == ids.back()) ids.pop_back();
    return ids.size() >= 3 ? f.add("IFCPOLYLOOP(" + refs(ids) + ")") : 0;
  };
  for (TopExp_Explorer fe(solid, TopAbs_FACE); fe.More(); fe.Next()) {
    const TopoDS_Face face = TopoDS::Face(fe.Current());
    const bool reversed = face.Orientation() == TopAbs_REVERSED;
    BRepAdaptor_Surface surface(face);
    bool flat = surface.GetType() == GeomAbs_Plane;
    for (TopExp_Explorer ee(face, TopAbs_EDGE); flat && ee.More(); ee.Next())
      flat = BRepAdaptor_Curve(TopoDS::Edge(ee.Current())).GetType() == GeomAbs_Line;
    if (flat) {
      gp_Vec outward(surface.Plane().Axis().Direction());
      if (reversed) outward.Reverse();
      const TopoDS_Wire outer = BRepTools::OuterWire(face);
      std::vector<int> bounds;
      bool ok = true;
      for (TopExp_Explorer we(face, TopAbs_WIRE); we.More(); we.Next()) {
        const TopoDS_Wire wire = TopoDS::Wire(we.Current());
        std::vector<gp_Pnt> points;
        for (BRepTools_WireExplorer ex(wire, face); ex.More(); ex.Next()) points.push_back(BRep_Tool::Pnt(ex.CurrentVertex()));
        if (points.size() < 3) {
          ok = false;
          break;
        }
        const bool isOuter = wire.IsSame(outer);
        // Outline: counter-clockwise seen from outside. Holes: the other way.
        const bool ccw = newell(points).Dot(outward) > 0;
        const int loop = loopOf(points, isOuter ? !ccw : ccw);
        if (!loop) {
          ok = false;
          break;
        }
        const int bound = f.add(std::string(isOuter ? "IFCFACEOUTERBOUND(" : "IFCFACEBOUND(") + ref(loop) + ",.T.)");
        if (isOuter) bounds.insert(bounds.begin(), bound);
        else bounds.push_back(bound);
      }
      if (ok && !bounds.empty()) {
        faces.push_back(f.add("IFCFACE(" + refs(bounds) + ")"));
        continue;
      }
    }
    // Curved, or with curved sides: triangles.
    if (!triangulated) {
      BRepMesh_IncrementalMesh mesh(solid, 2.0, Standard_False, 0.3, Standard_True);
      triangulated = true;
      meshed = true;
    }
    TopLoc_Location location;
    const Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, location);
    if (tri.IsNull()) continue;
    const gp_Trsf t = location.Transformation();
    for (int i = 1; i <= tri->NbTriangles(); ++i) {
      int a = 0, b = 0, c = 0;
      tri->Triangle(i).Get(a, b, c);
      if (reversed) std::swap(b, c);
      const int loop = loopOf({tri->Node(a).Transformed(t), tri->Node(b).Transformed(t), tri->Node(c).Transformed(t)}, false);
      if (!loop) continue;
      faces.push_back(f.add("IFCFACE((" + ref(f.add("IFCFACEOUTERBOUND(" + ref(loop) + ",.T.)")) + "))"));
    }
  }
  if (faces.empty()) return 0;
  return f.add("IFCFACETEDBREP(" + ref(f.add("IFCCLOSEDSHELL(" + refs(faces) + ")")) + ")");
}

std::string attribute(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

std::string word(const std::string& value) { return value.empty() ? std::string("$") : text(value); }

// What an object of a kind is in IFC4 (docs/lanes/exchange1.md). `objectType`: the kind's own name where the schema has
// no word for it (USERDEFINED), else the kind goes as the ObjectType.
struct ElementKind {
  const char* entity;
  const char* predefined;
  const char* objectType = nullptr;
};
const ElementKind* elementKind(const std::string& kind) {
  static const std::map<std::string, ElementKind> kinds = {
      {"column", {"IFCCOLUMN", "COLUMN"}},
      {"through_column", {"IFCCOLUMN", "COLUMN"}},
      {"roof_post", {"IFCCOLUMN", "COLUMN"}},
      {"floor_post", {"IFCCOLUMN", "COLUMN"}},
      {"beam", {"IFCBEAM", "BEAM"}},
      {"girder", {"IFCBEAM", "BEAM"}},
      {"floor_beam", {"IFCBEAM", "BEAM"}},
      {"rim_beam", {"IFCBEAM", "BEAM"}},
      {"eave_beam", {"IFCBEAM", "BEAM"}},
      {"roof_beam", {"IFCBEAM", "BEAM"}},
      {"sloped_beam", {"IFCBEAM", "BEAM"}},
      {"sill", {"IFCBEAM", "BEAM"}},
      {"ridge", {"IFCBEAM", "BEAM"}},
      {"purlin", {"IFCBEAM", "BEAM"}},
      {"floor_girder", {"IFCBEAM", "BEAM"}},
      {"lintel", {"IFCBEAM", "LINTEL"}},
      {"joist", {"IFCBEAM", "JOIST"}},
      {"rafter", {"IFCMEMBER", "RAFTER"}},
      {"eave_arm", {"IFCMEMBER", "RAFTER"}},  // lane refbuild5
      {"verge_arm", {"IFCMEMBER", "RAFTER"}},  // lane roofparts1
      {"fascia", {"IFCMEMBER", "USERDEFINED", "FASCIA"}},
      {"roof_sheathing", {"IFCPLATE", "SHEET"}},
      {"hip_rafter", {"IFCMEMBER", "RAFTER"}},
      {"valley_rafter", {"IFCMEMBER", "RAFTER"}},
      {"rafter_hanger", {"IFCMEMBER", "MEMBER"}},
      {"stud", {"IFCMEMBER", "STUD"}},
      {"brace", {"IFCMEMBER", "BRACE"}},
      {"horizontal_brace", {"IFCMEMBER", "BRACE"}},
      {"roof_sway_brace", {"IFCMEMBER", "BRACE"}},
      {"roof_nuki", {"IFCMEMBER", "MEMBER"}},
      {"window_sill", {"IFCMEMBER", "MEMBER"}},
      {"blocking", {"IFCMEMBER", "MEMBER"}},
      {"entrance_step", {"IFCMEMBER", "USERDEFINED", "ENTRANCE_STEP"}},
      {"floor_sheathing", {"IFCPLATE", "SHEET"}},
      {"anchor_bolt", {"IFCMECHANICALFASTENER", "ANCHORBOLT"}},
      {"joint", {"IFCDISCRETEACCESSORY", "USERDEFINED", "JOINT"}},
      {"column_connection", {"IFCDISCRETEACCESSORY", "USERDEFINED", "COLUMN_CONNECTION"}},
      {"brace_plate", {"IFCDISCRETEACCESSORY", "USERDEFINED", "BRACE_PLATE"}},
      {"beam_end_plate", {"IFCDISCRETEACCESSORY", "USERDEFINED", "BEAM_END_PLATE"}},
      {"snow_guard", {"IFCDISCRETEACCESSORY", "USERDEFINED", "SNOW_GUARD"}},
      {"foundation_stem", {"IFCFOOTING", "FOOTING_BEAM"}},
      {"foundation_ground_beam", {"IFCFOOTING", "FOOTING_BEAM"}},
      {"foundation_step", {"IFCFOOTING", "USERDEFINED", "FOUNDATION_STEP"}},  // lane refbuild6
      {"foundation_footing", {"IFCFOOTING", "STRIP_FOOTING"}},
      {"foundation_edge_footing", {"IFCFOOTING", "STRIP_FOOTING"}},
      {"foundation_post_footing", {"IFCFOOTING", "PAD_FOOTING"}},
      {"foundation_pad", {"IFCFOOTING", "PAD_FOOTING"}},
      {"foundation_slab", {"IFCSLAB", "BASESLAB"}},
      {"foundation_earth_floor", {"IFCSLAB", "BASESLAB"}},
      {"foundation_damp_proof", {"IFCSLAB", "BASESLAB"}},
      {"foundation_terrace", {"IFCSLAB", "BASESLAB"}},
      {"foundation_earth_fill", {"IFCGEOGRAPHICELEMENT", "USERDEFINED", "EARTH_FILL"}},
      {"porch", {"IFCSLAB", "USERDEFINED", "PORCH"}},
      {"roof_flashing", {"IFCCOVERING", "USERDEFINED", "FLASHING"}},
      {"ridge_vent", {"IFCCOVERING", "USERDEFINED", "RIDGE_VENT"}},
      {"roof_gutter", {"IFCPIPESEGMENT", "GUTTER"}},
      {"downspout", {"IFCPIPESEGMENT", "RIGIDSEGMENT"}},
      {"furnishing", {"IFCFURNITURE", "USERDEFINED", "BUILT_IN_FURNITURE"}},  // lane furniture1 (codereview2: it is a body, not a device)
      {"skylight", {"IFCWINDOW", "SKYLIGHT"}}};
  const auto found = kinds.find(kind);
  return found == kinds.end() ? nullptr : &found->second;
}

// The services' points (Modeler::deviceKinds) in IFC4; `fuel` tells a gas cooker from an electric one.
ElementKind deviceKind(const std::string& kind, const std::string& fuel) {
  static const std::map<std::string, ElementKind> kinds = {
      {"smoke_detector", {"IFCSENSOR", "SMOKESENSOR"}},
      {"heat_detector", {"IFCSENSOR", "HEATSENSOR"}},
      {"exhaust_fan", {"IFCFAN", "NOTDEFINED"}},
      {"range_hood", {"IFCFAN", "USERDEFINED", "RANGE_HOOD"}},
      {"supply_vent", {"IFCAIRTERMINAL", "GRILLE"}},
      {"undercut", {"IFCAIRTERMINAL", "USERDEFINED", "DOOR_UNDERCUT"}},
      {"water_heater", {"IFCBOILER", "WATER"}},
      {"floor_hatch", {"IFCBUILDINGELEMENTPROXY", "USERDEFINED", "FLOOR_HATCH"}},
      {"ceiling_hatch", {"IFCBUILDINGELEMENTPROXY", "USERDEFINED", "CEILING_HATCH"}},
      {"power_meter", {"IFCFLOWMETER", "ENERGYMETER"}},
      {"water_meter", {"IFCFLOWMETER", "WATERMETER"}},
      {"gas_meter", {"IFCFLOWMETER", "GASMETER"}},
      {"distribution_board", {"IFCELECTRICDISTRIBUTIONBOARD", "DISTRIBUTIONBOARD"}},
      {"stop_valve", {"IFCVALVE", "ISOLATING"}},
      {"outdoor_tap", {"IFCVALVE", "FAUCET"}},
      {"gas_cock", {"IFCVALVE", "GASCOCK"}},
      {"drain_stack", {"IFCPIPESEGMENT", "RIGIDSEGMENT"}},
      {"vent_pipe", {"IFCPIPESEGMENT", "RIGIDSEGMENT"}},
      {"trap", {"IFCWASTETERMINAL", "WASTETRAP"}},
      {"cleanout", {"IFCPIPEFITTING", "USERDEFINED", "CLEANOUT"}},
      {"ceiling_light", {"IFCLIGHTFIXTURE", "POINTSOURCE"}},
      {"wall_light", {"IFCLIGHTFIXTURE", "POINTSOURCE"}},
      {"downlight", {"IFCLIGHTFIXTURE", "DIRECTIONSOURCE"}},
      {"switch", {"IFCSWITCHINGDEVICE", "TOGGLESWITCH"}},
      {"switch_3way", {"IFCSWITCHINGDEVICE", "USERDEFINED", "SWITCH_3WAY"}},
      {"outlet", {"IFCOUTLET", "POWEROUTLET"}},
      {"data_outlet", {"IFCOUTLET", "DATAOUTLET"}},
      {"tv_outlet", {"IFCOUTLET", "AUDIOVISUALOUTLET"}},
      {"intercom_main", {"IFCCOMMUNICATIONSAPPLIANCE", "USERDEFINED", "INTERCOM_MAIN"}},  // lane refcompare5
      {"intercom_door", {"IFCCOMMUNICATIONSAPPLIANCE", "USERDEFINED", "INTERCOM_DOOR"}},
      {"heater_remote", {"IFCCONTROLLER", "USERDEFINED", "WATER_HEATER_REMOTE"}},
      {"switch_dimmer", {"IFCSWITCHINGDEVICE", "DIMMERSWITCH"}},  // lane fitout1
      {"switch_motion", {"IFCSWITCHINGDEVICE", "USERDEFINED", "MOTION_SWITCH"}},
      {"floor_outlet", {"IFCOUTLET", "POWEROUTLET"}},
      {"furniture_outlet", {"IFCOUTLET", "POWEROUTLET"}},
      {"phone_outlet", {"IFCOUTLET", "TELEPHONEOUTLET"}},
      {"security_camera", {"IFCAUDIOVISUALAPPLIANCE", "CAMERA"}},
      {"gate_light", {"IFCLIGHTFIXTURE", "POINTSOURCE"}},  // lane exterior3
      {"garden_light", {"IFCLIGHTFIXTURE", "POINTSOURCE"}},
      {"site_outlet", {"IFCOUTLET", "POWEROUTLET"}},
      {"nameplate", {"IFCBUILDINGELEMENTPROXY", "USERDEFINED", "NAMEPLATE"}},
      {"mailbox", {"IFCBUILDINGELEMENTPROXY", "USERDEFINED", "MAILBOX"}},
      {"ground_tap", {"IFCVALVE", "FAUCET"}},
      {"ac_indoor", {"IFCUNITARYEQUIPMENT", "SPLITSYSTEM"}},
      {"ac_outdoor", {"IFCUNITARYEQUIPMENT", "SPLITSYSTEM"}}};
  if (kind == "cooking_appliance")
    return fuel == "electric" ? ElementKind{"IFCELECTRICAPPLIANCE", "ELECTRICCOOKER"} : ElementKind{"IFCBURNER", "USERDEFINED", "COOKING_APPLIANCE"};
  const auto found = kinds.find(kind);
  return found == kinds.end() ? ElementKind{"IFCDISTRIBUTIONELEMENT", ""} : found->second;
}

// A member as it was designed: its section along a straight line. `frame`: z along it, x across its section, its origin
// the section's middle at the start (world). `whole`: nothing is cut from it, so it is its section swept along the line.
struct MemberDesign {
  geom::Section section;
  gp_Ax3 frame;
  double length = 0.0;
  bool whole = false;
};
double sectionArea(const geom::Section& s) {
  const double pi = std::acos(-1.0);
  if (s.kind == geom::Section::Kind::Rectangle) return s.width * s.depth;
  if (s.kind == geom::Section::Kind::Circle) return pi * s.width * s.width / 4;
  if (s.kind == geom::Section::Kind::H) return 2 * s.width * s.flange + (s.depth - 2 * s.flange) * s.web + (4 - pi) * s.radius * s.radius;
  return 0.0;  // a catalogue's outline: not worked out here
}
gp_Trsf into(const gp_Ax3& frame) {
  gp_Trsf t;
  t.SetTransformation(frame);
  return t;
}
std::optional<MemberDesign> memberDesign(const Document& document, const Object& o, const TopoDS_Shape& world, double volume) {
  const auto expanded = construction::frameMemberObject(document, o, true);
  const Object& source = expanded ? *expanded : o;
  // A member with a piece cut out of it is that member still: the first of what was subtracted from.
  gp_Trsf placed = document.worldTransform(source);
  const Recipe* recipe = &source.recipe;
  for (int depth = 0; depth < 64; ++depth) {
    const auto* cut = std::get_if<BooleanFeature>(&recipe->base);
    if (!cut || cut->kind != BooleanKind::Subtract || cut->operands.empty() || !cut->operands.front().recipe) break;
    placed = placed * cut->operands.front().placement;
    recipe = cut->operands.front().recipe.get();
  }
  const auto* member = std::get_if<LinearMember>(&recipe->base);
  if (!member) return std::nullopt;
  const auto frame = geom::memberFrame(member->start, member->end, member->up, member->roll);
  if (!frame) return std::nullopt;
  if (std::abs(std::abs(placed.ScaleFactor()) - 1.0) > 1e-9) return std::nullopt;
  const auto [across, up] = geom::anchorOffset(member->section, member->anchor);
  const gp_Pnt middle = member->start.Translated(-gp_Vec(frame->XDirection()) * across - gp_Vec(frame->YDirection()) * up);
  const gp_Dir z = gp_Dir(gp_Vec(frame->Direction()).Transformed(placed)), y = gp_Dir(gp_Vec(frame->YDirection()).Transformed(placed));
  MemberDesign out;
  out.section = member->section;
  out.length = member->start.Distance(member->end);
  out.frame = gp_Ax3(middle.Transformed(placed), z, y.Crossed(z));  // right-handed, of a mirrored member too
  // The solid as it stands must be within the section; edited to something else, it has none.
  const Bnd_Box box = geom::exactBounds(world.Moved(TopLoc_Location(into(out.frame))));
  if (box.IsVoid()) return std::nullopt;
  const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
  const double w = out.section.width / 2, d = out.section.depth / 2, near0 = 0.02;
  if (lo.X() < -w - near0 || hi.X() > w + near0 || lo.Y() < -d - near0 || hi.Y() > d + near0) return std::nullopt;
  int solids = 0;
  for (TopExp_Explorer e(world, TopAbs_SOLID); e.More(); e.Next()) ++solids;
  const double full = sectionArea(out.section) * out.length;
  out.whole = solids == 1 && full > 0 && std::abs(full - volume) <= 1e-6 * full + 1.0 && std::abs(lo.X() + w) < near0 && std::abs(hi.X() - w) < near0 &&
              std::abs(lo.Y() + d) < near0 && std::abs(hi.Y() - d) < near0 && std::abs(lo.Z()) < near0 && std::abs(hi.Z() - out.length) < near0;
  return out;
}

bool within(const std::vector<gp_Pnt>& outline, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
    const gp_Pnt &a = outline[i], &b = outline[j];
    if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
  }
  return in;
}

struct Storey {
  std::string id, name;
  double elevation = 0.0;
  bool holds = true;  // elements may be put in it: a floor, or the lowest level (not 土台天端, 桁天端 ...)
  int entity = 0, placement = 0;
  std::vector<int> elements, spaces;
};

}  // namespace

Result<std::string> ifcText(const Modeler& modeler, const std::string& fileName, IfcSummary* summaryOut) {
  using R = Result<std::string>;
  const Document& document = modeler.document();
  const auto& settings = document.settings();
  const nlohmann::json outlineItems = nlohmann::json::parse(settings.projectOutline, nullptr, false);
  auto outlineItem = [&](const char* key) {
    return outlineItems.is_object() && outlineItems.contains(key) && outlineItems.at(key).is_string() ? outlineItems.at(key).get<std::string>()
                                                                                                      : std::string();
  };
  IfcSummary summary;
  File f;
  // --- units, contexts (true north from the site's north) ---
  const int origin = f.add("IFCAXIS2PLACEMENT3D(" + ref(f.point(0, 0, 0)) + "," + ref(f.direction(0, 0, 1)) + "," + ref(f.direction(1, 0, 0)) + ")");
  std::string north = "$";
  if (settings.siteNorth) {
    const double a = settings.siteNorth->angle * std::acos(-1.0) / 180;  // clockwise from +Y
    north = ref(f.add("IFCDIRECTION((" + real(std::sin(a)) + "," + real(std::cos(a)) + "))"));
  }
  const int context = f.add("IFCGEOMETRICREPRESENTATIONCONTEXT($,'Model',3,1.E-5," + ref(origin) + "," + north + ")");
  auto subcontext = [&](const char* name, const char* view) {
    return f.add(std::string("IFCGEOMETRICREPRESENTATIONSUBCONTEXT('") + name + "','Model',*,*,*,*," + ref(context) + ",$,." + view + ".,$)");
  };
  const int body = subcontext("Body", "MODEL_VIEW"), axisContext = subcontext("Axis", "GRAPH_VIEW"), planContext = subcontext("FootPrint", "PLAN_VIEW");
  const int mm = f.add("IFCSIUNIT(*,.LENGTHUNIT.,.MILLI.,.METRE.)");
  const int m2 = f.add("IFCSIUNIT(*,.AREAUNIT.,$,.SQUARE_METRE.)");
  const int m3 = f.add("IFCSIUNIT(*,.VOLUMEUNIT.,$,.CUBIC_METRE.)");
  const int rad = f.add("IFCSIUNIT(*,.PLANEANGLEUNIT.,$,.RADIAN.)");
  const int metre = f.add("IFCSIUNIT(*,.LENGTHUNIT.,$,.METRE.)"), watt = f.add("IFCSIUNIT(*,.POWERUNIT.,$,.WATT.)"),
            kelvin = f.add("IFCSIUNIT(*,.THERMODYNAMICTEMPERATUREUNIT.,$,.KELVIN.)");
  auto derived = [&](const char* type, int watts, int metres, int kelvins) {
    auto part = [&](int unit, int power) { return f.add("IFCDERIVEDUNITELEMENT(" + ref(unit) + "," + std::to_string(power) + ")"); };
    return f.add("IFCDERIVEDUNIT(" + refs({part(watt, watts), part(metre, metres), part(kelvin, kelvins)}) + ",." + type + ".,$)");
  };
  // W/(m2 K), W/(m K), m2 K/W: the heat values are in these whatever the length unit is.
  const int units = f.add("IFCUNITASSIGNMENT(" + refs({mm, m2, m3, rad, kelvin, derived("THERMALTRANSMITTANCEUNIT", 1, -2, -1),
                                                       derived("THERMALCONDUCTANCEUNIT", 1, -1, -1), derived("THERMALRESISTANCEUNIT", -1, 2, 1)}) + ")");

  // --- properties and quantities ---
  auto relate = [&](const std::string& key, int element, int definition) {
    f.add("IFCRELDEFINESBYPROPERTIES(" + guid("rel:" + key) + ",$,$,$," + refs({element}) + "," + ref(definition) + ")");
  };
  auto quantities = [&](const std::string& key, int element, const char* name, const std::vector<int>& items) {
    if (items.empty()) return;
    relate(key, element, f.add("IFCELEMENTQUANTITY(" + guid("qto:" + key) + ",$," + text(name) + ",$,$," + refs(items) + ")"));
  };
  auto length = [&](const char* name, double v) { return f.add("IFCQUANTITYLENGTH(" + text(name) + ",$,$," + real(v) + ",$)"); };
  auto area = [&](const char* name, double mm2) { return f.add("IFCQUANTITYAREA(" + text(name) + ",$,$," + real(mm2 / 1e6) + ",$)"); };
  auto volumeOf = [&](const char* name, double mm3) { return f.add("IFCQUANTITYVOLUME(" + text(name) + ",$,$," + real(mm3 / 1e9) + ",$)"); };
  // A property set with only what is known: (name, typed value) pairs, empty words left out.
  using Values = std::vector<std::pair<std::string, std::string>>;
  auto say = [](Values& v, const char* name, const std::string& value, const char* type = "IFCLABEL") {
    if (!value.empty()) v.emplace_back(name, std::string(type) + "(" + text(value) + ")");
  };
  auto tell = [](Values& v, const char* name, bool value) { v.emplace_back(name, value ? "IFCBOOLEAN(.T.)" : "IFCBOOLEAN(.F.)"); };
  auto number = [](Values& v, const char* name, double value, const char* type) { v.emplace_back(name, std::string(type) + "(" + real(value) + ")"); };
  auto singles = [&](const Values& values) {
    std::vector<int> out;
    for (const auto& [name, value] : values) out.push_back(f.add("IFCPROPERTYSINGLEVALUE(" + text(name) + ",$," + value + ",$)"));
    return out;
  };
  auto properties = [&](const std::string& key, int element, const std::string& name, const Values& values) {
    if (values.empty()) return;
    relate("pset:" + name + ":" + key, element,
           f.add("IFCPROPERTYSET(" + guid("pset:" + name + ":" + key) + ",$," + text(name) + ",$," + refs(singles(values)) + ")"));
  };

  // --- project, site, building ---
  const std::string projectName = outlineItem("project_name");
  const int project = f.add("IFCPROJECT(" + guid("project") + ",$," + text(projectName.empty() ? fileName : projectName) + ",$,$,$,$," + refs({context}) +
                            "," + ref(units) + ")");
  const int sitePlacement = f.placement(0, 0, 0, 0);
  // The site's address (地名地番), never a person's or a company's name (docs/101).
  std::string address = "$";
  if (const std::string a = outlineItem("address"); !a.empty()) address = ref(f.add("IFCPOSTALADDRESS(.SITE.,$,$,$,(" + text(a) + "),$,$,$,$,$)"));
  std::string latitude = "$", longitude = "$", siteShape = "$";
  if (const auto map = vicinityMapOf(document)) {
    auto angle = [](double degrees) {  // degrees, minutes, seconds, millionths of a second
      const long long all = std::llround(std::abs(degrees) * 3600e6), sign = degrees < 0 ? -1 : 1;
      return "(" + std::to_string(sign * (all / 3600000000LL)) + "," + std::to_string(sign * (all / 60000000 % 60)) + "," +
             std::to_string(sign * (all / 1000000 % 60)) + "," + std::to_string(sign * (all % 1000000)) + ")";
    };
    latitude = angle(map->lat);
    longitude = angle(map->lon);
    summary.notes.push_back("The site's latitude and longitude are the middle of the vicinity map, not surveyed");
  }
  std::optional<SiteBoundaryGeometry> boundary;
  if (settings.siteBoundary)
    if (const auto known = document.siteBoundaryGeometry(settings.siteBoundary->outline); known && known->vertices.size() >= 3) boundary = known.value();
  if (boundary) {
    std::vector<int> points;
    for (const gp_Pnt& p : boundary->vertices) points.push_back(f.point2(p.X(), p.Y()));
    points.push_back(points.front());
    const int rep = f.add("IFCSHAPEREPRESENTATION(" + ref(planContext) + ",'FootPrint','Curve2D'," + refs({f.add("IFCPOLYLINE(" + refs(points) + ")")}) + ")");
    siteShape = ref(f.add("IFCPRODUCTDEFINITIONSHAPE($,$," + refs({rep}) + ")"));
  }
  const int site = f.add("IFCSITE(" + guid("site") + ",$,'Site',$,$," + ref(sitePlacement) + "," + siteShape + ",$,.ELEMENT.," + latitude + "," + longitude +
                         ",$,$," + address + ")");
  if (boundary) {
    double around = 0.0;
    for (std::size_t i = 0; i < boundary->vertices.size(); ++i) around += boundary->vertices[i].Distance(boundary->vertices[(i + 1) % boundary->vertices.size()]);
    quantities("site", site, "Qto_SiteBaseQuantities", {area("GrossArea", boundary->areaMm2), length("GrossPerimeter", around)});
  }
  const int buildingPlacement = f.placement(sitePlacement, 0, 0, 0);
  const int building = f.add("IFCBUILDING(" + guid("building") + ",$,'Building',$,$," + ref(buildingPlacement) + ",$,$,.ELEMENT.,$,$," + address + ")");
  f.add("IFCRELAGGREGATES(" + guid("rel:project-site") + ",$,$,$," + ref(project) + "," + refs({site}) + ")");
  f.add("IFCRELAGGREGATES(" + guid("rel:site-building") + ",$,$,$," + ref(site) + "," + refs({building}) + ")");
  {
    Values v;
    say(v, "OccupancyType", outlineItem("main_use"));
    properties("building", building, "Pset_BuildingCommon", v);
  }

  // --- storeys from the levels ---
  std::vector<Storey> storeys;
  for (const FloorLevel& l : modeler.levels()) storeys.push_back({l.id, l.name, l.elevation, true, 0, 0, {}, {}});
  if (storeys.empty()) {
    storeys.push_back({"ground", "GL", 0.0, true, 0, 0, {}, {}});
    summary.notes.push_back("No levels in the model: everything is on one storey 'GL' at height 0");
  }
  std::stable_sort(storeys.begin(), storeys.end(), [](const Storey& a, const Storey& b) { return a.elevation < b.elevation; });
  // Levels that are no floor (基礎天端・土台天端・桁天端) stay as levels; what stands near them is on the floor's storey.
  if (std::any_of(storeys.begin(), storeys.end(), [](const Storey& s) { return isFloorLevelName(s.name); })) {
    std::string others;
    for (std::size_t i = 0; i < storeys.size(); ++i) {
      storeys[i].holds = i == 0 || isFloorLevelName(storeys[i].name);
      if (!storeys[i].holds) others += (others.empty() ? "" : ", ") + levelLabel(document, storeys[i].name);
    }
    if (!others.empty()) summary.notes.push_back("Levels that are not floors have no elements in them: " + others);
  }
  for (Storey& s : storeys) {
    s.placement = f.placement(buildingPlacement, 0, 0, s.elevation);
    const std::string shortName = levelLabel(document, s.name);
    s.entity = f.add("IFCBUILDINGSTOREY(" + guid("storey:" + s.id) + ",$," + text(shortName) + ",$,$," + ref(s.placement) + ",$," +
                     (shortName == s.name ? std::string("$") : text(s.name)) + ",.ELEMENT.," + real(s.elevation) + ")");
  }
  {
    std::vector<int> all;
    for (const Storey& s : storeys) all.push_back(s.entity);
    f.add("IFCRELAGGREGATES(" + guid("rel:building-storeys") + ",$,$,$," + ref(building) + "," + refs(all) + ")");
  }
  summary.storeys = static_cast<int>(storeys.size());
  auto storeyAt = [&](double z) -> Storey& {
    std::size_t found = 0;
    for (std::size_t i = 0; i < storeys.size(); ++i)
      if (storeys[i].holds && storeys[i].elevation <= z + 1.0) found = i;
    return storeys[found];
  };
  // What stands on a floor may start a little under it (a column on its sill): told by a point up to 600 above its foot.
  auto standingOn = [&](double z0, double z1) -> Storey& { return storeyAt(std::min((z0 + z1) / 2, z0 + 600.0)); };
  auto storeyOf = [&](const std::string& levelId, double z0, double z1) -> Storey& {
    for (Storey& s : storeys)
      if (!levelId.empty() && s.holds && s.id == levelId) return s;
    return standingOn(z0, z1);
  };
  // What carries a floor is of that floor: its top is at the floor or a little under it.
  auto carrying = [&](double z0, double z1) -> Storey& {
    for (Storey& s : storeys)
      if (s.holds && s.elevation >= z1 - 100.0 && s.elevation <= z1 + 600.0) return s;
    return standingOn(z0, z1);
  };
  auto storeyFor = [&](const Object& o, const std::string& kind, double z0, double z1) -> Storey& {
    static const std::set<std::string> floorParts = {"beam", "girder", "floor_beam", "rim_beam", "sill", "floor_girder", "floor_post", "joist",
                                                     "floor_sheathing", "horizontal_brace", "joint", "beam_end_plate"};
    if (kind == "wall") return storeyOf(attribute(o, "base_level"), z0, z1);
    if (kind == "slab") {
      for (Storey& s : storeys)
        if (s.holds && s.id == attribute(o, "top_level")) return s;
      return carrying(z0, z1);
    }
    if (kind == "roof") return storeyOf(attribute(o, "top_level"), z0, z0);
    if (kind.rfind("foundation_", 0) == 0 || kind == "anchor_bolt") return storeys.front();
    if (kind == "column_connection" || kind == "brace_plate") return storeyAt((z0 + z1) / 2 + 100.0);
    return floorParts.count(kind) ? carrying(z0, z1) : standingOn(z0, z1);
  };

  // --- types, materials, colours: one of each, shared ---
  struct Shared {
    int entity = 0;
    std::vector<int> elements;
  };
  std::map<std::string, Shared> types, associations;  // key -> a type / a material (or its usage) and what has it
  auto typed = [&](const std::string& key, int element, const std::function<int()>& make) {
    Shared& t = types[key];
    if (!t.entity) t.entity = make();
    t.elements.push_back(element);
    return t.entity;
  };
  std::map<std::string, int> materials;
  auto materialOf = [&](const std::string& name, const char* category = nullptr) {
    int& material = materials[name];
    if (!material) material = f.add("IFCMATERIAL(" + text(name) + ",$," + (category ? text(category) : std::string("$")) + ")");
    return material;
  };
  // The structural timber as given for the member's role (set_structural_materials), else said to be not given.
  const auto timbers = Modeler::structuralMaterialsOf(document);
  std::set<std::string> described;
  bool timberMissing = false;
  // A member drawn by hand has no class: the timber given for its very role is its own when it is of a sawn section.
  auto timberGiven = [&](const std::string& role) {
    return std::any_of(timbers.begin(), timbers.end(), [&](const auto& m) { return m.role == role && !m.material.empty(); });
  };
  auto sawn = [](const geom::Section& s) { return s.kind == geom::Section::Kind::Rectangle; };
  auto timberOf = [&](const std::string& role) {
    const Modeler::StructuralMaterial* given = nullptr;
    for (const auto& m : timbers)
      if (m.role == role) given = &m;
    for (const auto& m : timbers)
      if (!given && m.role == "default") given = &m;
    if (!given || given->material.empty()) {
      timberMissing = true;
      return materialOf("木材（樹種は未入力）", "wood");
    }
    std::string name = given->material + (given->grade.empty() ? "" : " " + given->grade);
    if (!given->moisture.empty()) name += " " + given->moisture;
    if (!given->treatment.empty()) name += " " + given->treatment;
    const int material = materialOf(name, "wood");
    if (described.insert(name).second) {
      Values wood, own;
      say(wood, "Species", given->material);
      say(wood, "StrengthGrade", given->grade);
      say(own, "MoistureContent", given->moisture);
      say(own, "Treatment", given->treatment);
      say(own, "Source", given->source);
      for (const auto& [set, values] : {std::pair<const char*, Values>{"Pset_MaterialWood", wood}, {"SketchBRep_Timber", own}})
        if (!values.empty()) f.add("IFCMATERIALPROPERTIES(" + text(set) + ",$," + refs(singles(values)) + "," + ref(material) + ")");
    }
    return material;
  };
  auto associate = [&](const std::string& key, int material, int element) {
    Shared& a = associations[key];
    a.entity = material;
    a.elements.push_back(element);
  };
  std::map<std::string, int> styles;
  auto styleOf = [&](double r, double g, double b, double opacity, const std::string& name) {
    const std::string values = real(r) + "," + real(g) + "," + real(b);
    int& style = styles[name + "|" + values + "|" + real(opacity)];
    if (!style) {
      const int shading = f.add("IFCSURFACESTYLESHADING(" + ref(f.add("IFCCOLOURRGB($," + values + ")")) + "," + real(1 - opacity) + ")");
      style = f.add("IFCSURFACESTYLE(" + word(name) + ",.BOTH.," + refs({shading}) + ")");
    }
    return style;
  };

  // --- what the schedules and the envelope know of the openings and the walls ---
  // The marks and product numbers of the openings, as in the schedule (docs/117).
  std::map<std::string, const OpeningRow*> marks;
  const OpeningSchedule schedule = openingSchedule(document);
  for (const OpeningRow& r : schedule.rows) marks[r.host + ":" + r.openingId] = &r;
  std::map<std::pair<std::string, std::string>, std::map<std::string, TopoDS_Compound>> fittingBodies;  // by part (frame, glass, leaf)
  BRep_Builder builder;
  for (const draw::FittingSolid& part : draw::fittingSolids(document, nullptr, draw::FittingUse::Exchange)) {
    if (part.part == "symbol") continue;  // lane frameinputs: the elevation mark of a すべり出し窓 is drawing only
    auto& compound = fittingBodies[{part.host, part.openingId}][part.finish.empty() ? part.part : part.part + "/" + part.finish];
    if (compound.IsNull()) builder.MakeCompound(compound);
    builder.Add(compound, part.shape);
  }
  // U values of the envelope's parts, as the app's reference calculation has them (EnvelopePerformance.h).
  std::map<std::string, std::pair<double, std::string>> heat;
  std::set<std::string> heatDiffers;
  for (const EnvelopeHeatRow& r : envelopePerformance(document).rows) {
    if (!r.heatEvaluated || !(r.u > 0) || !r.part.openingId.empty()) continue;
    const auto [it, fresh] = heat.try_emplace(r.part.id, r.u, r.uBasis);
    if (!fresh && std::abs(it->second.first - r.u) > 1e-9) heatDiffers.insert(r.part.id);
  }
  for (const std::string& id : heatDiffers) heat.erase(id);  // more than one value: not one of the element
  bool heatSaid = false;
  auto thermal = [&](const Object& o, int element, Values& common) {
    if (const auto u = heat.find(o.id); u != heat.end()) {
      number(common, "ThermalTransmittance", u->second.first, "IFCTHERMALTRANSMITTANCEMEASURE");
      Values v;
      say(v, "Basis", "参考値（正式な外皮計算ではありません）: " + u->second.second, "IFCTEXT");
      properties(o.id, element, "SketchBRep_ThermalReference", v);
      heatSaid = true;
    }
    const auto j = nlohmann::json::parse(attribute(o, "insulation"), nullptr, false);
    if (!j.is_object() || j.value("material", std::string()).empty()) return;
    Values v;
    say(v, "Material", j.value("material", std::string()));
    if (const double t = j.value("thickness_mm", 0.0); t > 0) number(v, "Thickness", t, "IFCPOSITIVELENGTHMEASURE");
    if (const double c = j.value("conductivity", 0.0); c > 0) number(v, "ThermalConductivity", c, "IFCTHERMALCONDUCTIVITYMEASURE");
    if (const double r = j.value("resistance", 0.0); r > 0) number(v, "ThermalResistance", r, "IFCTHERMALRESISTANCEMEASURE");
    say(v, "Placement", j.value("placement", std::string()));
    say(v, "Position", j.value("position", std::string()));
    say(v, "Source", j.value("source", std::string()), "IFCTEXT");
    properties(o.id, element, "SketchBRep_Insulation", v);
  };

  // --- shapes ---
  bool meshedAny = false;
  auto paint = [&](int item, int style) {
    if (item && style) f.add("IFCSTYLEDITEM(" + ref(item) + "," + refs({style}) + ",$)");
    return item;
  };
  auto breps = [&](const TopoDS_Shape& local, int style, std::vector<int>& items) {
    for (TopExp_Explorer e(local, TopAbs_SOLID); e.More(); e.Next())
      if (const int item = paint(brep(f, e.Current(), meshedAny), style)) items.push_back(item);
  };
  auto product = [&](const std::vector<int>& items, const char* type, int otherRep = 0) {
    if (items.empty()) return 0;
    const int rep = f.add("IFCSHAPEREPRESENTATION(" + ref(body) + ",'Body','" + type + "'," + refs(items) + ")");
    return f.add("IFCPRODUCTDEFINITIONSHAPE($,$," + refs(otherRep ? std::vector{rep, otherRep} : std::vector{rep}) + ")");
  };
  auto shapeOf = [&](const TopoDS_Shape& local, int style = 0, int axisRep = 0) {
    std::vector<int> items;
    breps(local, style, items);
    return product(items, "Brep", axisRep);
  };
  auto lowered = [](double z) {
    gp_Trsf t;
    t.SetTranslation(gp_Vec(0, 0, -z));
    return t;
  };
  auto line3 = [&](const std::vector<gp_Pnt>& points) {
    std::vector<int> ids;
    for (const gp_Pnt& p : points) ids.push_back(f.point(p.X(), p.Y(), p.Z()));
    return f.add("IFCSHAPEREPRESENTATION(" + ref(axisContext) + ",'Axis','Curve3D'," + refs({f.add("IFCPOLYLINE(" + refs(ids) + ")")}) + ")");
  };
  std::map<std::string, int> profiles;
  auto profileOf = [&](const geom::Section& s) {
    const std::string name = geom::sectionName(s);
    int& profile = profiles[name + "|" + real(s.width) + "|" + real(s.depth)];
    if (profile) return profile;
    const std::string start = "(.AREA.," + text(name);
    if (s.kind == geom::Section::Kind::Rectangle) profile = f.add("IFCRECTANGLEPROFILEDEF" + start + ",$," + real(s.width) + "," + real(s.depth) + ")");
    else if (s.kind == geom::Section::Kind::Circle) profile = f.add("IFCCIRCLEPROFILEDEF" + start + ",$," + real(s.width / 2) + ")");
    else if (s.kind == geom::Section::Kind::H)
      profile = f.add("IFCISHAPEPROFILEDEF" + start + ",$," + real(s.width) + "," + real(s.depth) + "," + real(s.web) + "," + real(s.flange) + "," +
                      (s.radius > 0 ? real(s.radius) : std::string("$")) + ",$,$)");
    else profile = f.add("IFCPROFILEDEF" + start + ")");  // a catalogue's outline: its name; the body has the shape
    return profile;
  };

  // --- elements ---
  struct Hole {  // an opening as written, for the rooms' boundaries
    std::string host, id;
    int opening = 0, fill = 0;
    gp_Pnt center;
    gp_Dir normal;
    double depth = 0.0, bottom = 0.0, height = 0.0;
  };
  std::vector<Hole> holes;
  std::map<std::string, bool> external;               // a wall id -> whether it is an outer one, where that is known
  std::vector<std::pair<std::string, int>> ceilings;  // (room id, covering): related to the room's space below
  struct Standing {
    std::string id, host;
    int element = 0;
  };
  std::vector<Standing> canopies;  // canopies and balconies: connected to their walls (docs/155)
  std::map<std::string, int> written;                 // object id -> its element
  bool unselected = false;
  for (const Object& o : document.objects()) {
    if (o.isContainer() || !document.isVisible(o.id)) continue;
    const std::string kind = attribute(o, "kind");
    if (kind == "room") continue;  // spaces, below
    if (kind == "device" || isFixture(o) || isPipeRun(o)) continue;  // the services, below
    if (settings.siteBoundary && settings.siteBoundary->outline == o.id && boundary) continue;  // the site's own outline
    if (modeler.gridSpec(o.id) || o.layer == "Grid") continue;  // grids (their lines and labels) go as IfcGrid, below
    const TopoDS_Shape world = o.shape.IsNull() ? TopoDS_Shape() : document.worldShape(o);
    if (world.IsNull() || !TopExp_Explorer(world, TopAbs_SOLID).More()) {
      if (!std::holds_alternative<GuideLine>(o.recipe.base)) ++summary.skipped;
      continue;
    }
    const Bnd_Box box = geom::exactBounds(world);
    const double z0 = box.CornerMin().Z(), z1 = box.CornerMax().Z();
    const double solidVolume = geom::volume(world);
    Storey& storey = storeyFor(o, kind, z0, z1);
    const std::string materialId = document.inheritedMaterial(o);
    const Material* look = document.findMaterial(materialId);
    const Color color = document.displayColor(o);
    const int style = styleOf(color.r, color.g, color.b, document.displayOpacity(o), look ? look->name : std::string());
    // Where it stands: a wall along its drawn line, a member along its own axis, the others as the model has them.
    int placement = 0, axisRep = 0, shape = 0;
    gp_Trsf local = lowered(storey.elevation);
    const ElementKind* known = elementKind(kind);
    std::optional<MemberDesign> design;
    if (const auto line = Modeler::wallReferenceLine(document, o)) {
      const auto& [start, end] = *line;
      const gp_Vec run(start, end);
      const gp_Dir along(run.X(), run.Y(), 0);
      placement = f.placement(storey.placement, start.X(), start.Y(), start.Z() - storey.elevation, along);
      local = into(gp_Ax3(start, gp::DZ(), along));
      const int axis = f.add("IFCPOLYLINE(" + refs({f.point2(0, 0), f.point2(std::hypot(run.X(), run.Y()), 0)}) + ")");
      axisRep = f.add("IFCSHAPEREPRESENTATION(" + ref(axisContext) + ",'Axis','Curve2D'," + refs({axis}) + ")");
    } else if (known && (design = memberDesign(document, o, world, solidVolume))) {
      const gp_Ax3& frame = design->frame;
      const gp_Pnt at = frame.Location();
      placement = f.placement(storey.placement, gp_Pnt(at.X(), at.Y(), at.Z() - storey.elevation), frame.Direction(), frame.XDirection());
      local = into(frame);
      axisRep = line3({gp_Pnt(0, 0, 0), gp_Pnt(0, 0, design->length)});
      if (design->whole) {
        const int solid = f.add("IFCEXTRUDEDAREASOLID(" + ref(profileOf(design->section)) + ",$," + ref(f.direction(0, 0, 1)) + "," + real(design->length) + ")");
        shape = product({paint(solid, style)}, "SweptSolid", axisRep);
      }
    } else {
      placement = f.placement(storey.placement, 0, 0, 0);
    }
    // A balcony is written in its parts: its own whole shape only when it has none.
    const auto balcony = kind == "balcony" ? std::make_optional(modeler.balconyParts(o.id)) : std::nullopt;
    if (balcony && *balcony) shape = shapeOf((*balcony)->floor.Moved(TopLoc_Location(local)), style);
    if (!shape) shape = shapeOf(world.Moved(TopLoc_Location(local)), style, axisRep);
    if (!shape) {
      ++summary.skipped;
      continue;
    }
    const std::string head = guid("object:" + o.id) + ",$," + text(shownName(o.name)) + ",$,";
    const std::string tail = "," + ref(placement) + "," + ref(shape) + "," + text(o.id);
    int element = 0;
    bool hasMaterial = false, proxy = false;
    // Its layers as materials (docs/170): a wall from its drawn line, a floor / roof from its top. One set per build-up,
    // on a type of its own.
    const auto usage = writtenLayers(document, o);
    auto layered = [&](const char* typeEntity, const char* predefined) {
      if (!usage) return;
      std::vector<std::string> roles;  // of a wall's layers: core / finish / other
      const auto stored = usage->wall ? nlohmann::json::parse(attribute(o, "wall_layers"), nullptr, false) : nlohmann::json();
      if (stored.is_array() && stored.size() == usage->layers.size())
        for (const auto& l : stored) roles.push_back(l.value("role", std::string()));
      std::string key = std::string("layers:") + typeEntity + ":" + usage->setName;
      for (const Modeler::TypeLayer& l : usage->layers) key += "|" + l.name + "=" + real(l.thickness);
      static const char* setMark = "#set";
      int& set = materials[key + setMark];
      if (!set) {
        std::vector<int> layers;
        for (std::size_t i = 0; i < usage->layers.size(); ++i) {
          const Modeler::TypeLayer& l = usage->layers[i];
          const std::string role = i < roles.size() ? roles[i] : std::string();
          layers.push_back(f.add("IFCMATERIALLAYER(" + ref(materialOf(l.name)) + "," + real(l.thickness) + "," +
                                 (l.name.find("通気") != std::string::npos ? ".T." : "$") + "," + text(l.name) + ",$," +
                                 (role == "core" ? "'Core'" : role == "finish" ? "'Finish'" : "$") + ",$)"));
        }
        set = f.add("IFCMATERIALLAYERSET(" + refs(layers) + "," + word(usage->setName) + ",$)");
      }
      const int setId = set;
      const std::string direction = usage->wall ? ".AXIS2." : ".AXIS3.";
      const std::string sense = usage->wall ? (usage->towardsLeft ? ".POSITIVE." : ".NEGATIVE.") : ".NEGATIVE.";
      const int use = f.add("IFCMATERIALLAYERSETUSAGE(" + ref(setId) + "," + direction + "," + sense + "," + real(usage->wall ? usage->offset : 0.0) + ",$)");
      f.add("IFCRELASSOCIATESMATERIAL(" + guid("material:" + o.id) + ",$,$,$," + refs({element}) + "," + ref(use) + ")");
      const std::string typeKey = key + "|" + predefined;  // lane codereview2: a gable and a shed roof of one build-up are two types
      typed(typeKey, element, [&] {
        const int type = f.add(std::string(typeEntity) + "(" + guid("type:" + typeKey) + ",$," + text(usage->setName.empty() ? "Layers" : usage->setName) +
                               ",$,$,$,$,$,$,." + predefined + ".)");
        associate("type:" + typeKey, setId, type);
        return type;
      });
      ++summary.layerSets;
      hasMaterial = true;
    };
    if (kind == "wall") {
      const std::string type = attribute(o, "wall_type_name"), typeId = attribute(o, "wall_type");
      element = f.add("IFCWALL(" + head + word(type) + tail + ",.NOTDEFINED.)");
      ++summary.walls;
      Values common;
      say(common, "Reference", type, "IFCIDENTIFIER");
      if (const auto preset = construction::wallType(typeId)) external[o.id] = preset->exterior;
      else if (!type.empty()) external[o.id] = typeId.rfind("exterior", 0) == 0;
      if (const auto e = external.find(o.id); e != external.end()) tell(common, "IsExternal", e->second);
      // A bearing wall (耐力壁) put in on it, as the wall calculation has it; none: nothing is said of it.
      if (const auto bearing = construction::bearingWallsHosted(document, o.id); bearing.is_array() && !bearing.empty()) {
        tell(common, "LoadBearing", true);
        std::string which, where, ratios;
        bool verified = true;
        auto join = [](std::string& all, const std::string& one) {
          if (!one.empty()) all += (all.empty() ? "" : " / ") + one;
        };
        for (const auto& b : bearing) {
          join(which, b.value("kind_name", std::string()) + (b.contains("kind2_name") ? " + " + b.at("kind2_name").get<std::string>() : std::string()));
          join(where, b.value("from", std::string()) + " - " + b.value("to", std::string()));
          const auto row = construction::bearingWallKindRow(document, b.value("kind", std::string()));
          if (row.is_object() && row.contains("ratio") && row.at("ratio").is_number() && !b.contains("kind2_name")) {
            char r[32];
            std::snprintf(r, sizeof r, "%g", row.at("ratio").get<double>());
            join(ratios, r);
          }
          verified = verified && b.value("verified", false);
        }
        Values v;
        say(v, "Kind", which);
        say(v, "Between", where);
        say(v, "WallRatio", ratios);
        tell(v, "SpecificationVerified", verified);
        properties(o.id, element, "SketchBRep_BearingWall", v);
        ++summary.bearingWalls;
      }
      thermal(o, element, common);
      properties(o.id, element, "Pset_WallCommon", common);
      layered("IFCWALLTYPE", "NOTDEFINED");
      std::vector<int> q;
      if (const auto info = modeler.memberInfo(o.id)) {
        for (const auto& field : info->fields) {
          if (field.key == "length") q.push_back(length("Length", field.value));
          if (field.key == "thickness") q.push_back(length("Width", field.value));
          if (field.key == "height") q.push_back(length("Height", z1 - z0));
        }
      }
      q.push_back(volumeOf("NetVolume", solidVolume));
      quantities(o.id, element, "Qto_WallBaseQuantities", q);
      // Its openings: voids of the wall, each filled by a window or a door when it has a fitting.
      nlohmann::json fittings = nlohmann::json::object();
      if (const std::string stored = attribute(o, "opening_fittings"); !stored.empty()) {
        const auto parsed = nlohmann::json::parse(stored, nullptr, false);
        if (parsed.is_object()) fittings = parsed;
      }
      if (const auto openings = modeler.openings(o.id)) {
        for (const Modeler::OpeningInfo& op : *openings) {
          if (std::abs(op.normal.Z()) > 1e-6 || op.depth < 1.0) continue;
          // The opening stands on its own axes: x along the wall, y into it from the face it was cut from, z up; its
          // origin the lower corner at that face. The hole is its rectangle run through the wall.
          const gp_Dir along = gp::DZ().Crossed(op.normal);
          gp_Pnt corner = op.center.Translated(gp_Vec(along) * (-op.along / 2));
          corner.SetZ(op.bottom);
          const gp_Ax3 frame(corner, gp::DZ(), along);
          const std::string key = "opening:" + o.id + ":" + op.id;
          const int holePlacement = f.placement(placement, corner.Transformed(local), gp::DZ(), along.Transformed(local));
          // Lane slopewin1: a top edge that is not level: its outline (the profile's y runs down here: z = -y).
          int outline = 0;
          const bool raked = op.shape().raked();
          if (raked) {
            std::vector<int> points;
            for (const auto& [s, z] : op.shape().outline()) points.push_back(f.point2(s, -z));
            points.push_back(points.front());
            outline = f.add("IFCARBITRARYCLOSEDPROFILEDEF(.AREA.,$," + ref(f.add("IFCPOLYLINE(" + refs(points) + ")")) + ")");
          } else {
            outline = f.add("IFCRECTANGLEPROFILEDEF(.AREA.,$,$," + real(op.along) + "," + real(op.height) + ")");
          }
          const int across = f.add("IFCAXIS2PLACEMENT3D(" + ref(raked ? f.point(0, 0, 0) : f.point(op.along / 2, 0, op.height / 2)) + "," + ref(f.direction(0, 1, 0)) + "," +
                                   ref(f.direction(1, 0, 0)) + ")");
          const int holeShape =
              product({f.add("IFCEXTRUDEDAREASOLID(" + ref(outline) + "," + ref(across) + "," + ref(f.direction(0, 0, 1)) + "," + real(op.depth) + ")")}, "SweptSolid");
          const int opening = f.add("IFCOPENINGELEMENT(" + guid(key) + ",$," + text(op.name.empty() ? "Opening" : op.name) + ",$,$," +
                                    ref(holePlacement) + "," + ref(holeShape) + "," + text(op.id) + ",.OPENING.)");
          f.add("IFCRELVOIDSELEMENT(" + guid("void:" + key) + ",$,$,$," + ref(element) + "," + ref(opening) + ")");
          ++summary.openings;
          holes.push_back({o.id, op.id, opening, 0, op.center, op.normal, op.depth, op.bottom, op.height});
          const auto fitting = fittings.find(op.id);
          const std::string type = fitting != fittings.end() && fitting->is_object() ? fitting->value("type", std::string()) : std::string();
          if (type.empty() || type == "none") continue;
          // A fitting whose sill is on the floor is a door; above it, or a kind of window, a window.
          const bool door = draw::doorFitting(type, op.sill);
          // Its axes: y the way it opens (IFC tells left and right looking along it).
          const bool outward = door && fitting->value("swing", std::string("in")) == "out" &&
                               (type == "swing_single" || type == "swing_double" || type == "swing_unequal" || type == "folding");
          const gp_Ax3 fillFrame = outward ? gp_Ax3(corner.Translated(gp_Vec(along) * op.along), gp::DZ(), along.Reversed()) : frame;
          const int fillPlacement = outward ? f.placement(holePlacement, op.along, 0, 0, gp_Dir(-1, 0, 0)) : f.placement(holePlacement, 0, 0, 0);
          std::vector<int> parts;
          if (const auto found = fittingBodies.find({o.id, op.id}); found != fittingBodies.end())
            for (const auto& [part, compound] : found->second) {  // coloured as the screen shows them
              if (part == "cover") continue;  // lane fittings1: an element of its own, below
              const auto slash = part.find('/');
              const std::string finish = slash == std::string::npos ? std::string() : part.substr(slash + 1), what = part.substr(0, slash);
              const auto c = draw::fittingColor(what, finish);
              const int partStyle = styleOf(c.r, c.g, c.b, c.opacity, what == "glass" ? "Glass" : what == "leaf" ? "Leaf" : what == "trim" ? "Trim" : finish == "resin" ? "Resin" : what == "handle" ? "Handle" : "Frame");
              breps(compound.Moved(TopLoc_Location(into(fillFrame))), partStyle, parts);
            }
          const int fillShape = product(parts, "Brep");
          // Name: its mark (AW1, WD2, AW-1, ...); Description: its product number when given (docs/117).
          const auto marked = marks.find(o.id + ":" + op.id);
          const OpeningRow* row = marked == marks.end() ? nullptr : marked->second;
          const std::string name = row && !row->mark.empty() ? row->mark : (door ? "Door" : "Window");
          const std::string productNumber = row ? row->product : std::string();
          const std::string common = guid("fitting:" + key) + ",$," + text(name) + "," + word(productNumber) + "," + text(type) + "," + ref(fillPlacement) +
                                     "," + (fillShape ? ref(fillShape) : "$") + "," + text(op.id) + "," + real(op.height) + "," + real(op.width);
          std::string operation, own4;  // own4 (lane fittings1): the way of opening IFC has no word for
          const std::string slide = fitting->value("slide", std::string("left"));
          if (type == "shutter" || type == "hatch" || type == "sliding_pocket" || type == "sliding_triple" || (type == "folding" && fitting->value("fold", std::string()) == "both")) {
            if (type == "shutter" && fitting->value("form", std::string("roll")) == "overhead") own4 = "オーバーヘッドドア";
            else if (type == "hatch") own4 = "点検口";
            else if (type == "sliding_triple" && slide == "both" && door) own4 = "3枚引違い";
            operation = !door                    ? (type == "sliding_triple" ? "TRIPLE_PANEL_VERTICAL" : "SINGLE_PANEL")
                        : !own4.empty()          ? "USERDEFINED"
                        : type == "shutter"      ? "ROLLINGUP"
                        : type == "folding"      ? "DOUBLE_DOOR_FOLDING"
                        : slide == "right"       ? "SLIDING_TO_RIGHT"
                                                 : "SLIDING_TO_LEFT";
          } else if (door) {
            // The model tells a hinge as seen from the side the door opens to; IFC looks the way it opens, from the other.
            const bool hingeRight = fitting->value("hinge", std::string("left")) == "right", slideRight = fitting->value("slide", std::string("left")) == "right";
            const bool foldRight = (fitting->value("fold", std::string("left")) == "right") != outward;  // seen from the cut side
            operation = type == "swing_single"                              ? (hingeRight ? "SINGLE_SWING_LEFT" : "SINGLE_SWING_RIGHT")
                        : type == "swing_double" || type == "swing_unequal" ? "DOUBLE_DOOR_SINGLE_SWING"
                        : type == "folding"                                 ? (foldRight ? "FOLDING_TO_RIGHT" : "FOLDING_TO_LEFT")
                        : type == "sliding_single"                          ? (slideRight ? "SLIDING_TO_RIGHT" : "SLIDING_TO_LEFT")
                                                                            : "DOUBLE_DOOR_SLIDING";
          } else {
            operation = type == "sliding_double" || type == "sliding_bi" || type == "swing_double" ? "DOUBLE_PANEL_VERTICAL" : "SINGLE_PANEL";
          }
          const int fill = f.add((door ? "IFCDOOR(" + common + ",.DOOR.,." : "IFCWINDOW(" + common + ",.WINDOW.,.") + operation + ".," + word(own4) + ")");
          ++(door ? summary.doors : summary.windows);
          f.add("IFCRELFILLSELEMENT(" + guid("fill:" + key) + ",$,$,$," + ref(opening) + "," + ref(fill) + ")");
          storey.elements.push_back(fill);
          holes.back().fill = fill;
          // Lane fittings1: a 雨戸 or 窓シャッター: a shading device before the window.
          if (const std::string cover = fitting->value("cover", std::string()); !cover.empty())
            if (const auto found = fittingBodies.find({o.id, op.id}); found != fittingBodies.end() && found->second.count("cover")) {
              std::vector<int> its;
              breps(found->second.at("cover").Moved(TopLoc_Location(into(frame))), styleOf(0.55, 0.55, 0.57, 1.0, "Cover"), its);
              const std::string what = cover == "amado" ? "雨戸" : "窓シャッター";
              storey.elements.push_back(f.add("IFCSHADINGDEVICE(" + guid("cover:" + key) + ",$," + text(name + " " + what) + ",$," + text(what) + "," +
                                              ref(f.placement(holePlacement, 0, 0, 0)) + "," + ref(product(its, "Brep")) + "," + text(op.id) + ",.SHUTTER.)"));
            }
          // One type per mark, way of opening, size and product.
          const std::string typeKey = std::string(door ? "door" : "window") + ":" + name + "|" + type + "|" + operation + "|" + real(op.width) + "x" +
                                      real(op.height) + "|" + productNumber;
          typed(typeKey, fill, [&] {
            return f.add((door ? std::string("IFCDOORTYPE(") : std::string("IFCWINDOWTYPE(")) + guid("type:" + typeKey) + ",$," + text(name) + "," +
                         word(productNumber) + ",$,$,$,$," + text(type) + (door ? ",.DOOR.,." : ",.WINDOW.,.") + operation + ".,$," + word(own4) + ")");
          });
          // Its performance as given (set_opening_performance, set_opening_fire): only what is known.
          Values v, glazing, own, maker;
          if (row && !row->mark.empty()) say(v, "Reference", row->mark, "IFCIDENTIFIER");
          if (const auto e = external.find(o.id); e != external.end()) tell(v, "IsExternal", e->second);
          if (row) {
            say(v, "FireRating", row->fireSpec);
            if (row->uValue > 0) number(v, "ThermalTransmittance", row->uValue, "IFCTHERMALTRANSMITTANCEMEASURE");
            if (row->glassSolarGain >= 0 && row->glassSolarGain <= 1) number(glazing, "SolarHeatGainTransmittance", row->glassSolarGain, "IFCNORMALISEDRATIOMEASURE");
            if (row->solarGain >= 0 && row->solarGain <= 1) number(own, "SolarHeatGain", row->solarGain, "IFCNORMALISEDRATIOMEASURE");
            say(own, "Glass", row->glass);
            say(own, "Shading", row->shading);
            say(own, "PerformanceSource", row->performanceSource, "IFCTEXT");
            say(own, "FireCertification", row->fireCertification);
            say(own, "FireSource", row->fireSource, "IFCTEXT");
            say(own, "FittingName", row->fitting);
            say(maker, "ModelLabel", row->product);
          }
          properties(key, fill, door ? "Pset_DoorCommon" : "Pset_WindowCommon", v);
          properties(key, fill, "Pset_DoorWindowGlazingType", glazing);
          properties(key, fill, "SketchBRep_OpeningPerformance", own);
          properties(key, fill, "Pset_ManufacturerTypeInformation", maker);
          quantities("fitting:" + key, fill, door ? "Qto_DoorBaseQuantities" : "Qto_WindowBaseQuantities",
                     {length("Width", op.width), length("Height", op.height), area("Area", op.shape().area())});
        }
      }
    } else if (kind == "slab") {
      element = f.add("IFCSLAB(" + head + "$" + tail + ",.FLOOR.)");
      ++summary.slabs;
      quantities(o.id, element, "Qto_SlabBaseQuantities", {length("Width", z1 - z0), volumeOf("NetVolume", solidVolume)});
      Values common;
      if (usage) say(common, "Reference", usage->setName, "IFCIDENTIFIER");
      thermal(o, element, common);
      properties(o.id, element, "Pset_SlabCommon", common);
      layered("IFCSLABTYPE", "FLOOR");
    } else if (kind == "roof") {
      const auto roof = modeler.roofInfo(o.id);
      const std::string type = !roof ? "NOTDEFINED" : roof->spec.kind == "hip" ? "HIP_ROOF" : roof->spec.kind == "shed" ? "SHED_ROOF" : "GABLE_ROOF";
      element = f.add("IFCROOF(" + head + "$" + tail + ",." + type + ".)");
      ++summary.roofs;
      if (roof) quantities(o.id, element, "Qto_RoofBaseQuantities", {area("GrossArea", roof->slopeArea), area("ProjectedArea", roof->planArea)});
      Values common;
      if (usage) say(common, "Reference", usage->setName, "IFCIDENTIFIER");
      tell(common, "IsExternal", true);
      thermal(o, element, common);
      properties(o.id, element, "Pset_RoofCommon", common);
      layered("IFCROOFTYPE", type.c_str());
    } else if (kind == "stair") {
      // Its shape by its turns: winders or landings, a quarter turn or a half.
      const auto stair = modeler.stairInfo(o.id);
      std::string type = "NOTDEFINED";
      if (stair) {
        const int turns = stair->winders > 0 && stair->landings > 0 ? -1 : static_cast<int>(stair->spec.path.size()) - 2;
        const bool winding = stair->winders > 0;
        if (turns == 0) type = "STRAIGHT_RUN_STAIR";
        else if (turns == 1) type = winding ? "QUARTER_WINDING_STAIR" : "QUARTER_TURN_STAIR";
        else if (turns == 2) type = stair->flights == 2 ? (winding ? "HALF_WINDING_STAIR" : "HALF_TURN_STAIR")
                                                         : (winding ? "TWO_QUARTER_WINDING_STAIR" : "TWO_QUARTER_TURN_STAIR");
      }
      element = f.add("IFCSTAIR(" + head + "$" + tail + ",." + type + ".)");
      ++summary.stairs;
      if (stair) {
        Values v;
        v.emplace_back("NumberOfRiser", "IFCCOUNTMEASURE(" + std::to_string(stair->risers) + ")");
        v.emplace_back("NumberOfTreads", "IFCCOUNTMEASURE(" + std::to_string(stair->treads) + ")");
        if (stair->riser > 0) number(v, "RiserHeight", stair->riser, "IFCPOSITIVELENGTHMEASURE");
        if (stair->goingMin > 0 && std::abs(stair->goingMax - stair->goingMin) < 0.5) number(v, "TreadLength", stair->goingMin, "IFCPOSITIVELENGTHMEASURE");
        properties(o.id, element, "Pset_StairCommon", v);
      }
    } else if (kind == "canopy") {
      // A canopy (docs/147): a slab of its own kind, connected to the wall it stands out from (docs/155).
      element = f.add("IFCSLAB(" + head + text("CANOPY") + tail + ",.USERDEFINED.)");
      ++summary.canopies;
      quantities(o.id, element, "Qto_SlabBaseQuantities", {length("Width", z1 - z0), volumeOf("NetVolume", solidVolume)});
      if (const std::string host = attribute(o, "host"); !host.empty()) canopies.push_back({o.id, host, element});
    } else if (kind == "balcony") {
      // A balcony (docs/163, docs/167): its floor a slab of its own kind, its rail a railing, its
      // posts columns, connected to the wall it stands out from. Moved or reshaped by hand: one slab.
      const auto& parts = *balcony;
      const TopLoc_Location moved(local);
      element = f.add("IFCSLAB(" + head + text("BALCONY") + tail + ",.USERDEFINED.)");
      ++summary.balconies;
      if (!parts) summary.notes.push_back("Balcony '" + o.name + "': " + parts.error() + " - written as one slab");
      std::vector<int> others;
      if (parts && !parts->rail.IsNull())
        if (const int railShape = shapeOf(parts->rail.Moved(moved), style)) {
          const int rail = f.add("IFCRAILING(" + guid("rail:" + o.id) + ",$," + text(shownName(o.name) + " 手すり") + ",$,$," + ref(placement) + "," + ref(railShape) +
                                 "," + text(o.id + ":rail") + ",.GUARDRAIL.)");
          ++summary.railings;
          storey.elements.push_back(rail);
          others.push_back(rail);
        }
      if (parts && !parts->posts.IsNull()) {
        int n = 0;
        for (TopExp_Explorer e(parts->posts, TopAbs_SOLID); e.More(); e.Next(), ++n) {
          const int postShape = shapeOf(e.Current().Moved(moved), style);
          if (!postShape) continue;
          const int post = f.add("IFCCOLUMN(" + guid("post:" + o.id + ":" + std::to_string(n)) + ",$," + text(shownName(o.name) + " 柱 " + std::to_string(n + 1)) +
                                 ",$," + text("balcony_post") + "," + ref(placement) + "," + ref(postShape) + "," + text(o.id + ":post") + ",.COLUMN.)");
          ++summary.columns;
          storey.elements.push_back(post);
          others.push_back(post);
        }
      }
      for (std::size_t i = 0; i < others.size(); ++i)
        f.add("IFCRELCONNECTSELEMENTS(" + guid("balcony:" + o.id + ":" + std::to_string(i)) + ",$,$,$,$," + ref(element) + "," + ref(others[i]) + ")");
      quantities(o.id, element, "Qto_SlabBaseQuantities", {volumeOf("NetVolume", geom::volume(parts ? parts->floor : world))});
      if (const std::string host = attribute(o, "host"); !host.empty()) canopies.push_back({o.id, host, element});
    } else if (kind == "ceiling") {
      // A ceiling board (docs/123): a covering of its room (docs/127).
      element = f.add("IFCCOVERING(" + head + "$" + tail + ",.CEILING.)");
      ++summary.coverings;
      Values common;
      thermal(o, element, common);
      properties(o.id, element, "Pset_CoveringCommon", common);
      if (const std::string roomId = attribute(o, "room"); !roomId.empty()) ceilings.emplace_back(roomId, element);
    } else if (kind == "foundation_pile") {
      // Lane pile1 (docs/lanes/pile1.md): a pile (基礎ぐい) of a foundation plan; how it is made is not told (NOTDEFINED).
      element = f.add("IFCPILE(" + head + text(kind) + tail + ",.NOTDEFINED.,$)");
      ++summary.piles;
    } else if (known) {
      const std::string entity = known->entity;
      const std::string start = entity + "(" + head + text(known->objectType ? known->objectType : kind) + tail;
      const std::string predefined = std::string(",.") + known->predefined + ".";
      element = f.add(entity == "IFCMECHANICALFASTENER" ? start + ",$,$" + predefined + ")"
                      : entity == "IFCWINDOW"           ? start + ",$,$" + predefined + ",$,$)"
                                                        : start + predefined + ")");
      ++(entity == "IFCCOLUMN"   ? summary.columns
         : entity == "IFCBEAM"   ? summary.beams
         : entity == "IFCMEMBER" ? summary.members
         : entity == "IFCPLATE"  ? summary.plates
         : entity == "IFCFOOTING" ? summary.footings
         : entity == "IFCSLAB"   ? summary.slabs
         : entity == "IFCWINDOW" ? summary.windows
         : entity == "IFCCOVERING" ? summary.coverings
         : entity == "IFCMECHANICALFASTENER" || entity == "IFCDISCRETEACCESSORY" ? summary.hardware
                                                                                : summary.others);
      // What it is called in the set names: Pset_ColumnCommon, Qto_ColumnBaseQuantities ...
      const char* family = entity == "IFCCOLUMN" ? "Column" : entity == "IFCBEAM" ? "Beam" : entity == "IFCMEMBER" ? "Member" : entity == "IFCPLATE" ? "Plate"
                           : entity == "IFCFOOTING" ? "Footing" : entity == "IFCSLAB" ? "Slab" : nullptr;
      const bool linear = entity == "IFCCOLUMN" || entity == "IFCBEAM" || entity == "IFCMEMBER";
      // Its material: the timber given for its role, or what its class says; the kind of steel or concrete is not told.
      const std::string materialClass = attribute(o, "material_class");
      int material = 0;
      std::string materialName;
      if (kind == "floor_sheathing") material = materialOf(materialName = "床合板（規格は未入力）", "wood");
      else if (construction::materialWithPart(kind) && !attribute(o, "frame_key").empty())  // lane roofparts1: as given
        material = materialOf(materialName = attribute(o, "part_material").empty() ? std::string(kind == "fascia" ? "鼻隠し" : "野地板") + "（材料は未入力）" : attribute(o, "part_material"), "wood");
      else if (materialClass == "timber" || (materialClass.empty() && timberGiven(kind) && design && sawn(design->section)))
        material = timberOf(kind), materialName = "timber:" + kind;  // lane codereview2: not the line's number: the GlobalIds stay
      else if (materialClass == "steel") material = materialOf(materialName = "鋼材（鋼種は未入力）", "steel");
      else if (materialClass == "rc") material = materialOf(materialName = "鉄筋コンクリート（強度は未入力）", "concrete");
      else if (look) material = materialOf(materialName = look->name);
      Values common;
      if (design) {
        const std::string section = geom::sectionName(design->section);
        say(common, "Reference", section, "IFCIDENTIFIER");
        if (linear) {
          const int profile = profileOf(design->section);
          const std::string key = "profile:" + entity + "|" + known->predefined + "|" + kind + "|" + section + "|" + real(design->section.width) + "x" +
                                  real(design->section.depth) + "|" + materialName;
          int& set = materials[key + "#set"];
          int& use = materials[key + "#use"];
          if (!set) {
            const int one = f.add("IFCMATERIALPROFILE(" + text(section) + ",$," + (material ? ref(material) : std::string("$")) + "," + ref(profile) + ",$,$)");
            set = f.add("IFCMATERIALPROFILESET(" + text(section) + ",$," + refs({one}) + ",$)");
            use = f.add("IFCMATERIALPROFILESETUSAGE(" + ref(set) + ",5,$)");  // 5: the axis runs through the section's middle
          }
          const int setId = set;
          associate(key, use, element);
          typed(key, element, [&] {
            const int type = f.add(entity + "TYPE(" + guid("type:" + key) + ",$," + text(kind + " " + section) + ",$,$,$,$,$," +
                                   (known->objectType ? text(known->objectType) : text(kind)) + ",." + known->predefined + ".)");
            associate("type:" + key, setId, type);
            return type;
          });
          hasMaterial = true;
          ++summary.sections;
        }
      }
      if (entity == "IFCCOLUMN" || (entity == "IFCBEAM" && kind != "joist") || kind == "foundation_stem" || kind == "foundation_footing")
        tell(common, "LoadBearing", true);
      if (material && !hasMaterial) {
        associate("material:" + materialName, material, element);
        hasMaterial = true;
      }
      if (family) {
        thermal(o, element, common);  // a foundation's stem may be insulated
        properties(o.id, element, std::string("Pset_") + family + "Common", common);
        std::vector<int> q;
        if (linear && design) {
          q.push_back(length("Length", design->length));
          if (const double a = sectionArea(design->section); a > 0) q.push_back(area("CrossSectionArea", a));
        } else if (entity == "IFCSLAB") {
          q.push_back(length("Width", z1 - z0));
        } else if (entity == "IFCPLATE" && design) {
          q.push_back(length("Width", std::min({design->section.width, design->section.depth, design->length})));
        }
        q.push_back(volumeOf("NetVolume", solidVolume));
        quantities(o.id, element, (std::string("Qto_") + family + "BaseQuantities").c_str(), q);
      }
      if (construction::materialWithPart(kind) && !attribute(o, "frame_key").empty()) {  // lane roofmat1: as given (the 材料 is above)
        Values v;
        say(v, "Finish", attribute(o, "part_finish"));
        say(v, "Fixing", attribute(o, "part_fixing"));
        if (!v.empty()) properties(o.id, element, "SketchBRep_RoofPart", v);
      }
      // A mark of where hardware goes, its product not chosen: said on the element, never as a product.
      if (attribute(o, "display_only") == "true") {
        Values v;
        tell(v, "PlaceholderOnly", true);
        say(v, "SelectionState", attribute(o, "selection_state"));
        properties(o.id, element, "SketchBRep_Hardware", v);
        unselected = true;
      }
    } else {
      element = f.add("IFCBUILDINGELEMENTPROXY(" + head + word(kind) + tail + ",.NOTDEFINED.)");
      ++summary.proxies;
      proxy = true;
    }
    // Lane exchange2: how much there is of the solids IFC4 has no volume for (a roof, a stair, a covering, the fill), and of the parts with no
    // class of their own, as the model's own lists count them.
    const bool noVolumeOfItsOwn = kind == "roof" || kind == "stair" || kind == "ceiling" ||
                                  (known && (std::string(known->entity) == "IFCCOVERING" || std::string(known->entity) == "IFCGEOGRAPHICELEMENT"));
    if ((proxy || noVolumeOfItsOwn) && solidVolume > 1 && TopExp_Explorer(world, TopAbs_SOLID).More())
      quantities("volume:" + o.id, element, proxy ? "Qto_BuildingElementProxyQuantities" : "SketchBRep_Quantities", {volumeOf("NetVolume", solidVolume)});
    storey.elements.push_back(element);
    written[o.id] = element;
    if (!hasMaterial && look && !look->name.empty()) associate("material:" + look->name, materialOf(look->name), element);
  }
  for (const Standing& s : canopies) {
    const auto wall = written.find(s.host);
    if (wall == written.end()) continue;
    f.add("IFCRELCONNECTSELEMENTS(" + guid("canopy:" + s.host + ":" + s.id) + ",$,$,$,$," + ref(wall->second) + "," + ref(s.element) + ")");
  }
  if (unselected) summary.notes.push_back("Hardware whose product is not chosen is written as a place marker (SketchBRep_Hardware.PlaceholderOnly)");
  if (timberMissing) summary.notes.push_back("The timber's species is not given (set_structural_materials): written as not given");

  // --- the services: fixtures, devices, pipes and cables (their places, no solids: the model has none) ---
  for (const FixtureInfo& fixture : fixturesIn(document)) {
    const Object* o = document.find(fixture.id);
    if (!o || !document.isVisible(fixture.id)) continue;
    Storey& storey = storeyAt(fixture.position.Z());
    const gp_Dir back = fixture.front.Reversed();  // y to its back, so its front looks along -y
    const gp_Ax3 frame(fixture.position, gp::DZ(), back.Crossed(gp::DZ()));
    const int placement = f.placement(storey.placement, fixture.position.X(), fixture.position.Y(), fixture.position.Z() - storey.elevation, frame.XDirection());
    std::string shape = "$";
    if (const auto outline = fixture.outline(); outline.size() >= 3) {
      std::vector<int> points;
      for (const gp_Pnt& p : outline) {
        const gp_Pnt q = p.Transformed(into(frame));
        points.push_back(f.point2(q.X(), q.Y()));
      }
      points.push_back(points.front());
      const int rep = f.add("IFCSHAPEREPRESENTATION(" + ref(planContext) + ",'FootPrint','Curve2D'," + refs({f.add("IFCPOLYLINE(" + refs(points) + ")")}) + ")");
      shape = ref(f.add("IFCPRODUCTDEFINITIONSHAPE($,$," + refs({rep}) + ")"));
    }
    const std::string& k = fixture.kind;
    const char* type = k == "unit_bath" ? "BATH" : k == "toilet" ? "TOILETPAN" : k == "washbasin" ? "WASHHANDBASIN" : k == "kitchen" ? "SINK" : "USERDEFINED";
    const int element = f.add("IFCSANITARYTERMINAL(" + guid("object:" + o->id) + ",$," + text(shownName(o->name)) + ",$," + text(k) + "," + ref(placement) + "," + shape +
                              "," + text(o->id) + ",." + type + ".)");
    storey.elements.push_back(element);
    ++summary.fixtures;
    Values v, maker;
    if (const FixtureProduct* p = fixture.product) {
      say(maker, "ModelReference", p->model);
      say(maker, "ModelLabel", p->label);
      if (p->width > 0) number(v, "Width", p->width, "IFCPOSITIVELENGTHMEASURE");
      if (p->depth > 0) number(v, "Depth", p->depth, "IFCPOSITIVELENGTHMEASURE");
      if (p->height > 0) number(v, "Height", p->height, "IFCPOSITIVELENGTHMEASURE");
    } else {
      say(maker, "ModelReference", fixture.productId);
    }
    properties(o->id, element, "SketchBRep_Fixture", v);
    properties(o->id, element, "Pset_ManufacturerTypeInformation", maker);
  }
  std::map<std::string, LightDevice> lights;
  for (const LightDevice& l : lightDevicesIn(document)) lights.emplace(l.id, l);
  const auto roomTops = roomCeilings(document);
  for (const Modeler::DeviceInfo& device : Modeler::devicesIn(document)) {
    const Object* o = document.find(device.id);
    if (!o || !document.isVisible(device.id)) continue;
    Storey& storey = storeyAt(deviceStoreyZ(roomTops, device.position));
    const ElementKind type = deviceKind(device.kind, device.fuel);
    const auto light = lights.find(device.id);
    gp_Dir along = gp::DX();  // y the way it faces, or the way its air goes
    if (light != lights.end() && light->second.front) along = light->second.front->Crossed(gp::DZ());
    else if (device.airflow) along = device.airflow->Crossed(gp::DZ());
    const int placement = f.placement(storey.placement, device.position.X(), device.position.Y(), device.position.Z() - storey.elevation, along);
    const int element = f.add(std::string(type.entity) + "(" + guid("object:" + o->id) + ",$," + text(shownName(o->name)) + "," + word(device.note) + "," +
                              text(type.objectType ? type.objectType : device.kind) + "," + ref(placement) + ",$," + text(o->id) +
                              (*type.predefined ? std::string(",.") + type.predefined + ".)" : std::string(")")));
    storey.elements.push_back(element);
    ++summary.devices;
    Values v;
    say(v, "Kind", device.kind);
    say(v, "Mount", device.mount);
    say(v, "Fuel", device.fuel);
    if (device.heat) number(v, device.fuel == "kerosene" ? "FuelConsumption_kg_h" : "HeatOutput_kW", *device.heat, "IFCREAL");
    if (device.flowM3h) number(v, "Airflow_m3_h", *device.flowM3h, "IFCREAL");
    say(v, "AirflowSource", device.flowSource, "IFCTEXT");
    if (light != lights.end()) {
      const LightDevice& l = light->second;
      if (l.count > 1) v.emplace_back("Count", "IFCINTEGER(" + std::to_string(l.count) + ")");
      if (l.earth) tell(v, "Earth", true);
      if (l.weatherproof) tell(v, "Weatherproof", true);
      if (l.guide) tell(v, "HeightIsGuide", true);
      say(v, "Product", l.product);
    }
    properties(o->id, element, "SketchBRep_Device", v);
  }
  std::map<std::string, std::vector<int>> systems;
  for (const PipeRun& run : pipeRunsIn(document)) {
    const Object* o = document.find(run.id);
    if (!o || !document.isVisible(run.id) || run.points.size() < 2) continue;
    double lowest = run.points.front().Z();
    for (const gp_Pnt& p : run.points) lowest = std::min(lowest, p.Z());
    Storey& storey = storeyAt(lowest);
    std::vector<gp_Pnt> points;
    for (const gp_Pnt& p : run.points) points.push_back(p.Transformed(lowered(storey.elevation)));
    const int shape = f.add("IFCPRODUCTDEFINITIONSHAPE($,$," + refs({line3(points)}) + ")");
    const bool cable = run.system == "power", duct = run.system == "duct";  // lane refcompare5
    const int element = f.add(std::string(cable ? "IFCCABLESEGMENT(" : duct ? "IFCDUCTSEGMENT(" : "IFCPIPESEGMENT(") + guid("object:" + o->id) + ",$," + text(shownName(o->name)) + "," + word(run.note) +
                              "," + text(run.system) + "," + ref(f.placement(storey.placement, 0, 0, 0)) + "," + ref(shape) + "," + text(o->id) +
                              (cable ? ",.CABLESEGMENT.)" : ",.RIGIDSEGMENT.)"));
    storey.elements.push_back(element);
    systems[run.system].push_back(element);
    ++summary.pipes;
    Values v;
    say(v, "Size", run.size);
    say(v, "Place", run.place);
    say(v, "Slope", run.slope);
    if (run.proposed) tell(v, "ProposedRoute", true);  // the app's proposal, not a person's
    properties(o->id, element, "SketchBRep_PipeRun", v);
    quantities(o->id, element, cable ? "Qto_CableSegmentBaseQuantities" : duct ? "Qto_DuctSegmentBaseQuantities" : "Qto_PipeSegmentBaseQuantities", {length("Length", run.length)});
  }
  for (const auto& [system, elements] : systems) {
    const char* type = system == "service"     ? "WATERSUPPLY"
                       : system == "water"     ? "DOMESTICCOLDWATER"
                       : system == "hot_water" ? "DOMESTICHOTWATER"
                       : system == "drain"     ? "DRAINAGE"
                       : system == "vent"      ? "VENT"
                       : system == "gas"       ? "GAS"
                       : system == "power"     ? "ELECTRICAL"
                       : system == "duct"      ? "VENTILATION"
                       : system == "refrigerant" ? "REFRIGERATION"
                                               : "NOTDEFINED";
    const int entity = f.add("IFCDISTRIBUTIONSYSTEM(" + guid("system:" + system) + ",$," + text(runSystemLabel(system)) + ",$," + text(system) + ",$,." + type + ".)");
    f.add("IFCRELASSIGNSTOGROUP(" + guid("rel:system:" + system) + ",$,$,$," + refs(elements) + ",$," + ref(entity) + ")");
    f.add("IFCRELSERVICESBUILDINGS(" + guid("rel:serves:" + system) + ",$,$,$," + ref(entity) + "," + refs({building}) + ")");
  }

  // --- rooms as spaces ---
  for (const RoomInfo& room : modeler.rooms()) {
    if (!room.closed || !room.problem.empty()) {
      summary.notes.push_back("Room '" + room.name + "' is not exported: " + (room.closed ? room.problem : "not enclosed by walls"));
      continue;
    }
    Storey& storey = storeyOf(room.level, room.at.Z(), room.at.Z());
    // Up to the next level; without one above, 2400 (said in the notes).
    double height = 2400.0;
    bool assumed = true;
    for (const Storey& s : storeys)
      if (s.elevation > room.at.Z() + 1.0) {
        height = s.elevation - room.at.Z();
        assumed = false;
        break;
      }
    if (assumed) summary.notes.push_back("Room '" + room.name + "': no level above it, its space is 2400 high");
    const std::vector<gp_Pnt>& outline = room.innerKnown ? room.inner : room.centre;
    std::vector<int> points;
    for (const gp_Pnt& p : outline) points.push_back(f.point2(p.X(), p.Y()));
    points.push_back(points.front());
    const int profile = f.add("IFCARBITRARYCLOSEDPROFILEDEF(.AREA.,$," + ref(f.add("IFCPOLYLINE(" + refs(points) + ")")) + ")");
    const int at = f.add("IFCAXIS2PLACEMENT3D(" + ref(f.point(0, 0, room.at.Z() - storey.elevation)) + "," + ref(f.direction(0, 0, 1)) + "," +
                         ref(f.direction(1, 0, 0)) + ")");
    const int solid = f.add("IFCEXTRUDEDAREASOLID(" + ref(profile) + "," + ref(at) + "," + ref(f.direction(0, 0, 1)) + "," + real(height) + ")");
    const int shape = product({solid}, "SweptSolid");
    const int placement = f.placement(storey.placement, 0, 0, 0);
    // Its use and finishes (docs/115, docs/117): the use as its object type, the finishes in
    // Pset_SpaceCoveringRequirements, the ceiling height as a quantity.
    const Object* marker = document.find(room.id);
    const RoomFinish finish = marker ? roomFinishOf(*marker) : RoomFinish{};
    const int space = f.add("IFCSPACE(" + guid("object:" + room.id) + ",$," + text(room.name) + ",$," + word(finish.use) + "," + ref(placement) + "," +
                            ref(shape) + "," + text(room.name) + ",.ELEMENT.,.SPACE.,$)");
    std::vector<int> q = {area("GrossFloorArea", room.centreArea), length("Height", height)};
    if (room.innerKnown) {
      q.push_back(area("NetFloorArea", room.innerArea));
      q.push_back(length("NetPerimeter", room.innerPerimeter));
    }
    if (finish.ceilingHeight > 0) q.push_back(length("FinishCeilingHeight", finish.ceilingHeight));
    quantities(room.id, space, "Qto_SpaceBaseQuantities", q);
    Values coverings, own;
    say(coverings, "FloorCovering", finish.floor);
    say(coverings, "WallCovering", finish.wall);
    say(coverings, "CeilingCovering", finish.ceiling);
    say(coverings, "SkirtingBoard", finish.skirting);
    say(coverings, "Molding", finish.cornice);
    properties(room.id, space, "Pset_SpaceCoveringRequirements", coverings);
    say(own, "FloorBase", finish.floorBase);  // 下地
    say(own, "WallBase", finish.wallBase);
    say(own, "CeilingBase", finish.ceilingBase);
    if (finish.floorOffset) number(own, "FloorOffsetFromStorey", *finish.floorOffset, "IFCLENGTHMEASURE");
    if (finish.slopedCeiling) tell(own, "CeilingFollowsRoof", true);
    if (finish.noCeiling) tell(own, "NoCeiling", true);
    properties(room.id, space, "SketchBRep_Room", own);
    storey.spaces.push_back(space);
    ++summary.spaces;
    std::vector<int> covered;
    for (const auto& [roomId, covering] : ceilings)
      if (roomId == room.id) covered.push_back(covering);
    if (!covered.empty()) f.add("IFCRELCOVERSSPACES(" + guid("rel:covers:" + room.id) + ",$,$,$," + ref(space) + "," + refs(covered) + ")");
    // What is around it: its walls, and their doors, windows and plain openings that look into it.
    auto bounds = [&](const std::string& key, int element, const char* physical, const std::string& wall) {
      const auto e = external.find(wall);
      f.add("IFCRELSPACEBOUNDARY(" + guid("boundary:" + room.id + ":" + key) + ",$,$,$," + ref(space) + "," + ref(element) + ",$,." + physical + ".,." +
            (e == external.end() ? "NOTDEFINED" : e->second ? "EXTERNAL" : "INTERNAL") + ".)");
      ++summary.boundaries;
    };
    std::set<std::string> around;
    for (const ObjectId& wall : room.walls)
      if (const auto w = written.find(wall); w != written.end() && around.insert(wall).second) bounds(wall, w->second, "PHYSICAL", wall);
    for (const Hole& hole : holes) {
      if (!around.count(hole.host) || hole.bottom + hole.height < room.at.Z() || hole.bottom > room.at.Z() + height) continue;
      bool looksIn = false;
      for (const double s : {100.0, -hole.depth - 100.0}) {
        const gp_Pnt p = hole.center.Translated(gp_Vec(hole.normal) * s);
        looksIn = looksIn || within(outline, p.X(), p.Y());
      }
      if (looksIn) bounds(hole.host + ":" + hole.id, hole.fill ? hole.fill : hole.opening, hole.fill ? "PHYSICAL" : "VIRTUAL", hole.host);
    }
  }

  // --- grids ---
  for (const Object& o : document.objects()) {
    const GridSpec* grid = modeler.gridSpec(o.id);
    if (!grid || grid->x.empty() || grid->y.empty() || !document.isVisible(o.id)) continue;
    const gp_Trsf world = document.worldTransform(o);
    auto range = [](const std::vector<GridAxis>& axes) {
      double lo = 1e300, hi = -1e300;
      for (const GridAxis& a : axes) {
        lo = std::min(lo, a.offset);
        hi = std::max(hi, a.offset);
      }
      return std::make_pair(lo - 1500.0, hi + 1500.0);
    };
    const auto [x0, x1] = range(grid->x);
    const auto [y0, y1] = range(grid->y);
    Storey& storey = storeys.front();
    std::vector<int> lines;
    auto axis = [&](const GridAxis& a, bool alongY) {
      const gp_Pnt p = (alongY ? gp_Pnt(a.offset, y0, 0) : gp_Pnt(x0, a.offset, 0)).Transformed(world);
      const gp_Pnt q = (alongY ? gp_Pnt(a.offset, y1, 0) : gp_Pnt(x1, a.offset, 0)).Transformed(world);
      lines.push_back(f.add("IFCPOLYLINE(" + refs({f.point2(p.X(), p.Y()), f.point2(q.X(), q.Y())}) + ")"));
      return f.add("IFCGRIDAXIS(" + text(a.name) + "," + ref(lines.back()) + ",.T.)");
    };
    std::vector<int> us, vs;
    for (const GridAxis& a : grid->x) us.push_back(axis(a, true));
    for (const GridAxis& a : grid->y) vs.push_back(axis(a, false));
    const int placement = f.placement(storey.placement, 0, 0, -storey.elevation);
    // Its lines as a drawing too: viewers show a grid by it.
    const int set = f.add("IFCGEOMETRICCURVESET(" + refs(lines) + ")");
    const int rep = f.add("IFCSHAPEREPRESENTATION(" + ref(planContext) + ",'FootPrint','GeometricCurveSet'," + refs({set}) + ")");
    storey.elements.push_back(f.add("IFCGRID(" + guid("object:" + o.id) + ",$," + text(shownName(o.name)) + ",$,$," + ref(placement) + "," +
                                    ref(f.add("IFCPRODUCTDEFINITIONSHAPE($,$," + refs({rep}) + ")")) + "," + refs(us) + "," + refs(vs) + ",$,.RECTANGULAR.)"));
    ++summary.grids;
  }

  // --- what is of each type and material, and in each storey ---
  for (const auto& [key, type] : types)
    f.add("IFCRELDEFINESBYTYPE(" + guid("rel:type:" + key) + ",$,$,$," + refs(type.elements) + "," + ref(type.entity) + ")");
  summary.types = static_cast<int>(types.size());
  for (const auto& [key, material] : associations)
    f.add("IFCRELASSOCIATESMATERIAL(" + guid("rel:material:" + key) + ",$,$,$," + refs(material.elements) + "," + ref(material.entity) + ")");
  for (const Storey& s : storeys) {
    if (!s.elements.empty())
      f.add("IFCRELCONTAINEDINSPATIALSTRUCTURE(" + guid("rel:contains:" + s.id) + ",$,$,$," + refs(s.elements) + "," + ref(s.entity) + ")");
    if (!s.spaces.empty()) f.add("IFCRELAGGREGATES(" + guid("rel:spaces:" + s.id) + ",$,$,$," + ref(s.entity) + "," + refs(s.spaces) + ")");
  }
  if (heatSaid) summary.notes.push_back("ThermalTransmittance of walls, floors and roofs is the app's reference value, not the official calculation");
  if (meshedAny) summary.notes.push_back("Curved faces are written as triangles");
  if (summary.fixtures + summary.devices + summary.pipes > 0)
    summary.notes.push_back("Fixtures, devices, pipes and cables are written by their places and lines: the model has no solids of them");
  if (summary.skipped > 0)
    summary.notes.push_back(std::to_string(summary.skipped) + " visible objects without volume (lines, faces, notes) are not exported");
  const int elements = static_cast<int>(written.size()) + summary.fixtures + summary.devices + summary.pipes + summary.spaces + summary.grids;
  if (elements == 0) return R::failure("Nothing to export: the model has no solids, rooms or grids");

  // --- the file ---
  std::time_t now = std::time(nullptr);
  char stamp[32] = "1970-01-01T00:00:00";
  if (const std::tm* utc = std::gmtime(&now)) std::strftime(stamp, sizeof stamp, "%Y-%m-%dT%H:%M:%S", utc);
  std::ostringstream out;
  out << "ISO-10303-21;\nHEADER;\n"
      << "FILE_DESCRIPTION(('ViewDefinition [DesignTransferView_V1.0]'),'2;1');\n"
      << "FILE_NAME(" << text(fileName) << ",'" << stamp << "',(''),(''),'SketchBRep','SketchBRep','');\n"
      << "FILE_SCHEMA(('IFC4'));\nENDSEC;\nDATA;\n";
  for (std::size_t i = 0; i < f.lines.size(); ++i) out << '#' << (i + 1) << '=' << f.lines[i] << ";\n";
  out << "ENDSEC;\nEND-ISO-10303-21;\n";
  if (summaryOut) *summaryOut = summary;
  return out.str();
}

Result<IfcSummary> exportIfc(const Modeler& modeler, const std::string& path) {
  using R = Result<IfcSummary>;
  std::string name = path;
  if (const auto slash = name.find_last_of("/\\"); slash != std::string::npos) name = name.substr(slash + 1);
  IfcSummary summary;
  const auto content = ifcText(modeler, name, &summary);
  if (!content) return R::failure(content.error());
  if (const Status written = writeWholeFile(path, content.value()); !written) return R::failure(written.message());
  return summary;
}

}  // namespace sbr::doc
