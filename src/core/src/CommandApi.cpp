#include <ctime>
#include "sbr/doc/Region.h"
#include "sbr/doc/FinishLaying.h"  // lane fitout1
#include "sbr/doc/RegionOrdinances.h"  // docs/lanes/region2.md
#include "sbr/doc/RegionValues.h"  // lane region1
#include "sbr/doc/PermitChanges.h"  // lane change1
#include "sbr/doc/SashCatalog.h"  // docs/lanes/sash.md
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/Fixtures.h"  // docs/lanes/fixtures.md
#include "sbr/doc/Lighting.h"
#include "sbr/doc/ExteriorDevices.h"  // lane exterior3
#include "sbr/doc/Switchboard.h"  // docs/lanes/light1.md
#include "sbr/doc/Mep.h"  // docs/lanes/mep1.md
#include "sbr/doc/AtticStorage.h"  // docs/lanes/rebarloft.md
#include "sbr/doc/SheetAgreement.h"  // lane energyfix
#include "sbr/doc/PipeSleeves.h"  // lane elevparts1
#include "sbr/doc/SiteFit.h"  // lane sitefix1
#include "sbr/doc/SheetScales.h"  // lane hfinish
#include "sbr/doc/LabelEdits.h"   // lane f6
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"  // lane wallsfirst2
#include "sbr/doc/SeismicLoad.h"  // docs/lanes/seismic1.md
#include "sbr/doc/BeamHoles.h"  // lane finishspec1
#include "sbr/doc/FinishMaterials.h"
#include "sbr/doc/SpecInputs.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/PermitApplication.h"  // lane forms1
#include "sbr/doc/OtherLaws.h"  // lane otherlaw1
#include "sbr/doc/SlopedCeiling.h"  // lane nobori4
#include "sbr/doc/VentOutlets.h"  // lane drawpolish1
#include "sbr/doc/VentilationBasis.h"
#include "sbr/doc/VentilationCalc.h"
#include "sbr/doc/EnvelopeInputs.h"  // docs/lanes/energy1.md
#include "sbr/doc/DetailInputs.h"  // lane partdetail2
#include "sbr/doc/EarthFloor.h"  // docs/lanes/doma.md
#include "sbr/doc/LoweredFloor.h"
#include "sbr/doc/Porch.h"  // docs/lanes/porch.md
#include "sbr/doc/PlanPlaces.h"  // docs/lanes/houses5.md
#include "sbr/doc/Zoning.h"  // lane sitedraw
#include "sbr/doc/DistrictPlan.h"  // lane district
#include "sbr/doc/OpeningFrame.h"  // docs/lanes/smallfix6.md
#include "sbr/doc/BayWindow.h"  // docs/lanes/baywindow.md
#include "sbr/doc/OpeningTop.h"  // docs/lanes/slopewin1.md
#include "sbr/doc/EnvelopePerformance.h"  // docs/lanes/energy2b.md
#include "sbr/doc/EnergyDocuments.h"  // docs/lanes/energy3.md
#include "sbr/doc/EnergyWeb.h"  // docs/lanes/energy4.md
#include "sbr/doc/EnergyHouse.h"  // docs/lanes/energy5.md
#include "sbr/doc/EnergyHouseCandidates.h"  // docs/lanes/energy6.md
#include "sbr/doc/EnergyHouseHistory.h"  // docs/lanes/energy6.md
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/FireEnvelope.h"  // docs/lanes/fire.md
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/EditEffects.h"  // lane effects1
#include "sbr/doc/DrawingStyle.h"  // docs/lanes/drawsmall.md
#include "sbr/doc/WorkGrid.h"  // C9-1 (docs/lanes/ux4.md)
#include "sbr/doc/SectionDetails.h"  // docs/lanes/kanabakari.md
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/IntakeSheets.h"
#include "HeightTwoApi.h"  // docs/lanes/height2.md
#include "RoofPartsApi.h"  // docs/lanes/roofparts1.md
#include "sbr/Interference.h"  // lane smalltools
#include "sbr/doc/SelectionTools.h"  // lane smalltools
#include "PointRef.h"  // docs/lanes/pointref.md
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/GroundStress.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/Loads.h"  // docs/lanes/loads.md
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/MemberCheck.h"  // docs/lanes/member1.md  // docs/lanes/beamcheck.md
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/FireCompartments.h"
#include "sbr/doc/RegionalRules.h"  // docs/lanes/smallfix4.md
#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionWall.h"
#include "sbr/RoofTypes.h"  // docs/lanes/rooflayers.md
#include "sbr/doc/Roofing.h"  // docs/lanes/smallrules.md
#include "sbr/doc/SheetNotes.h"  // docs/lanes/sheetnotes.md
#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionDiagnostics.h"
#include "sbr/doc/Overlays.h"  // lane visual1
#include "sbr/ConstructionAssist.h"
#include "sbr/ConstructionCheck.h"
#include "sbr/api/CommandApi.h"
#include "sbr/FittingExtras.h"  // lane fittings1
#include "sbr/OpeningSymbols.h"
#include "sbr/doc/IfcExport.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionRoofParts.h"  // lane roofmat1
#include "sbr/ConstructionFrame.h"
#include "sbr/FrameJoints.h"  // lane frame238 (B)
#include "sbr/BearingWall.h"  // lane bearingwall (M-5)
#include "sbr/BearingWallLayout.h"  // lane wallsfirst2
#include "sbr/DeviceFit.h"  // lane wallsfirst2
#include "sbr/SiteFitFix.h"  // lane sitefix1b
#include "sbr/StructureFixes.h"  // lane fix1
#include "sbr/WallFrame.h"  // lane wallframe (M-6)
#include "sbr/LayoutStorey.h"  // lane layout1
#include "sbr/WallTypes.h"  // lane layout1
#include "sbr/FrameMemberNotes.h"  // lane gui2
#include "sbr/InputGuard.h"  // lane robust1
#include "sbr/FileWrite.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/KernelError.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"
#include "sbr/geom/Surfaces.h"
#include <limits>
#include <TopExp_Explorer.hxx>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <unordered_map>
#include <stdexcept>

#include <nlohmann/json.hpp>

#include <BRepTools.hxx>
#include <Standard_Failure.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRep_Tool.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>

#include "sbr/doc/ChangeSummary.h"
#include "sbr/doc/ConstructionSet.h"  // lane ceiling1
#include "sbr/doc/SubmissionSet.h"  // lane submitset
#include "sbr/doc/SitePassage.h"  // lane refcompare1
#include "sbr/doc/SiteMarkers.h"  // lane refcompare2
#include "sbr/doc/SmokeWindowless.h"  // lane smoke2
#include "sbr/doc/WindLoad.h"  // lane wind1
#include "CommandHelp.h"  // lane mcpwalk1
#include "CommandHints.h"
#include "AuditReads.h"
#include "KeptInputs.h"  // lane mcpaudit2
#include "ToldBeside.h"  // lane fuzz1
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include "sbr/geom/FaceRef.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"

// Lane f6: the views of the drawing set kept between the commands of the AI (Schedules.h DrawingSetCache): a word moved by hand
// and the sheet checked again lays the papers out again without computing the views again. Lane perfdrawings: the app's
// one cache (F6 and the set written from the File menu make it through the same).
static std::shared_ptr<sbr::doc::DrawingSetCache> apiDrawingSetCache() { return sbr::doc::sharedDrawingSetCache(); }

namespace sbr::api {
namespace {

using json = nlohmann::json;
using doc::ObjectId;

// Thrown for invalid requests; turned into {"ok": false, "error": ...}.
struct ApiError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

constexpr double kDegree = M_PI / 180.0;

// --- argument helpers -------------------------------------------------------------

const json& arg(const json& args, const char* key) {
  if (!args.contains(key)) throw ApiError(std::string("missing argument '") + key + "'");
  return args.at(key);
}

double number(const json& args, const char* key) {
  const json& v = arg(args, key);
  if (!v.is_number()) throw ApiError(std::string("'") + key + "' must be a number");
  return v.get<double>();
}

double numberOr(const json& args, const char* key, double fallback) {
  return args.contains(key) ? number(args, key) : fallback;
}

std::vector<double> numbersOr(const json& args, const char* key) {
  std::vector<double> out;
  if (!args.contains(key)) return out;
  const json& v = args.at(key);
  if (!v.is_array()) throw ApiError(std::string("'") + key + "' must be an array of numbers");
  for (const json& n : v) {
    if (!n.is_number()) throw ApiError(std::string("'") + key + "' must be an array of numbers");
    out.push_back(n.get<double>());
  }
  return out;
}

std::string text(const json& args, const char* key) {
  const json& v = arg(args, key);
  if (!v.is_string()) throw ApiError(std::string("'") + key + "' must be a string");
  return v.get<std::string>();
}
// Lane loadsets1: the loads' inputs' text for `parts` {key: {row} | {n_m2, source} | null}, over what stands when `keep`.
std::string loadChoicesText(const doc::Document& document, const json& parts, bool keep) {
  if (!parts.is_object()) throw ApiError("parts は {部位: {row} か {n_m2, source}} の object です");
  std::vector<std::pair<std::string, doc::LoadChoice>> choices;
  if (keep)
    for (const auto& given : doc::loadInputsOf(document))
      if (!parts.contains(given.first)) choices.push_back(given);
  for (const auto& [key, j] : parts.items()) {
    if (keep && j.is_null()) continue;  // taken back
    if (!j.is_object()) throw ApiError(key + ": {row} か {n_m2, source} の object です");
    doc::LoadChoice c;
    c.row = j.value("row", std::string());
    if (j.contains("n_m2") && !j.at("n_m2").is_null()) c.value = number(j, "n_m2");
    c.source = j.value("source", std::string());
    choices.emplace_back(key, c);
  }
  const auto checked = doc::loadInputsText(choices);
  if (!checked) throw ApiError(checked.error());
  return *checked;
}

// Lane wallsfirst2: a gable roof over an L, T or U as it came out: the sides a gable stands at, and where two of them meet at one
// corner (each wing's ridge run to the end of the plan). The lower ridge then comes out of the other wing's slope there and nothing
// under it carries it: said, with the gable_sides that make a hip of the corner. Empty for a plain rectangle.
json roofGableEnds(const geom::RoofSpec& spec, const TopoDS_Shape& solid) {
  const std::size_t n = spec.outline.size();
  if (spec.kind != "gable" || n < 5 || solid.IsNull()) return json();
  double area = 0;
  for (std::size_t i = 0; i < n; ++i) area += spec.outline[i].X() * spec.outline[(i + 1) % n].Y() - spec.outline[(i + 1) % n].X() * spec.outline[i].Y();
  std::vector<bool> gable(n, false);
  for (TopExp_Explorer v(solid, TopAbs_VERTEX); v.More(); v.Next()) {
    const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
    if (p.Z() < spec.height + 1.0) continue;  // the ridges' ends stand above the walls' tops, the eaves below them
    for (std::size_t i = 0; i < n; ++i) {
      const gp_Pnt &a = spec.outline[i], &b = spec.outline[(i + 1) % n];
      const double length = std::hypot(b.X() - a.X(), b.Y() - a.Y());
      if (length < 1.0) continue;
      const double along = ((p.X() - a.X()) * (b.X() - a.X()) + (p.Y() - a.Y()) * (b.Y() - a.Y())) / length;
      double out = ((p.X() - a.X()) * (b.Y() - a.Y()) - (p.Y() - a.Y()) * (b.X() - a.X())) / length;
      if (area < 0) out = -out;
      if (std::abs(out - spec.gableEave) < 1.0 && along > 1.0 && along < length - 1.0) gable[i] = true;
    }
  }
  std::vector<bool> crossed(n, false);
  json sides = json::array(), corners = json::array(), rest = json::array();
  for (std::size_t i = 0; i < n; ++i) {
    if (gable[i]) sides.push_back(i);
    if (gable[i] && gable[(i + 1) % n]) {
      crossed[i] = crossed[(i + 1) % n] = true;
      corners.push_back({spec.outline[(i + 1) % n].X(), spec.outline[(i + 1) % n].Y()});
    }
  }
  if (sides.empty()) return json();
  json out = {{"sides", sides}};
  if (corners.empty()) return out;
  for (std::size_t i = 0; i < n; ++i)
    if (gable[i] && !crossed[i]) rest.push_back(i);
  if (rest.empty()) {  // every gable is at such a corner (a plain L): the ends of its wings, each beside a side that runs to an inner corner
    const auto inner = [&](std::size_t i) {
      const gp_Pnt &a = spec.outline[(i + n - 1) % n], &b = spec.outline[i % n], &c = spec.outline[(i + 1) % n];
      return ((b.X() - a.X()) * (c.Y() - b.Y()) - (b.Y() - a.Y()) * (c.X() - b.X())) * area < 0;
    };
    std::vector<bool> end(n, false);
    for (std::size_t i = 0; i < n; ++i) end[i] = !inner(i) && !inner(i + 1) && (inner(i + 2) || inner(i + n - 1));
    for (std::size_t i = 0; i < n; ++i)
      if (end[i] && !end[(i + 1) % n] && !end[(i + n - 1) % n]) rest.push_back(i);
  }
  out["crossed_corners"] = corners;
  out["to_confirm"] = "同じ角の 2 辺に妻が並んでいます。低い方の棟が、もう一方の棟の屋根の斜面から角の近くで突き出し、その棟を受ける材が無くなりがちです（check_structure の COM-02）。"
                      + std::string(rest.empty() ? "妻にする辺（gable_sides）を選んで作り直します。" : "角を隅棟で納めるなら、屋根を消して try を足してもう 1 回作ります。") +
                      "どちらの形にするかは人が決めます";
  if (!rest.empty()) out["try"] = {{"gable_sides", rest}};
  return out;
}

std::string textOr(const json& args, const char* key, const std::string& fallback) {
  return args.contains(key) ? text(args, key) : fallback;
}

// Lane pointref: the model the running command reads references in (set by run()); its hooks (defined below).
thread_local const doc::Modeler* tRefModeler = nullptr;
const pointref::Hooks& refHooks();

gp_XYZ xyz(const json& v, const char* key) {
  // Lane pointref: a point / vector written as a reference to the model ({"id", "corner"}, {"from", "to"}, ...).
  if (v.is_object() && tRefModeler) {
    return pointref::isVectorKey(key) ? pointref::vector(v, refHooks(), key).XYZ() : pointref::point(v, refHooks(), key).XYZ();
  }
  if (!v.is_array()|| v.size() != 3 || !v[0].is_number() || !v[1].is_number() || !v[2].is_number()) {
    throw ApiError(std::string("'") + key + "' must be [x, y, z]");
  }
  return gp_XYZ(v[0].get<double>(), v[1].get<double>(), v[2].get<double>());
}

gp_Pnt point(const json& args, const char* key) { return gp_Pnt(xyz(arg(args, key), key)); }

// Lane pointref: a move's vector as `key`, or as 'from' and 'to' (points or references): to - from.
gp_Vec vectorArg(const json& args, const char* key) {
  if (args.contains(key)) {
    if (args.contains("from") || args.contains("to")) throw ApiError(std::string("give '") + key + "' or 'from' and 'to', not both");
    return gp_Vec(xyz(args.at(key), key));
  }
  if (args.contains("from") != args.contains("to")) throw ApiError("'from' and 'to' go together (the move is to - from)");
  if (!args.contains("from")) throw ApiError(std::string("missing argument '") + key + "' (or 'from' and 'to')");
  return gp_Vec(point(args, "from"), point(args, "to"));
}

// Lane pointref: a plan point [x, y] (z = 0) or a point reference (its x, y and z); `shape` says the form on error.
gp_Pnt planAt(const json& v, const char* key, const char* shape) {
  if (v.is_object()) return gp_Pnt(xyz(v, key));
  if (!v.is_array() || v.size() < 2 || !v[0].is_number() || !v[1].is_number()) throw ApiError(shape);
  return gp_Pnt(v[0].get<double>(), v[1].get<double>(), 0.0);
}

// The roof sizes given in `a` put into `s` (the others stay).
void roofArgs(const json& a, geom::RoofSpec& s) {
  if (a.contains("kind")) s.kind = text(a, "kind");
  if (a.contains("ridge")) s.ridge = text(a, "ridge");
  if (a.contains("height")) s.height = number(a, "height");
  if (a.contains("pitch")) s.pitch = number(a, "pitch");
  if (a.contains("eave")) s.eave = number(a, "eave");
  if (a.contains("gable_eave")) s.gableEave = number(a, "gable_eave");
  if (a.contains("thickness")) s.thickness = number(a, "thickness");
  if (a.contains("fall")) {
    const json& v = a.at("fall");
    if (!v.is_array() || v.size() < 2 || !v[0].is_number() || !v[1].is_number()) throw ApiError("'fall' is [x, y]");
    s.fallX = v[0].get<double>();
    s.fallY = v[1].get<double>();
  }
  // docs/138: the gable sides of an outline with slanted sides (0-based); a new outline without
  // them: chosen again.
  if (a.contains("gable_sides")) {
    const json& v = a.at("gable_sides");
    if (!v.is_array()) throw ApiError("'gable_sides' is a list of side numbers (0: from corner 0 to corner 1)");
    s.gableSides.clear();
    for (const json& g : v) {
      if (!g.is_number_integer()) throw ApiError("'gable_sides' is a list of side numbers (0: from corner 0 to corner 1)");
      s.gableSides.push_back(g.get<int>());
    }
  } else if (a.contains("outline")) {
    s.gableSides.clear();
  }
  // docs/161: sides against a higher wall ("auto" is worked out by the command itself).
  if (a.contains("wall_sides") && !a.at("wall_sides").is_string()) {
    const json& v = a.at("wall_sides");
    const char* shape = "'wall_sides' is a list of side numbers (0: from corner 0 to corner 1) or \"auto\"";
    if (!v.is_array()) throw ApiError(shape);
    s.wallSides.clear();
    for (const json& g : v) {
      if (!g.is_number_integer()) throw ApiError(shape);
      s.wallSides.push_back(g.get<int>());
    }
  } else if (a.contains("outline") && !a.contains("wall_sides")) {
    s.wallSides.clear();
  }
  // C1-1: holes in the outline ([[x, y], ...] each: roof all round what stands there); a new outline without them: none.
  if (a.contains("holes")) {
    const char* shape = "'holes' is a list of outlines, each a list of [x, y] points";
    if (!a.at("holes").is_array()) throw ApiError(shape);
    s.holes.clear();
    for (const json& hole : a.at("holes")) {
      if (!hole.is_array()) throw ApiError(shape);
      std::vector<gp_Pnt> points;
      for (const json& p : hole) {
        if (!p.is_array() || p.size() < 2 || !p[0].is_number() || !p[1].is_number()) throw ApiError(shape);
        points.emplace_back(p[0].get<double>(), p[1].get<double>(), 0.0);
      }
      s.holes.push_back(std::move(points));
    }
  } else if (a.contains("outline")) {
    s.holes.clear();
  }
  // docs/160: sides with a pitch / an overhang of their own; the list replaces the one before.
  if (a.contains("sides")) {
    const json& v = a.at("sides");
    const char* shape = "'sides' is a list of {side, pitch, eave} (side 0: from corner 0 to corner 1; pitch and eave may be left out)";
    if (!v.is_array()) throw ApiError(shape);
    s.sidePitch.clear();
    s.sideEave.clear();
    for (const json& one : v) {
      if (!one.is_object() || !one.contains("side") || !one.at("side").is_number_integer()) throw ApiError(shape);
      for (const auto& [key, value] : one.items())
        if (key != "side" && key != "pitch" && key != "eave") throw ApiError(shape);
      const int side = one.at("side").get<int>();
      if (one.contains("pitch")) {
        if (!one.at("pitch").is_number()) throw ApiError(shape);
        s.sidePitch[side] = one.at("pitch").get<double>();
      }
      if (one.contains("eave")) {
        if (!one.at("eave").is_number()) throw ApiError(shape);
        s.sideEave[side] = one.at("eave").get<double>();
      }
    }
  } else if (a.contains("outline")) {
    s.sidePitch.clear();
    s.sideEave.clear();
  }
}

// docs/161: 'wall_sides': "auto": the sides lying along walls that stand higher than the roof.
void wallSidesAuto(const doc::Modeler& m, const json& a, geom::RoofSpec& s) {
  if (!a.contains("wall_sides") || !a.at("wall_sides").is_string()) return;
  if (a.at("wall_sides").get<std::string>() != "auto") throw ApiError("'wall_sides' is a list of side numbers (0: from corner 0 to corner 1) or \"auto\"");
  s.wallSides = m.roofSidesAtWalls(s);
}

// Lane wallsfirst2: the wall a balcony goes on by the point given (as place_openings finds it): the one drawn wall standing at
// the height of its floor whose line runs within 1 m of the point, the nearest.
std::string balconyHostAt(const doc::Modeler& m, const json& a) {
  if (!a.contains("at") || !a.contains("top"))
    throw ApiError("バルコニーの付く壁を 'host'（壁の id）で指すか、'at'（壁の近くの [x, y]。出る側に）と 'top'（床の高さ）を両方書きます");
  const gp_Pnt at = planAt(a.at("at"), "at", "'at' is [x, y] or a point reference");
  const double top = number(a, "top");
  std::string best;
  double nearest = 1000.0 + 1e-6;
  bool two = false;
  for (const doc::Object& o : m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall") continue;
    if (!m.balconyNear(o.id, gp_Pnt(at.X(), at.Y(), 0.0))) continue;
    const Bnd_Box box = m.document().worldBounds(o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    if (top < z0 - 400 || top > z1 - 400) continue;  // the storey's own wall, not the one under it
    const double away = std::hypot(std::max({x0 - at.X(), 0.0, at.X() - x1}), std::max({y0 - at.Y(), 0.0, at.Y() - y1}));
    if (away < nearest - 1.0) nearest = away, best = o.id, two = false;
    else if (away < nearest + 1.0 && !best.empty()) two = true;
  }
  if (best.empty())
    throw ApiError("'at' から 1 m までの所に、'top' の高さに立つ壁がありません。壁に近い点にするか、'host' で壁を指します（query_objects {attributes: {kind: \"wall\"}}）");
  if (two) throw ApiError("'at' の近くに壁が 2 枚あります。壁の端から離れた点にするか、'host' で壁を指します");
  return best;
}

// docs/163: the balcony sizes given in `a` put into `s` (the others stay).
void balconyArgs(const doc::Modeler& m, const json& a, doc::Modeler::BalconySpec& s) {
  if (a.contains("at")) {
    const gp_Pnt at = planAt(a.at("at"), "at", "'at' is [x, y] or a point reference");
    const auto near = m.balconyNear(s.host, gp_Pnt(at.X(), at.Y(), 0.0));
    if (!near) throw ApiError(near.error());
    s.along = near->first;
    s.side = near->second;
  }
  if (a.contains("along")) s.along = number(a, "along");
  if (a.contains("side")) {
    if (!a.at("side").is_number_integer() || (a.at("side").get<int>() != 1 && a.at("side").get<int>() != -1)) throw ApiError("'side' is 1 or -1");
    s.side = a.at("side").get<int>();
  }
  if (a.contains("width")) s.width = number(a, "width");
  if (a.contains("depth")) s.depth = number(a, "depth");
  if (a.contains("top")) s.top = number(a, "top");
  if (a.contains("thickness")) s.thickness = number(a, "thickness");
  if (a.contains("rail")) s.rail = text(a, "rail");
  if (a.contains("rail_height")) s.railHeight = number(a, "rail_height");
  if (a.contains("floor_area")) s.floorArea = text(a, "floor_area");
  if (a.contains("posts")) {
    if (!a.at("posts").is_number_integer()) throw ApiError("'posts' is 0 or 2 to 6");
    s.posts = a.at("posts").get<int>();
  }
  if (a.contains("post_size")) s.postSize = number(a, "post_size");
  if (a.contains("wrap")) s.wrap = text(a, "wrap");
  if (a.contains("wrap_length")) s.wrapLength = number(a, "wrap_length");
  if (a.contains("waterproof")) s.waterproof = text(a, "waterproof");  // lane persona3a (K-11)
  if (a.contains("drain")) s.drain = text(a, "drain");
  if (doc::letterCount(s.waterproof) > 120 || doc::letterCount(s.drain) > 120) throw ApiError("'waterproof' and 'drain' are at most 120 characters");  // lane houses5
}

json balconyJson(const std::string& id, const doc::Modeler::BalconySpec& s) {
  return json{{"id", id}, {"host", s.host}, {"along", s.along}, {"side", s.side}, {"width", s.width}, {"depth", s.depth}, {"top", s.top},
              {"thickness", s.thickness}, {"rail", s.rail}, {"rail_height", s.railHeight}, {"floor_area", s.floorArea},
              {"posts", s.posts}, {"post_size", s.postSize}, {"wrap", s.wrap}, {"wrap_length", s.wrapLength},
              {"waterproof", s.waterproof}, {"drain", s.drain}};  // lane persona3a (K-11)
}

// The stair sizes given in `a` put into `s` (the others stay).
void stairArgs(const json& a, geom::StairSpec& s) {
  if (a.contains("base")) s.base = number(a, "base");
  if (a.contains("rise")) s.rise = number(a, "rise");
  if (a.contains("top")) s.rise = number(a, "top") - s.base;
  if (a.contains("width")) s.width = number(a, "width");
  if (a.contains("risers")) s.risers = static_cast<int>(number(a, "risers"));
  if (a.contains("riser_limit")) s.riserLimit = number(a, "riser_limit");
  if (a.contains("style")) s.style = text(a, "style");
  if (a.contains("thickness")) s.thickness = number(a, "thickness");
  if (a.contains("handrail")) s.handrail = text(a, "handrail");
  if (a.contains("handrail_height")) s.handrailHeight = number(a, "handrail_height");
  if (a.contains("stringer")) s.stringer = text(a, "stringer");
  if (a.contains("stringer_thickness")) s.stringerThickness = number(a, "stringer_thickness");
  if (a.contains("stringer_style")) s.stringerStyle = text(a, "stringer_style");
  if (a.contains("riser_boards")) s.riserBoards = a.at("riser_boards").get<bool>();
  if (a.contains("riser_thickness")) s.riserThickness = number(a, "riser_thickness");
  if (a.contains("newels")) s.newels = a.at("newels").get<bool>();
  if (a.contains("newel_size")) s.newelSize = number(a, "newel_size");
  if (a.contains("nosing")) s.nosing = number(a, "nosing");
  if (a.contains("shape")) s.shape = text(a, "shape");
  if (a.contains("sweep")) s.sweep = number(a, "sweep");
  if (a.contains("turns")) {
    const json& v = a.at("turns");
    s.turns.clear();
    auto one = [](const json& t) {
      if (t.is_number_integer()) return t.get<int>();
      if (t.is_string() && t.get<std::string>() == "landing") return 1;
      throw ApiError("'turns': per turn 1 or \"landing\" (a flat landing), or 2 to 6 (winders: treads its corner is cut into)");
    };
    if (v.is_array()) for (const json& t : v) s.turns.push_back(one(t));
    else s.turns.push_back(one(v));
  }
}

json stairJson(const doc::StairInfo& r) {
  json path = json::array(), checks = json::array();
  for (const gp_Pnt& p : r.spec.path) path.push_back({p.X(), p.Y()});
  bool allOk = true;
  // Lane houses4: what is not ok said in words (which size, by how much, what to change): 「ng」 alone did not tell.
  const auto mm = [](double v) {
    char t[32];
    std::snprintf(t, sizeof t, "%.0f", v);
    return std::string(t);
  };
  json why = json::array();
  for (const auto& c : r.checks) {
    if (c.state != "ng") continue;
    if (c.item == "going")
      why.push_back("直の段の踏面の最小が " + mm(c.value) + " mm で、" + mm(c.limit) + " mm に足りません（直の段は " + mm(r.goingMin) + "〜" + mm(r.goingMax) +
                    " mm）。曲がり角と曲がり角の間に残る直の部分が短いと、そこの 1 段が狭くなります：path のその辺を width と同じか、width ＋ 150 以上にします（または width を変える）");
    else if (c.item == "winder_going")
      why.push_back("回り段の踏面（狭い方の端から 300 mm の所）が " + mm(c.value) + " mm で、" + mm(c.limit) +
                    " mm に足りません。turns（角を割る段の数）を減らします");
    else if (c.item == "riser")
      why.push_back("蹴上が " + mm(c.value) + " mm で、" + mm(c.limit) + " mm を超えます。risers を増やします");
    else if (c.item == "width")
      why.push_back("幅が " + mm(c.value) + " mm で、" + mm(c.limit) + " mm に足りません");
    else
      why.push_back(c.item + "：" + mm(c.value) + "（限度 " + mm(c.limit) + "）");
  }
  const double least = r.goingMin > 0 && r.winderGoing > 0 ? std::min(r.goingMin, r.winderGoing) : std::max(r.goingMin, r.winderGoing);
  for (const auto& c : r.checks) {
    checks.push_back({{"item", c.item}, {"value", c.value}, {"limit", c.limit}, {"state", c.state}});
    allOk &= c.state == "ok";
  }
  return json{{"path", path}, {"base", r.spec.base}, {"rise", r.spec.rise}, {"width", r.spec.width},
              {"risers", r.risers}, {"risers_automatic", r.spec.risers == 0}, {"riser_limit", r.spec.riserLimit},
              {"riser", r.riser}, {"treads", r.treads}, {"going_min", r.goingMin}, {"going_max", r.goingMax},
              {"winder_going", r.winderGoing}, {"walk_length", r.walkLength}, {"flights", r.flights},
              {"landings", r.landings}, {"winders", r.winders}, {"turns", r.spec.turns}, {"style", r.spec.style},
              {"thickness", r.spec.thickness}, {"handrail", r.spec.handrail}, {"handrail_height", r.spec.handrailHeight},
              {"stringer", r.spec.stringer}, {"stringer_thickness", r.spec.stringerThickness},
              {"stringer_style", r.spec.stringerStyle}, {"riser_boards", r.spec.riserBoards}, {"riser_thickness", r.spec.riserThickness},
              {"newels", r.spec.newels}, {"newel_size", r.spec.newelSize}, {"nosing", r.spec.nosing}, {"shape", r.spec.shape}, {"sweep", r.spec.sweep}, {"base_level", r.baseLevel}, {"top_level", r.topLevel},
              {"opened_slabs", r.openedSlabs}, {"checks", checks}, {"checks_all_ok", allOk}, {"tread_least", least}, {"why_not_ok", why},
              {"checks_basis",
               "Sizes for a house's own stair (not a shared stair of flats), Building Standards Act Enforcement Order "
               "arts. 23-25 as recorded in docs/103: riser <= 230, going >= 150 (winders: measured 300 from the narrow "
               "end, here as the chord of the tread's angle), width >= 750, a landing within every 4000 of height, a "
               "handrail on at least one side (none made here: not_evaluated, it may be made otherwise). "
               "not_evaluated = not measured here (clear width between finishes, landings of taller stairs): "
               "never a pass. Other uses of building have other sizes."}};
}

json flashingJson(const doc::RoofFlashingInfo& f) {  // C1-1: flash_roof, roof_info
  return json{{"flashing", f.id}, {"rise", f.rise}, {"width", f.width}, {"length", f.length / 1e3},
              {"level_length", f.levelLength / 1e3}, {"sloping_length", (f.length - f.levelLength) / 1e3},
              {"valley_length", f.valleyLength / 1e3}};
}

json roofJson(const doc::RoofInfo& r) {
  json outline = json::array();
  for (const gp_Pnt& p : r.spec.outline) outline.push_back({p.X(), p.Y()});
  json sides = json::array();
  for (const auto& [side, pitch] : r.spec.sidePitch) {
    json one{{"side", side}, {"pitch", pitch}};
    if (const auto it = r.spec.sideEave.find(side); it != r.spec.sideEave.end()) one["eave"] = it->second;
    sides.push_back(one);
  }
  for (const auto& [side, eave] : r.spec.sideEave)
    if (!r.spec.sidePitch.count(side)) sides.push_back({{"side", side}, {"eave", eave}});
  json out{{"kind", r.spec.kind}, {"outline", outline}, {"height", r.spec.height}, {"pitch", r.spec.pitch},
              {"eave", r.spec.eave}, {"gable_eave", r.spec.gableEave}, {"thickness", r.spec.thickness},
              {"ridge", r.spec.ridge}, {"fall", {r.spec.fallX, r.spec.fallY}}, {"gable_sides", r.spec.gableSides}, {"sides", sides}, {"wall_sides", r.spec.wallSides}, {"plan_area", r.planArea / 1e6},
              {"slope_area", r.slopeArea / 1e6}, {"ridge_height", r.ridgeHeight}, {"eave_height", r.eaveHeight},
              {"parts", r.parts}, {"level", r.level}};
  if (!r.joins.empty()) out["joined_with"] = r.joins;  // C1-1: roofs it meets (join_roofs)
  if (r.flashing) {  // C1-1: its flashing at the walls (flash_roof)
    out["flashing"] = flashingJson(*r.flashing);
    out["flashing"]["id"] = r.flashing->id;
    out["flashing"].erase("flashing");
  }
  if (!r.spec.holes.empty()) {  // C1-1: roof all round an upper storey
    json holes = json::array();
    for (const auto& hole : r.spec.holes) {
      json one = json::array();
      for (const gp_Pnt& p : hole) one.push_back({p.X(), p.Y()});
      holes.push_back(one);
    }
    out["holes"] = holes;
  }
  return out;
}

json roomJson(const doc::RoomInfo& r) {
  auto outline = [](const std::vector<gp_Pnt>& points) {
    json out = json::array();
    for (const gp_Pnt& p : points) out.push_back({p.X(), p.Y()});
    return out;
  };
  json j{{"name", r.name}, {"level", r.level}, {"at", {r.at.X(), r.at.Y(), r.at.Z()}}, {"closed", r.closed},
         {"problem", r.problem}, {"unreadable_walls", r.unreadableWalls}};
  if (!r.id.empty()) j["id"] = r.id;
  if (r.closed) {
    j["area_centre"] = r.centreArea / 1e6;
    j["area_inner"] = r.innerKnown ? json(r.innerArea / 1e6) : json(nullptr);
    j["inner_perimeter"] = r.innerKnown ? json(r.innerPerimeter) : json(nullptr);
    j["outline_centre"] = outline(r.centre);
    j["outline_inner"] = outline(r.inner);
    j["walls"] = r.walls;
    if (!r.lines.empty()) {  // lane refbuild2: parted from others by a room_line only
      j["lines"] = r.lines;
      json with = json::array();
      for (const auto& o : r.openTo) with.push_back({{"id", o.id}, {"name", o.name}});
      j["one_space_with"] = with;
      if (r.openUnnamed) j["space_not_named"] = true;
    }
  } else {
    json ends = json::array();
    for (const gp_Pnt& p : r.looseEnds) ends.push_back({p.X(), p.Y()});
    j["loose_ends"] = ends;
  }
  return j;
}

gp_Dir direction(const json& args, const char* key, const gp_Dir& fallback) {
  if (!args.contains(key)) return fallback;
  const gp_XYZ v = xyz(args.at(key), key);
  if (v.Modulus() < 1e-12) throw ApiError(std::string("'") + key + "' must not be zero");
  return gp_Dir(v);
}

// Lane houses4: a point on the site's boundary: as 'point', or [x, y] alone (its height is the boundary's there).
gp_Pnt boundaryPoint(const doc::Document& document, const json& args, const char* key) {
  const json& v = arg(args, key);
  if (!v.is_array() || v.size() != 2 || !v[0].is_number() || !v[1].is_number()) {
    if (v.is_array() && v.size() != 3) throw ApiError(std::string("'") + key + "' は敷地境界の上の点 [x, y]（または [x, y, z]、mm）です");
    return point(args, key);
  }
  const double x = v[0].get<double>(), y = v[1].get<double>();
  double z = 0.0, nearest = 1e300;
  if (const auto& site = document.settings().siteBoundary)
    if (const auto geometry = document.siteBoundaryGeometry(site->outline))
      for (const gp_Pnt& p : geometry->vertices)
        if (const double d = std::hypot(p.X() - x, p.Y() - y); d < nearest) nearest = d, z = p.Z();
  return gp_Pnt(x, y, z);
}

std::vector<std::array<gp_Pnt, 2>> confirmedNeighborEdges(const doc::Document& document, const json& args) {
  if (!args.at("boundaries").is_array()) throw ApiError("boundaries must be an array");
  std::vector<std::array<gp_Pnt, 2>> edges;
  for (const auto& edge : args.at("boundaries")) edges.push_back({boundaryPoint(document, edge, "start"), boundaryPoint(document, edge, "end")});
  return edges;
}

// Lane houses4: the object a reading command is asked about: 'id', or without one the only one of its kind; with more, the
// refusal lists them.
std::string idOrOnly(const doc::Modeler& m, const json& args, const std::string& kind, const std::string& word) {
  if (args.contains("id")) return text(args, "id");
  std::vector<const doc::Object*> found;
  for (const doc::Object& o : m.document().objects())
    if (const auto it = o.attributes.find("kind"); it != o.attributes.end() && it->second == kind) found.push_back(&o);
  if (found.size() == 1) return found.front()->id;
  if (found.empty()) throw ApiError(word + "がまだありません");
  std::string list;
  for (std::size_t i = 0; i < found.size() && i < 12; ++i) list += (i ? "、" : "") + found[i]->name + " = " + found[i]->id;
  throw ApiError(word + "が " + std::to_string(found.size()) + " つあります。'id' でどれかを指定します：" + list);
}

std::vector<gp_Pnt> points(const json& args, const char* key) {
  const json& v = arg(args, key);
  if (!v.is_array()) throw ApiError(std::string("'") + key + "' must be an array of points");
  std::vector<gp_Pnt> out;
  for (const json& p : v) out.emplace_back(xyz(p, key));
  return out;
}

std::vector<ObjectId> ids(const json& args, const char* key) {
  const json& v = arg(args, key);
  if (v.is_string()) return {v.get<std::string>()};
  if (!v.is_array()) throw ApiError(std::string("'") + key + "' must be an id or an array of ids");
  std::vector<ObjectId> out;
  for (const json& id : v) out.push_back(id.get<std::string>());
  return out;
}

doc::Color color(const json& args, const char* key) {
  const json& v = arg(args, key);
  if (v.is_string()) {
    const std::string s = v.get<std::string>();
    if (s.size() == 7 && s[0] == '#') {
      auto channel = [&](int i) { return std::stoi(s.substr(1 + 2 * i, 2), nullptr, 16) / 255.0; };
      return doc::Color{channel(0), channel(1), channel(2)};
    }
    throw ApiError("colour must be [r, g, b] (0..1) or \"#rrggbb\"");
  }
  const gp_XYZ c = xyz(v, key);
  return doc::Color{c.X(), c.Y(), c.Z()};
}

json toJson(const gp_Pnt& p) { return json::array({p.X(), p.Y(), p.Z()}); }

// A material named by its id or its (unique) name; "" = inherit.
std::string materialRef(const doc::Document& d, const json& args, const char* key) {
  const std::string v = text(args, key);
  if (v.empty() || d.findMaterial(v)) return v;
  std::string found;
  for (const doc::Material& m : d.materials()) {
    if (m.name != v) continue;
    if (!found.empty()) throw ApiError("several materials are named '" + v + "'; use the id");
    found = m.id;
  }
  if (found.empty()) throw ApiError("no material '" + v + "' (see list_materials)");
  return found;
}

json materialJson(const doc::Document& d, const std::string& id) {
  const doc::Material* m = d.findMaterial(id);
  if (!m) return nullptr;
  json j = {{"id", m->id},
            {"name", m->name},
            {"color", {m->color.r, m->color.g, m->color.b}},
            {"opacity", m->opacity},
            {"metallic", m->metallic},
            {"roughness", m->roughness},
            {"reflectance", m->reflectance}};
  if (m->texture) {
    j["texture"] = {{"image", m->texture->image},
                    {"width", m->texture->width},
                    {"height", m->texture->height},
                    {"colorize", m->texture->colorize}};
  }
  return j;
}
json toJson(const gp_XYZ& p) { return json::array({p.X(), p.Y(), p.Z()}); }

template <class T>
T must(Result<T> r) {
  if (!r) throw ApiError(r.error());
  return r.value();
}

void must(const Status& s) {
  if (!s) throw ApiError(s.message());
}

// Lane hdraw: what set_text_heights and text_heights return.
json textHeightsJson(const doc::Document& document) {
  const doc::TextHeights now = doc::textHeights(document);
  const auto style = json::parse(document.settings().drawingStyle, nullptr, false);
  const json chosen = style.is_object() && style.contains("text_heights") ? style.at("text_heights") : json::object();
  json out = json::array();
  for (const auto& [key, label] : doc::textHeightKinds())
    out.push_back({{"kind", key}, {"label", label}, {"height", doc::textHeightOf(now, key)}, {"given", chosen.contains(key)}});
  return json{{"heights", out}, {"leader_angle", doc::leaderAngle(document)}, {"leader_angles", doc::leaderAngles()}};
}

// Lane layout: what set_drawing_choices and drawing_choices return.
json drawingChoicesJson(const doc::Document& document) {
  const doc::DrawingChoices now = doc::drawingChoices(document);
  const auto style = json::parse(document.settings().drawingStyle, nullptr, false);
  json out = json::array();
  for (const doc::DrawingChoiceKind& k : doc::drawingChoiceKinds()) {
    json values = json::array();
    for (const auto& [value, label] : k.values) values.push_back({{"value", value}, {"label", label}});
    out.push_back({{"key", k.key}, {"label", k.label}, {"value", doc::drawingChoiceOf(now, k.key)},
                   {"given", style.is_object() && style.contains(k.key)}, {"values", values}});
  }
  return json{{"choices", out}};
}

#include "CommandApiFinish.inc"  // lane finishspec1

// docs/lanes/interior1.md: what spec_inputs and set_spec_inputs return.
json specInputsJson(const doc::Document& document) {
  const doc::SpecInputs now = doc::specInputsOf(document);
  json items = json::array(), rows = json::array(), missing = json::array();
  for (const doc::SpecInputField& f : doc::specInputFields()) {
    const auto it = now.items.find(f.key);
    items.push_back({{"key", f.key}, {"work", f.work}, {"item", f.item}, {"words", it == now.items.end() ? std::string() : it->second},
                     {"hint", f.hint}, {"always", f.always}});
  }
  for (const doc::SpecInputRow& r : now.rows) rows.push_back({{"work", r.work}, {"item", r.item}, {"words", r.words}});
  for (const doc::SpecOpenRow& r : doc::specOpenRows(document))
    missing.push_back({{"work", r.work}, {"item", r.item}, {"words", r.words}, {"window", r.place.window}, {"command", r.place.command}});
  return {{"items", std::move(items)}, {"rows", std::move(rows)}, {"clauses", specClausesJson(now.clauses)}, {"missing", std::move(missing)}};
}

// A6-6 (docs/lanes/kanabakari.md): what detail_drawings and set_detail_drawings return.
json detailDrawingsReport(const doc::Document& document) {
  const doc::DetailDrawings d = doc::detailDrawingsOf(document);
  json cuts = json::array();
  for (const auto& c : doc::kanabakariCuts(document))
    cuts.push_back({{"wall", c.wall}, {"name", c.wallName}, {"point", {c.point.X(), c.point.Y()}},
                    {"outward", {c.outward.X(), c.outward.Y()}}, {"chosen", c.chosen}, {"through_window", c.throughWindow}});
  json candidates = json::array();
  for (const auto& c : doc::kanabakariCandidates(document))
    candidates.push_back({{"id", c.wall}, {"name", c.wallName}, {"base", c.base}, {"length", c.length},
                          {"outward", {c.outward.X(), c.outward.Y()}}, {"through_window", c.throughWindow}});
  json rooms = json::array(), drawings = json::array();
  for (const auto& r : doc::interiorElevationCandidates(document)) rooms.push_back({{"id", r.id}, {"name", r.name}, {"level", r.level}});
  // The sheets' names without making the drawings (those are made with the set).
  {
    const auto all = doc::interiorElevationCandidates(document);
    for (const auto& id : d.elevationRooms)
      for (const auto& r : all)
        if (r.id == id) drawings.push_back({{"room", r.id}, {"name", "展開図（" + r.name + "）"}});
  }
  return json{{"kanabakari", {{"enabled", d.kanabakari}, {"walls", d.kanabakariWalls}, {"cuts", cuts}, {"candidates", candidates}}},
              {"interior_elevations", {{"rooms", d.elevationRooms}, {"drawings", drawings}, {"candidates", rooms}}}};
}

// 'openings' of an opening command on 'host': ids (text) or numbers from list_openings.
// Empty when the argument is absent (the commands then take every opening).
std::vector<std::size_t> openingNumbers(doc::Modeler& m, const json& a) {
  std::vector<std::size_t> which;
  if (!a.contains("openings")) return which;
  if (!a.at("openings").is_array()) throw ApiError("'openings' must be an array");
  for (const json& i : a.at("openings")) {
    if (i.is_string())
      which.push_back(must(m.openingIndices(text(a, "host"), {i.get<std::string>()})).front());
    else if (i.is_number_integer() && i.get<long long>() >= 1)
      which.push_back(i.get<std::size_t>());
    else
      throw ApiError("'openings' must be ids or numbers >= 1 from list_openings");
  }
  return which;
}

// --- object descriptions ---------------------------------------------------------------

json bounds(const TopoDS_Shape& shape) {
  const Bnd_Box box = geom::exactBounds(shape);
  if (box.IsVoid()) return nullptr;
  return json{{"min", toJson(box.CornerMin())}, {"max", toJson(box.CornerMax())}};
}

// Volume, area and bounds of local canonical shapes, computed once per
// shape: every placement of a component shares its shape, and unchanged
// objects keep theirs (the cache holds the shape, so entries never refer
// to a freed one). Bounded: cleared when it grows too large.
struct Measures {
  TopoDS_Shape shape;
  std::optional<double> volume, area;
  std::optional<Bnd_Box> box;  // exact, local coordinates

  double volumeValue() {
    if (!volume) volume = geom::volume(shape);
    return *volume;
  }
  double areaValue() {
    if (!area) area = geom::area(shape);
    return *area;
  }
  const Bnd_Box& boxValue() {
    if (!box) box = geom::exactBounds(shape);
    return *box;
  }
};

Measures& measuresOf(const TopoDS_Shape& local) {
  struct Key {
    const void* tshape;
    int orientation;
    bool operator==(const Key& o) const { return tshape == o.tshape && orientation == o.orientation; }
  };
  struct Hash {
    std::size_t operator()(const Key& k) const { return std::hash<const void*>()(k.tshape) ^ k.orientation; }
  };
  static std::unordered_map<Key, Measures, Hash> cache;
  const Key key{local.TShape().get(), static_cast<int>(local.Orientation())};
  auto it = cache.find(key);
  if (it != cache.end() && it->second.shape.Location().IsEqual(local.Location())) return it->second;
  if (cache.size() > 50000) cache.clear();
  Measures& m = cache[key];
  m = Measures{};
  m.shape = local;
  return m;
}

// Exact world bounds: shifted from the cached local box when the placement
// is a pure translation, recomputed otherwise.
json worldBounds(const doc::Document& d, const doc::Object& o) {
  if (o.shape.IsNull()) return nullptr;
  const gp_Trsf t = d.worldTransform(o);
  if (t.Form() == gp_Identity || t.Form() == gp_Translation) {
    const Bnd_Box& box = measuresOf(o.shape).boxValue();
    if (box.IsVoid()) return nullptr;
    const gp_Vec v = t.TranslationPart();
    return json{{"min", toJson(box.CornerMin().Translated(v))}, {"max", toJson(box.CornerMax().Translated(v))}};
  }
  return bounds(d.worldShape(o));
}

// A grid's lines (docs/43): by direction, in order of position, each with
// its id, name, position (from the grid's origin) and spacing from the one
// before.
json gridJson(const doc::GridSpec& spec) {
  auto axes = [](std::vector<doc::GridAxis> list) {
    std::sort(list.begin(), list.end(), [](const doc::GridAxis& a, const doc::GridAxis& b) { return a.offset < b.offset; });
    json out = json::array();
    for (std::size_t i = 0; i < list.size(); ++i) {
      json a = {{"id", list[i].id}, {"name", list[i].name}, {"position", list[i].offset}};
      if (i > 0) a["spacing"] = list[i].offset - list[i - 1].offset;
      out.push_back(a);
    }
    return out;
  };
  return json{{"x", axes(spec.x)}, {"y", axes(spec.y)}, {"label_offset", spec.labelOffset}};
}

// A4-1: the parts for the ground level from [{name, spans: [[from, to], ...]}], each point "P3", "P2+3000" or [X, Y].
std::vector<doc::SiteGroundZone> groundZonesFromJson(const std::vector<gp_Pnt>& vertices, const json& list) {
  if (!list.is_array()) throw std::runtime_error("zones must be an array");
  std::vector<doc::SiteGroundZone> zones;
  for (const auto& z : list) {
    doc::SiteGroundZone zone{z.value("name", std::string()), {}};
    if (!z.contains("spans") || !z.at("spans").is_array()) throw std::runtime_error("Each zone needs spans");
    for (const auto& span : z.at("spans")) {
      if (!span.is_array() || span.size() != 2) throw std::runtime_error("Each span must be [from, to]");
      std::array<double, 4> ends{};
      for (std::size_t k = 0; k < 2; ++k) {
        const auto& p = span[k];
        std::string words;
        if (p.is_string()) words = p.get<std::string>();
        else if (p.is_array() && p.size() == 2 && p[0].is_number() && p[1].is_number())
          words = "(" + json(p[0].get<double>()).dump() + ", " + json(p[1].get<double>()).dump() + ")";
        const auto at = must(doc::groundZonePoint(vertices, words.empty() ? p.dump() : words));
        ends[2 * k] = at[0];
        ends[2 * k + 1] = at[1];
      }
      zone.spans.push_back(ends);
    }
    zones.push_back(std::move(zone));
  }
  return zones;
}

json sunJson(const geom::SunSettings& s) {
  const geom::SunPosition p = geom::sunPosition(s);
  return {{"month", s.month},       {"day", s.day},
          {"hour", s.hour},         {"latitude", s.latitude},
          {"longitude", s.longitude}, {"time_zone", s.timeZone},
          {"north_angle", s.northAngle}, {"altitude", p.altitude},
          {"azimuth", p.azimuth},   {"toward_sun", p.towardSun},
          {"up", p.up()}};
}

// A4-4: a storey's basement judgement with its numbers.
json basementJson(const doc::BasementJudgement& j) {
  auto one = [](const doc::BasementAgainst& a) {
    json out{{"ground", a.ground}, {"ground_z", a.groundZ}, {"depth", a.depth}, {"ceiling_above_ground", a.ceilingAbove},
             {"basement", a.basement}, {"ceiling_1m_or_less", a.lowCeiling}};
    out["top_above_ground"] = a.topAbove ? json(*a.topAbove) : json(nullptr);
    return out;
  };
  json against = json::array();
  for (const auto& a : j.against) against.push_back(one(a));
  return {{"state", j.state}, {"basement", j.basement}, {"ceiling_1m_or_less", j.lowCeiling}, {"out_of_building_area", j.lowTop},
          {"used", j.used ? one(*j.used) : json(nullptr)}, {"against", against}, {"designation", j.designation},
          {"ground_zone", j.zone}, {"reasons", j.reasons}};
}

json levelsJson(const doc::Modeler& m) {
  json out = json::array();
  for (const doc::FloorLevel& l : m.levels()) {
    json level = {{"id", l.id}, {"name", l.name}, {"elevation", l.elevation}};
    if (!l.basement.empty()) level["basement"] = l.basement;        // A4-4
    if (!l.groundZone.empty()) level["ground_zone"] = l.groundZone;  // A4-4
    out.push_back(std::move(level));
  }
  return out;
}

json describeObject(const doc::Modeler& m, const doc::Object& o, bool withFaces) {
  const doc::Document& d = m.document();
  const TopoDS_Shape world = d.worldShape(o);
  json j = {{"id", o.id},
            {"name", doc::shownName(o.name)},  // lane wording2: 「Wall 27」 of an older file said 「壁 27」
            {"kind", doc::toString(o.kind())},
            {"tag", o.layer},
            {"visible", o.visible},
            {"color", [&] {
               const doc::Color c = d.displayColor(o);
               return json::array({c.r, c.g, c.b});
             }()},
            {"history", doc::describe(o.recipe)},
            {"bounds", worldBounds(d, o)}};
  if (!o.parent.empty()) j["parent"] = o.parent;
  if (o.locked) j["locked"] = true;  // docs/lanes/mcp-thick.md: set_locked's read-back
  if (!o.hiddenEdges.empty()) j["hidden_edges"] = doc::hiddenEdgeIndices(o);  // set_edges_hidden's (edge numbers)
  if (const auto soft = doc::softEdgeIndices(o); !soft.empty()) j["soft_edges"] = soft;  // lane intersect: soften_edges'
  if (!o.attributes.empty()) j["attributes"] = o.attributes;
  if (const doc::GridSpec* grid = m.gridSpec(o.id)) j["grid"] = gridJson(*grid);
  if (o.gridPin) {
    j["grid_pin"] = {{"grid", o.gridPin->grid},
                     {"start", {o.gridPin->startX, o.gridPin->startY}},
                     {"end", {o.gridPin->endX, o.gridPin->endY}}};
    if (!o.gridPin->startLevel.empty() || !o.gridPin->endLevel.empty()) {
      j["grid_pin"]["levels"] = {o.gridPin->startLevel, o.gridPin->endLevel};
    }
  }
  if (o.follow) {
    j["follow"] = {{"host", o.follow->host},
                   {"state", m.followState(o.id) == doc::Modeler::FollowState::Active ? "active" : "suspended"}};
  }
  j["material"] = o.material.empty() ? json(nullptr) : json(o.material);
  if (const std::string shown = d.inheritedMaterial(o); shown != o.material) j["inherited_material"] = shown;
  if (!o.faceMaterials.empty()) {
    const doc::FaceMaterialMap faces = doc::resolveFaceMaterials(o);
    json list = json::array();
    for (const auto& [index, material] : faces.faces) list.push_back({{"face", index}, {"material", material}});
    j["face_materials"] = list;
    if (faces.unresolved) j["unresolved_face_materials"] = faces.unresolved;
  }
  // Rigid placements keep volume and area: measured on the local shape.
  if (o.kind() == doc::ObjectKind::Solid) j["volume"] = measuresOf(o.shape).volumeValue();
  if (o.kind() == doc::ObjectKind::Face) j["area"] = measuresOf(o.shape).areaValue();
  if (const auto label = doc::annotationLabel(o.recipe)) j["text"] = label->text;
  json params = json::array();
  for (const doc::Parameter& p : m.parameters(o.id)) {
    params.push_back({{"key", p.key}, {"label", p.label}, {"value", p.value},
                      {"unit", p.isLength ? "mm" : "deg"}});
  }
  j["parameters"] = params;
  if (const auto* curve = std::get_if<doc::InterpolatedCurve>(&o.recipe.base); curve && withFaces) {  // lane mcpaudit1: set_curve_points'
    const gp_Trsf placed = d.worldTransform(o);
    json through = json::array();
    for (const gp_Pnt& p : curve->points) through.push_back(toJson(p.Transformed(placed)));
    j["curve_points"] = through;
  }
  if (withFaces && !world.IsNull()) {
    // Faces are numbered like the viewport does (TopExp map order, 1-based).
    TopTools_IndexedMapOfShape faces;
    TopExp::MapShapes(world, TopAbs_FACE, faces);
    json list = json::array();
    for (int i = 1; i <= faces.Extent(); ++i) {
      const TopoDS_Face face = TopoDS::Face(faces(i));
      json f = {{"index", i}, {"area", geom::area(face)}};
      if (const auto ref = geom::FaceRef::fromFace(face)) {
        f["normal"] = toJson(ref->normal.XYZ());
        f["centroid"] = toJson(ref->centroid);
      } else {
        f["planar"] = false;
      }
      list.push_back(f);
    }
    j["faces"] = list;
  }
  return j;
}

const doc::Object& object(const doc::Modeler& m, const ObjectId& id) {
  const doc::Object* o = m.document().find(id);
  if (!o) throw ApiError("no object with id '" + id + "'");
  return *o;
}

// Face selection: {"face": 3} (index from get_object),
// {"face": {"normal": [0,0,1]}} (the outermost planar face with that
// normal) or {"face": {"normal": [...], "near": [x,y,z]}} (of those facing
// that way, the one closest to the point). Ties are refused with the
// candidates' indices rather than one being picked arbitrarily.
TopoDS_Face selectFace(const doc::Modeler& m, const ObjectId& id, const json& selector) {
  const TopoDS_Shape world = m.document().worldShape(object(m, id));
  TopTools_IndexedMapOfShape faces;
  TopExp::MapShapes(world, TopAbs_FACE, faces);
  if (selector.is_number_integer()) {
    const int index = selector.get<int>();
    if (index < 1 || index > faces.Extent()) throw ApiError("face index out of range");
    return TopoDS::Face(faces(index));
  }
  if (selector.is_object() && selector.contains("normal")) {
    const gp_Dir wanted(xyz(selector.at("normal"), "normal"));
    const std::optional<gp_Pnt> near =
        selector.contains("near") ? std::optional<gp_Pnt>(gp_Pnt(xyz(selector.at("near"), "near"))) : std::nullopt;
    // Score: outermost (largest offset along the normal) or closest to the point.
    std::vector<std::pair<double, int>> scored;
    for (int i = 1; i <= faces.Extent(); ++i) {
      const TopoDS_Face face = TopoDS::Face(faces(i));
      const auto ref = geom::FaceRef::fromFace(face);
      if (!ref || ref->normal.Angle(wanted) > 1e-6) continue;
      double score = -gp_Vec(ref->centroid.XYZ()).Dot(gp_Vec(wanted));
      if (near) {
        BRepExtrema_DistShapeShape dist(BRepBuilderAPI_MakeVertex(*near).Vertex(), face);
        if (!dist.IsDone()) continue;
        score = dist.Value();
      }
      scored.emplace_back(score, i);
    }
    if (scored.empty()) throw ApiError("no planar face with that normal");
    std::sort(scored.begin(), scored.end());
    std::vector<int> tied;
    for (const auto& [score, index] : scored) {
      if (score - scored.front().first < 1e-3) tied.push_back(index);
    }
    if (tied.size() > 1) {
      std::string list;
      for (int i : tied) list += (list.empty() ? "" : ", ") + std::to_string(i);
      throw ApiError("ambiguous face: faces " + list + (near ? " are equally close to 'near'" : " are equally outermost") +
                     "; give the face index or add 'near': [x, y, z] (a point on the face you mean)");
    }
    return TopoDS::Face(faces(scored.front().second));
  }
  throw ApiError("'face' must be an index or {\"normal\": [x, y, z], \"near\": [x, y, z]}");
}

// Edge selection: {"edge": 3} (index in the object's edge map, 1-based) or
// {"edge": {"near": [x, y, z]}} (the edge closest to the point; ties refused).
TopoDS_Edge selectEdge(const doc::Modeler& m, const ObjectId& id, const json& selector) {
  const TopoDS_Shape world = m.document().worldShape(object(m, id));
  TopTools_IndexedMapOfShape edges;
  TopExp::MapShapes(world, TopAbs_EDGE, edges);
  if (selector.is_number_integer()) {
    const int index = selector.get<int>();
    if (index < 1 || index > edges.Extent()) throw ApiError("edge index out of range");
    return TopoDS::Edge(edges(index));
  }
  if (!selector.is_object() || !selector.contains("near")) {
    throw ApiError("'edge' must be an index or {\"near\": [x, y, z]}");
  }
  const TopoDS_Vertex v = BRepBuilderAPI_MakeVertex(gp_Pnt(xyz(selector.at("near"), "near"))).Vertex();
  std::vector<std::pair<double, int>> scored;
  for (int i = 1; i <= edges.Extent(); ++i) {
    BRepExtrema_DistShapeShape d(v, edges(i));
    if (d.IsDone()) scored.emplace_back(d.Value(), i);
  }
  if (scored.empty()) throw ApiError("the object has no edges");
  std::sort(scored.begin(), scored.end());
  if (scored.size() > 1 && scored[1].first - scored[0].first < 1e-3) {
    throw ApiError("ambiguous edge: edges " + std::to_string(scored[0].second) + " and " +
                   std::to_string(scored[1].second) + " are equally close; move 'near' onto the edge you mean");
  }
  return TopoDS::Edge(edges(scored.front().second));
}

// Lane trimedit (G-D): trim / extend from the command API.
json trimCommand(doc::Modeler& m, const json& a, bool extend) {
  doc::Modeler::TrimRequest r;
  r.id = text(a, "id");
  r.clicked = gp_Pnt(xyz(arg(a, "at"), "at"));
  r.extend = extend;
  if (a.contains("segment")) {
    if (!a.at("segment").is_number_integer() || a.at("segment").get<int>() < 0) throw ApiError("'segment' is 0 or more");
    r.segment = a.at("segment").get<std::size_t>();
  }
  if (a.contains("boundaries")) {
    if (!a.at("boundaries").is_array()) throw ApiError("'boundaries' must be an array");
    for (const json& b : a.at("boundaries")) {
      if (b.is_string()) {
        object(m, b.get<std::string>());
        r.boundaries.push_back({b.get<std::string>(), std::nullopt});
        continue;
      }
      const ObjectId id = text(b, "id");
      object(m, id);
      doc::Modeler::TrimBoundary boundary{id, std::nullopt};
      if (b.contains("edge")) boundary.part = TopoDS_Shape(selectEdge(m, id, b.at("edge")));
      else if (b.contains("face")) boundary.part = TopoDS_Shape(selectFace(m, id, b.at("face")));
      r.boundaries.push_back(std::move(boundary));
    }
  }
  auto pointJson = [](const gp_Pnt& p) { return json::array({p.X(), p.Y(), p.Z()}); };
  auto planJson = [&](const doc::Modeler::TrimPlan& p) {
    json j{{"id", r.id}, {"target", p.target}, {"action", p.action}, {"from", pointJson(p.from)},
           {"to", pointJson(p.to)}, {"change", p.change}};
    if (!p.end.empty()) j["end"] = p.end;
    if (p.boundary) j["boundary"] = *p.boundary;
    return j;
  };
  if (a.value("preview", false)) {
    json j = planJson(must(m.planTrim(r)));
    j["preview"] = true;
    return j;
  }
  const auto done = must(m.trim(r));
  json j = planJson(done.plan);
  if (done.made) j["made"] = *done.made;
  if (done.plan.target == "wall") j["joined_walls"] = json::object();  // nothing carried: joined ends are refused
  return j;
}

// Lane stretch (G-F, docs/lanes/stretch.md): stretch from the command API.
json stretchCommand(doc::Modeler& m, const json& a) {
  doc::Modeler::StretchRequest r;
  const json& region = arg(a, "region");
  if (!region.is_object())
    throw ApiError("'region' is {\"min\": p, \"max\": q} or {\"outline\": [[x, y], ...], \"z\": [lo, hi]}");
  if (region.contains("min") || region.contains("max")) {
    r.region.box = std::make_pair(point(region, "min"), point(region, "max"));
  } else if (region.contains("outline")) {
    const json& outline = region.at("outline");
    if (!outline.is_array() || outline.size() < 3) throw ApiError("'outline' is three plan points [x, y] or more");
    for (const json& p : outline) r.region.outline.push_back(planAt(p, "outline", "'outline' points are [x, y] (or references)"));
    if (region.contains("z")) {
      const json& z = region.at("z");
      if (!z.is_array() || z.size() != 2 || !z[0].is_number() || !z[1].is_number()) throw ApiError("'z' is [lowest, highest]");
      r.region.zMin = std::min(z[0].get<double>(), z[1].get<double>());
      r.region.zMax = std::max(z[0].get<double>(), z[1].get<double>());
    }
  } else {
    throw ApiError("'region' needs 'min' and 'max' (a box) or 'outline' (a polygon in plan)");
  }
  r.delta = vectorArg(a, "vector");
  if (a.contains("ids")) r.ids = ids(a, "ids");
  auto planJson = [](const doc::Modeler::StretchPlan& p) {
    json items = json::array(), refused = json::array(), left = json::array();
    for (const auto& i : p.items) {
      json j{{"id", i.id}, {"name", i.name}, {"target", i.target}, {"action", i.action}, {"points", i.points}};
      if (!i.end.empty()) j["end"] = i.end;
      if (i.action == "length" || i.action == "height") j["change"] = i.change;
      if (!i.openings.empty()) j["openings"] = i.openings;
      items.push_back(j);
    }
    for (const auto& [id, why] : p.refused) refused.push_back(json{{"id", id}, {"why", why}});
    for (const auto& id : p.left) left.push_back(id);
    return json{{"items", items}, {"refused", refused}, {"left", left}};
  };
  if (a.value("preview", false)) {
    json j = planJson(must(m.planStretch(r)));
    j["preview"] = true;
    return j;
  }
  json j = planJson(must(m.stretchRegion(r)));
  j["done"] = true;
  return j;
}

// A curve input: an object id (the whole curve) or {"id", "edge"} for one edge of it.
doc::Modeler::CurvePick curvePick(const doc::Modeler& m, const json& item) {
  if (item.is_string()) return {item.get<std::string>(), std::nullopt};
  const ObjectId id = text(item, "id");
  if (!item.contains("edge")) return {id, std::nullopt};
  return {id, selectEdge(m, id, item.at("edge"))};
}

// The selection as the GUI holds it ('ids' whole, 'elements' = faces /
// edges picked on an object), shared by delete and copy.
std::vector<doc::DeleteTarget> selectionTargets(const doc::Modeler& m, const json& a) {
  std::vector<doc::DeleteTarget> targets;
  if (a.contains("ids")) {
    for (const ObjectId& id : ids(a, "ids")) targets.push_back(doc::DeleteTarget{id, true, {}, {}});
  }
  if (a.contains("elements")) {
    for (const json& item : arg(a, "elements")) {
      doc::DeleteTarget t;
      t.id = text(item, "id");
      if (item.contains("faces")) {
        for (const json& f : item.at("faces")) t.faces.push_back(selectFace(m, t.id, f));
      }
      if (item.contains("edges")) {
        for (const json& e : item.at("edges")) t.edges.push_back(selectEdge(m, t.id, e));
      }
      targets.push_back(std::move(t));
    }
  }
  if (targets.empty()) throw ApiError("give ids or elements");
  return targets;
}

doc::BooleanKind booleanKind(const std::string& s) {
  if (s == "union") return doc::BooleanKind::Union;
  if (s == "subtract") return doc::BooleanKind::Subtract;
  if (s == "intersect") return doc::BooleanKind::Intersect;
  throw ApiError("operation must be union, subtract or intersect");
}

json idResult(const ObjectId& id) { return json{{"id", id}}; }

// docs/lanes/sash.md: a product as set_opening_sash and place_openings' 'sash' give it.
doc::SashChoice sashChoice(const json& a) {
  doc::SashChoice c;
  c.product = text(a, "product");
  c.frame = textOr(a, "frame", "");
  c.glass = a.value("glass", -1);
  c.grade = textOr(a, "grade", "");
  c.accessory = textOr(a, "accessory", "");
  c.lattice = a.value("lattice", false);
  c.size = textOr(a, "size", "inner");
  c.hand = textOr(a, "hand", "");
  return c;
}

// docs/lanes/sash.md: place_openings with 'sash': the openings at the product's size (unless given), then the product
// on each new one (the last of the wall's list, as withFitting finds them), all one undo step.
json placeOpeningsWithSash(doc::Modeler& m, const json& a, const std::function<json(const json&)>& place) {
  if (!a.contains("sash")) {
    if (!a.contains("width") || !a.contains("height")) throw ApiError("give 'width' and 'height' (or 'sash')");
    return place(a);
  }
  if (!a.at("sash").is_object())
    throw ApiError("'sash' must be an object as set_opening_sash takes it: product, frame, glass, grade, accessory, lattice, size");
  const doc::SashChoice choice = sashChoice(a.at("sash"));
  const doc::SashResolved r = doc::resolveSash(choice);
  if (!r.refused.empty()) throw ApiError(r.refused);
  json b = a;
  b.erase("sash");
  if (!b.contains("width")) b["width"] = r.width;
  if (!b.contains("height")) b["height"] = r.height;
  if (!b.contains("fitting")) b["fitting"] = json::parse(r.product->fitting);
  auto& history = m.history();
  const int openBefore = history.groupDepth();
  history.beginGroup("Place Sash");
  try {
    json result = place(b);
    const std::string host = result.contains("host") ? result.at("host").get<std::string>() : result.value("id", std::string());
    const std::size_t fresh = b.contains("at") ? 1 : static_cast<std::size_t>(std::max(1, b.value("count", 1)));
    const auto list = m.openings(host);
    if (!list || list->size() < fresh) throw ApiError("the new openings were not found on " + host);
    std::string said;
    for (std::size_t i = list->size() - fresh + 1; i <= list->size(); ++i)
      if (const Status s = doc::applySash(m, host, i, choice, &said); !s) throw ApiError(s.message());
    history.endGroup();
    result["sashes"] = json::parse(doc::openingSashesJson(m.document(), host));
    if (!said.empty()) result["hand_note"] = said;
    return result;
  } catch (...) {
    history.abortTo(openBefore);
    throw;
  }
}

// Lane slopewin1 (docs/lanes/slopewin1.md): the top edge of the openings `which` (all when empty) of a host by the keys
// left / right / under / clearance of `a` (each with `prefix` before it), one undo step.
json setOpeningTops(doc::Modeler& m, const std::string& host, const std::vector<std::size_t>& which, const json& a, const std::string& prefix) {
  const auto given = [&](const char* key) -> std::optional<double> {
    const std::string name = prefix + key;
    return a.contains(name) ? std::optional<double>(number(a, name.c_str())) : std::nullopt;
  };
  const auto left = given("left"), right = given("right"), clearance = given("clearance");
  const std::string under = a.contains(prefix + "under") ? a.at(prefix + "under").get<std::string>() : std::string();
  if (under.empty() && !left && !right) throw ApiError("'" + prefix + "left' / '" + prefix + "right'（mm）か、'" + prefix + "under'（roof / ceiling）を指定します");
  if (!under.empty() && (left || right)) throw ApiError("'" + prefix + "under' と '" + prefix + "left' / '" + prefix + "right' は、どちらか一方を指定します");
  if (clearance && under.empty()) throw ApiError("'" + prefix + "clearance' は '" + prefix + "under' と一緒に指定します");
  auto& history = m.history();
  const int openBefore = history.groupDepth();
  history.beginGroup("Opening Top");
  try {
    const auto list = must(m.openings(host));
    json rows = json::array();
    for (const auto& o : list) {
      if (!which.empty() && std::find(which.begin(), which.end(), o.index) == which.end()) continue;
      const std::pair<double, double> now{o.shape().leftHeight(), o.shape().rightHeight()};
      const std::pair<double, double> to = under.empty() ? std::make_pair(left.value_or(now.first), right.value_or(now.second))
                                                         : must(doc::openingTopUnder(m.document(), host, o.index, under, clearance));
      if (std::abs(to.first - now.first) > 1e-6 || std::abs(to.second - now.second) > 1e-6)
        must(m.setOpeningTop(host, {o.index}, to.first, to.second));
      const double high = std::max(to.first, to.second);
      const doc::OpeningShape shape{o.width, high, high - to.first, high - to.second};
      rows.push_back({{"index", o.index}, {"id", o.id}, {"left", to.first}, {"right", to.second}, {"area_m2", shape.area() / 1e6}});
    }
    if (rows.empty()) throw ApiError("この壁に開口がありません");
    history.endGroup();
    return json{{"host", host}, {"openings", rows},
                {"note", "この形の製品があるか、開けられるかは見ていません（未評価）。架構がある時は、まぐさは架構を作り直すと傾きます。"}};
  } catch (...) {
    history.abortTo(openBefore);
    throw;
  }
}

// The new openings of place_openings with their top edge as asked for (top_left / top_right, or top_under), in the same step.
json placeOpeningsWithTop(doc::Modeler& m, const json& a, const std::function<json(const json&)>& place) {
  const bool asked = a.contains("top_left") || a.contains("top_right") || a.contains("top_under");
  if (!asked) {
    if (a.contains("top_clearance")) throw ApiError("'top_clearance' は 'top_under' と一緒に指定します");
    return place(a);
  }
  if (a.contains("sash")) throw ApiError("上の辺が傾いた開口に、カタログの製品（sash：四角の窓の寸法）は当てられません（この形の製品があるかは未評価）");
  json b = a;
  for (const char* key : {"top_left", "top_right", "top_under", "top_clearance"}) b.erase(key);
  if (!b.contains("height")) {
    if (!a.contains("top_left") || !a.contains("top_right")) throw ApiError("give 'height', or both 'top_left' and 'top_right'");
    b["height"] = std::max(number(a, "top_left"), number(a, "top_right"));
  }
  auto& history = m.history();
  const int openBefore = history.groupDepth();
  history.beginGroup("Openings");
  try {
    json result = place(b);
    const std::string host = result.contains("host") ? result.at("host").get<std::string>() : result.value("id", std::string());
    const std::size_t fresh = b.contains("at") ? 1 : static_cast<std::size_t>(std::max(1, b.value("count", 1)));
    const auto list = must(m.openings(host));
    if (list.size() < fresh) throw ApiError("the new openings were not found on " + host);
    std::vector<std::size_t> made;
    for (std::size_t i = list.size() - fresh; i < list.size(); ++i) made.push_back(list[i].index);
    const json tops = setOpeningTops(m, host, made, a, "top_");
    result["tops"] = tops.at("openings");
    result["note"] = tops.at("note");
    history.endGroup();
    return result;
  } catch (...) {
    history.abortTo(openBefore);
    throw;
  }
}

// Lane smallfix6 (docs/lanes/smallfix6.md): the frame's columns / braces running through the new openings, and the clear
// bay nearest (OpeningFrame.h), as 'members_in_opening' rows (nothing when none). `had`: the host's openings before
// (unknown: the last one only, as with 'at').
json withOpeningFrameNotes(const doc::Modeler& m, std::optional<std::size_t> had, json result) {
  const std::string host = result.contains("host") ? result.at("host").get<std::string>() : result.value("id", std::string());
  if (host.empty()) return result;
  const auto list = m.openings(host);
  if (!list || list->empty()) return result;
  const std::size_t first = had && *had < list->size() ? *had + 1 : list->size();
  json rows = json::parse(doc::openingFrameNotes(m.document(), host, first));
  if (!rows.empty()) result["members_in_opening"] = std::move(rows);
  return result;
}

// A member section: a catalog id, or {kind, width, depth[, web, flange, radius]}.
std::string constructionPatch(const doc::Modeler& m, const std::string& system) {
  const auto& patches = m.document().settings().constructionOverrides;
  const auto it = patches.find(system);
  return it == patches.end() ? "{}" : it->second;
}

geom::Section sectionFrom(const json& v, const doc::Modeler& m) {
  if (v.is_string() && (v.get<std::string>().rfind("TIMBER-", 0) == 0 ||
                        v.get<std::string>().rfind("PLYWOOD-", 0) == 0 ||
                        v.get<std::string>().rfind("STEEL-", 0) == 0)) {
    return construction::section(v.get<std::string>(), constructionPatch(m, "timber"));
  }
  if (v.is_string()) {
    const geom::CatalogSection* entry = geom::findSection(v.get<std::string>());
    if (!entry) throw ApiError("no section '" + v.get<std::string>() + "' in the catalog (see list_sections)");
    return entry->section;
  }
  if (!v.is_object()) throw ApiError("'section' must be a catalog id or {kind, width, depth, ...}");
  geom::Section s;
  const std::string kind = textOr(v, "kind", "rectangle");
  if (kind == "circle") {
    s.kind = geom::Section::Kind::Circle;
    s.width = s.depth = number(v, "diameter");
    return s;
  }
  if (kind == "h") s.kind = geom::Section::Kind::H;
  else if (kind != "rectangle") throw ApiError("section kind: rectangle, circle or h (catalog sections by id)");
  s.width = number(v, "width");
  s.depth = number(v, "depth");
  if (s.kind == geom::Section::Kind::H) {
    s.web = number(v, "web");
    s.flange = number(v, "flange");
    s.radius = numberOr(v, "radius", 0.0);
  }
  return s;
}

geom::SectionAnchor anchorFrom(const json& v) {
  if (!v.is_object()) throw ApiError("'anchor' must be {across: left|center|right, up: top|center|bottom}");
  geom::SectionAnchor anchor;
  const std::string across = textOr(v, "across", "center"), up = textOr(v, "up", "center");
  if (across == "left") anchor.across = 1;
  else if (across == "right") anchor.across = -1;
  else if (across != "center") throw ApiError("anchor across: left, center or right");
  if (up == "top") anchor.up = 1;
  else if (up == "bottom") anchor.up = -1;
  else if (up != "center") throw ApiError("anchor up: top, center or bottom");
  return anchor;
}

json memberInfoJson(const doc::Modeler::MemberInfo& info) {
  json fields = json::array();
  for (const auto& f : info.fields) {
    json field{{"key", f.key}, {"meaning", f.meaning}, {"unit", f.unit}, {"value", f.value},
               {"basis", f.basis}, {"editable", f.editable}};
    if (!f.note.empty()) field["note"] = f.note;
    fields.push_back(field);
  }
  static const char* across[] = {"right", "center", "left"};
  static const char* up[] = {"bottom", "center", "top"};
  if (info.element != "member") {
    json out{{"id", info.id}, {"element", info.element}, {"edited", info.edited}, {"fields", fields}};
    if (!info.materialClass.empty()) out["material_class"] = info.materialClass;
    return out;
  }
  json out{{"id", info.id},
           {"element", info.element},
           {"section", info.section},
           {"kind", geom::toString(info.kind)},
           {"catalog", info.catalog.empty() ? json(nullptr) : json(info.catalog)},
           {"made_from", info.origin.empty() ? json(nullptr) : json(info.origin)},
           {"anchor", {{"across", across[info.anchor.across + 1]}, {"up", up[info.anchor.up + 1]}}},
           {"edited", info.edited},
           {"fields", fields}};
  if (!info.role.empty()) out["role"] = info.role;
  if (!info.materialClass.empty()) out["material_class"] = info.materialClass;
  return out;
}
// The session's switch "walls keep their joints" for one command, put back also when it is refused half way (lane fuzz2).
struct KeepJoins {
  doc::Modeler& m;
  const bool was;
  KeepJoins(doc::Modeler& modeler, bool on) : m(modeler), was(modeler.keepWallJoins()) { m.setKeepWallJoins(on); }
  ~KeepJoins() { m.setKeepWallJoins(was); }
  KeepJoins(const KeepJoins&) = delete;
  KeepJoins& operator=(const KeepJoins&) = delete;
};

json idsResult(const std::vector<ObjectId>& v) { return json{{"ids", v}}; }
// What the last edit did to the walls joined to the changed ones (docs/102), into `result`
// as 'joined_walls' when anything followed or could not.
void addJoinedWalls(const doc::Modeler& m, json& result) {
  const doc::JoinFollow& joins = m.lastJoinFollow();
  if (joins.followed > 0 || joins.carried > 0 || joins.slabs > 0 || joins.members > 0 || joins.roofs > 0 || !joins.left.empty() ||
      joins.split > 0 || !joins.unsplit.empty() || joins.beams > 0 || joins.rooms > 0 || !joins.sharedRooms.empty()) {
    result["joined_walls"] = {{"followed", joins.followed}, {"carried", joins.carried}, {"slabs", joins.slabs},
                              {"members", joins.members}, {"roofs", joins.roofs}, {"left", joins.left}};
    // Lane modeler-c: walls moved across a standing wall, parted at its faces.
    if (joins.split > 0) result["joined_walls"]["split"] = {{"walls", joins.split}, {"new_ids", joins.splitIds}};
    if (!joins.unsplit.empty()) result["joined_walls"]["unsplit"] = joins.unsplit;
    if (joins.rooms > 0) result["joined_walls"]["rooms"] = joins.rooms;  // lane houses7
    if (!joins.sharedRooms.empty()) result["joined_walls"]["shared_rooms"] = joins.sharedRooms;
    if (joins.beams > 0) result["joined_walls"]["beams"] = joins.beams;  // beams from wall to wall made longer / shorter
  }
}

// --- queries for agents on large models -------------------------------------------------

// Filter shared by query_objects and aggregate. Cheap tests run first;
// bounds are only computed for objects that pass them.
struct ObjectFilter {
  std::set<std::string> kinds, tags, ids;
  std::optional<std::string> name, parent, within, definition, material;
  std::optional<bool> visible;
  std::optional<Bnd_Box> region;
  std::map<std::string, std::string> attributes;  // all must match ("*" = has the key)

  static std::set<std::string> strings(const json& a, const char* key) {
    std::set<std::string> out;
    if (!a.contains(key)) return out;
    const json& v = a.at(key);
    if (v.is_string()) {
      out.insert(v.get<std::string>());
    } else if (v.is_array()) {
      for (const json& s : v) {
        if (!s.is_string()) throw ApiError(std::string("'") + key + "' must be a string or strings");
        out.insert(s.get<std::string>());
      }
    } else {
      throw ApiError(std::string("'") + key + "' must be a string or strings");
    }
    return out;
  }

  // Lane houses4: 'where' holds the same filters (as edit_each takes them), and a filter not known is refused: passed over, it
  // answered with every object of the model (and edit_each would have changed them all).
  static json known(const json& given, const std::set<std::string>& beside) {
    static const std::set<std::string> filters = {"kind", "tag", "ids", "name", "parent", "within", "definition", "visible", "material", "region", "attributes"};
    if (!given.is_object()) throw ApiError("'where' is an object of filters {kind, tag, ids, name, parent, within, definition, visible, material, region, attributes}");
    json out = given;
    if (given.contains("where") && beside.count("where")) {
      out.erase("where");
      const json inside = known(given.at("where"), {});
      for (const auto& [key, value] : inside.items()) out[key] = value;
    }
    for (const auto& [key, value] : out.items()) {
      if (filters.count(key) || beside.count(key)) continue;
      throw ApiError("知らない条件：'" + key + "'。使えるのは kind, tag, ids, name, parent, within, definition, visible, material, region, attributes です。"
                     "役割（壁・柱・屋根など）でさがす時は attributes: {\"kind\": \"wall\"} の形で書きます（条件を捨てると全部の物が答えになるので、断りました）");
    }
    return out;
  }

  explicit ObjectFilter(const json& a) {
    kinds = strings(a, "kind");
    tags = strings(a, "tag");
    ids = strings(a, "ids");
    if (a.contains("name")) name = text(a, "name");
    if (a.contains("parent")) parent = text(a, "parent");
    if (a.contains("within")) within = text(a, "within");
    if (a.contains("definition")) definition = text(a, "definition");
    if (a.contains("material")) material = text(a, "material");
    if (a.contains("visible")) {
      if (!a.at("visible").is_boolean()) throw ApiError("'visible' must be true or false");
      visible = a.at("visible").get<bool>();
    }
    if (a.contains("attributes")) {
      const json& at = a.at("attributes");
      if (!at.is_object()) throw ApiError("'attributes' must be an object of strings");
      for (auto it = at.begin(); it != at.end(); ++it) {
        if (!it.value().is_string()) throw ApiError("'attributes' must be an object of strings");
        attributes[it.key()] = it.value().get<std::string>();
      }
    }
    if (a.contains("region")) {
      const json& r = a.at("region");
      Bnd_Box box;
      box.Add(gp_Pnt(xyz(arg(r, "min"), "min")));
      box.Add(gp_Pnt(xyz(arg(r, "max"), "max")));
      region = box;
    }
  }

  bool matches(const doc::Document& d, const doc::Object& o) const {
    if (!ids.empty() && !ids.count(o.id)) return false;
    if (!kinds.empty() && !kinds.count(doc::toString(o.kind()))) {  // lane wallsfirst2: {kind: "wall"} found nothing, without a word
      const auto what = o.attributes.find("kind");
      if (what == o.attributes.end() || !kinds.count(what->second)) return false;
    }
    if (!tags.empty() && !tags.count(o.layer)) return false;
    if (name && !doc::nameHas(o.name, *name)) return false;  // lane wording2: 「Wall」 and 「壁」 find either
    if (parent && o.parent != *parent) return false;
    if (within && !d.isAncestor(*within, o.id)) return false;
    if (definition) {
      const auto* c = std::get_if<doc::ComponentInstance>(&o.recipe.base);
      if (!c || c->definitionId != *definition) return false;
    }
    if (visible && d.isVisible(o.id) != *visible) return false;
    if (material) {  // what the object shows as a whole (own or inherited); id or name
      const std::string shown = d.inheritedMaterial(o);
      const doc::Material* mat = d.findMaterial(shown);
      if (shown != *material && !(mat && mat->name == *material)) return false;
    }
    for (const auto& [key, value] : attributes) {
      const auto it = o.attributes.find(key);
      if (it == o.attributes.end() || (value != "*" && it->second != value)) return false;
    }
    if (region) {
      const json b = worldBounds(d, o);
      if (b.is_null()) return false;
      Bnd_Box box;
      box.Add(gp_Pnt(xyz(b["min"], "min")));
      box.Add(gp_Pnt(xyz(b["max"], "max")));
      if (box.IsOut(*region)) return false;
    }
    return true;
  }
};

// Only the requested fields: an agent listing 10,000 windows by name does
// not pay for volumes and parameters.
json objectFields(const doc::Modeler& m, const doc::Object& o, const std::set<std::string>& fields) {
  if (fields.count("all")) return describeObject(m, o, false);
  const doc::Document& d = m.document();
  json j = json::object();
  for (const std::string& f : fields) {
    if (f == "id") {
      j["id"] = o.id;
    } else if (f == "name") {
      j["name"] = doc::shownName(o.name);
    } else if (f == "kind") {
      j["kind"] = doc::toString(o.kind());
    } else if (f == "tag") {
      j["tag"] = o.layer;
    } else if (f == "visible") {
      j["visible"] = d.isVisible(o.id);
    } else if (f == "parent") {
      j["parent"] = o.parent;
    } else if (f == "color") {
      const doc::Color c = d.displayColor(o);
      j["color"] = {c.r, c.g, c.b};
    } else if (f == "material") {
      j["material"] = d.inheritedMaterial(o);
    } else if (f == "bounds") {
      j["bounds"] = worldBounds(d, o);
    } else if (f == "volume") {
      if (o.kind() == doc::ObjectKind::Solid || o.kind() == doc::ObjectKind::Instance) {
        j["volume"] = measuresOf(o.shape).volumeValue();
      }
    } else if (f == "area") {
      if (o.kind() == doc::ObjectKind::Face) j["area"] = measuresOf(o.shape).areaValue();
    } else if (f == "definition") {
      if (const auto* c = std::get_if<doc::ComponentInstance>(&o.recipe.base)) {
        j["definition"] = c->definitionId;
        if (c->mirrored) j["mirrored"] = true;
        if (!c->overrides.empty()) j["own_parameters"] = c->overrides.size();
      }
    } else if (f == "history") {
      j["history"] = doc::describe(o.recipe);
    } else if (f == "parameters") {
      json params = json::array();
      for (const doc::Parameter& p : m.parameters(o.id)) params.push_back({{"key", p.key}, {"value", p.value}});
      j["parameters"] = params;
    } else if (f == "attributes") {
      j["attributes"] = o.attributes;
    } else if (f == "text") {
      if (const auto label = doc::annotationLabel(o.recipe)) j["text"] = label->text;
    } else {
      throw ApiError("unknown field '" + f + "'");
    }
  }
  return j;
}

json queryObjects(const doc::Modeler& m, const json& a) {
  const ObjectFilter filter(ObjectFilter::known(a, {"where", "fields", "limit", "cursor"}));
  std::set<std::string> fields = ObjectFilter::strings(a, "fields");
  if (fields.empty()) fields = {"id", "name", "kind", "tag"};
  const std::size_t limit = static_cast<std::size_t>(std::clamp(numberOr(a, "limit", 200), 1.0, 5000.0));
  std::size_t start = 0;
  if (a.contains("cursor")) {
    const std::string c = text(a, "cursor");
    try {
      start = std::stoul(c);
    } catch (...) {
      throw ApiError("bad cursor");
    }
  }
  json objects = json::array();
  std::size_t matched = 0;
  std::optional<std::size_t> next;
  for (const doc::Object& o : m.document().objects()) {
    if (!filter.matches(m.document(), o)) continue;
    if (matched++ < start) continue;
    if (objects.size() == limit) {
      if (!next) next = start + limit;
      continue;  // keep counting the total
    }
    objects.push_back(objectFields(m, o, fields));
  }
  json result = {{"objects", objects}, {"total", matched}, {"sequence", m.document().sequence()}};
  if (next) result["next_cursor"] = std::to_string(*next);
  return result;
}

json aggregateObjects(const doc::Modeler& m, const json& a) {
  const ObjectFilter filter(ObjectFilter::known(a, {"where", "group_by"}));
  const std::string by = a.contains("group_by") ? text(a, "group_by") : std::string();
  if (!by.empty() && by != "kind" && by != "tag" && by != "definition" && by != "name" && by != "parent" &&
      by != "material" && by.rfind("attribute:", 0) != 0) {
    throw ApiError("group_by must be kind, tag, definition, name, parent, material or attribute:<key>");
  }
  struct Sum {
    std::size_t count = 0;
    double volume = 0.0, area = 0.0;
  };
  std::map<std::string, Sum> groups;
  Sum total;
  for (const doc::Object& o : m.document().objects()) {
    if (!filter.matches(m.document(), o)) continue;
    std::string key;
    if (by == "kind") key = doc::toString(o.kind());
    if (by == "tag") key = o.layer;
    if (by == "name") key = doc::shownName(o.name);
    if (by == "parent") key = o.parent;
    if (by == "material") key = m.document().inheritedMaterial(o);
    if (by.rfind("attribute:", 0) == 0) {
      const auto it = o.attributes.find(by.substr(10));
      key = it == o.attributes.end() ? std::string() : it->second;
    }
    if (by == "definition") {
      const auto* c = std::get_if<doc::ComponentInstance>(&o.recipe.base);
      key = c ? c->definitionId : std::string();
    }
    Sum add;
    add.count = 1;
    // Component placements count with their definition's volume.
    if (o.kind() == doc::ObjectKind::Solid || o.kind() == doc::ObjectKind::Instance) {
      add.volume = measuresOf(o.shape).volumeValue();
    }
    if (o.kind() == doc::ObjectKind::Face) add.area = measuresOf(o.shape).areaValue();
    for (Sum* s : {&groups[key], &total}) {
      s->count += add.count;
      s->volume += add.volume;
      s->area += add.area;
    }
  }
  json result = {{"count", total.count}, {"volume", total.volume}, {"area", total.area}};
  if (!by.empty()) {
    json list = json::array();
    for (const auto& [key, s] : groups) {
      list.push_back({{"key", key}, {"count", s.count}, {"volume", s.volume}, {"area", s.area}});
    }
    result["groups"] = list;
  }
  return result;
}

json changesSince(const doc::Modeler& m, const json& a) {
  const json& since = arg(a, "since");
  if (!since.is_number_integer() || since.get<long long>() < 0) throw ApiError("'since' must be a sequence number");
  const doc::Document& d = m.document();
  const auto changed = d.changedSince(since.get<std::uint64_t>());
  json result = {{"sequence", d.sequence()}};
  if (!changed) {
    result["full"] = true;  // re-read what you need (model reloaded, tags changed, ...)
    return result;
  }
  json present = json::array(), removed = json::array();
  for (const doc::ObjectId& id : *changed) (d.find(id) ? present : removed).push_back(id);
  result["full"] = false;
  result["changed"] = present;
  result["removed"] = removed;
  return result;
}

json runPlaceOnGrid(doc::Modeler& m, const json& args);

// generate_frame's run (preview or apply), shared with set_frame_member_sections (lane frameinputs).
json generateFrameCommand(doc::Modeler& m, const json& given) {
  // Lane wallframe (M-6, docs/lanes/wallframe.md): from_walls: the inputs read from the walls drawn (the grid, the plans,
  // the columns, sills and openings); inputs given beside it win key by key. The record of what was read from which wall
  // is kept in the frame's inputs (from_walls) and answered with the members found on each wall.
  json a = given;
  json fromWalls = nullptr;
  // Lane mcpwalk1: written among the inputs, from_walls was passed over without a word and a house of 10 x 8 bays was made
  // instead; it is read there too. (The record a frame keeps in inputs.from_walls has its axes; {walls: [ids]} is a person's: lane codereview2.)
  if (!a.contains("from_walls") && a.contains("inputs") && a.at("inputs").is_object() && a.at("inputs").contains("from_walls")) {
    const json& asked = a.at("inputs").at("from_walls");
    if (asked.is_boolean() || (asked.is_object() && !asked.contains("axes"))) {
      a["from_walls"] = asked;
      a["inputs"].erase("from_walls");
    }
  }
  if (a.contains("from_walls") && !a.at("from_walls").is_null() && a.at("from_walls") != false) {
    json derived;
    try {
      derived = construction::wallFrameInputs(m, a.at("from_walls"), a.value("replace", std::string()));
    } catch (const std::runtime_error& e) {
      throw ApiError(e.what());
    }
    json inputs = derived.at("inputs");
    json report = derived.at("report");
    json own = json::array();
    const json givenInputs = a.value("inputs", json::object());  // not a temporary in the loop
    for (const auto& [k, v] : givenInputs.items()) {
      // columns and interior_sills given are added to those read from the walls (a 棟持ち柱, a sill under a future
      // wall); every other key given replaces the one read
      if ((k == "columns" || k == "interior_sills") && v.is_array() && inputs.contains(k) && inputs.at(k).is_array())
        for (const auto& e : v) inputs[k].push_back(e);
      else
        inputs[k] = v;
      own.push_back(k);
    }
    report["inputs_given"] = own;
    a["inputs"] = inputs;
    a.erase("from_walls");
    if (!report.value("upper_columns_on_beams", json::array()).empty() || !report.value("upper_walls_over_rooms", json::array()).empty())
      construction::sizeWallFrameBeams(m, a, report);
    a["inputs"]["from_walls"] = report;
    fromWalls = report;
  }
  const auto wallsAnswer = [&](const doc::Document& after, json& result) {
    // Lane houses5: the columns this frame put in the middle of a room by itself, said with the room's name (they were only in
    // added_supports, by their grid point, and no check said more): in the warnings, so in the short answer and the preview bar too.
    {
      std::vector<doc::RoomColumn> mine;
      for (auto& c : doc::columnsInRooms(after))
        if (c.frame == result.value("frame", std::string())) mine.push_back(std::move(c));
      if (!mine.empty()) {
        if (!result.contains("warnings") || !result["warnings"].is_array()) result["warnings"] = json::array();
        result["warnings"].push_back(doc::roomColumnsWords(mine));
        for (const auto& c : mine)
          result["columns_in_rooms"].push_back({{"id", c.id}, {"room", c.roomName}, {"room_id", c.room}, {"level", c.level},
                                                {"at", {c.x, c.y}}, {"for_beam_joint", c.joint}});
      }
    }
    if (fromWalls.is_null()) return;
    json r = fromWalls;
    r.erase("decided");
    r["members"] = construction::wallFrameMembers(after, result.value("frame", std::string()), fromWalls);
    r["inputs"] = a.at("inputs");
    r["inputs"].erase("from_walls");
    result["from_walls"] = r;
  };
  // docs/lanes/smallfix4.md: made again (replace), the frame's sills are new objects and a foundation plan made
  // from them asks to be made again (stage 8). Said in the answer with the command to do it; never done here.
  const std::string replacing = a.value("replace", std::string());
  const std::string before = construction::foundationsOnFrame(m.document(), replacing);
  const auto foundations = [&](const doc::Document& after, json& result) {
    const json now = json::parse(construction::foundationsNow(after, before));
    if (now.empty()) return;
    result["foundations"] = now;
    for (const auto& f : now) {
      if (f.value("status", std::string()) == "current") continue;
      const std::string name = f.value("name", std::string("基礎"));
      std::string text = "基礎「" + name + "」は作り直す前の土台から作られています（申請図の工程 8 が「土台が変わりました」の要確認になります）。";
      if (f.value("regenerable", false))
        text += "同じ入力で作り直すには generate_foundation " + json{{"replace", f.at("foundation")}}.dump() +
                "（プレビューしてから expected_revision で適用。画面では工程 8 の行の「基礎を同じ入力で作り直す」）。基礎は自動では作り直していません。";
      else
        text += f.value("why", std::string());
      if (!result.contains("warnings") || !result["warnings"].is_array()) result["warnings"] = json::array();
      result["warnings"].push_back(text);
    }
  };
  // Lane smallfix10 (frameinputs 聞く事 2): move_levels: made again with another sill_packing, the 土台天端 and the
  // frame's levels above it move by the difference first (set_levels: what stands on them follows), in the same step.
  json movedLevels = nullptr;
  const auto moveLevels = [&](doc::Modeler& target) {
    if (!a.value("move_levels", false)) return;
    const json asked = a.value("inputs", json::object());
    if (replacing.empty() || !asked.contains("sill_packing") || !asked.at("sill_packing").is_number())
      throw ApiError("move_levels needs replace (the frame made again) and inputs.sill_packing");
    json moved;
    const auto levels = construction::levelsForPacking(target.document(), replacing, asked.at("sill_packing").get<double>(), moved);
    movedLevels = moved;
    if (levels) must(target.setLevels(*levels));
  };
  if (a.value("preview", true)) {
    doc::Modeler scratch;scratch.copyFrom(m);
    if (a.contains("expected_revision") && a.at("expected_revision") != m.history().revision())
      throw ApiError("The model changed; preview the frame again");
    json trial=a;trial.erase("expected_revision");
    moveLevels(scratch);
    json result=json::parse(must(scratch.generateFrame(trial.dump())));
    if (!movedLevels.is_null()) result["moved_levels"] = movedLevels;
    foundations(scratch.document(), result);
    wallsAnswer(scratch.document(), result);
    result["preview"]=true;result["revision"]=m.history().revision();
    result["apply"]={{"preview",false},{"expected_revision",m.history().revision()}};
    return result;
  }
  if (!a.contains("expected_revision") && !m.history().inGroup())
    throw ApiError("Preview first and supply expected_revision, or apply inside a revision-checked batch/proposal");
  if (a.value("move_levels", false)) {
    // the levels and the frame: one undo step, nothing changed when either fails
    const int openBefore = m.history().groupDepth();
    m.history().beginGroup("基礎パッキンとレベル");
    try {
      moveLevels(m);
      json result = json::parse(must(m.generateFrame(a.dump())));
      m.history().endGroup();
      result["moved_levels"] = movedLevels;
      foundations(m.document(), result);
      wallsAnswer(m.document(), result);
      result["preview"] = false;
      return result;
    } catch (...) {
      m.history().abortTo(openBefore);
      throw;
    }
  }
  json result=json::parse(must(m.generateFrame(a.dump())));
  foundations(m.document(), result);
  wallsAnswer(m.document(), result);
  result["preview"]=false;return result;
}

// Named grid lines (from create_grid): lines and their crossings. The same
// name twice is ambiguous and refused rather than guessed.
struct GridLookup {
  const doc::Document& d;
  std::map<std::string, const doc::Object*> lines;
  std::set<std::string> duplicated;

  explicit GridLookup(const doc::Document& document) : d(document) {
    for (const doc::Object& o : d.objects()) {
      if (o.kind() != doc::ObjectKind::Guide) continue;
      if (!lines.emplace(o.name, &o).second) duplicated.insert(o.name);
    }
  }
  std::vector<std::string> named(char prefix) const {
    std::vector<std::string> names;
    for (const auto& [name, o] : lines) {
      if (!name.empty() && name[0] == prefix && o->layer == "Grid") names.push_back(name);
    }
    if (names.empty()) throw ApiError(std::string("no grid lines ") + prefix + "1.. (create_grid first)");
    return names;
  }
  gp_Lin line(const std::string& name) const {
    if (duplicated.count(name)) throw ApiError("grid line name '" + name + "' is ambiguous (used twice)");
    const auto it = lines.find(name);
    if (it == lines.end()) throw ApiError("no grid line named '" + name + "'");
    const auto& g = std::get<doc::GuideLine>(it->second->recipe.base);
    const gp_Trsf t = d.worldTransform(*it->second);
    return gp_Lin(g.point.Transformed(t), g.direction.Transformed(t));
  }
  // Crossing in plan, at the height of the first line.
  gp_Pnt crossing(const std::string& a, const std::string& b) const {
    const gp_Lin xl = line(a), yl = line(b);
    const gp_Dir u = xl.Direction(), v = yl.Direction();
    const double det = u.X() * v.Y() - u.Y() * v.X();
    if (std::abs(det) < 1e-9) throw ApiError("grid lines '" + a + "' and '" + b + "' are parallel");
    const gp_Vec w(xl.Location(), yl.Location());
    const double s = (w.X() * v.Y() - w.Y() * v.X()) / det;
    return xl.Location().Translated(gp_Vec(u) * s);
  }
  // One coordinate (axis 0: x, 1: y): a number (mm) or the name of a grid line across it (X lines give x, Y lines y).
  double coordinate(const json& v, int axis) const {
    if (v.is_number()) return v.get<double>();
    if (!v.is_string()) throw ApiError("座標は数値（mm）か通り芯の名前（\"X1\"）で書きます");
    const gp_Lin l = line(v.get<std::string>());
    if (std::abs(axis == 0 ? l.Direction().X() : l.Direction().Y()) > 1e-6)
      throw ApiError("通り芯「" + v.get<std::string>() + "」では" + (axis == 0 ? " x " : " y ") + "が決まりません（[\"X1\", \"Y1\"] の順に書きます）");
    return axis == 0 ? l.Location().X() : l.Location().Y();
  }
  // A plan point: [x, y(, z)] or a crossing name "X1/Y2"; z = base.
  gp_Pnt point(const json& v, double base) const {
    if (v.is_object()) {  // lane pointref: a reference; its plan place, at the base
      const gp_XYZ p = xyz(v, "point");
      return gp_Pnt(p.X(), p.Y(), base);
    }
    if (v.is_string()) {
      const std::string s = v.get<std::string>();
      const auto slash = s.find('/');
      if (slash == std::string::npos) throw ApiError("a grid point is written like \"X1/Y2\"");
      const gp_Pnt p = crossing(s.substr(0, slash), s.substr(slash + 1));
      return gp_Pnt(p.X(), p.Y(), base);
    }
    if (!v.is_array() || v.size() < 2) throw ApiError("a point is [x, y] or a grid crossing \"X1/Y2\"");
    // Lane guidefix1 (docs/lanes/guide2.md 不具合 24): ["X1", "Y2"] is the same crossing, and [1820, "Y2"] a number and a line.
    if (v.at(0).is_string() && v.at(1).is_string()) {
      const gp_Pnt p = crossing(v.at(0).get<std::string>(), v.at(1).get<std::string>());
      return gp_Pnt(p.X(), p.Y(), base);
    }
    return gp_Pnt(coordinate(v.at(0), 0), coordinate(v.at(1), 1), base);
  }
};

// Lane pointref: how a reference reads the model (faces / edges numbered as every command numbers them).
const pointref::Hooks& refHooks() {
  static const pointref::Hooks hooks = [] {
    pointref::Hooks h;
    auto modeler = []() -> const doc::Modeler& {
      if (!tRefModeler) throw ApiError("references to the model are read only inside a command");
      return *tRefModeler;
    };
    h.shape = [modeler](const std::string& id) {
      const doc::Modeler& m = modeler();
      const TopoDS_Shape s = m.document().worldShape(object(m, id));
      if (s.IsNull()) throw ApiError("object '" + id + "' has no shape to point at");
      return s;
    };
    h.bounds = [modeler](const std::string& id) {
      const doc::Modeler& m = modeler();
      const json b = worldBounds(m.document(), object(m, id));
      if (b.is_null()) throw ApiError("object '" + id + "' has no bounds (no shape)");
      return std::pair<gp_Pnt, gp_Pnt>(gp_Pnt(xyz(b["min"], "min")), gp_Pnt(xyz(b["max"], "max")));
    };
    h.face = [modeler](const std::string& id, const json& sel) { return selectFace(modeler(), id, sel); };
    h.edge = [modeler](const std::string& id, const json& sel) { return selectEdge(modeler(), id, sel); };
    h.grid = [modeler](const std::string& crossing) {
      const auto slash = crossing.find('/');
      if (slash == std::string::npos) throw ApiError("a grid crossing is written like \"X1/Y2\"");
      return GridLookup(modeler().document()).crossing(crossing.substr(0, slash), crossing.substr(slash + 1));
    };
    h.level = [modeler](const std::string& name) {
      std::string names;
      for (const doc::FloorLevel& l : modeler().levels()) {
        if (l.name == name || l.id == name) return l.elevation;
        names += (names.empty() ? "" : ", ") + l.name;
      }
      throw ApiError("no level '" + name + "' (" + (names.empty() ? std::string("no levels yet: set_levels") : "levels: " + names) + ")");
    };
    return h;
  }();
  return hooks;
}

// The model references are read in while a command runs (nested runs restore the outer one).
struct RefModelerScope {
  const doc::Modeler* before;
  explicit RefModelerScope(const doc::Modeler& m) : before(tRefModeler) { tRefModeler = &m; }
  ~RefModelerScope() { tRefModeler = before; }
};

// --- read-backs (docs/lanes/mcp-thick.md): what the set_* commands wrote, with their keys ------------------

// Lane change1 (docs/lanes/change1.md): the frozen set and the changes since, and the 軽微な変更説明書.
json permitChangesJson(const doc::Document& document) {
  const doc::PermitFreeze f = doc::permitFreezeOf(document);
  json changes = json::array();
  for (const auto& c : doc::permitChanges(document))
    changes.push_back({{"item", c.item}, {"verdict", c.verdict}, {"article", c.article}, {"drawings", c.drawings},
                       {"summary", c.summary}, {"note", c.note}, {"ids", c.ids}});
  const draw::Table t = doc::permitChangeTable(document);
  return {{"frozen", f.frozen}, {"date", f.date}, {"number", f.number}, {"changes", changes},
          {"sheet", {{"title", t.title}, {"headers", t.headers}, {"rows", t.rows}, {"notes", t.notes}}},
          {"basis", "建築基準法施行規則 第3条の2 第1項（e-Gov 325M50004000040、令和8年11月24日施行の版）・法第6条第1項後段"}};
}

// Lane region1 (docs/lanes/region1.md): the site's region values as candidates with their sources.
json regionValuesJson(const doc::Document& document) {
  const auto values = doc::siteRegionValues(document);
  json out = json::array();
  for (const auto& c : values.items) {
    json parts = json::array();
    for (const auto& [former, value] : c.parts) parts.push_back({{"former", former}, {"value", value}});
    const auto opt = [](const std::optional<double>& v) { return v ? json(*v) : json(nullptr); };
    out.push_back({{"key", c.key}, {"label", c.label}, {"unit", c.unit}, {"state", c.state}, {"value", opt(c.value)},
                   {"confirmed", opt(c.confirmed)}, {"given", opt(c.given)}, {"region_data", opt(c.regionData)},
                   {"former", c.former}, {"parts", parts}, {"needs", c.needs}, {"text", c.text}, {"source", c.source},
                   {"url", c.url}, {"verification", c.verification}, {"verified", c.verified}, {"confirmable", c.confirmable},
                   {"heavy_snow", c.heavySnow ? json(*c.heavySnow) : json(nullptr)}});
  }
  return out;
}
json municipalityJson(const doc::Document& document) {
  const auto values = doc::siteRegionValues(document);
  if (!values.municipality) return nullptr;
  return {{"code", values.municipality->code}, {"prefecture", values.municipality->prefecture},
          {"name", values.municipality->name}, {"how", values.how}};
}

// docs/lanes/region-layers.md: the site's region, its layers and items (site_region, set_site_region).
json siteRegionJson(const doc::Document& document) {
  const auto choice = doc::regionChoiceOf(document);
  json out{{"how", choice.how}, {"region", nullptr}, {"layers", json::array()}, {"items", json::array()}};
  if (const doc::Region* r = choice.region) {
    out["region"] = {{"id", r->id}, {"name", r->name}, {"full_name", r->fullName}};
    out["layers"].push_back({{"id", "national"}, {"name", "国"}, {"kind", "national"}});
    for (const auto& l : r->stack) out["layers"].push_back({{"id", l.id}, {"name", l.name}, {"kind", l.kind}});
    for (const auto& i : doc::regionItems(*r))
      out["items"].push_back({{"key", i.key}, {"label", i.label}, {"state", i.state}, {"from", i.from}, {"text", i.text}});
  }
  // docs/lanes/ordinance2.md §7: no municipality's file: the prefecture's ordinance alone, with the caution.
  out["prefecture"] = nullptr;
  if (const auto p = doc::prefectureOrdinanceOf(document); p.region) {
    json items = json::array();
    for (const auto& i : doc::regionItems(*p.region))
      if (i.key == "building_ordinance" || i.key == "shadow_regulation" || i.key == "corner_coverage")
        items.push_back({{"key", i.key}, {"label", i.label}, {"state", i.state}, {"from", i.from}, {"text", i.text}});
    out["prefecture"] = {{"id", p.region->id}, {"name", p.region->name}, {"municipality", p.municipality},
                         {"caution", p.caution}, {"items", items}};
  }
  json choices = json::array();
  for (const auto& [id, label] : doc::regionOutlineChoices()) choices.push_back({{"id", id}, {"name", label}});
  out["choices"] = std::move(choices);
  out["municipality"] = municipalityJson(document);  // lane region1
  out["candidates"] = regionValuesJson(document);
  return out;
}

// set_fire_spread_conditions: the neighbour edges as {start, end}, parallel_road_confirmed, source.
json fireSpreadConditionsJson(const doc::Document& document) {
  const auto study = doc::fireSpreadStudy(document, false, false);
  json boundaries = json::array();
  for (const auto& b : study.bases)
    if (!b.road) boundaries.push_back({{"start", toJson(b.line[0])}, {"end", toJson(b.line[1])}});
  return json{{"configured", study.configured}, {"basis_changed", study.changed}, {"issue", study.issue},
              {"boundaries", boundaries}, {"parallel_road_confirmed", study.conditions.parallelRoad},
              {"source", study.conditions.source}};
}

std::string attributeOr(const doc::Object* o, const char* key) {
  if (!o) return {};
  const auto it = o->attributes.find(key);
  return it == o->attributes.end() ? std::string() : it->second;
}

// Everything the set_site_* commands (and set_energy_route, set_vicinity_map, set_fire_spread_conditions) keep,
// each under the name of its command without set_ / site_, with the keys the command takes.
void putRoofDownspouts(const doc::Document& document, json& out) {  // docs/lanes/roofparts1.md
  json spouts = json::array();
  for (const doc::DrainagePoint& p : doc::siteDrainageOf(document).points)
    if (!p.part.empty()) spouts.push_back({{"id", p.part}, {"at", {p.at[0], p.at[1]}}, {"name", p.name}, {"note", p.note}});
  if (!spouts.empty()) out["roof_downspouts"] = std::move(spouts);
}

json siteInfoJson(const doc::Document& document) {
  const auto& settings = document.settings();
  const auto& site = settings.siteBoundary;
  json out;
  // set_site_north
  out["north"] = settings.siteNorth ? json{{"angle", settings.siteNorth->angle}, {"source", settings.siteNorth->source},
                                           {"checked_on", settings.siteNorth->checkedOn}}
                                    : json(nullptr);
  // set_vicinity_map
  if (const auto map = doc::vicinityMapOf(document)) {
    json marks = json::array();
    for (const auto& k : map->marks) {
      json mark{{"name", k.name}, {"lat", k.lat}, {"lon", k.lon}};
      if (k.road) {  // A6-4 (docs/lanes/intake.md)
        mark["lat2"] = k.lat2;
        mark["lon2"] = k.lon2;
      }
      marks.push_back(std::move(mark));
    }
    out["vicinity_map"] = {{"lat", map->lat}, {"lon", map->lon}, {"zoom", map->zoom}, {"layer", map->layer}, {"marks", marks}};
  } else {
    out["vicinity_map"] = nullptr;
  }
  if (!site) {
    out["boundary"] = nullptr;
    out["roads"] = json::array();
    out["zone"] = nullptr;
    out["height_conditions"] = nullptr;
    out["energy_route"] = nullptr;
    out["ground"] = nullptr;
    out["drainage"] = json::parse(settings.siteDrainage, nullptr, false);
    putRoofDownspouts(document, out);
    out["fences"] = json::parse(settings.siteFences, nullptr, false);  // docs/lanes/fence.md
    out["exterior"] = json::parse(settings.exteriorWorks, nullptr, false);  // lane exterior1
    out["fire_spread_conditions"] = fireSpreadConditionsJson(document);
    return out;
  }
  const doc::Object* outline = document.find(site->outline);
  // set_site_boundary
  json boundary = {{"outline", site->outline}, {"source", site->source}};
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  json roads = json::array();
  if (geometry) {
    boundary["area_m2"] = geometry->areaMm2 / 1e6;  // lane draw5: the site's area (法42条2項 roads' setback parts left out)
    boundary["outline_area_m2"] = geometry->outlineAreaMm2 / 1e6;
    boundary["setback_area_m2"] = geometry->setbackMm2 / 1e6;
    json vertices = json::array();
    for (const gp_Pnt& p : geometry->vertices) vertices.push_back(toJson(p));
    boundary["vertices"] = vertices;
    // set_site_road (docs/369: every road; 'first' the 前面道路, the others as given with another: true)
    for (const auto& r : document.siteRoadEdges(*geometry)) {
      if (!r.road) continue;
      roads.push_back({{"start", toJson(r.edge[0])}, {"end", toJson(r.edge[1])}, {"kind", r.road->kind},
                       {"source", r.road->source},
                       {"width_m", r.road->widthMm > 0 ? json(r.road->widthMm / 1000.0) : json(nullptr)},
                       {"frontage_m", r.road->frontageMm > 0 ? json(r.road->frontageMm / 1000.0) : json(nullptr)},
                       {"surface_z", r.road->surfaceZ ? json(*r.road->surfaceZ) : json(nullptr)},
                       {"first", r.first}});
    }
  } else {
    boundary["problem"] = geometry.error();
  }
  out["boundary"] = boundary;
  out["roads"] = roads;
  // set_site_zone
  const std::string zone = attributeOr(outline, "use_zone");
  out["zone"] = zone.empty() ? json(nullptr) : json{{"zone", zone}, {"source", attributeOr(outline, "use_zone_source")}};
  // set_site_height_conditions (as site_height_conditions)
  const auto height = doc::siteHeightConditions(document);
  out["height_conditions"] = height.zone.empty() && height.district.empty()
                                 ? json(nullptr)
                                 : json{{"zone", height.zone}, {"district", height.district}, {"source", height.source}};
  // set_energy_route
  const std::string route = attributeOr(outline, "energy_route"), region = attributeOr(outline, "energy_region");
  out["energy_route"] = route.empty() && region.empty()
                            ? json(nullptr)
                            : json{{"route", route}, {"region", region.empty() ? 0 : std::atoi(region.c_str())},
                                   {"source", attributeOr(outline, "energy_source")}};
  // set_site_ground (+ set_ground_zones: spans as [[from X, from Y], [to X, to Y]])
  if (site->ground) {
    const auto& g = *site->ground;
    json samples = json::array();
    for (const auto& s : g.samples) samples.push_back({s[0], s[1], s[2]});
    json zones = json::array();
    for (const auto& z : g.zones) {
      json spans = json::array();
      for (const auto& s : z.spans) spans.push_back({{s[0], s[1]}, {s[2], s[3]}});
      zones.push_back({{"name", z.name}, {"spans", spans}});
    }
    out["ground"] = {{"outline", g.outline}, {"datum", g.datum}, {"source", g.source}, {"samples", samples},
                     {"building", g.placement ? json(g.placement->building) : json(nullptr)},
                     {"datum_z", g.datumZ ? json(*g.datumZ) : json(nullptr)}, {"zones", zones}};
  } else {
    out["ground"] = nullptr;
  }
  // set_site_drainage (as kept, the keys it takes)
  out["drainage"] = json::parse(settings.siteDrainage, nullptr, false);
  // docs/lanes/roofparts1.md: the 竪樋 the model has on its roofs, not kept in set_site_drainage (roof_parts)
  putRoofDownspouts(document, out);
  // set_site_fences (as kept): docs/lanes/fence.md
  out["fences"] = json::parse(settings.siteFences, nullptr, false);
  // set_exterior_works (as kept): lane exterior1
  out["exterior"] = json::parse(settings.exteriorWorks, nullptr, false);
  out["markers"] = json::parse(doc::siteMarkersJson(document));  // lane refcompare2
  out["passage"] = json::parse(settings.sitePassage, nullptr, false);  // set_site_passage (as kept): lane refcompare1
  // set_fire_spread_conditions
  out["fire_spread_conditions"] = fireSpreadConditionsJson(document);
  // lane region1: the region values (candidates with their sources; set_site_region confirms)
  out["municipality"] = municipalityJson(document);
  out["region_values"] = regionValuesJson(document);
  return out;
}

// Lane ceiling1: the set the intake's forms are held against: an application's set, so the whole one when the project's choice
// is the construction drawings (which are not sent in).
std::string permitPurpose(const doc::Modeler& m, const json& a) {
  const std::string chosen = doc::drawingChoices(m.document()).drawingSetPurpose;
  const std::string purpose = textOr(a, "purpose", chosen == doc::kConstructionPurpose ? std::string("all") : chosen);
  if (purpose == doc::kConstructionPurpose) throw ApiError("'purpose': all, submit or keep (the construction set is not an application's)");
  return purpose;
}

// Lane mcpwalk1: a group of edits that is one undo step when kept, taken back whole when left by an exception.
class HistoryGroup {
 public:
  HistoryGroup(doc::Modeler& m, const std::string& name) : m_(m), openBefore_(m.history().groupDepth()) { m_.history().beginGroup(name); }
  ~HistoryGroup() {
    if (!kept_) m_.history().abortTo(openBefore_);
  }
  HistoryGroup(const HistoryGroup&) = delete;
  HistoryGroup& operator=(const HistoryGroup&) = delete;
  void keep() const {
    m_.history().endGroup();
    kept_ = true;
  }

 private:
  doc::Modeler& m_;
  const int openBefore_;
  mutable bool kept_ = false;
};

// Lane calls1 (docs/lanes/calls1.md): the bodies of change_device, place_device, place_fixture, set_opening_daylight and
// permit_checks as functions, so each can take a list ('devices', 'fixtures', 'items', 'stages') and do it in ONE call
// and ONE undo step (all or none), as a person's several edits are.
#include "CommandApiLighting.inc"  // lane light1
#include "CommandApiExterior.inc"  // lane exterior3

json changeDeviceOne(doc::Modeler& m, const json& a) {
  const std::string id = text(a, "id");
  const auto devices = doc::Modeler::devicesIn(m.document());
  const auto it = std::find_if(devices.begin(), devices.end(), [&](const auto& d) { return d.id == id; });
  if (it == devices.end()) throw ApiError("Not a device: " + id);
  if (doc::isLightDeviceKind(it->kind)) return changeLightOne(m, a);  // lane light1
  if (doc::isSiteDeviceKind(it->kind)) return changeSiteDeviceOne(m, a, *it);  // lane exterior3
  gp_Pnt position = it->position;
  if (a.contains("position")) {
    const auto& p = a.at("position");
    if (!p.is_array() || p.size() != 3) throw ApiError("'position' is [x, y, z]");
    position = gp_Pnt(p[0].get<double>(), p[1].get<double>(), p[2].get<double>());
  }
  std::optional<gp_Dir> airflow = it->airflow;
  if (a.contains("airflow")) {
    const auto& f = a.at("airflow");
    if (!f.is_array() || f.size() != 2 || std::hypot(f[0].get<double>(), f[1].get<double>()) < 1e-9)
      throw ApiError("'airflow' is [x, y], not zero");
    airflow = gp_Dir(f[0].get<double>(), f[1].get<double>(), 0);
  }
  const std::string note = a.contains("note") ? text(a, "note") : it->note;
  const bool moved = a.contains("position") || a.contains("airflow") || a.contains("note");
  const HistoryGroup group(m, "Edit device");  // lane codereview4: all of it or none, one undo step
  if (moved)
    if (const auto done = m.setDevice(id, position, airflow, note); !done) throw ApiError(done.message());
  // docs/395 (A2-1): the room using fire's inputs; keys not given stay.
  if (a.contains("fuel") || a.contains("heat") || a.contains("sealed") || a.contains("hood") || a.contains("flow_m3h") ||
      a.contains("flow_source")) {
    doc::Modeler::DeviceVentilation v{it->fuel, it->heat, it->sealed, it->hood, it->flowM3h, it->flowSource};
    if (a.contains("fuel")) v.fuel = text(a, "fuel");
    if (a.contains("heat")) v.heat = a.at("heat").is_null() ? std::optional<double>() : std::optional<double>(a.at("heat").get<double>());
    if (a.contains("sealed")) v.sealed = a.at("sealed").get<bool>();
    if (a.contains("hood")) v.hood = text(a, "hood");
    if (a.contains("flow_m3h"))
      v.flowM3h = a.at("flow_m3h").is_null() ? std::optional<double>() : std::optional<double>(a.at("flow_m3h").get<double>());
    if (a.contains("flow_source")) v.flowSource = text(a, "flow_source");
    if (const auto done = m.setDeviceVentilation(id, v); !done) throw ApiError(done.message());
  }
  if (a.contains("outside_guard"))  // lane drawpolish1
    if (const auto done = doc::setDeviceOutsideGuard(m, id, text(a, "outside_guard")); !done) throw ApiError(done.message());
  if (a.contains("product") || a.contains("duct")) {  // lane refcompare5
    const auto given = [&](const char* key) { return a.contains(key) ? std::optional<std::string>(text(a, key)) : std::nullopt; };
    if (const auto done = doc::setDeviceAirwork(m, id, given("product"), given("duct")); !done) throw ApiError(done.message());
  }
  if (a.contains("mount"))  // docs/lanes/smallfix.md (A2-4)
    if (const auto done = m.setDeviceMount(id, text(a, "mount")); !done) throw ApiError(done.message());
  group.keep();
  return json{{"id", id}};
}

const char* const kDeviceSettingKeys[] = {"fuel", "heat", "sealed", "hood", "flow_m3h", "flow_source", "outside_guard", "product", "duct"};

// place_device for one device; the keys change_device takes are set on it after it is placed.
json placeDeviceOne(doc::Modeler& m, const json& a, std::optional<doc::LightModel>& rooms) {
  if (doc::isLightDeviceKind(textOr(a, "kind", {}))) {  // lane light1 (the rooms and walls read once for a list)
    if (!rooms) rooms = doc::lightModel(m.document());
    return placeLightOne(m, a, *rooms);
  }
  if (doc::isSiteDeviceKind(textOr(a, "kind", {}))) return placeSiteDeviceOne(m, a);  // lane exterior3
  std::optional<gp_Dir> airflow;
  if (a.contains("airflow")) {
    const auto& v = a.at("airflow");
    const double x = v.at(0).get<double>(), y = v.at(1).get<double>();
    if (std::hypot(x, y) < 1e-9) throw ApiError("'airflow' must not be zero");
    airflow = gp_Dir(x, y, 0);
  }
  const ObjectId id = must(m.placeDevice(text(a, "kind"), point(a, "position"), airflow, textOr(a, "note", {}), textOr(a, "mount", {})));
  json settings = json{{"id", id}};
  bool any = false;
  for (const char* k : kDeviceSettingKeys)
    if (a.contains(k)) {
      settings[k] = a.at(k);
      any = true;
    }
  if (any) changeDeviceOne(m, settings);
  return idResult(id);
}

// Runs 'one' on each item of the list a[key] in one undo step; a refused item is named by its number and all is taken back.
template <class One>
json eachItem(doc::Modeler& m, const json& a, const char* key, const char* group, One one) {
  const json& list = a.at(key);
  if (!list.is_array() || list.empty()) throw ApiError(std::string("'") + key + "' is a list of at least one");
  const int openBefore = m.history().groupDepth();
  m.history().beginGroup(group);
  try {
    json out = json::array();
    for (std::size_t i = 0; i < list.size(); ++i) {
      try {
        out.push_back(one(m, list[i]));
      } catch (const ApiError& e) {
        throw ApiError(std::string(key) + " " + std::to_string(i + 1) + ": " + e.what());
      }
    }
    m.history().endGroup();
    return out;
  } catch (...) {
    m.history().abortTo(openBefore);
    throw;
  }
}

json setRoomFinishOne(doc::Modeler& m, const json& a) {
  const doc::Object* marker = m.document().find(text(a, "id"));
  if (!marker) throw ApiError("Object not found");
  doc::RoomFinish finish = doc::roomFinishOf(*marker);
  if (a.contains("use")) finish.use = text(a, "use");
  if (a.contains("floor")) finish.floor = text(a, "floor");
  if (a.contains("wall")) finish.wall = text(a, "wall");
  if (a.contains("ceiling")) finish.ceiling = text(a, "ceiling");
  if (a.contains("ceiling_height")) finish.ceilingHeight = number(a, "ceiling_height");
  if (a.contains("ratio_part")) finish.ratioPart = text(a, "ratio_part");
  if (a.contains("use_code")) finish.useCode = text(a, "use_code");  // docs/324
  if (a.contains("use_name")) finish.useName = text(a, "use_name");
  if (a.contains("kind")) finish.kind = text(a, "kind");  // docs/lanes/energy2.md
  if (a.contains("no_ceiling")) finish.noCeiling = a.at("no_ceiling").get<bool>();  // docs/lanes/smallrules.md
  if (a.contains("ceiling_shape")) {  // lane nobori4
    const std::string shape = text(a, "ceiling_shape");
    if (shape != "flat" && shape != "sloped") throw ApiError("ceiling_shape is \"flat\" or \"sloped\"");
    finish.slopedCeiling = shape == "sloped";
  }
  if (a.contains("floor_base")) finish.floorBase = text(a, "floor_base");  // lane sheetnotes
  if (a.contains("wall_base")) finish.wallBase = text(a, "wall_base");
  if (a.contains("ceiling_base")) finish.ceilingBase = text(a, "ceiling_base");
  if (a.contains("skirting")) finish.skirting = text(a, "skirting");
  if (a.contains("cornice")) finish.cornice = text(a, "cornice");
  if (a.contains("fittings")) finish.fittings = text(a, "fittings");  // lane hlast
  for (const auto& [key, to] : {std::pair{"floor_direction", &finish.floorDirection}, std::pair{"floor_start", &finish.floorStart},  // lane fitout1
                                std::pair{"ceiling_direction", &finish.ceilingDirection}, std::pair{"ceiling_start", &finish.ceilingStart}})
    if (a.contains(key)) *to = a.at(key).is_number() ? doc::layingAngleWord(a.at(key).get<double>()) : text(a, key);
  if (a.contains("floor_offset")) {  // docs/321
    if (a.at("floor_offset").is_null()) finish.floorOffset.reset();
    else finish.floorOffset = number(a, "floor_offset");
  }
  must(m.setRoomFinish(text(a, "id"), finish));
  return json{{"id", text(a, "id")}, {"use", finish.use}, {"floor", finish.floor}, {"wall", finish.wall},
              {"ceiling", finish.ceiling}, {"ceiling_height", finish.ceilingHeight}, {"ratio_part", finish.ratioPart},
              {"floor_offset", finish.floorOffset ? json(*finish.floorOffset) : json()},
              {"use_code", finish.useCode}, {"use_name", finish.useName}, {"kind", finish.kind},
              {"no_ceiling", finish.noCeiling}, {"floor_base", finish.floorBase}, {"wall_base", finish.wallBase},
              {"ceiling_base", finish.ceilingBase}, {"skirting", finish.skirting}, {"cornice", finish.cornice},
              {"fittings", finish.fittings}, {"ceiling_shape", finish.slopedCeiling ? "sloped" : "flat"},
              {"floor_direction", finish.floorDirection}, {"floor_start", finish.floorStart},
              {"ceiling_direction", finish.ceilingDirection}, {"ceiling_start", finish.ceilingStart}};
}

// Lane houses5: the answer says the room each device came to be in, and what is odd with its place: a vent 800 m off the house, or
// one on the centre line of a wall that was in no room, were taken without a word. The lights' own answer says theirs (placed_as).
struct DevicePlaces {
  const doc::Document& document;
  std::map<doc::ObjectId, doc::Modeler::DeviceInfo> devices;
  doc::StoreyRooms rooms;
  explicit DevicePlaces(const doc::Document& d) : document(d), rooms(d) {
    for (auto& device : doc::Modeler::devicesIn(d)) devices.emplace(device.id, device);
  }
  // {room: {id, name, level} | null, note?}
  json of(const std::string& id) const {
    json out = {{"room", nullptr}};
    const auto it = devices.find(id);
    if (it == devices.end()) return out;
    const doc::RoomInfo* room = rooms.of(it->second);
    if (room) out["room"] = {{"id", room->id}, {"name", room->name}, {"level", room->level}};
    static const std::set<std::string> ofRooms{"smoke_detector", "heat_detector", "exhaust_fan", "range_hood", "supply_vent", "cooking_appliance"};
    if (const auto off = doc::deviceOffHouse(document, it->second))
      out["note"] = "建物から " + std::to_string(std::llround(*off)) + " mm 離れた所に置きました。位置の数を確かめます（change_device の position で動かせます）";
    else if (!room && !rooms.empty() && ofRooms.count(it->second.kind))
      out["note"] = "どの室の中でもありません（壁の外、壁の芯の上、又は室を置いていない所）。室の側へ寄せるか、給気口・換気扇は airflow の向きを確かめます"
                    "（階段など室を置いていない所の感知器は、このままでかまいません）";
    else if (it->second.kind == "floor_hatch")  // lane examplefix2
      for (const doc::SiteFit& f : doc::siteFits(document))
        if (f.kind == "hatch_over_framing" && f.ids.front() == id) out["note"] = f.text + "。" + f.todo;
    return out;
  }
};

json placeDevices(doc::Modeler& m, const json& a) {
  std::optional<doc::LightModel> rooms;
  if (a.contains("devices")) {
    const json made = eachItem(m, a, "devices", "Place devices", [&](doc::Modeler& to, const json& d) { return placeDeviceOne(to, d, rooms); });
    json ids = json::array();
    for (const json& d : made) ids.push_back(d.at("id"));
    json out = {{"ids", ids}, {"count", ids.size()}, {"rooms", json::array()}};
    const DevicePlaces places(m.document());
    for (std::size_t i = 0; i < ids.size(); ++i) {
      const json place = places.of(ids[i].get<std::string>());
      out["rooms"].push_back(place.at("room").is_null() ? json(nullptr) : place.at("room").at("name"));
      if (place.contains("note")) out["notes"].push_back("devices " + std::to_string(i + 1) + "：" + place.at("note").get<std::string>());
    }
    return out;
  }
  const auto told = [&](json r) {
    if (!doc::isLightDeviceKind(textOr(a, "kind", {}))) r.update(DevicePlaces(m.document()).of(r.at("id").get<std::string>()));
    return r;
  };
  bool any = false;
  for (const char* k : kDeviceSettingKeys) any = any || a.contains(k);
  if (!any) return told(placeDeviceOne(m, a, rooms));
  const int openBefore = m.history().groupDepth();
  m.history().beginGroup("Place device");
  try {
    json r = placeDeviceOne(m, a, rooms);
    m.history().endGroup();
    return told(std::move(r));
  } catch (...) {
    m.history().abortTo(openBefore);
    throw;
  }
}

// Lane examplefix2: said at once when it stands before a door (check_drawing_set says it too).
void sayFixtureBeforeDoor(const doc::Document& document, const ObjectId& id, json& out) {
  for (const doc::SiteFit& f : doc::siteFits(document))
    if (f.kind == "fixture_before_door" && !f.ids.empty() && f.ids.front() == id) out["note"] = f.text + "。" + f.todo;
}

json placeFixtureOne(doc::Modeler& m, const json& a) {
  const std::string productId = text(a, "product");
  const doc::FixtureProduct* product = doc::fixtureProduct(productId);
  if (!product)
    throw ApiError(doc::fixtureCatalog().empty() ? "no fixture catalog (fixtures folder beside SketchBRep.exe)"
                                                  : "no such product: " + productId + " (see fixture_catalog)");
  gp_Pnt at = point(a, "position");
  gp_Dir front(0, -1, 0);
  std::string said;
  if (a.contains("front")) {
    const auto f = numbersOr(a, "front");
    if (f.size() != 2 || std::hypot(f[0], f[1]) < 1e-9) throw ApiError("'front' must be [dx, dy], not zero");
    front = gp_Dir(f[0], f[1], 0);
  } else {
    const doc::FixtureFit fit = doc::fitFixture(m.document(), *product, at);
    at = fit.position;
    front = fit.front;
    said = fit.said;
  }
  const ObjectId id = must(doc::placeFixture(m, productId, at, front, a.value("mirrored", false)));
  json out = json::parse(doc::fixtureJson(m.document(), id));
  sayFixtureBeforeDoor(m.document(), id, out);
  if (!said.empty()) out["placed_as"] = said;
  return out;
}

json placeFixtures(doc::Modeler& m, const json& a) {
  if (!a.contains("fixtures")) return placeFixtureOne(m, a);
  return json{{"fixtures", eachItem(m, a, "fixtures", "Place fixtures", placeFixtureOne)}};
}

// Lane furniture1: the 造作 (sbr/doc/Furnishing.h).
json placeFurnishingOne(doc::Modeler& m, const json& a) {
  if (!a.contains("kind")) throw ApiError("'kind' is needed (see furnishing_catalog)");
  if (a.contains("refit") || a.contains("keep")) throw ApiError("'refit' and 'keep' are change_furnishing's");
  const doc::FurnishingInput input = must(doc::furnishingInputFromJson(a.dump()));
  std::string said;
  const ObjectId id = must(doc::placeFurnishing(m, input, &said));
  json out = json::parse(doc::furnishingJson(m.document(), id));
  if (!said.empty()) out["placed_as"] = said;
  return out;
}
json placeFurnishings(doc::Modeler& m, const json& a) {
  if (!a.contains("furnishings")) return placeFurnishingOne(m, a);
  return json{{"furnishings", eachItem(m, a, "furnishings", "Place furnishings", placeFurnishingOne)}};
}
json changeFurnishingOne(doc::Modeler& m, const json& a) {
  const std::string id = text(a, "id");
  if (a.contains("kind")) throw ApiError("a 造作's kind is not changed: delete it and place the other");
  const doc::FurnishingInput input = must(doc::furnishingInputFromJson(a.dump()));
  std::string said;
  must(doc::changeFurnishing(m, id, input, &said));
  json out = json::parse(doc::furnishingJson(m.document(), id));
  if (!said.empty()) out["placed_as"] = said;
  return out;
}

json setOpeningDaylightOne(doc::Modeler& m, const json& a) {
  const std::vector<std::size_t> which = openingNumbers(m, a);
  const double keep = std::numeric_limits<double>::quiet_NaN();  // not given: stays
  must(m.setOpeningDaylight(text(a, "host"), which, numberOr(a, "factor", keep), textOr(a, "basis", ""),
                            numberOr(a, "ventilation_m2", keep), numberOr(a, "glass_m2", keep)));
  return json::object();
}

json setOpeningDaylights(doc::Modeler& m, const json& a) {
  if (!a.contains("items")) return setOpeningDaylightOne(m, a);
  return json{{"items", eachItem(m, a, "items", "Opening daylight", setOpeningDaylightOne)}};
}

json permitChecksOne(doc::Modeler& m, const json& a) {
  const int stage = a.at("stage").get<int>();
  if (stage < 1 || stage > 12) throw std::runtime_error("stage must be 1 to 12");
  json rows = json::array();
  for (const auto& c : doc::permitChecks(m.document(), stage)) {
    rows.push_back({{"item", c.item}, {"state", c.state}, {"details", c.details}, {"targets", c.targets},
                    {"attention", c.attention}});
    if (!c.summary.empty()) rows.back()["summary"] = c.summary;  // lane comparefix1
  }
  for (json& row : rows)  // lane mcpwalk1: the screen's place is in the details; the command beside it
    if (const std::string command = help::permitRowCommand(stage, row["item"]); !command.empty()) row["command"] = command;
  const auto mark = doc::permitConfirmation(m.document(), stage);
  json confirmation = {{"state", mark.state}, {"changed", mark.changed}};
  if (!mark.on.empty()) confirmation["on"] = mark.on;
  if (!mark.by.empty()) confirmation["by"] = mark.by;
  if (!mark.note.empty()) confirmation["note"] = mark.note;
  return json{{"stage", stage}, {"title", help::permitStageTitle(stage)}, {"rows", std::move(rows)}, {"confirmation", std::move(confirmation)}};
}

json permitChecksRows(doc::Modeler& m, const json& a) {
  if (!a.contains("stages") && a.contains("stage")) return permitChecksOne(m, a);
  const json& list = a.at("stages");
  if (!list.is_array() || list.empty()) throw ApiError("'stages' is a list of at least one stage");
  json out = json::array();
  for (const json& stage : list) out.push_back(permitChecksOne(m, json{{"stage", stage}}));
  return json{{"stages", out}};
}

// place_device / change_device: each device with the keys those take, its legend label and the room it is in
// (a closed room of its storey whose outline has it; the storey up to the next floor level).
json devicesJson(const doc::Document& document) {
  const doc::StoreyRooms rooms(document);  // lane houses5: a vent on its wall's centre line in the room it serves, as stage 3 reads it
  std::map<doc::ObjectId, std::string> guards;  // lane drawpolish1
  std::map<doc::ObjectId, doc::VentOutlet> outlets;  // lane refcompare5
  for (const doc::VentOutlet& v : doc::ventOutlets(document)) guards[v.id] = v.guard, outlets[v.id] = v;
  std::map<doc::ObjectId, doc::LightDevice> lights;  // lane light1
  for (const doc::LightDevice& d : doc::lightDevicesIn(document)) lights[d.id] = d;
  const auto letters = lights.empty() ? std::map<doc::ObjectId, std::string>() : doc::lightCircuitLetters(document);
  const doc::LightModel lightRooms = lights.empty() ? doc::LightModel() : doc::lightModel(document);
  json list = json::array();
  for (const auto& d : doc::Modeler::devicesIn(document)) {
    std::string label = d.kind;
    for (const auto& [key, text] : doc::Modeler::deviceKinds())
      if (key == d.kind) label = text;
    json j = {{"id", d.id}, {"kind", d.kind}, {"label", label}, {"position", toJson(d.position)},
              {"airflow", d.airflow ? json::array({d.airflow->X(), d.airflow->Y()}) : json(nullptr)},
              {"note", d.note}, {"mount", d.mount}, {"fuel", d.fuel}, {"outside_guard", guards.count(d.id) ? guards.at(d.id) : std::string()},
              {"heat", d.heat ? json(*d.heat) : json(nullptr)}, {"sealed", d.sealed}, {"hood", d.hood},
              {"flow_m3h", d.flowM3h ? json(*d.flowM3h) : json(nullptr)}, {"flow_source", d.flowSource},
              {"system", doc::mepSystemOf(d.kind)}};  // lane mep1: electrical / plumbing / gas, "" for the others
    json room = nullptr;
    if (const doc::RoomInfo* in = rooms.of(d)) room = {{"id", in->id}, {"name", in->name}, {"level", in->level}};
    j["room"] = room;
    if (const auto it = outlets.find(d.id); it != outlets.end()) j["product"] = it->second.product, j["duct"] = it->second.duct;  // lane refcompare5
    if (const auto it = lights.find(d.id); it != lights.end()) addLightJson(j, it->second, lightRooms, letters);
    addSiteDeviceJson(document, d, j);  // lane exterior3
    list.push_back(std::move(j));
  }
  return list;
}

// A level outline drawn from plan points ([x, y] or [x, y, ...]: the third value is not its height), named.
ObjectId outlineFromPoints(doc::Modeler& m, const json& points, const std::string& name) {
  if (!points.is_array() || points.size() < 3) throw ApiError("an outline needs 3 points or more, each [x, y] in mm");
  std::vector<gp_Pnt> corners;
  for (const json& p : points) {
    if (!p.is_array() || p.size() < 2 || !p[0].is_number() || !p[1].is_number())
      throw ApiError("each point of the outline is [x, y] in mm");
    corners.emplace_back(p[0].get<double>(), p[1].get<double>(), 0.0);
  }
  // Lane reviewfix1 (Fuzz1): told which corners, in the words of the one who gave them, before the geometry is asked. (The first
  // point given again at the end closes the outline: taken.)
  const bool closed = corners.size() > 3 && corners.front().Distance(corners.back()) < tolerance::kLinear;
  const std::size_t count = corners.size() - (closed ? 1 : 0);
  for (std::size_t i = 0; i < count; ++i) {
    const std::size_t next = (i + 1) % count;
    if (corners[i].Distance(corners[next]) < tolerance::kMinDimension)
      throw ApiError(name + "の輪郭の " + std::to_string(i + 1) + " 番目と " + std::to_string(next + 1) +
                     " 番目の点が同じ位置です。どちらかを消すか、位置を直します");
  }
  try {
    return must(m.createPolygon(corners, name));
  } catch (const Standard_Failure&) {
    throw ApiError(name + "の輪郭を、この点では作れません。同じ位置の点、行って戻る辺、離れすぎた点が無いかを確かめます");
  }
}

// set_wall_calculation {merge}: the inputs kept with the model, changed by those given; floors and walls by their id.
json mergedWallInputs(const doc::Modeler& m, const json& given) {
  json kept = json::parse(m.document().settings().wallCalculation, nullptr, false);
  if (!kept.is_object()) kept = json::object();
  json patch = given;
  for (const char* list : {"floors", "walls"}) {
    if (!patch.contains(list) || !patch.at(list).is_array()) continue;
    json rows = kept.value(list, json::array());
    for (const json& row : patch.at(list)) {
      const auto same = std::find_if(rows.begin(), rows.end(), [&](const json& r) {
        return r.is_object() && row.is_object() && row.contains("id") && r.value("id", json()) == row.at("id");
      });
      if (same == rows.end()) rows.push_back(row);
      else same->merge_patch(row);
    }
    patch[list] = rows;
  }
  kept.merge_patch(patch);
  return kept;
}

// --- command table ---------------------------------------------------------------------

using Handler = std::function<json(doc::Modeler&, const json&)>;

struct CommandDef {
  const char* name;
  const char* description;
  const char* schema;  // JSON Schema of "args"
  Handler run;
};

#define SCHEMA(...) #__VA_ARGS__

#include "CommandApiLayout.inc"  // lane layout1
#include "CommandApiScreen.inc"  // lane mcpaudit1

// docs/lanes/smallfix3.md: names that do not depend on the region. The table keeps the names first given (from
// 横浜市) so earlier scripts still run; each gets the region-neutral name as a second entry with the same handler.
// The new name is the one the description leads with.
std::vector<CommandDef> withRegionNeutralNames(std::vector<CommandDef> table) {
  struct Alias {
    const char* name;  // the region-neutral name
    const char* old;   // the name kept for compatibility
  };
  static const Alias aliases[] = {
      {"height_district_at", "yokohama_height_district_at"},
      {"compare_height_district", "compare_yokohama_height_district"},
  };
  static std::vector<std::string> texts;  // the descriptions' storage (the table keeps const char*)
  texts.reserve(2 * std::size(aliases));
  for (const Alias& alias : aliases) {
    const auto old = std::find_if(table.begin(), table.end(),
                                  [&](const CommandDef& d) { return std::string(d.name) == alias.old; });
    if (old == table.end()) continue;
    CommandDef added = *old;
    added.name = alias.name;
    texts.push_back(std::string(old->description) + " (" + alias.old + " is the same command under its first name.)");
    added.description = texts.back().c_str();
    texts.push_back(std::string("The first name of ") + alias.name + ", kept so earlier scripts run; use " +
                    alias.name + " (the same arguments and answer; its description says what they are).");
    old->description = texts.back().c_str();
    table.push_back(std::move(added));
  }
  return table;
}

const std::vector<CommandDef>& commands() {
  static const std::vector<CommandDef> table = withRegionNeutralNames({
      // ---- inspection
      {"list_objects", "List all objects (id, name, kind, bounds, parameters). Units: mm.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         json list = json::array();
         for (const doc::Object& o : m.document().objects()) list.push_back(describeObject(m, o, false));
         return json{{"objects", list}};
       }},
      {"get_object",
       "Describe one object including its numbered faces (index, normal, centroid, area) for push_pull, and its "
       "numbered edges (index, start, end, mid, length; straight: false for curves) and corners (index, point): "
       "the numbers 'face', 'edge' and 'vertex' take in selectors and point references. 'elements': false leaves "
       "the edges and corners out; at most 400 of each are listed (edges_more / corners_more say how many more).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "elements": {"type": "boolean"}},
               "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         const doc::Object& o = object(m, text(a, "id"));
         json j = describeObject(m, o, true);
         if (a.value("elements", true)) {  // lane pointref
           const TopoDS_Shape world = m.document().worldShape(o);
           if (!world.IsNull()) pointref::describeElements(world, j, 400);
         }
         return j;
       }},
      {"measure",
       "Measure without changing anything (lane pointref): the shortest distance between 'a' and 'b', each a "
       "point ([x, y, z] or a point reference such as {\"id\", \"corner\": \"max\"} or {\"grid\": \"X1/Y2\"}), an "
       "object id (its whole shape), {\"id\", \"face\": n or {\"normal\"...}} or {\"id\", \"edge\": n or {\"near\"...}}. "
       "Returns distance (mm), the nearest points a.point / b.point, delta (b.point - a.point, per axis), touching "
       "(true when they touch or overlap) and, for two straight edges / flat faces, angle (degrees, the acute one: "
       "0 = parallel), parallel and perpendicular. Use it to check a placement instead of a screenshot.",
       SCHEMA({"type": "object", "properties": {"a": {}, "b": {}}, "required": ["a", "b"]}),
       [](doc::Modeler&, const json& a) { return pointref::measure(arg(a, "a"), arg(a, "b"), refHooks()); }},

      // ---- creation
      {"create_rectangle",
       "Create a rectangular profile. origin = first corner; normal = plane normal (default +Z); "
       "width along the plane's x direction (world X for horizontal planes), height along y.",
       SCHEMA({"type": "object", "properties": {
         "origin": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "normal": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "width": {"type": "number"}, "height": {"type": "number"}, "name": {"type": "string"}},
         "required": ["origin", "width", "height"]}),
       [](doc::Modeler& m, const json& a) {
         const auto plane = geom::SketchPlane::fromNormal(point(a, "origin"), direction(a, "normal", gp::DZ()));
         return idResult(must(m.createRectangle(plane, number(a, "width"), number(a, "height"),
                                                textOr(a, "name", {}))));
       }},
      {"create_circle", "Create a circular profile (centre, radius, optional plane normal).",
       SCHEMA({"type": "object", "properties": {
         "center": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "normal": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "radius": {"type": "number"}, "name": {"type": "string"}},
         "required": ["center", "radius"]}),
       [](doc::Modeler& m, const json& a) {
         const auto plane = geom::SketchPlane::fromNormal(point(a, "center"), direction(a, "normal", gp::DZ()));
         return idResult(must(m.createCircle(plane, number(a, "radius"), textOr(a, "name", {}))));
       }},
      {"create_regular_polygon",
       "Create a regular polygon profile: 'sides' corners on a circle of 'radius' around 'center' (first corner "
       "along 'x_direction', default +X or the plane's horizontal). Radius and sides stay editable parameters.",
       SCHEMA({"type": "object", "properties": {
         "center": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "normal": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "x_direction": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "radius": {"type": "number"}, "sides": {"type": "integer"}, "name": {"type": "string"}},
         "required": ["center", "radius", "sides"]}),
       [](doc::Modeler& m, const json& a) {
         auto plane = geom::SketchPlane::fromNormal(point(a, "center"), direction(a, "normal", gp::DZ()));
         if (a.contains("x_direction")) {
           gp_Vec x(direction(a, "x_direction", plane.xDir));
           x -= gp_Vec(plane.normal) * x.Dot(gp_Vec(plane.normal));
           if (x.Magnitude() < 1e-9) throw ApiError("'x_direction' must not be along the normal");
           plane.xDir = gp_Dir(x);
         }
         const json& sides = arg(a, "sides");
         if (!sides.is_number_integer()) throw ApiError("'sides' must be an integer");
         return idResult(must(m.createRegularPolygon(plane, number(a, "radius"), sides.get<int>(),
                                                     textOr(a, "name", {}))));
       }},
      {"create_arc",
       "Create an exact circular arc from start to end. bulge = signed distance of the arc's apex from "
       "the chord midpoint (half the chord = semicircle), on the side normal x (end - start). normal = "
       "plane normal (default +Z). closed = segment face (arc + chord) that can be extruded.",
       SCHEMA({"type": "object", "properties": {
         "start": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "end": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "normal": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "bulge": {"type": "number"}, "closed": {"type": "boolean"}, "name": {"type": "string"}},
         "required": ["start", "end", "bulge"]}),
       [](doc::Modeler& m, const json& a) {
         return idResult(must(m.createArc(point(a, "start"), point(a, "end"), direction(a, "normal", gp::DZ()),
                                          number(a, "bulge"), a.value("closed", false), textOr(a, "name", {}))));
       }},
      {"create_dimension",
       "Add a linear dimension between two points. offset = vector moving the dimension line away from "
       "the measured points (e.g. [0, -600, 0]). text overrides the measured value (optional).",
       SCHEMA({"type": "object", "properties": {
         "start": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "end": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "offset": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "text": {"type": "string"}}, "required": ["start", "end"]}),
       [](doc::Modeler& m, const json& a) {
         const gp_XYZ offset = a.contains("offset") ? xyz(a.at("offset"), "offset") : gp_XYZ(0, 0, 0);
         return idResult(must(m.createDimension(point(a, "start"), point(a, "end"), gp_Vec(offset),
                                                textOr(a, "text", {}))));
       }},
      {"create_guide",
       "Add a construction line (guide) through 'point' along 'direction': drawing snaps to it. Guides are "
       "not exported and can be hidden with the 'Guides' tag.",
       SCHEMA({"type": "object", "properties": {
         "point": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "direction": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3}},
         "required": ["point", "direction"]}),
       [](doc::Modeler& m, const json& a) {
         return idResult(must(m.createGuide(point(a, "point"), direction(a, "direction", gp::DX()))));
       }},
      {"create_grid",
       "Structural grid (通り芯) on the ground: lines X1.. (along Y) at the cumulative 'x_spacings' from "
       "'origin', lines Y1.. (along X) at 'y_spacings', with labels and chained spacing dimensions, all on the "
       "'Grid' tag, in a group (the grid) that remembers them: edit with set_grid, place members with "
       "place_members_on_grid. Drawing snaps to the lines and their crossings. Returns the grid's id and "
       "line ids by name.",
       SCHEMA({"type": "object", "properties": {
         "origin": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "x_spacings": {"type": "array", "items": {"type": "number"}},
         "y_spacings": {"type": "array", "items": {"type": "number"}},
         "label_offset": {"type": "number"}}}),
       [](doc::Modeler& m, const json& a) {
         const gp_Pnt origin = a.contains("origin") ? point(a, "origin") : gp::Origin();
         const auto grid = must(m.createGridLines(origin, numbersOr(a, "x_spacings"), numbersOr(a, "y_spacings"),
                                                  numberOr(a, "label_offset", 1500.0)));
         json lines = json::object();
         for (const ObjectId& id : grid.lines) lines[m.document().find(id)->name] = id;
         return json{{"grid", grid.grid}, {"lines", lines}, {"labels", grid.labels}, {"dimensions", grid.dimensions}};
       }},
      {"hide", "Hide objects (one undo step). Hidden objects are not drawn, snapped to or exported.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.hide(ids(a, "ids")));
         return json::object();
       }},
      {"set_visible",  // lane mcpaudit1
       "表示・非表示: show or hide just these objects, as the outliner's check box (hide only hides, unhide_all shows every "
       "object). One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "visible": {"type": "boolean"}}, "required": ["ids", "visible"]}),
       [](doc::Modeler& m, const json& a) { return setVisibleOf(m, a); }},
      {"unhide_all", "Show every hidden object again (one undo step).", SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         must(m.unhideAll());
         return json::object();
       }},
      {"clear_guides", "Delete all guides (one undo step).", SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         must(m.clearGuides());
         return json::object();
       }},
      {"create_text",
       "Add a text note at 'position' (e.g. a room name or area), with a leader line from 'target' if given.",
       SCHEMA({"type": "object", "properties": {
         "position": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "target": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "text": {"type": "string"}}, "required": ["position", "text"]}),
       [](doc::Modeler& m, const json& a) {
         std::optional<gp_Pnt> target;
         if (a.contains("target")) target = point(a, "target");
         return idResult(must(m.createText(point(a, "position"), target, text(a, "text"))));
       }},
      {"place_device",
       "docs/334: Place a device the plan shows where it is (規則1条の3 表1: 給気口・排気機の位置、住宅用防災機器の位置及び種類): "
       "kind smoke_detector / heat_detector / exhaust_fan / range_hood / supply_vent / water_heater / floor_hatch / undercut / "
       "cooking_appliance (docs/337: こんろ等; its 'note' required: 種別及び発熱量, e.g. \"ガスこんろ 都市ガス 10.78kW\") / ceiling_hatch "
       "(天井点検口, lane ceiling1: its 'note' the size \"450×450\" when known, else the drawing says 未入力; on the 天井伏図 of the "
       "construction set only, z the ceiling's height), "
       "'position' [x,y,z] in mm (z its height, e.g. the storey's FL + 2100), 'airflow' [dx,dy] the way its air goes "
       "(fans and range hoods: out; supply vents: in; undercuts: through the door) and an optional one-line 'note' for the "
       "legend (\"100φ・防火覆い付 FL+2100\"). Drawn on the plan of its storey with the MLIT manual's symbols. "
       "A detector's 'mount': ceiling (天井付け: 壁・はりから 0.6 m 以上) or wall (壁付け: 天井から下へ 0.15〜0.5 m; its z "
       "the detector's centre), as stage 3 looks at its place (docs/lanes/smallfix.md). Lane mep1 (docs/lanes/mep1.md): the "
       "building services' points for the 給排水衛生・電気設備図 (規則1条の3 第4項 表一（五）（十）): service_point (受電点), "
       "power_meter (電力量計), distribution_board (分電盤), water_meter (水道メーター), stop_valve (止水弁), outdoor_tap "
       "(屋外水栓), drain_stack (排水立て管; an upper storey's fixtures drain to the nearest), vent_pipe (通気管), trap "
       "(排水トラップ outside a fixture), cleanout (掃除口), gas_meter, gas_cock; drawn on the services plans only "
       "(plumbing_info reads the connections). Lane calls1: 'devices': [{kind, position, airflow, note, mount, and the keys "
       "change_device takes (cooking_appliance: fuel city_gas|lpg|kerosene|electric, heat kW, sealed; range_hood: hood i (イ形)|ro (ロ形)|none; "
       "range_hood and exhaust_fan: flow_m3h, flow_source; outside_guard, product, duct)}] places many in ONE call and ONE undo step "
       "(all or none; 'ids' in the order given, a refused one named by its number). The same change_device keys on one "
       "device are set on it after it is placed. The answer says the 'room' each is in (null: none; 'rooms' in the list's order) and a "
       "'note' when it is off the house or in no room: look at it. "
       "Lane light1 (docs/lanes/light1.md): for the 電灯・コンセント図 (drawing choice electrical_plans; on no permit sheet): "
       "ceiling_light, downlight, wall_light, switch, switch_3way, outlet, data_outlet (LAN), tv_outlet, ac_indoor, ac_outdoor, "
       "intercom_main (インターホン親機), intercom_door (玄関子機), heater_remote (給湯器リモコン); lane fitout1: switch_dimmer (調光), "
       "switch_motion (人感), floor_outlet (床のコンセント), furniture_outlet (家具内), phone_outlet (電話), security_camera (防犯カメラ). "
       "Their 'position' is a place near the wall or in the room (z any height of the storey): each goes to the ceiling or "
       "the wall face that suits it, clear of doors and windows ('placed_as' says where), at 'height' above the floor (else the "
       "usual one, 目安); with 'front' [dx, dy] or 'snap' false it stays exactly at 'position'. 'count' (口数・連数), 'earth', "
       "'weatherproof', 'product', 'use' (what an outlet is for: 冷蔵庫, エアコン専用 …) and 'circuit' (the 分電盤's circuit it is on: "
       "\"1\"; set_circuits for many at once). Lane exterior3 (docs/lanes/exterior3.md), outside the house, on the 外構図 and its 外の設備の表 (no permit sheet): "
       "gate_light 門灯, garden_light 庭園灯, site_outlet 外のコンセント (as the lights and outlets: circuit, product, weatherproof), nameplate 表札, mailbox ポスト, "
       "ground_tap 散水栓 (height, product, note, front, snap). 'position' near a 門柱 (set_exterior_works) or a 塀 (set_site_fences), within 600 mm, puts it on that face, else on "
       "the ground there; 'height' is over the ground. intercom_door, outlet, wall_light and security_camera near a 門柱 go on it too. "
       "room_device_proposal gives a room's usual set, place_device_row a row of them.",
       SCHEMA({"type": "object", "properties": {
         "kind": {"type": "string", "enum": ["smoke_detector", "heat_detector", "exhaust_fan", "range_hood", "supply_vent", "water_heater", "floor_hatch", "undercut", "cooking_appliance", "ceiling_hatch",
                                             "service_point", "power_meter", "distribution_board", "water_meter", "stop_valve", "outdoor_tap", "drain_stack", "vent_pipe", "trap", "cleanout", "gas_meter", "gas_cock",
                                             "ceiling_light", "downlight", "wall_light", "switch", "switch_3way", "outlet", "data_outlet", "tv_outlet", "ac_indoor", "ac_outdoor", "intercom_main", "intercom_door", "heater_remote",
                                             "switch_dimmer", "switch_motion", "floor_outlet", "furniture_outlet", "phone_outlet", "security_camera",
                                             "gate_light", "garden_light", "site_outlet", "nameplate", "mailbox", "ground_tap"]},
         "height": {"type": "number"}, "count": {"type": "integer"}, "earth": {"type": "boolean"}, "weatherproof": {"type": "boolean"},
         "product": {"type": "string"}, "use": {"type": "string"}, "circuit": {"type": "string"}, "front": {"type": "array", "items": {"type": "number"}}, "snap": {"type": "boolean"},
         "position": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "airflow": {"type": "array", "items": {"type": "number"}, "minItems": 2, "maxItems": 2},
         "note": {"type": "string"},
         "mount": {"type": "string", "enum": ["ceiling", "wall"]},
         "fuel": {"enum": ["city_gas", "lpg", "kerosene", "electric", ""]}, "heat": {"type": "number"}, "sealed": {"type": "boolean"},
         "hood": {"enum": ["i", "ro", "none", ""]},
         "flow_m3h": {"type": "number"}, "flow_source": {"type": "string"}, "outside_guard": {"type": "string"}, "duct": {"type": "string"},
         "devices": {"type": "array", "items": {"type": "object"}}}}),
       [](doc::Modeler& m, const json& a) { return placeDevices(m, a); }},
#include "CommandApiLightingTable.inc"  // lane light1
#include "CommandApiFinishTable.inc"  // lane finishspec1
      {"set_text", "Change the text of a dimension (empty = measured value) or a text note.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "text": {"type": "string"}},
               "required": ["id", "text"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.setAnnotationText(text(a, "id"), text(a, "text")));
         return idResult(text(a, "id"));
       }},
      {"create_polygon", "Create a planar polygon profile from 3+ coplanar points (closed implicitly).",
       SCHEMA({"type": "object", "properties": {
         "points": {"type": "array", "items": {"type": "array", "items": {"type": "number"}}},
         "name": {"type": "string"}}, "required": ["points"]}),
       [](doc::Modeler& m, const json& a) {
         return idResult(must(m.createPolygon(points(a, "points"), textOr(a, "name", {}))));
       }},
      {"create_curve", "Create a NURBS curve through points (closed = periodic).",
       SCHEMA({"type": "object", "properties": {
         "points": {"type": "array", "items": {"type": "array", "items": {"type": "number"}}},
         "closed": {"type": "boolean"}, "name": {"type": "string"}}, "required": ["points"]}),
       [](doc::Modeler& m, const json& a) {
         return idResult(must(m.createCurve(points(a, "points"), a.value("closed", false),
                                            textOr(a, "name", {}))));
       }},
      {"set_curve_points",  // lane mcpaudit1
       "曲線の通る点を直す: change the points a create_curve curve goes through: all of them ('points'), or one ('index' from 0 "
       "and 'point'). World points. get_object lists them as curve_points. One undo step.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"},
               "points": {"type": "array", "items": {"type": "array", "items": {"type": "number"}}},
               "index": {"type": "integer", "minimum": 0}, "point": {"type": "array", "items": {"type": "number"}}},
               "required": ["id"]}),
       [](doc::Modeler& m, const json& a) { return setCurvePointsOf(m, a); }},
      {"create_box",
       "Create a parametric box: rectangle at origin (min corner) extruded upwards. One undo step.",
       SCHEMA({"type": "object", "properties": {
         "origin": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "width": {"type": "number"}, "depth": {"type": "number"}, "height": {"type": "number"},
         "name": {"type": "string"}}, "required": ["origin", "width", "depth", "height"]}),
       [](doc::Modeler& m, const json& a) {
         geom::SketchPlane plane = geom::SketchPlane::ground();
         plane.origin = point(a, "origin");
         const int openBefore = m.history().groupDepth();
         m.history().beginGroup("Box");
         try {
           const ObjectId id = must(m.createRectangle(plane, number(a, "width"), number(a, "depth"),
                                                      textOr(a, "name", {})));
           must(m.extrude(id, number(a, "height")));
           m.history().endGroup();
           return idResult(id);
         } catch (...) {
           m.history().abortTo(openBefore);
           throw;
         }
       }},

      // ---- editing
      {"extrude", "Extrude a profile object along its normal (distance may be negative).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "distance": {"type": "number"}},
               "required": ["id", "distance"]}),
       [](doc::Modeler& m, const json& a) {
         const auto r = must(m.extrude(text(a, "id"), number(a, "distance")));
         return json{{"id", r.id}, {"parameter", r.parameterKey}};
       }},
      {"push_pull",
       "Push/pull a planar face. face = index from get_object, or {\"normal\": [x,y,z]} for the outermost "
       "face facing that way, plus \"near\": [x,y,z] for the one of those closest to a point (several "
       "equally outermost / close are refused, listing them). Planar faces only; curved faces by index, "
       "e.g. a cylinder side changes its radius. Positive distance moves the face outwards. A profile lying on another "
       "solid's face cuts into it (negative) or joins it (positive); the merged object gets a new "
       "id, so always continue with the returned id. A flat face of an open shape (faces deleted, or faces "
       "drawn edge to edge) moves out as on a SketchUp surface: side faces join it back to its edges, a face "
       "beyond an edge on the same plane grows or is divided; closing it makes a solid. With keep_start_face "
       "(SketchUp's Ctrl) the face stays and gives a new solid of its own instead (returned id), the face "
       "taken out of the open shape, which stays open. A wall (create_wall) stays a wall: its end face "
       "changes its length at that end (the wall at that corner goes with it), a side face its thickness "
       "(the other face and its line stay; the walls joined to it follow the face; its openings are cut "
       "through the new thickness), its top its height; parameter is then wall.length / wall.thickness / wall.height "
       "(change it again with change_member) and 'joined_walls' says what followed, as for move. Any other "
       "face of a wall (its bottom, a face inside an opening) is pushed as on any solid: the wall is then no "
       "longer a wall, and the result says so once in 'walls_edited_directly' {names, note} (undo to keep it a wall).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"},
         "face": {"oneOf": [{"type": "integer"}, {"type": "object", "properties": {"normal": {"type": "array"},
                                                                                   "near": {"type": "array"}}}]},
         "distance": {"type": "number"}, "keep_start_face": {"type": "boolean"}}, "required": ["id", "face", "distance"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         const bool keep = a.contains("keep_start_face") && a.at("keep_start_face").get<bool>();
         const auto r = must(m.pushPull(id, selectFace(m, id, arg(a, "face")), number(a, "distance"), keep));
         json result{{"id", r.id}, {"parameter", r.parameterKey}};
         addJoinedWalls(m, result);
         return result;
       }},
      {"face_from_loop",
       "Turn loose open curves (lines from create_polyline-like drawing, open arcs, NURBS) that chain into a "
       "closed planar loop with the given curve into one face (e.g. an arched window outline). The curves' "
       "parameters stay editable as in<i>.<key>. Returns the face id.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) { return idResult(must(m.faceFromLoop(text(a, "id")))); }},
      {"create_line",
       "Draw an open polyline (2+ points), like the line tool: if it closes a planar loop with other loose "
       "lines/arcs it becomes a face (auto_face, default true; one undo step) and the result says so; lines "
       "crossing so that areas close make those faces too. Pieces lying on an edge already there (same "
       "group) are not drawn twice ('ids': the lines left; empty when all was there). A line from edge to "
       "edge across a face splits it (use split_face).",
       SCHEMA({"type": "object", "properties": {
         "points": {"type": "array", "items": {"type": "array", "items": {"type": "number"}}},
         "auto_face": {"type": "boolean"}, "name": {"type": "string"}}, "required": ["points"]}),
       [](doc::Modeler& m, const json& a) {
         const std::vector<gp_Pnt> pts = points(a, "points");
         if (!a.value("auto_face", true)) return idResult(must(m.createPolyline(pts, textOr(a, "name", {}))));
         m.history().beginGroup("Line");
         auto line = m.createPolyline(pts, textOr(a, "name", {}));
         if (!line) {
           m.history().abortGroup();
           throw ApiError(line.error());
         }
         bool loopFound = false;
         auto face = m.faceFromLoop(*line, &loopFound);
         // As the line tool: faces from crossings, then nothing stacked twice.
         std::vector<doc::ObjectId> made{face ? *face : *line};
         if (!face && !loopFound) {
           if (auto crossed = m.facesFromCrossings(*line); crossed) {
             made.insert(made.end(), crossed->begin(), crossed->end());
           }
         }
         auto settled = m.settleOverlaps(made);
         if (!settled) {
           m.history().abortGroup();
           throw ApiError(settled.error());
         }
         m.history().endGroup();
         const std::vector<doc::ObjectId> now = doc::Modeler::settledIds(made, *settled);
         if (face) return json{{"id", now.empty() ? *face : now.front()}, {"face", true}};
         json r = {{"id", now.empty() || !m.document().find(now.front()) ? std::string() : now.front()},
                   {"face", false}, {"ids", now}};
         if (loopFound) r["warning"] = "closed loop could not become a face: " + face.error();
         return r;
       }},
      {"split_face",
       "Draw a line (2+ points) across planar faces to split them, so each part can be pushed/pulled "
       "separately (e.g. a band at 1 m on a wall). The line may start and end outside the faces and run "
       "across several faces side by side; each part running across a face from edge to edge divides it "
       "(a part stopping inside a face does not). Returns the number of faces divided. Or 'curve' instead of 'points': the "
       "id of a loose curve already drawn on the face (create_arc, create_curve): the face is divided along it, as drawing "
       "it on the screen does; the part used is taken up, what sticks out stays. Returns divided.",
       SCHEMA({"type": "object", "properties": {
         "points": {"type": "array", "items": {"type": "array", "items": {"type": "number"}}},
         "curve": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         if (a.contains("curve")) {  // lane mcpaudit1
           if (a.contains("points")) throw ApiError("give 'points' or 'curve', not both");
           if (!must(m.splitWithCurve(text(a, "curve")))) throw ApiError("The curve does not cross a face from edge to edge");
           return json{{"divided", true}};
         }
         // As drawing it: a line across several faces side by side, or
         // starting / ending outside them, divides each face it runs across.
         const doc::Modeler::Divided d = must(m.splitAcross(points(a, "points")));
         if (d.faces == 0) throw ApiError("The line does not cross a face from edge to edge");
         return json{{"faces", d.faces}};
       }},
      {"delete_faces",
       "Delete faces on their own, like selecting faces and pressing Delete (SketchUp): the faces go, their "
       "edges stay as lines unless still used by a face that is left. A loose profile leaves its outline; a "
       "solid becomes an open shape (kind Shell) that can still be drawn on, painted and have more faces "
       "deleted (push/pull and Booleans need it closed again: fill_holes); all faces of an object leave all "
       "its edges as lines. 'edges' (optional) are taken away too, with the faces they bound. faces = list of "
       "selectors (index, {\"normal\": [...], \"near\": [...]}); edges = edge selectors as for erase_line. "
       "Returns the object's id (absent when nothing of it is left) and the lines made. One undo step.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "faces": {"type": "array"},
               "edges": {"type": "array"}},
               "required": ["id", "faces"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         const json& list = arg(a, "faces");
         if (!list.is_array()) throw ApiError("'faces' must be a list");
         std::vector<TopoDS_Face> faces;
         for (const json& f : list) faces.push_back(selectFace(m, id, f));
         std::vector<TopoDS_Edge> edges;
         if (a.contains("edges")) {
           for (const json& e : arg(a, "edges")) edges.push_back(selectEdge(m, id, e));
         }
         const auto lines = must(m.deleteFaces(id, faces, edges));
         json out{{"lines", lines}};
         if (m.document().find(id)) out["id"] = id;
         return out;
       }},
      {"fill_holes", "Fill the flat holes of open shapes with faces; closed again they are solids. One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.fillHoles(ids(a, "ids")));
         return idsResult(ids(a, "ids"));
       }},
      {"reverse_faces", "Turn the faces of open shapes / single faces over (front <-> back). Solids always face out.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.reverseFaces(ids(a, "ids")));
         return idsResult(ids(a, "ids"));
       }},
      {"set_locked",
       "Lock objects (true) so that nobody moves, scales or deletes them by accident - e.g. an image underlay "
       "traced over (kind Image) - or unlock them (false). Locked objects are still shown and snapped to.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "locked": {"type": "boolean"}}, "required": ["ids", "locked"]}),
       [](doc::Modeler& m, const json& a) {
         const json& locked = arg(a, "locked");
         if (!locked.is_boolean()) throw ApiError("'locked' must be true or false");
         must(m.setLocked(ids(a, "ids"), locked.get<bool>()));
         return idsResult(ids(a, "ids"));
       }},
      {"erase_edge",
       "The eraser on a line: a line dividing a flat face (made by split_face, or a line drawn across a "
       "loose profile) is taken away and the face is one again; the shape itself does not change. A real "
       "corner of the shape is refused. edge = index or {\"near\": [x,y,z]} (a point on the line). Returns "
       "the object holding the merged face (a loose profile's parts become one new object).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "edge": {}}, "required": ["id", "edge"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         return idResult(must(m.eraseEdge(id, selectEdge(m, id, arg(a, "edge")))));
       }},
      {"move_vertices",
       "Reshape a solid, face or open shape by moving corners (world points on its vertices) by delta, "
       "keeping every face flat: two corners = an edge (e.g. lift the top edge of a box into a roof slope), "
       "all corners of a face = the face (any direction, unlike push/pull). Faces beside it in the same group "
       "that share an edge with it (the other half of a split face) follow. A face that cannot stay flat is "
       "folded into flat pieces along new edges (SketchUp Autofold; only where needed, convex faces without "
       "holes) unless autofold is false, then the move is refused. Refused when a face would turn over or "
       "collapse, or the solid would cross itself; nothing changes then. Or pass edge (index or "
       "{\"near\": [x,y,z]}) instead of points to move that edge, or 'vertices': corner numbers from "
       "get_object.corners. The move is 'delta', or 'from' and 'to' (points or references: to - from, e.g. "
       "from the corner to a grid crossing). One undo step; the distance becomes a parameter (opN.distance). "
       "Lane trimedit (G-D): a point inside a straight edge (not a corner) becomes a corner there and moves: "
       "points may be [x,y,z] on an edge or {\"id\", \"edge\": n, \"t\": 0..1}; or give edge with 't' "
       "(0..1 along it, 0.5 the middle) to move that one point of the edge instead of the whole edge, e.g. "
       "{\"id\": box, \"edge\": 6, \"t\": 0.5, \"delta\": [0, 0, 1500]} lifts the middle of a box's top edge "
       "into a gable. Read back with get_object (corners).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"},
               "points": {"type": "array", "items": {}},
               "vertices": {"type": "array", "items": {"type": "integer"}},
               "edge": {}, "t": {"type": "number"}, "delta": {"type": "array", "items": {"type": "number"}}, "from": {"type": "array"},
               "to": {"type": "array"}, "autofold": {"type": "boolean"}},
               "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         std::vector<gp_Pnt> corners;
         if (a.contains("vertices")) {  // lane pointref: get_object.corners numbers
           for (const json& n : arg(a, "vertices")) corners.push_back(xyz(json{{"id", id}, {"vertex", n}}, "vertices"));
         }
         if (a.contains("edge")) {
           const TopoDS_Edge edge = selectEdge(m, id, a.at("edge"));
           TopoDS_Vertex v1, v2;
           TopExp::Vertices(edge, v1, v2);
           if (a.contains("t")) {  // lane trimedit: one point of the edge
             const double t = number(a, "t");
             if (!(t > 0 && t < 1)) throw ApiError("'t' must be between 0 and 1 (0 and 1 are its corners: use vertices)");
             const gp_Pnt p1 = BRep_Tool::Pnt(v1), p2 = BRep_Tool::Pnt(v2);
             corners.push_back(p1.Translated(gp_Vec(p1, p2) * t));
           } else {
             corners.push_back(BRep_Tool::Pnt(v1));
             corners.push_back(BRep_Tool::Pnt(v2));
           }
         }
         if (a.contains("points")) {
           const std::vector<gp_Pnt> more = points(a, "points");
           corners.insert(corners.end(), more.begin(), more.end());
         }
         if (corners.empty()) throw ApiError("give points, vertices or edge");
         must(m.moveVertices(id, corners, vectorArg(a, "delta"), a.value("autofold", true)));
         return idResult(id);
       }},
      {"set_edges_hidden",
       "Hide (hidden=true, default) or show again the lines of edges of a solid, face or open shape. Display "
       "only: the faces on both sides stay split (e.g. keep a wall divided for two materials without the "
       "line showing). edges = list of index or {\"near\": [x,y,z]}. One undo step; saved.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "edges": {"type": "array"},
               "hidden": {"type": "boolean"}}, "required": ["id", "edges"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         std::vector<TopoDS_Edge> edges;
         for (const json& e : arg(a, "edges")) edges.push_back(selectEdge(m, id, e));
         must(m.setEdgesHidden(id, edges, a.value("hidden", true)));
         return json{{"id", id}, {"hidden_edges", m.document().find(id)->hiddenEdges.size()}};
       }},
      {"show_hidden_edges", "Show every hidden edge line of the objects (and of what they contain).",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.showHiddenEdges(ids(a, "ids")));
         return idsResult(ids(a, "ids"));
       }},
      // Lane intersect (G-C, docs/lanes/intersect.md).
      {"intersect_faces",
       "Intersect Faces, as in SketchUp: where the objects meet, their faces are divided along the lines they meet "
       "in; the form does not change, and each piece can then be pushed / pulled, painted or deleted on its own "
       "(get_object lists the faces). with = \"selection\" (default: the objects with each other, 2 or more) or "
       "\"model\" (the objects with everything visible). Groups count as what they hold. Only solids, faces and "
       "open shapes made by drawing are divided: walls, floors, roofs, members and other building elements (their "
       "parameters make their form, which a division could not keep), components and locked objects are not - they "
       "still divide the others; 'skipped' gives each one's reason. preview = true: what would be divided, nothing "
       "changes. One undo step; nothing changes on a failure (also when nothing meets).",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "with": {"type": "string", "enum": ["selection", "model"]}, "preview": {"type": "boolean"}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string with = a.value("with", std::string("selection"));
         if (with != "selection" && with != "model") throw ApiError("'with' is selection or model");
         const bool preview = a.value("preview", false);
         const auto outcome = m.intersectFaces(ids(a, "ids"), with == "model", preview);
         if (!outcome) throw ApiError(outcome.error());
         json divided = json::array(), skipped = json::array();
         for (const auto& d : outcome->divided)
           divided.push_back({{"id", d.id}, {"faces_before", d.facesBefore}, {"faces_after", d.facesAfter},
                              {"lines", d.lines}});
         for (const auto& [id, why] : outcome->skipped) skipped.push_back({{"id", id}, {"reason", why}});
         return json{{"divided", divided}, {"skipped", skipped}, {"preview", preview}};
       }},
      {"soften_edges",
       "Soften Edges, as in SketchUp: the edges of the objects (and of what they hold) where the faces on both "
       "sides meet at 'angle' degrees or less (default 20; their normals turning by at most that) are hidden and "
       "shaded smooth across; edges softened before above the angle are shown again. Lines dividing a flat face "
       "stay. Display only: the faces and the shape stay, and a softened edge is not drawn on drawings except where "
       "it is the outline. angle 0 unsoftens. Read back with get_object (soft_edges, hidden_edges). One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "angle": {"type": "number"}}, "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         const auto outcome = m.softenEdges(ids(a, "ids"), a.value("angle", 20.0));
         if (!outcome) throw ApiError(outcome.error());
         json skipped = json::array();
         for (const auto& [id, why] : outcome->skipped) skipped.push_back({{"id", id}, {"reason", why}});
         return json{{"changed", outcome->objects}, {"soft_edges", outcome->softened}, {"skipped", skipped}};
       }},
      {"unsoften_edges",
       "Unsoften: the softened edges of the objects (and of what they hold) are shown again and shaded sharp; "
       "edges hidden by hand (set_edges_hidden) stay hidden. One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         const auto outcome = m.unsoftenEdges(ids(a, "ids"));
         if (!outcome) throw ApiError(outcome.error());
         return json{{"changed", outcome->objects}};
       }},
      {"erase_line",
       "The eraser on a line, as in SketchUp: on a loose line / arc only the piece between its neighbouring "
       "crossings or touching ends goes (the rest stays as lines); on the outline of a flat face the face goes "
       "and its other edges stay as lines; on a line dividing a flat face of a solid the faces merge; on a "
       "corner edge of a solid the faces meeting there go and the shape stays open. edge = index or "
       "{\"near\": [x,y,z]} (a point on the line, also choosing the piece). Returns the lines left.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "edge": {}}, "required": ["id", "edge"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         const json& selector = arg(a, "edge");
         const TopoDS_Edge edge = selectEdge(m, id, selector);
         gp_Pnt at;
         if (selector.is_object() && selector.contains("near")) {
           at = gp_Pnt(xyz(selector.at("near"), "near"));
         } else {
           BRepAdaptor_Curve c(edge);
           at = c.Value(0.5 * (c.FirstParameter() + c.LastParameter()));
         }
         const doc::ObjectKind kind = object(m, id).kind();
         if (kind == doc::ObjectKind::Curve) return json{{"lines", must(m.eraseLinePiece(id, edge, at))}};
         if (kind == doc::ObjectKind::Face) {
           if (m.eraseEdge(id, edge)) return json{{"id", id}};
           return json{{"lines", must(m.eraseLinePiece(id, edge, at))}};
         }
         if (auto merged = m.eraseEdge(id, edge)) return json{{"id", *merged}};
         must(m.eraseCornerEdge(id, edge));
         return json{{"id", id}, {"open", true}};
       }},
      {"set_parameter", "Change a parameter (see get_object.parameters), e.g. op0.distance or width.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "key": {"type": "string"},
               "value": {"type": "number"}}, "required": ["id", "key", "value"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.setParameter(text(a, "id"), text(a, "key"), number(a, "value")));
         return idResult(text(a, "id"));
       }},
      {"offset",
       "Offset a profile's outline (new object; positive = outwards). The two outlines divide the plane as in "
       "SketchUp: inwards the original becomes the frame around the new face, outwards the new face is the "
       "frame; either can be pushed/pulled alone. With 'face' (a solid's planar face) and a negative distance "
       "the outline is drawn onto that face, dividing it into frame and inner face of the solid (returns the "
       "solid; the distance is its last opN.distance parameter); outwards it is a new profile on that plane.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "distance": {"type": "number"},
               "face": {"oneOf": [{"type": "integer"}, {"type": "object"}]}}, "required": ["id", "distance"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         if (a.contains("face")) {
           return idResult(must(m.offsetSolidFace(id, selectFace(m, id, a.at("face")), number(a, "distance"))));
         }
         return idResult(must(m.offset(id, number(a, "distance"))).id);
       }},
      {"move",
       "Move objects by a vector. Walls joined to a moved wall (corners, T joints made by create_wall) are made "
       "longer or shorter so the joints stay: 'joined_walls' {followed, left: [names that could not follow, e.g. "
       "an opening would be left outside], beams: beams that end in a moved wall they run across (wall to "
       "wall), made longer / shorter, rooms: room markers the wall reached or passed, put back inside their room, "
       "shared_rooms: [rooms now in one region with another room]}. A wall moved across a wall that stands still is parted there, one "
       "wall to each of that wall's faces, as a wall drawn across one (its openings go with their part): "
       "'joined_walls.split' {walls, new_ids: [the walls made of the far parts; the moved id keeps the near "
       "part]}; with an opening where the walls cross it stays whole and is named in 'joined_walls.unsplit' "
       "(move the opening with move_opening, or the wall). keep_joins: false moves the objects alone. One undo step. "
       "Instead of 'vector' give 'from' and 'to' (points or references, e.g. from {\"id\": box, \"corner\": \"min\"} "
       "to {\"id\": wall, \"vertex\": 3}): the move is to - from, so that point lands on this one.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "vector": {"type": "array", "items": {"type": "number"}}, "from": {"type": "array"},
               "to": {"type": "array"}, "keep_joins": {"type": "boolean"}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         {
           const KeepJoins joins(m, a.value("keep_joins", true));
           must(m.move(ids(a, "ids"), vectorArg(a, "vector")));
         }
         json result = idsResult(ids(a, "ids"));
         addJoinedWalls(m, result);
         return result;
       }},
      {"rotate",
       "Rotate objects about an axis (degrees). A wall turned in plan (about an upright axis) keeps its corners "
       "and T joints: the walls joined to it, and the wall itself, are made longer or shorter to where their "
       "lines meet now ('joined_walls' as for move; a corner turned until the walls run alongside is let go). "
       "keep_joins: false turns the objects alone. One undo step. Instead of 'angle' give 'from_direction' and "
       "'to_direction' (vectors or references such as {\"id\", \"edge\"}): the turn about the axis that brings the "
       "first onto the second as seen along the axis (e.g. a box's edge onto a slanted wall's edge); the result "
       "says the 'angle' used.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "axis_origin": {"type": "array"}, "axis_direction": {"type": "array"}, "angle": {"type": "number"},
               "from_direction": {"type": "array"}, "to_direction": {"type": "array"},
               "keep_joins": {"type": "boolean"}},
               "required": ["ids", "axis_origin"]}),
       [](doc::Modeler& m, const json& a) {
         const gp_Dir axis = direction(a, "axis_direction", gp::DZ());
         double angle = 0.0;
         if (a.contains("from_direction") || a.contains("to_direction")) {  // lane pointref
           if (a.contains("angle")) throw ApiError("give 'angle' or 'from_direction' and 'to_direction', not both");
           angle = pointref::turnAngle(gp_Vec(xyz(arg(a, "from_direction"), "from_direction")),
                                       gp_Vec(xyz(arg(a, "to_direction"), "to_direction")), gp_Vec(axis));
         } else {
           angle = number(a, "angle") * kDegree;
         }
         {
           const KeepJoins joins(m, a.value("keep_joins", true));
           must(m.rotate(ids(a, "ids"), gp_Ax1(point(a, "axis_origin"), axis), angle));
         }
         json result = idsResult(ids(a, "ids"));
         if (a.contains("from_direction")) result["angle"] = std::round(angle / kDegree * 1e6) / 1e6;
         addJoinedWalls(m, result);
         return result;
       }},
      {"scale",
       "Scale objects about the world point 'center'. Uniformly by 'factor' (parametric: stays editable as "
       "op<N>.scale), or per direction with 'factors': [fx, fy, fz] along 'x_axis' / 'y_axis' (world, "
       "perpendicular; default the world axes; z = x cross y), e.g. a 1000 box twice as wide: factors [2,1,1] "
       "about its min corner. Exact B-rep (circles become ellipses). Factors must be positive. Groups scale "
       "their contents; components and images (per direction) are refused. One undo step.",
       SCHEMA({"type": "object", "properties": {
         "ids": {"type": "array", "items": {"type": "string"}},
         "center": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "factor": {"type": "number"},
         "factors": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "x_axis": {"type": "array"}, "y_axis": {"type": "array"}}, "required": ["ids", "center"]}),
       [](doc::Modeler& m, const json& a) {
         if (a.contains("factors")) {
           const gp_XYZ f = xyz(a.at("factors"), "factors");
           must(m.stretch(ids(a, "ids"), point(a, "center"), direction(a, "x_axis", gp::DX()),
                          direction(a, "y_axis", gp::DY()), f.X(), f.Y(), f.Z()));
           return json::object();
         }
         must(m.scale(ids(a, "ids"), point(a, "center"), number(a, "factor")));
         return json::object();
       }},
      {"copy_array",
       "Copy objects ('ids') or only some edges ('edges': [{\"id\": object, \"edge\": index or "
       "{\"near\": [x,y,z]}}], copied as lines; a straight copy lying across a face from edge to edge divides "
       "it, a copy on an existing edge is not made twice) 'count' times. Linear: give 'vector'; it is the step "
       "between copies, or with 'divide': true the whole distance divided into 'count' steps (SketchUp '/3'). "
       "Polar: give axis_origin, axis_direction and 'angle' (step, degrees; 'divide' divides it too). "
       "'elements' (as in delete: faces / edges picked on an object) copies just those faces (each a face of "
       "its own) and edges (lines), never the object they belong to. One undo step. Instead of 'vector' give "
       "'from' and 'to' (points or references): the step is to - from (with divide, the whole distance).",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "edges": {"type": "array"}, "elements": {"type": "array"}, "count": {"type": "integer"},
               "vector": {"type": "array"}, "from": {"type": "array"}, "to": {"type": "array"},
               "divide": {"type": "boolean"}, "axis_origin": {"type": "array"},
               "axis_direction": {"type": "array"}, "angle": {"type": "number"}}}),
       [](doc::Modeler& m, const json& a) {
         const int count = a.value("count", 1);
         if (count < 1 || count > 10000) throw ApiError("count must be between 1 and 10000");
         const double share = a.value("divide", false) ? 1.0 / count : 1.0;
         gp_Trsf step;
         if (a.contains("vector") || a.contains("from")) {
           step.SetTranslation(vectorArg(a, "vector") * share);
         } else {
           step.SetRotation(gp_Ax1(point(a, "axis_origin"), direction(a, "axis_direction", gp::DZ())),
                            number(a, "angle") * kDegree * share);
         }
         if (a.contains("edges")) {
           std::vector<TopoDS_Edge> edges;
           for (const json& item : arg(a, "edges")) edges.push_back(selectEdge(m, text(item, "id"), arg(item, "edge")));
           return idsResult(must(m.copyEdges(edges, step, count)));
         }
         if (a.contains("elements")) return idsResult(must(m.copyElements(selectionTargets(m, a), step, count)));
         return idsResult(must(m.copy(ids(a, "ids"), step, count)));
       }},
      {"boolean", "Solid union / subtract (first minus the others) / intersect. Parametric.",
       SCHEMA({"type": "object", "properties": {"operation": {"enum": ["union", "subtract", "intersect"]},
               "ids": {"type": "array", "items": {"type": "string"}}}, "required": ["operation", "ids"]}),
       [](doc::Modeler& m, const json& a) {
         return idResult(must(m.boolean(booleanKind(text(a, "operation")), ids(a, "ids"))));
       }},
      {"revolve", "Revolve a profile around an axis (degrees, default 360). Parametric angle.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "axis_origin": {"type": "array"},
               "axis_direction": {"type": "array"}, "angle": {"type": "number"}}, "required": ["id", "axis_origin"]}),
       [](doc::Modeler& m, const json& a) {
         return idResult(must(m.revolveObject(
             text(a, "id"), gp_Ax1(point(a, "axis_origin"), direction(a, "axis_direction", gp::DZ())),
             numberOr(a, "angle", 360.0) * kDegree)));
       }},
      {"loft", "Loft through section profiles/curves in order (solid by default). Parametric.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "solid": {"type": "boolean"}}, "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         return idResult(must(m.loftObjects(ids(a, "ids"), a.value("solid", true))));
       }},
      {"follow_me",
       "SketchUp's Follow Me: sweep the profile face along 'path' (a curve object), along 'path_edges' (edges "
       "selected first, possibly of several objects: a list of {\"id\": object} for all its edges or "
       "{\"id\": object, \"edge\": index or {\"near\": [x,y,z]}}; joined into one path whatever their order; "
       "branches, gaps and duplicates are refused with the reason), or around the outline of a solid's face "
       "('around': {\"id\": solid, \"face\": index or {\"normal\": [...]}}). The profile is consumed; its "
       "dimensions stay editable on the result (in0.<key>).",
       SCHEMA({"type": "object", "properties": {"profile": {"type": "string"}, "path": {"type": "string"},
               "path_edges": {"type": "array"}, "around": {"type": "object"}}, "required": ["profile"]}),
       [](doc::Modeler& m, const json& a) {
         if (a.contains("path")) return idResult(must(m.followMe(text(a, "profile"), text(a, "path"))));
         if (a.contains("path_edges")) {
           std::vector<TopoDS_Edge> edges;
           for (const json& item : arg(a, "path_edges")) {
             const ObjectId owner = text(item, "id");
             if (item.contains("edge")) {
               edges.push_back(selectEdge(m, owner, item.at("edge")));
               continue;
             }
             TopTools_IndexedMapOfShape all;
             TopExp::MapShapes(m.document().worldShape(object(m, owner)), TopAbs_EDGE, all);
             for (int i = 1; i <= all.Extent(); ++i) edges.push_back(TopoDS::Edge(all(i)));
           }
           return idResult(must(m.followMe(text(a, "profile"), edges)));
         }
         const json& around = arg(a, "around");
         const ObjectId solid = text(around, "id");
         const TopoDS_Face face = selectFace(m, solid, arg(around, "face"));
         return idResult(must(m.followMe(text(a, "profile"), BRepTools::OuterWire(face))));
       }},
      {"sweep", "Sweep a profile along a path curve. Parametric.",
       SCHEMA({"type": "object", "properties": {"profile": {"type": "string"}, "path": {"type": "string"}},
               "required": ["profile", "path"]}),
       [](doc::Modeler& m, const json& a) {
         return idResult(must(m.sweepObject(text(a, "profile"), text(a, "path"))));
       }},
      {"sweep2",
       "Rhino's Sweep2: 'profiles' (curves or faces) swept along 'rail1' while kept touching 'rail2', each "
       "turned and stretched to span the rails. Each of rail1 / rail2 / profiles items is an object id "
       "(a curve) or {\"id\": object, \"edge\": index or {\"near\": [x,y,z]}} for one edge of it. The inputs "
       "stay; the result is a new object (closed profiles give a solid).",
       SCHEMA({"type": "object", "properties": {"rail1": {}, "rail2": {}, "profiles": {"type": "array"}},
               "required": ["rail1", "rail2", "profiles"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::Modeler::CurvePick> profiles;
         for (const json& p : arg(a, "profiles")) profiles.push_back(curvePick(m, p));
         return idResult(must(m.sweep2(curvePick(m, arg(a, "rail1")), curvePick(m, arg(a, "rail2")), profiles)));
       }},
      {"edge_surface",
       "Rhino's EdgeSrf: a surface from 2, 3 or 4 boundary curves ('curves': ids or {\"id\", \"edge\"} picks). "
       "Two are joined straight across; three or four must meet end to end. The curves stay.",
       SCHEMA({"type": "object", "properties": {"curves": {"type": "array"}}, "required": ["curves"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::Modeler::CurvePick> curves;
         for (const json& p : arg(a, "curves")) curves.push_back(curvePick(m, p));
         return idResult(must(m.surfaceFromCurves(curves, false)));
       }},
      {"patch",
       "Rhino's Patch: a smooth surface over one closed outline of any number of curves ('curves': ids or "
       "{\"id\", \"edge\"} picks); a flat outline gives a flat face. The curves stay.",
       SCHEMA({"type": "object", "properties": {"curves": {"type": "array"}}, "required": ["curves"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::Modeler::CurvePick> curves;
         for (const json& p : arg(a, "curves")) curves.push_back(curvePick(m, p));
         return idResult(must(m.surfaceFromCurves(curves, true)));
       }},
      {"fillet_edges",
       "Round edges of a solid: 'edges' are edge indices or {\"near\": [x,y,z]} selectors, 'radius' in mm. "
       "Returns the parameter key; set_parameter changes the radius later.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "edges": {"type": "array"},
               "radius": {"type": "number"}}, "required": ["id", "edges", "radius"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         std::vector<TopoDS_Edge> edges;
         for (const json& e : arg(a, "edges")) edges.push_back(selectEdge(m, id, e));
         return json{{"id", id}, {"parameter", must(m.roundEdges(id, edges, number(a, "radius"), false))}};
       }},
      {"chamfer_edges",
       "Bevel edges of a solid by equal distances: 'edges' as fillet_edges, 'size' in mm. Returns the "
       "parameter key.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "edges": {"type": "array"},
               "size": {"type": "number"}}, "required": ["id", "edges", "size"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         std::vector<TopoDS_Edge> edges;
         for (const json& e : arg(a, "edges")) edges.push_back(selectEdge(m, id, e));
         return json{{"id", id}, {"parameter", must(m.roundEdges(id, edges, number(a, "size"), true))}};
       }},
      {"fillet_corners",
       "Round (or with 'chamfer': true, cut) corners of a flat face object: 'corners' are points [x,y,z] at "
       "the corners, or omitted for every corner; 'size' in mm. Returns the parameter key.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "corners": {"type": "array"},
               "size": {"type": "number"}, "chamfer": {"type": "boolean"}}, "required": ["id", "size"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         std::vector<gp_Pnt> corners;
         if (a.contains("corners")) {
           for (const json& c : arg(a, "corners")) corners.push_back(gp_Pnt(c.at(0), c.at(1), c.at(2)));
         } else {
           TopExp_Explorer f(m.document().worldShape(object(m, id)), TopAbs_FACE);
           if (f.More()) corners = geom::faceCorners(TopoDS::Face(f.Current()));
         }
         return json{{"id", id},
                     {"parameter", must(m.roundCorners(id, corners, number(a, "size"), a.value("chamfer", false)))}};
       }},
      {"fillet_lines",
       "AutoCAD's fillet (or with 'chamfer': true, chamfer) of two straight lines: 'a' and 'b' are "
       "{\"id\": line object, \"segment\": index (default 0), \"near\": [x,y,z] on the part to keep}; each is "
       "cut back or extended to meet the other and joined by an arc of 'size' mm (0: they just meet). "
       "Returns the new arc / cut line, if any.",
       SCHEMA({"type": "object", "properties": {"a": {"type": "object"}, "b": {"type": "object"},
               "size": {"type": "number"}, "chamfer": {"type": "boolean"}}, "required": ["a", "b", "size"]}),
       [](doc::Modeler& m, const json& a) {
         auto pick = [&](const json& p) {
           return doc::Modeler::LinePick{text(p, "id"), p.value("segment", std::size_t(0)), point(p, "near")};
         };
         const auto joint = must(m.filletLines(pick(arg(a, "a")), pick(arg(a, "b")), number(a, "size"),
                                               a.value("chamfer", false)));
         return joint ? json{{"id", *joint}} : json{{"id", nullptr}};
       }},
      // ---- lane trimedit (G-D, docs/lanes/trimedit.md)
      {"add_edge_points",
       "Points on an edge (SketchUp: a point on a line): new corners inside a straight edge of a solid, face or "
       "open shape; the form stays, and each new corner can then be moved (move_vertices) to reshape it. "
       "edge = index or {\"near\": [x,y,z]}; where: 't' (0..1, 0.5 = middle), 'ts' (several), 'divisions' n "
       "(n equal parts: n - 1 points), or 'distance' mm from the edge's first corner (get_object.edges 'start'). "
       "Or 'points': [x,y,z] / references on edges. A neighbour in the same group sharing the edge gets the "
       "points too. One undo step. Returns the points added (world); read back with get_object (corners).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "edge": {}, "t": {"type": "number"},
               "ts": {"type": "array", "items": {"type": "number"}}, "divisions": {"type": "integer"},
               "distance": {"type": "number"}, "points": {"type": "array", "items": {}}},
               "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         std::vector<gp_Pnt> pts;
         if (a.contains("edge")) {
           const TopoDS_Edge edge = selectEdge(m, id, a.at("edge"));
           if (BRepAdaptor_Curve(edge).GetType() != GeomAbs_Line) throw ApiError("points are added on straight edges only");
           const gp_Pnt p1 = BRep_Tool::Pnt(TopExp::FirstVertex(edge)), p2 = BRep_Tool::Pnt(TopExp::LastVertex(edge));
           const double length = p1.Distance(p2);
           std::vector<double> ts;
           if (a.contains("t")) ts.push_back(number(a, "t"));
           for (double t : numbersOr(a, "ts")) ts.push_back(t);
           if (a.contains("divisions")) {
             const json& n = a.at("divisions");
             if (!n.is_number_integer() || n.get<int>() < 2 || n.get<int>() > 100) throw ApiError("'divisions' is 2 to 100");
             for (int i = 1; i < n.get<int>(); ++i) ts.push_back(static_cast<double>(i) / n.get<int>());
           }
           if (a.contains("distance")) ts.push_back(number(a, "distance") / std::max(length, 1e-9));
           if (ts.empty()) throw ApiError("say where on the edge: t, ts, divisions or distance");
           for (double t : ts) {
             if (!(t > 0 && t < 1)) throw ApiError("a point must lie inside the edge (t between 0 and 1, distance between 0 and its length)");
             pts.push_back(p1.Translated(gp_Vec(p1, p2) * t));
           }
         }
         if (a.contains("points")) {
           const std::vector<gp_Pnt> more = points(a, "points");
           pts.insert(pts.end(), more.begin(), more.end());
         }
         if (pts.empty()) throw ApiError("give edge (with t, ts, divisions or distance) or points");
         must(m.insertEdgePoints(id, pts));
         json added = json::array();
         for (const gp_Pnt& p : pts) added.push_back({p.X(), p.Y(), p.Z()});
         return json{{"id", id}, {"points", added}};
       }},
      {"trim",
       "AutoCAD's trim (quick mode): cut a straight line, a wall (drawn by the wall tool) or a member (beam, "
       "column, brace) back at the boundaries crossing it. 'at' = a point on the part to take away (or a "
       "reference such as {\"id\", \"edge\": n, \"t\": 0.9}): that part goes, up to the nearest boundary "
       "either side (or the end). boundaries (optional, default every visible object): ids, or "
       "{\"id\", \"edge\": n | {near}} / {\"id\", \"face\": n | {normal, near}} for one edge / face. A line's "
       "middle taken away parts it in two (returns 'made', the new line). A wall or member stops at the face of "
       "the boundary on the side kept; it is trimmed at its ends only. Refused (nothing changes) where a wall's "
       "joint would break: the end is joined to another wall (corner / T; change_member {length, fixed_end} "
       "carries the corner along instead), another wall is joined to the part that would go, the wall is pinned "
       "to the grid, an opening would be left outside. 'preview': true says what would happen and changes "
       "nothing. One undo step. Read back with get_object (a line) or member_info (a wall or member).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "at": {}, "boundaries": {"type": "array"},
               "segment": {"type": "integer"}, "preview": {"type": "boolean"}}, "required": ["id", "at"]}),
       [](doc::Modeler& m, const json& a) { return trimCommand(m, a, false); }},
      {"extend",
       "AutoCAD's extend: lengthen a straight line, a wall (drawn by the wall tool) or a member to the first "
       "boundary beyond its end. 'at' = a point near the end to lengthen (or {\"id\", \"edge\": n, \"t\": "
       "0.9}); boundaries as for trim (default every visible object). A wall or member reaches the near face of "
       "what it meets (a wall then butts against it: a T joint). A line extends at its free ends only. Refused "
       "(nothing changes) when nothing lies beyond the end, the wall's end is joined to another wall, the wall or "
       "the member's end is pinned to the grid. 'preview': true changes nothing. One undo step. Read back with "
       "get_object (a line) or member_info (a wall or member).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "at": {}, "boundaries": {"type": "array"},
               "segment": {"type": "integer"}, "preview": {"type": "boolean"}}, "required": ["id", "at"]}),
       [](doc::Modeler& m, const json& a) { return trimCommand(m, a, true); }},
      // ---- lane mirror (G-E, docs/lanes/mirror.md)
      {"mirror",
       "Mirror objects ('ids') across a plane, in place or ('copy': true) as a mirrored copy with the originals kept "
       "(Rhino's Mirror; a mirrored plan in one step). The plane: 'line': [p, q] (points or references) = the upright "
       "plane through that line in plan (the usual case); or 'point' + 'normal'; or 'face': {\"id\", \"face\": index or "
       "{\"normal\"/\"near\"}} = the plane of that flat face. Each thing keeps what it is: walls stay walls (drawn the "
       "other way so the outside stays outside; their openings go with the mirror) and 'flip_hands' (default true) turns "
       "their doors / windows over (hinge, slide, fold: left <-> right; false keeps the hands as they were); fixtures are "
       "turned over (left / right); stairs are laid out mirrored (they turn and go up the mirrored way, handrails and side "
       "boards change sides); members and frames take the mirrored place (sections unchanged; a section with a left and a "
       "right, an angle or a channel, is refused); slabs, rooms, devices, texts, dimensions, guides, lines and solids "
       "mirrored exactly. Walls, slabs, stairs, fixtures and devices need an upright plane. Refused with the reason "
       "(nothing changes): roofs, balconies and other things whose sizes the mirror would break, images, grid lines, walls "
       "pinned to the grid or edited by hand. One undo step. Returns ids (with copy: the new ones), hands_flipped, "
       "fixtures_flipped. Read back with get_object / list_objects (member_info, stair_info, list_openings for the hands).",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "line": {"type": "array", "minItems": 2, "maxItems": 2}, "point": {}, "normal": {"type": "array"},
               "face": {"type": "object"}, "copy": {"type": "boolean"}, "flip_hands": {"type": "boolean"}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         const bool copy = a.value("copy", false), hands = a.value("flip_hands", true);
         const std::vector<ObjectId> objects = ids(a, "ids");
         std::optional<doc::Modeler::MirrorReport> done;
         if (a.contains("face")) {
           const json& f = arg(a, "face");
           done = must(m.mirrorAcrossFace(objects, selectFace(m, text(f, "id"), arg(f, "face")), copy, hands));
         } else if (a.contains("line")) {
           const json& line = arg(a, "line");
           if (!line.is_array() || line.size() != 2) throw ApiError("'line' is two points [p, q]");
           const json p{{"line_start", line[0]}}, q{{"line_end", line[1]}};
           const auto plane = must(doc::Modeler::mirrorPlaneOfLine(point(p, "line_start"), point(q, "line_end")));
           done = must(m.mirror(objects, plane.first, plane.second, copy, hands));
         } else if (a.contains("point") && a.contains("normal")) {
           done = must(m.mirror(objects, point(a, "point"), direction(a, "normal", gp::DX()), copy, hands));
         } else {
           throw ApiError("give the mirror plane: 'line' [p, q], 'point' + 'normal', or 'face' {id, face}");
         }
         return json{{"ids", done->ids}, {"copy", copy}, {"hands_flipped", done->handsFlipped},
                     {"fixtures_flipped", done->fixturesFlipped}};
       }},
      {"distribute",
       "Distribute (等間隔に並べる): copies of 'ids' evenly from 'from' to 'to' (points or references): 'count' copies, the "
       "last one at 'to' (the originals stay where they are, at 'from'); or 'spacing' mm apart, as many as fit up to 'to'. "
       "The same as moving a copy from 'from' to 'to' and typing /count. One undo step. Returns ids (the new copies). Read "
       "back with list_objects.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "from": {},
               "to": {}, "count": {"type": "integer"}, "spacing": {"type": "number"}},
               "required": ["ids", "from", "to"]}),
       [](doc::Modeler& m, const json& a) {
         const gp_Pnt from = point(a, "from"), to = point(a, "to");
         int count = a.value("count", 0);
         if (a.contains("spacing")) {
           if (a.contains("count")) throw ApiError("give 'count' or 'spacing', not both");
           const double spacing = number(a, "spacing");
           if (!(spacing > 0)) throw ApiError("'spacing' must be positive");
           const double fit = std::floor(from.Distance(to) / spacing + 1e-9);
           if (fit > 10000) throw ApiError("'spacing' would make more than 10000 copies");  // lane robust1: before it is an int
           count = static_cast<int>(fit);
           if (count < 1) throw ApiError("not even one copy fits: 'spacing' is longer than from -> to");
           const gp_Vec unit = gp_Vec(from, to).Normalized();
           return idsResult(must(m.distribute(ids(a, "ids"), from, from.Translated(unit * spacing * count), count)));
         }
         if (count < 1) throw ApiError("give 'count' (copies, 1 to 10000) or 'spacing'");
         return idsResult(must(m.distribute(ids(a, "ids"), from, to, count)));
       }},
      {"array_grid",
       "A two-way array (2 次元配列): 'ids' repeated 'nx' times along 'x_step' and 'ny' times along 'y_step' ([dx, dy, dz] "
       "mm each), the originals counted as the first place, so nx * ny - 1 copies. One undo step. Returns ids (the new "
       "copies). Read back with list_objects.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "x_step": {"type": "array"}, "nx": {"type": "integer"}, "y_step": {"type": "array"},
               "ny": {"type": "integer"}}, "required": ["ids", "x_step", "nx", "y_step", "ny"]}),
       [](doc::Modeler& m, const json& a) {
         return idsResult(must(m.arrayGrid(ids(a, "ids"), gp_Vec(xyz(arg(a, "x_step"), "x_step")), a.value("nx", 1),
                                           gp_Vec(xyz(arg(a, "y_step"), "y_step")), a.value("ny", 1))));
       }},
      // ---- lane stretch (G-F, docs/lanes/stretch.md)
      {"stretch",
       "AutoCAD's STRETCH (SketchUp: corners picked by a window, then moved): the points inside 'region' move by "
       "'vector' (or 'from' -> 'to', points or references); the rest stay, so what the region cuts across grows or "
       "shrinks. region: {\"min\": p, \"max\": q} (a world box) or {\"outline\": [[x, y], ...], \"z\": [lo, hi]} (a "
       "polygon in plan; z optional). 'ids' (optional) limits it to those objects; default every visible object (in the "
       "group being edited). Wholly inside: moved. Lines and curves through points: their points inside move. Solids, "
       "faces, shells: their corners inside move (a face that would bend is folded). A wall (wall tool) with one end "
       "inside: its length changes (the vector must run along the wall); with only its top inside and a vector straight "
       "up / down: its height; its openings whose middle is inside move with the vector. A member (beam, column, brace): "
       "its end inside moves. A slab: its outline corners inside move (level vectors only). A dimension: its end inside "
       "moves. Wall joints are kept as trim / extend keeps them: a moving wall end joined to a wall the region leaves, or "
       "a wall joined to the part that would go, is refused. Refused with the reason (nothing changes): roofs, stairs, "
       "balconies and other things whose sizes their own tool keeps, groups and components, arcs cut across by the "
       "region, walls edited by hand, locked things, ends pinned to the grid. Grids, guides and images are left as they "
       "are ('left'). Returns items [{id, name, target: wall|member|slab|line|curve|dimension|shape|object, action: "
       "move|length|height|points|openings, end, change (mm), points, openings}], refused [{id, why}], left. 'preview': "
       "true changes nothing and lists the refusals too. One undo step. Read back with get_object, member_info (walls, "
       "members) and list_openings.",
       SCHEMA({"type": "object", "properties": {"region": {"type": "object"}, "vector": {"type": "array"},
               "from": {}, "to": {}, "ids": {"type": "array", "items": {"type": "string"}},
               "preview": {"type": "boolean"}}, "required": ["region"]}),
       [](doc::Modeler& m, const json& a) { return stretchCommand(m, a); }},
      {"shell",
       "Rhino's Shell: hollow a solid to walls 'thickness' mm thick, the faces in 'open' (face indices or "
       "{\"normal\": [...]} / {\"near\": [...]} selectors) left open. Returns the parameter key.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "open": {"type": "array"},
               "thickness": {"type": "number"}}, "required": ["id", "open", "thickness"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         std::vector<TopoDS_Face> faces;
         for (const json& f : arg(a, "open")) faces.push_back(selectFace(m, id, f));
         return json{{"id", id}, {"parameter", must(m.shellSolid(id, faces, number(a, "thickness")))}};
       }},

      // ---- structure & attributes
      {"group", "Group objects (same parent).",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "name": {"type": "string"}}, "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) { return idResult(must(m.group(ids(a, "ids"), textOr(a, "name", {})))); }},
      {"ungroup", "Dissolve a group, keeping its children in place.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.ungroup(text(a, "id")));
         return json::object();
       }},
      {"explode",  // lane mcpaudit1
       "分解: take a component placement apart into independent objects (its definition and the other placements stay), or a "
       "group into its members (as ungroup). A mirrored placement is refused (mirror it back first). Returns the new ids. "
       "One undo step.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) { return explodeOne(m, a); }},
      {"rename_definition",  // lane mcpaudit1
       "コンポーネントの定義の名前: rename a component definition, by its id ('definition', from placement_parameters) or by one "
       "of its placements ('id'). The placements keep their own names (rename). One undo step.",
       SCHEMA({"type": "object", "properties": {"definition": {"type": "string"}, "id": {"type": "string"},
               "name": {"type": "string"}}, "required": ["name"]}),
       [](doc::Modeler& m, const json& a) { return renameDefinition(m, a); }},
      {"copy_to_clipboard",  // lane mcpaudit1
       "コピー: keep a copy of objects ('ids') or of picked faces / edges only ('elements', as in delete) for paste. The model "
       "does not change. The copy stays when another file is opened, so it carries objects from one .sbr to another (open, "
       "copy_to_clipboard, open, paste). It is apart from the copy the person made with Ctrl+C. Within one file copy_array "
       "copies in one step; an opening: copy_opening. Returns copied and anchor (the lowest corner of its bounds).",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "elements": {"type": "array"}}}),
       [](doc::Modeler& m, const json& a) { return copyToHeld(m, a); }},
      {"paste",  // lane mcpaudit1
       "貼り付け: add what copy_to_clipboard kept, with new ids: where it was copied (no arguments), with its anchor at the point "
       "'at', or moved by 'delta' (or 'from' and 'to'). May be repeated. A component is refused when its definition is not in "
       "this file (explode it before copying). Materials and pictures do not come along to another file: those "
       "missing here are listed (materials_not_in_this_file, images_not_in_this_file). One undo step.",
       SCHEMA({"type": "object", "properties": {"at": {"type": "array", "items": {"type": "number"}},
               "delta": {"type": "array", "items": {"type": "number"}}, "from": {"type": "array"}, "to": {"type": "array"}}}),
       [](doc::Modeler& m, const json& a) { return pasteHeld(m, a); }},
      {"make_component", "Turn objects into a shared component definition (returns the instance id).",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "name": {"type": "string"}}, "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         return idResult(must(m.makeComponent(ids(a, "ids"), textOr(a, "name", {}))));
       }},
      {"set_definition_parameter", "Edit a parameter inside a component definition (all instances update).",
       SCHEMA({"type": "object", "properties": {"definition": {"type": "string"}, "object": {"type": "string"},
               "key": {"type": "string"}, "value": {"type": "number"}},
               "required": ["definition", "object", "key", "value"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.setDefinitionParameter(text(a, "definition"), text(a, "object"), text(a, "key"),
                                       number(a, "value")));
         return json::object();
       }},
      {"placement_parameters",
       "Parameters of a component placement: for each object of its definition, key, value as this placement "
       "shows it, the shared (definition) value, and own=true where only this placement differs. Also the "
       "definition (id and definition_name), how many placements share it, and whether this one is mirrored.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         const doc::Object* o = m.document().find(text(a, "id"));
         const auto* c = o ? std::get_if<doc::ComponentInstance>(&o->recipe.base) : nullptr;
         if (!c) throw ApiError("'" + text(a, "id") + "' is not a component placement");
         json list = json::array();
         for (const auto& p : m.placementParameters(o->id)) {
           list.push_back({{"object", p.object}, {"object_name", p.objectName}, {"key", p.parameter.key},
                           {"value", p.parameter.value}, {"shared", p.shared}, {"own", p.own}});
         }
         const doc::ComponentDefinition* definition = m.document().findDefinition(c->definitionId);
         return json{{"definition", c->definitionId},
                     {"definition_name", definition ? definition->name : std::string()},  // lane mcpaudit1
                     {"placements", m.document().instanceCount(c->definitionId)},
                     {"mirrored", c->mirrored},
                     {"parameters", list}};
       }},
      {"set_placement_parameter",
       "Change a parameter of a component for ONE placement only (e.g. one door wider); the other placements "
       "keep the shared value, and later shared edits do not touch this one. Setting the shared value again "
       "removes the placement's own value. Use set_definition_parameter to change every placement.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "object": {"type": "string"},
               "key": {"type": "string"}, "value": {"type": "number"}},
               "required": ["id", "object", "key", "value"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.setPlacementParameter(text(a, "id"), text(a, "object"), text(a, "key"), number(a, "value")));
         return idResult(text(a, "id"));
       }},
      {"clear_placement_parameters", "Give a component placement the shared values again (drop its own ones).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.clearPlacementParameters(text(a, "id")));
         return idResult(text(a, "id"));
       }},
      {"make_unique",
       "Give one component placement a definition of its own (a copy with its own parameters written in); "
       "the other placements are unaffected. Returns the new definition id.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         return json{{"id", text(a, "id")}, {"definition", must(m.makeUnique(text(a, "id")))}};
       }},
      {"mirror_placement",
       "Mirror component placements in place across their own axis: red (x), green (y) or blue (z). Bounds stay; "
       "the geometry is a mirrored copy of the definition (the placement transform stays rigid).",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "axis": {"type": "string", "enum": ["red", "green", "blue", "x", "y", "z"]}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string axis = textOr(a, "axis", "red");
         const int index = axis == "red" || axis == "x" ? 0 : axis == "green" || axis == "y" ? 1
                         : axis == "blue" || axis == "z" ? 2 : -1;
         if (index < 0) throw ApiError("axis must be red, green or blue");
         HistoryGroup group(m, "Mirror Placement");  // lane mcpaudit2: several ids were as many undo steps
         for (const std::string& id : ids(a, "ids")) must(m.mirrorPlacement(id, index));
         group.keep();
         return idsResult(ids(a, "ids"));
       }},
      {"set_component_axes",
       "Move a component's origin to a world point and optionally turn its red axis toward x_axis (about its "
       "blue axis). No placement moves; all placements of the definition are adjusted.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "origin": {"type": "array"},
               "x_axis": {"type": "array"}}, "required": ["id", "origin"]}),
       [](doc::Modeler& m, const json& a) {
         std::optional<gp_Dir> red;
         if (a.contains("x_axis")) red = direction(a, "x_axis", gp::DX());
         must(m.setComponentOrigin(text(a, "id"), point(a, "origin"), red));
         return idResult(text(a, "id"));
       }},
      {"rename", "Rename an object. A room (create_room): its room name, as on plans and in the tables (docs/246).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "name": {"type": "string"}},
               "required": ["id", "name"]}),
       [](doc::Modeler& m, const json& a) {
         // docs/246: a room's name is the text of its marker; renaming the object alone left the room as it was.
         if (const doc::Object* o = m.document().find(text(a, "id"))) {
           const auto kind = o->attributes.find("kind");
           if (kind != o->attributes.end() && kind->second == "room" && std::holds_alternative<doc::TextNote>(o->recipe.base)) {
             if (text(a, "name").empty()) throw ApiError("Name must not be empty");
             must(m.setAnnotationText(text(a, "id"), text(a, "name")));
             return json{{"id", text(a, "id")}, {"room_name", text(a, "name")}};
           }
         }
         must(m.rename(text(a, "id"), text(a, "name")));
         return idResult(text(a, "id"));
       }},
      {"set_tag", "Set an object's tag (layer).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "tag": {"type": "string"}},
               "required": ["id", "tag"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.setLayer(text(a, "id"), text(a, "tag")));
         return idResult(text(a, "id"));
       }},
      {"paint", "Paint objects with a plain colour ([r,g,b] 0..1 or \"#rrggbb\"): the material made from that "
                "colour is assigned (created when missing). Groups colour their contents. Prefer named "
                "materials (create_material / assign_material).",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "color": {}}, "required": ["ids", "color"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.paint(ids(a, "ids"), color(a, "color")));
         return idsResult(ids(a, "ids"));
       }},
      {"list_materials",
       "The material library: id (stable), name, color, and how many objects (as a whole) and faces use it.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         std::map<std::string, std::pair<int, int>> users;  // objects, faces
         auto count = [&](const doc::Object& o) {
           if (!o.material.empty()) ++users[o.material].first;
           for (const doc::FaceMaterial& f : o.faceMaterials) ++users[f.material].second;
         };
         for (const doc::Object& o : m.document().objects()) count(o);
         for (const doc::ComponentDefinition& d : m.document().definitions()) {
           for (const doc::Object& o : d.objects) count(o);
         }
         json list = json::array();
         for (const doc::Material& mat : m.document().materials()) {
           json j = materialJson(m.document(), mat.id);
           j["objects"] = users[mat.id].first;
           j["faces"] = users[mat.id].second;
           list.push_back(j);
         }
         return json{{"materials", list}};
       }},
      {"create_material",
       "Add a named solid-colour material to the library (color [r,g,b] 0..1 or \"#rrggbb\"). Returns its "
       "stable id; refer to materials by id (or by a unique name).",
       SCHEMA({"type": "object", "properties": {"name": {"type": "string"}, "color": {}},
               "required": ["name", "color"]}),
       [](doc::Modeler& m, const json& a) { return idResult(must(m.createMaterial(text(a, "name"), color(a, "color")))); }},
      {"update_material",
       "Change a material; everything using it changes with it, its id stays. Any of: name, color, opacity "
       "(0..1), texture {width, height (mm per tile), colorize} for its picture or null to remove it, and the "
       "rendering values metallic / roughness / reflectance (0..1; kept for rendering, not shown while "
       "modelling). One undo step. A new picture comes from set_material_texture.",
       SCHEMA({"type": "object", "properties": {"material": {"type": "string"}, "name": {"type": "string"},
               "color": {}, "opacity": {"type": "number"}, "texture": {}, "metallic": {"type": "number"},
               "roughness": {"type": "number"}, "reflectance": {"type": "number"}}, "required": ["material"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string id = materialRef(m.document(), a, "material");
         if (id.empty()) throw ApiError("'material' must name a material");
         doc::Material changed = *m.document().findMaterial(id);
         if (a.contains("name")) changed.name = text(a, "name");
         if (a.contains("color")) changed.color = color(a, "color");
         if (a.contains("opacity")) changed.opacity = number(a, "opacity");
         if (a.contains("metallic")) changed.metallic = number(a, "metallic");
         if (a.contains("roughness")) changed.roughness = number(a, "roughness");
         if (a.contains("reflectance")) changed.reflectance = number(a, "reflectance");
         if (a.contains("texture")) {
           const json& t = a.at("texture");
           if (t.is_null()) {
             changed.texture.reset();
           } else {
             if (!changed.texture) throw ApiError("the material has no texture picture yet (set_material_texture)");
             changed.texture->width = t.value("width", changed.texture->width);
             changed.texture->height = t.value("height", changed.texture->height);
             changed.texture->colorize = t.value("colorize", changed.texture->colorize);
           }
         }
         must(m.editMaterial(changed));
         return materialJson(m.document(), id);
       }},
      {"duplicate_material",
       "Copy a material under a new id (and name, default \"<name> 2\") to change it separately.",
       SCHEMA({"type": "object", "properties": {"material": {"type": "string"}, "name": {"type": "string"}},
               "required": ["material"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string id = materialRef(m.document(), a, "material");
         if (id.empty()) throw ApiError("'material' must name a material");
         return materialJson(m.document(), must(m.duplicateMaterial(id, textOr(a, "name", {}))));
       }},
      {"set_material_texture",
       "Give a material a picture (PNG / JPEG file, embedded in the document) shown at its real size: one tile "
       "covers width x height mm; what is not given follows the picture's proportions (a new one is 1000 mm wide). colorize tints it with the material colour.",
       SCHEMA({"type": "object", "properties": {"material": {"type": "string"}, "file": {"type": "string"},
               "width": {"type": "number"}, "height": {"type": "number"}, "colorize": {"type": "boolean"}},
               "required": ["material", "file"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string id = materialRef(m.document(), a, "material");
         if (id.empty()) throw ApiError("'material' must name a material");
         const std::string path = text(a, "file");
         const std::string bytes = fileBytes(path);
         const auto [pixelsWide, pixelsHigh] = imagePixels(bytes);
         const json tile = kept::setMaterialTexture(m, id, bytes, std::filesystem::u8path(path).filename().u8string(), pixelsWide, pixelsHigh, a);
         json out = materialJson(m.document(), id);
         out["tile"] = tile;  // lane mcpaudit2: the size it is shown at (mm) and the picture's own
         return out;
       }},
      {"delete_material",
       "Remove a material from the library; objects and faces using it inherit again (same undo step).",
       SCHEMA({"type": "object", "properties": {"material": {"type": "string"}}, "required": ["material"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string id = materialRef(m.document(), a, "material");
         if (id.empty()) throw ApiError("'material' must name a material");
         must(m.deleteMaterial(id));
         return json::object();
       }},
      {"assign_material",
       "Give whole objects a material (id or unique name; \"\" = inherit from the containing group / "
       "component placement again). A group or component placement colours everything inside without a "
       "material of its own; faces painted on their own keep theirs. One undo step. For all walls: "
       "edit_each with where {attributes: {kind: wall}} and ids [\"$id\"].",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "material": {"type": "string"}}, "required": ["ids", "material"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.assignMaterial(ids(a, "ids"), materialRef(m.document(), a, "material")));
         return idsResult(ids(a, "ids"));
       }},
      {"paint_faces",
       "Paint single faces of an object: 'faces' is a list of face selectors (index from get_object, "
       "{\"normal\": [x,y,z]} with optional \"near\"); material \"\" removes their own material (back to the "
       "object's). The paint follows the face through later edits (push/pull, parameters, splits); a face "
       "that cannot be told apart afterwards is left unpainted, never moved to another face.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "faces": {"type": "array"},
               "material": {"type": "string"}}, "required": ["id", "faces", "material"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         const json& list = arg(a, "faces");
         if (!list.is_array() || list.empty()) throw ApiError("'faces' must be a non-empty list");
         std::vector<TopoDS_Face> faces;
         for (const json& f : list) faces.push_back(selectFace(m, id, f));
         must(m.paintFaces(id, faces, materialRef(m.document(), a, "material")));
         return idResult(id);
       }},
      {"clear_face_materials", "Remove the faces' own materials of objects (they show the object's again).",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.clearFaceMaterials(ids(a, "ids")));
         return idsResult(ids(a, "ids"));
       }},
      {"material_at",
       "What one face shows and why (source: face, object, container, none): the eyedropper. Use it to "
       "apply \"the same material as this face\" elsewhere.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "face": {}}, "required": ["id", "face"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "id");
         const auto at = must(m.materialAt(id, selectFace(m, id, arg(a, "face"))));
         return json{{"material", at.material},
                     {"name", at.material.empty() ? json(nullptr) : materialJson(m.document(), at.material)["name"]},
                     {"source", at.source},
                     {"color", {at.color.r, at.color.g, at.color.b}}};
       }},
      {"delete",
       "Delete, like the Delete key on a selection: 'ids' go as whole objects (with their children); "
       "'elements' = [{\"id\": object, \"faces\": [face selectors], \"edges\": [edge selectors]}] delete "
       "only those faces / edges: a line's edges go alone (the rest of the line stays), a line dividing a flat "
       "face joins the faces, other edges take the faces they bound with them, faces go and leave their edges "
       "as lines. Faces inside a wall's opening (its jambs, head, sill), selected on their own, stand for "
       "the opening: it is removed and the wall is whole again there (as delete_openings). All is located "
       "first, then done as one undo step; on a failure nothing changes. Returns removed, lines, merged, "
       "openings.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "elements": {"type": "array"}}}),
       [](doc::Modeler& m, const json& a) {
         const std::vector<doc::DeleteTarget> targets = selectionTargets(m, a);
         const doc::DeleteOutcome out = must(m.deleteSelection(targets));
         return json{{"removed", out.removed}, {"lines", out.lines}, {"merged", out.merged},
                     {"openings", out.openings}};
       }},

      // ---- view state (kept in the file; each change is one undo step)
      {"set_section",
       "Show the model cut by a section plane through 'origin'; the side 'normal' points to is removed "
       "(e.g. origin [0,0,1200], normal [0,0,1] = floor plan at 1.2 m). Each call saves one more plane (change_section "
       "changes a saved one, remove_section deletes it). Without 'origin' the view is no longer cut; the saved planes stay. Lane hdraw: "
       "'name' (optional) and 'drawing' true: the plane is also one of the drawing set's sections (断面図), kept when "
       "another section is set later (the set draws every plane so marked; none marked: the active vertical one, else "
       "A-A and B-B through the middle). set_section_drawing marks or unmarks a saved one.",
       SCHEMA({"type": "object", "properties": {
         "origin": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "normal": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
         "name": {"type": "string"}, "drawing": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         if (!a.contains("origin")) {
           m.setSection(std::nullopt);
           return json{{"section", nullptr}};
         }
         doc::SectionPlane plane;
         const gp_Pnt o = point(a, "origin");
         const gp_Dir n = direction(a, "normal", gp::DZ());
         plane.origin = {o.X(), o.Y(), o.Z()};
         plane.normal = {n.X(), n.Y(), n.Z()};
         if (a.contains("name")) plane.name = text(a, "name");
         plane.drawing = a.value("drawing", false);  // lane hdraw
         m.setSection(plane);
         return json{{"section", {{"origin", toJson(o)}, {"normal", toJson(n.XYZ())}, {"drawing", plane.drawing}}}};
       }},
      {"set_section_drawing",  // lane hdraw
       "Lane hdraw: mark a saved section plane ('index' from 0 as get_section lists them, or its 'name') as one of the "
       "drawing set's sections (断面図) or not ('drawing' true / false). Its cut (active) and the other planes stay. "
       "When any vertical plane is marked, the set draws every marked one, labelled A-A, B-B ... in their order "
       "(規則 第1条の3 表一: 断面図 二面以上); none marked: the active vertical one, else A-A and B-B through the "
       "building's middle. One undo step.",
       SCHEMA({"type": "object", "properties": {"index": {"type": "integer", "minimum": 0}, "name": {"type": "string"},
               "drawing": {"type": "boolean"}}, "required": ["drawing"]}),
       [](doc::Modeler& m, const json& a) {
         const auto& planes = m.document().settings().sections;
         std::size_t index = planes.size();
         if (a.contains("index")) index = a.at("index").get<std::size_t>();
         else if (a.contains("name"))
           for (std::size_t i = 0; i < planes.size(); ++i)
             if (planes[i].name == text(a, "name")) index = i;
         if (index >= planes.size()) throw ApiError("その断面はありません（get_section の sections の番号か名前）");
         m.setSectionDrawing(index, a.at("drawing").get<bool>());
         return json{{"index", index}, {"name", planes[index].name}, {"drawing", planes[index].drawing}};
       }},
      {"change_section",  // lane mcpaudit1
       "保存済み断面を直す: change a saved section plane ('index' from 0 as get_section lists them, or its 'name'): 'new_name'; "
       "'origin' / 'normal' (the cut's place and direction); 'distance' (mm along its normal); 'flip': true (cut the other "
       "side); 'visible' (the plane's mark); 'active': true cuts the view by it (the others stop), false stops. Keys left out "
       "stay. One undo step. Read back with get_section.",
       SCHEMA({"type": "object", "properties": {"index": {"type": "integer", "minimum": 0}, "name": {"type": "string"},
               "new_name": {"type": "string"},
               "origin": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
               "normal": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
               "distance": {"type": "number"}, "flip": {"type": "boolean"}, "visible": {"type": "boolean"},
               "active": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) { return changeSection(m, a); }},
      {"remove_section",  // lane mcpaudit1
       "保存済み断面を消す: delete a saved section plane ('index' from 0 as get_section lists them, or its 'name'), or every one "
       "('all': true). The numbers after it shift down. One undo step.",
       SCHEMA({"type": "object", "properties": {"index": {"type": "integer", "minimum": 0}, "name": {"type": "string"},
               "all": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) { return removeSections(m, a); }},
      {"set_section_display",  // lane mcpaudit1
       "断面の表示: 'planes' (the section planes' marks), 'cuts' (the view cut by the active plane; the planes stay saved when "
       "off, and turning it on with none active takes the last one), 'fill' (the cut faces filled). Keys left out stay. One "
       "undo step. Read back with get_section (display).",
       SCHEMA({"type": "object", "properties": {"planes": {"type": "boolean"}, "cuts": {"type": "boolean"},
               "fill": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) { return setSectionDisplay(m, a); }},
      {"get_section",  // docs/lanes/mcp-thick.md
       "Read only (docs/lanes/mcp-thick.md): the section set_section shows: 'section' {origin, normal, name} (null: none "
       "cutting), every saved section plane ('sections': index, name, origin, normal, active, visible, drawing) and "
       "'display' {planes, cuts, fill} (set_section_display).",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto& s = m.document().settings();
         json active = nullptr, all = json::array();
         for (const doc::SectionPlane& p : s.sections) {
           if (p.active && s.sectionDisplay.cuts && active.is_null())
             active = {{"origin", p.origin}, {"normal", p.normal}, {"name", p.name}};
           all.push_back(savedSectionJson(p, all.size()));
         }
         return json{{"section", active}, {"sections", all}, {"display", sectionDisplayJson(m)}};
       }},
      {"list_openings",
       "Rectangular openings (doors, windows pushed through) of the given objects (all objects when 'ids' is "
       "omitted): id (stays with the opening when others are removed; use it in 'openings' of "
       "set_opening_size / set_opening_fittings / move_opening / delete_openings), index (its number, "
       "which shifts when an earlier opening is removed), name, width, height, centre, the world height of "
       "the lowest edge (sill), offset (from the wall's left end, seen from the side it was cut from, to "
       "the opening's left edge), sill_height (above the wall's bottom), depth (wall thickness), 'top' {left, right, area_m2} "
       "when its top edge is not level (set_opening_top), and its "
       "door / window 'fitting' if set. mm.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         std::vector<ObjectId> hosts;
         if (a.contains("ids")) {
           hosts = ids(a, "ids");
         } else {
           for (const doc::Object& o : m.document().objects()) hosts.push_back(o.id);
         }
         json list = json::array();
         for (const ObjectId& h : hosts) {
           const auto found = must(m.openings(h));
           if (found.empty()) continue;
           json openings = json::array();
           json fittings = json::object();
           const auto& attrs = object(m, h).attributes;
           if (const auto it = attrs.find("opening_fittings"); it != attrs.end())
             fittings = json::parse(it->second, nullptr, false);
           // docs/lanes/mcp-thick.md: what set_opening_mark / _daylight / _veranda / _performance / _fire_equipment
           // gave each opening, with the keys those take.
           const auto stored = [&](const char* key) {
             const auto it = attrs.find(key);
             json j = it == attrs.end() ? json::object() : json::parse(it->second, nullptr, false);
             return j.is_object() ? j : json::object();
           };
           const json marks = stored("opening_marks"), daylight = stored("opening_daylight"),
                      performance = stored("opening_performance"), fire = stored("opening_fire"),
                      bare = stored("opening_no_fitting"),  // lane smallfix8
                      joinery = stored("opening_joinery");  // lane refcompare5
           for (const auto& o : found) {
             json entry = {{"id", o.id}, {"index", o.index}, {"name", o.name}, {"width", o.width},
                           {"height", o.height}, {"center", toJson(o.center)}, {"sill", o.bottom},
                           {"offset", o.offset}, {"sill_height", o.sill}, {"depth", o.depth},
                           {"normal", toJson(o.normal.XYZ())}};
             if (o.shape().raked()) entry["top"] = {{"left", o.shape().leftHeight()}, {"right", o.shape().rightHeight()}, {"area_m2", o.shape().area() / 1e6}};  // lane slopewin1
             if (fittings.is_object() && fittings.contains(o.id)) entry["fitting"] = fittings.at(o.id);
             else if (bare.value(o.id, false)) entry["no_fitting"] = true;  // lane smallfix8: 建具なし（決めた）
             const auto of = [&](const json& all) {
               const std::string key = o.id.empty() ? std::to_string(o.index) : o.id;
               return all.contains(key) && all.at(key).is_object() ? all.at(key) : json();
             };
             if (const json k = of(marks); !k.is_null()) {
               if (!k.value("mark", std::string()).empty()) entry["mark"] = k.at("mark");
               if (!k.value("product", std::string()).empty()) entry["product"] = k.at("product");
             }
             if (const json d = of(daylight); !d.is_null()) {
               json day = json::object();
               for (const char* key : {"factor", "basis", "ventilation_m2", "glass_m2"})
                 if (d.contains(key)) day[key] = d.at(key);
               if (!day.empty()) entry["daylight"] = day;
               if (d.value("veranda", false)) entry["veranda"] = true;
               if (d.contains("smoke_ratio"))  // lane smoke2
                 entry["smoke"] = {{"ratio", d.at("smoke_ratio")}, {"basis", d.value("smoke_basis", std::string())}};
             }
             if (const json p = of(performance); !p.is_null()) {
               json perf = {{"u_value", p.value("u", 0.0)}, {"glass", p.value("glass", std::string())},
                            {"source", p.value("source", std::string())}};
               if (p.contains("eta")) perf["solar_gain"] = p.at("eta");
               if (p.contains("glass_eta")) perf["glass_solar_gain"] = p.at("glass_eta");
               if (p.contains("shading")) perf["shading"] = p.at("shading");
               entry["performance"] = perf;
             }
             if (const json f = of(fire); !f.is_null()) entry["fire_equipment"] = f;
             if (const json j = of(joinery); !j.is_null()) entry["joinery"] = j;  // lane refcompare5
             openings.push_back(entry);
           }
           list.push_back({{"host", h}, {"name", object(m, h).name}, {"openings", openings}});
         }
         return json{{"hosts", list}};
       }},
      {"set_opening_size",
       "Resize the rectangular openings of 'host' ('openings': ids or numbers from list_openings, default all) to "
       "'width' and/or 'height' (mm). The horizontal centre and the sill stay put ('keep': \"sill\", "
       "default) or the centre stays ('keep': \"center\"). Stays parametric; one undo step. For many walls "
       "use edit_each with host \"$id\".",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "openings": {"type": "array", "items": {"type": ["string", "integer"]}}, "width": {"type": "number"},
               "height": {"type": "number"}, "keep": {"enum": ["sill", "center"]}}, "required": ["host"]}),
       [](doc::Modeler& m, const json& a) {
         const std::vector<std::size_t> which = openingNumbers(m, a);
         const std::string keep = textOr(a, "keep", "sill");
         if (keep != "sill" && keep != "center") throw ApiError("'keep' must be sill or center");
         const std::optional<double> w = a.contains("width") ? std::optional<double>(number(a, "width")) : std::nullopt;
         const std::optional<double> h = a.contains("height") ? std::optional<double>(number(a, "height")) : std::nullopt;
         must(m.setOpeningSize(text(a, "host"), which, w, h, keep == "center"));
         return json::object();
       }},
      {"set_opening_top",
       "docs/lanes/slopewin1.md: the top edge of rectangular openings of 'host' ('openings': ids or numbers, default all) not "
       "level: a window along the roof or a sloped ceiling (台形), or a triangle. 'left' and / or 'right': its height over the "
       "sill at that end, mm, seen from the side the opening was cut from (list_openings 'normal'; one not given stays; 0: "
       "a point; both the same: level again). Or 'under': \"roof\" / \"ceiling\" (勾配天井): along the underside over it, "
       "with the higher end where the top is now, or 'clearance' mm (plumb) under it; worked out once, it does not follow "
       "the roof later. The sill, width, place and fitting stay; 'height' in list_openings is the higher end. Areas "
       "(採光・換気・排煙・外皮), 立面・断面・展開・姿図, IFC and the frame's まぐさ (generate_frame again) take the shape as it is. "
       "Refused where it would come over the wall's own top, onto another opening or under a bay window. Whether a sash is "
       "made, or opens, in this shape is not said (未評価); a catalog product is not put on it. One undo step. Returns "
       "'openings': [{index, left, right, area_m2}].",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "openings": {"type": "array", "items": {"type": ["string", "integer"]}}, "left": {"type": "number", "minimum": 0},
               "right": {"type": "number", "minimum": 0}, "under": {"enum": ["roof", "ceiling"]}, "clearance": {"type": "number", "minimum": 0}},
               "required": ["host"]}),
       [](doc::Modeler& m, const json& a) { return setOpeningTops(m, text(a, "host"), openingNumbers(m, a), a, ""); }},
      {"pin_to_grid",
       "Pin members drawn before (create_member, columns and beams) to a grid (docs/122): each end on a crossing "
       "(within 'tolerance', default 10 mm in plan) is pinned to it and to the level at its height; they then "
       "follow set_grid and set_levels as place_members_on_grid members do. Walls (create_wall) too (docs/129): each "
       "end of the wall's line to the nearest crossing within its thickness; when set_grid changes the spacings, "
       "each end goes as far as its crossing (sideways, longer, shorter) and walls joined to it follow. 'ids' "
       "(default: every member and wall not pinned yet), 'grid' (default: the only grid). Members not on crossings "
       "at both ends and walls not between two crossings are left and named. One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "grid": {"type": "string"}, "tolerance": {"type": "number"}}}),
       [](doc::Modeler& m, const json& a) {
         const auto pinned = must(m.pinToGrid(a.contains("ids") ? ids(a, "ids") : std::vector<doc::ObjectId>{},
                                               textOr(a, "grid", ""), numberOr(a, "tolerance", 10.0)));
         return json{{"pinned", pinned.pinned}, {"walls", pinned.walls}, {"left", pinned.left}};
       }},
      {"unpin_from_grid",
       "Let members and walls go of their grid (docs/144): they stay where they are and no longer follow set_grid "
       "(nor the levels pinned with it). 'ids' (default: every pinned one). One undo step. Returns how many.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         return json{{"unpinned", must(m.unpinFromGrid(a.contains("ids") ? ids(a, "ids") : std::vector<doc::ObjectId>{}))}};
       }},
      {"copy_storey",
       "Copy a storey to another level (docs/121): 'from' and 'to' (level ids or names). Every top-level solid "
       "starting in the storey of 'from' (300 under its floor to 300 under the next floor) and its rooms, moved by "
       "the difference of the levels; their levels follow (what was on a level goes onto the one as far above). "
       "Slabs are left when the target storey has a slab. Refused when walls already stand there. One undo step.",
       SCHEMA({"type": "object", "properties": {"from": {"type": "string"}, "to": {"type": "string"}}, "required": ["from", "to"]}),
       [](doc::Modeler& m, const json& a) {
         const auto copied = must(m.copyStorey(text(a, "from"), text(a, "to")));
         return json{{"ids", copied.made}, {"walls", copied.walls}, {"slabs", copied.slabs}, {"rooms", copied.rooms},
                     {"others", copied.others}, {"slabs_left", copied.slabsLeft}};
       }},
      {"copy_opening",
       "Copy one opening of 'host' ('opening': id or number from list_openings): the same width, height and "
       "fitting, and its mark / product number when given by hand (set_opening_mark); a new id. Either 'by': "
       "[dx, dy, dz] (world mm) within the same wall (only the part along the wall and up / down counts), or "
       "'to_host' (another wall) and 'at': [x, y] or [x, y, z], where along that wall it is centred (same sill "
       "height; cut from the side facing the way the original does). 'count' (default 1) copies along 'by' "
       "repeatedly (an array). Refused, with nothing changed, where a copy would not fit or would overlap. One "
       "undo step. Returns the new ids.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "opening": {"type": ["string", "integer"]},
               "by": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
               "to_host": {"type": "string"}, "at": {"type": "array", "items": {"type": "number"}},
               "count": {"type": "integer"}},
               "required": ["host", "opening"]}),
       [](doc::Modeler& m, const json& a) {
         json one = {{"host", arg(a, "host")}, {"openings", json::array({arg(a, "opening")})}};
         const std::size_t index = openingNumbers(m, one).front();
         const bool by = a.contains("by"), to = a.contains("to_host");
         if (by == to) throw ApiError("Give either 'by' (the same wall) or 'to_host' and 'at'");
         json made = json::array();
         if (to) {
           const gp_Pnt p = planAt(arg(a, "at"), "at", "'at' is [x, y], [x, y, z] or a point reference");
           made.push_back(must(m.copyOpening(text(a, "host"), index, gp_Vec(p.X(), p.Y(), 0.0),
                                             text(a, "to_host"))));
           return json{{"ids", made}};
         }
         const int count = a.contains("count") ? static_cast<int>(number(a, "count")) : 1;
         if (count < 1 || count > 100) throw ApiError("'count' is 1 to 100");
         const gp_Vec step(xyz(arg(a, "by"), "by"));
         m.history().beginGroup("Copy Opening");
         for (int k = 1; k <= count; ++k) {
           const auto copy = m.copyOpening(text(a, "host"), index, step * k);
           if (!copy) {
             m.history().abortGroup();
             throw ApiError(copy.error() + (count > 1 ? " (copy " + std::to_string(k) + "; nothing was changed)" : ""));
           }
           made.push_back(*copy);
         }
         m.history().endGroup();
         return json{{"ids", made}};
       }},
      {"move_opening",
       "Move one opening of 'host' within its wall: 'opening' (id or number from list_openings) and either "
       "'by': [dx, dy, dz] (world mm; only the part along the wall and up / down counts) or 'offset' and / "
       "or 'sill_height' as list_openings reports them (from the wall's left end seen from the cut side, "
       "and above the wall's bottom). The opening keeps its id, size and fitting; it must stay inside the "
       "wall and clear of the other openings (otherwise nothing changes). One undo step.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "opening": {"type": ["string", "integer"]},
               "by": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
               "offset": {"type": "number"}, "sill_height": {"type": "number"}},
               "required": ["host", "opening"]}),
       [](doc::Modeler& m, const json& a) {
         json one = {{"host", arg(a, "host")}, {"openings", json::array({arg(a, "opening")})}};
         const std::size_t index = openingNumbers(m, one).front();
         const bool by = a.contains("by"), to = a.contains("offset") || a.contains("sill_height");
         if (by == to) throw ApiError("Give either 'by' or 'offset' / 'sill_height'");
         if (by) {
           must(m.moveOpening(text(a, "host"), index, gp_Vec(xyz(arg(a, "by"), "by"))));
         } else {
           must(m.placeOpening(text(a, "host"), index,
                               a.contains("offset") ? std::optional<double>(number(a, "offset")) : std::nullopt,
                               a.contains("sill_height") ? std::optional<double>(number(a, "sill_height"))
                                                         : std::nullopt));
         }
         json moved = json::object();
         for (const auto& o : must(m.openings(text(a, "host"))))
           if (o.index == index)
             moved = {{"id", o.id}, {"index", o.index}, {"offset", o.offset}, {"sill_height", o.sill},
                      {"center", toJson(o.center)}};
         return json{{"opening", moved}};
       }},
      {"delete_openings",
       "Remove openings of 'host' ('openings': ids or numbers from list_openings): the wall is whole again "
       "there. Their fittings go with them; the other openings keep their ids, sizes and fittings (their "
       "numbers shift). One undo step.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "openings": {"type": "array", "items": {"type": ["string", "integer"]}, "minItems": 1}},
               "required": ["host", "openings"]}),
       [](doc::Modeler& m, const json& a) {
         const auto which = openingNumbers(m, a);
         if (which.empty()) throw ApiError("'openings' must name at least one opening");
         must(m.removeOpenings(text(a, "host"), which));
         return json{{"remaining", must(m.openings(text(a, "host"))).size()}};
       }},
      {"point_opening_fitting",
       "Choose the way an opening's door opens by a point in plan (docs/188), as clicking beside it does: the side "
       "of the wall the point is on gives in / out, the half of the opening it is over gives the hinge (swing_single, "
       "swing_unequal), the jamb a 折れ戸 gathers at, the way a 片引き opens. 'host', 'opening' (id or number from "
       "list_openings), 'point' [x, y]. The fitting's type stays (give it first with set_opening_fittings). One undo "
       "step. Returns the fitting now.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"}, "opening": {"type": ["string", "integer"]},
               "point": {"type": "array"}}, "required": ["host", "opening", "point"]}),
       [](doc::Modeler& m, const json& a) {
         const auto list = must(m.openings(text(a, "host")));
         const json& which = arg(a, "opening");
         const doc::Modeler::OpeningInfo* op = nullptr;
         for (const auto& o : list)
           if ((which.is_string() && o.id == which.get<std::string>()) ||
               (which.is_number_integer() && static_cast<long long>(o.index) == which.get<long long>()))
             op = &o;
         if (!op) throw ApiError("No such opening on that host");
         const doc::Object* host = m.document().find(text(a, "host"));
         const auto stored = host->attributes.find("opening_fittings");
         const json fittings = stored == host->attributes.end() ? json() : json::parse(stored->second, nullptr, false);
         if (!fittings.is_object() || !fittings.contains(op->id))
           throw ApiError("The opening has no door yet: give it one with set_opening_fittings first");
         const gp_Pnt p = planAt(arg(a, "point"), "point", "'point' is [x, y] or a point reference");
         const std::string fitting = must(draw::fittingTowards(fittings.at(op->id).dump(), op->center, op->normal, op->depth,
                                                               gp_Pnt(p.X(), p.Y(), op->center.Z())));
         must(m.setOpeningFittings(text(a, "host"), {op->index}, fitting));
         return json{{"fitting", json::parse(fitting)}};
       }},
      {"set_opening_fittings",
       "Door / window kind of openings of 'host' ('openings': ids or numbers from list_openings, default all), "
       "drawn as plan symbols in the plan cut and on plan drawings (DXF / JWW / PDF) to the real width and "
       "wall thickness. 'fitting': {\"type\": none | window | swing_single (\"hinge\": left|right, "
       "\"swing\": in|out) | swing_double (\"swing\") | swing_unequal (親子開き: \"hinge\" of the parent leaf, "
       "\"swing\", \"child\" leaf width 150-900, default 300) | folding (折れ戸: \"fold\": left|right, the jamb it "
       "gathers at; \"swing\") | sliding_single (\"slide\": left|right; 片引き) | "
       "sliding_double (引違い) | sliding_bi (両引き) | projected (すべり出し窓: \"pivot\": vertical (縦すべり出し, \"hinge\": "
       "left|right seen from the cut side) | horizontal (横すべり出し); opens to the cut side; the elevation shows its mark) | "
       "shutter (車庫などのシャッター: \"form\": roll (巻き上げ) | overhead (オーバーヘッドドア); a door down to the floor) | "
       "sliding_pocket (引込み戸: \"slide\": left|right, the wall the leaf goes into) | sliding_triple (3枚引き戸: \"slide\": "
       "left|right, all to one side, | both, 3枚引違い) | hatch (壁の点検口; 床下・天井の点検口 are fixtures)}; folding also takes "
       "\"fold\": both (half to each jamb, a closet's); sliding_single / _bi / _pocket / _triple take \"hung\": \"top\" (上吊り). "
       "A window, or a door that swings or slides on the wall's face, may have \"cover\": shutter (窓シャッター) | amado (雨戸, \"cover_side\": left|right|both, its "
       "戸袋 seen from outside) | none (takes it away; left out, the one there stays). It goes with the window when that is moved, "
       "resized or copied. \"case_height\" / \"case_depth\" (シャッターのケース) and \"case_width\" / \"case_depth\" (戸袋), mm: only as "
       "the product says; without them the drawings show signs and say 未入力. A cover is not counted as 防火設備 "
       "(set_opening_fire_equipment, from the product's papers). 'notes' of the result: what is in the way of a pocket or 戸袋. "
       "a door may have \"transom\": mm (欄間付き: fixed glass over the leaves, from the opening's top; 0 = none; the "
       "schedule says 欄間付き). Sizes in mm, each optional: \"frame\" 枠の見付, \"frame_depth\" 枠の見込み, \"reveal\" ちり (the frame out of the "
       "room's finish, 0 flush), \"frame_material\" 枠の材 (words), a door's \"undercut\" 戸の下のすき間 (over the 敷居・沓摺, else the floor), \"threshold\": none | "
       "shikii (敷居) | kutsuzuri (沓摺) with \"threshold_height\" (over the floor, 0 level) and \"threshold_width\" (見込み), \"casing\" ケーシング: none | yes with "
       "\"casing_width\" (見付) and \"casing_thickness\" (null takes one away; the whole fitting is replaced: give the keys to keep too), \"leaf\" 戸の厚さ, \"glass\", \"sash\" 框の見付; the 部分詳細図 says 未入力 of those not given. point_opening_fitting chooses the way it opens by a point. \"out\" is the side the opening was cut from (its "
       "normal); left / right as seen from the side a door opens to, or from the cut side for sliding doors. "
       "\"none\" removes it. Another type takes away what was given for the former fitting (glass, ventilation, U, 防火設備, product, "
       "hardware; the notes name them): give the new one's after it. One undo step; combine with place_openings in a batch.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "openings": {"type": "array", "items": {"type": ["string", "integer"]}}, "fitting": {"type": "object"}},
               "required": ["host", "fitting"]}),
       [](doc::Modeler& m, const json& a) {
         const std::vector<std::size_t> which = openingNumbers(m, a);
         if (!arg(a, "fitting").is_object()) throw ApiError("'fitting' must be an object");
         must(m.setOpeningFittings(text(a, "host"), which, a.at("fitting").dump()));
         json notes = json::array();  // lane fittings1
         for (const auto& o : must(m.openings(text(a, "host"))))
           if (which.empty() || std::find(which.begin(), which.end(), o.index) != which.end())
             for (const std::string& n : draw::fittingProblems(m.document(), text(a, "host"), o.id)) notes.push_back(n);
         return notes.empty() ? json::object() : json{{"notes", notes}};
       }},
      {"assign_levels",
       "Give objects (topmost of 'ids', or all top-level objects) the attribute 'key' (default \"level\") "
       "= the name of the highest level at or below their lowest point. 'levels': [{name, elevation}] in mm "
       "(e.g. 1F 0, 2F 3000). Returns objects below every level (left unchanged). One undo step.",
       SCHEMA({"type": "object", "properties": {
         "levels": {"type": "array", "items": {"type": "object"}}, "ids": {"type": "array", "items": {"type": "string"}},
         "key": {"type": "string"}}, "required": ["levels"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::Modeler::Level> levels;
         const json& list = arg(a, "levels");
         if (!list.is_array()) throw ApiError("'levels' must be an array");
         for (const json& l : list) levels.push_back({text(l, "name"), number(l, "elevation")});
         const auto below = must(m.assignLevels(a.contains("ids") ? ids(a, "ids") : std::vector<ObjectId>{}, levels,
                                                textOr(a, "key", "level")));
         return json{{"below_all_levels", below}};
       }},
      {"align",
       "Line objects up along a world 'axis' (x, y or z): their bounds' 'edge' (min, max or center) is moved "
       "to 'value' (mm), or to that of the first object. One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "axis": {"enum": ["x", "y", "z"]}, "edge": {"enum": ["min", "max", "center"]},
               "value": {"type": "number"}}, "required": ["ids", "axis", "edge"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string axis = text(a, "axis"), edge = text(a, "edge");
         const int ax = axis == "x" ? 0 : axis == "y" ? 1 : axis == "z" ? 2 : -1;
         const int ed = edge == "min" ? -1 : edge == "max" ? 1 : edge == "center" ? 0 : 2;
         if (ax < 0 || ed == 2) throw ApiError("axis must be x/y/z and edge min/max/center");
         must(m.align(ids(a, "ids"), ax, ed, a.contains("value") ? std::optional<double>(number(a, "value"))
                                                                 : std::nullopt));
         return json::object();
       }},
      {"set_attribute",
       "Give objects a meaning attribute (e.g. key \"kind\" value \"wall\", key \"level\" value \"2F\") "
       "to find them later with query_objects / edit_each (attributes filter) or aggregate "
       "(group_by \"attribute:level\"). An empty value removes the key. One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "key": {"type": "string"}, "value": {"type": "string"}}, "required": ["ids", "key", "value"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.setAttribute(ids(a, "ids"), text(a, "key"), text(a, "value")));
         return json::object();
       }},
      {"set_follow",
       "Objects 'ids' follow 'host' (an id) from where they are now: when the host is moved or turned, "
       "they go with it, keeping their place on it (its own shape changes move nothing). Moved "
       "themselves, they keep following from there; moved together with the host, once. 'host' null: "
       "stop following. Nothing follows unless asked (snapping or placing never makes it). Refused for "
       "itself, an object inside the other, or a circle of followers. The host deleted: they stay put "
       "(get_object follow.state = suspended). One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "host": {"type": ["string", "null"]}}, "required": ["ids", "host"]}),
       [](doc::Modeler& m, const json& a) {
         const json& host = arg(a, "host");
         if (!host.is_null() && !host.is_string()) throw ApiError("'host' must be an id or null");
         must(m.setFollow(ids(a, "ids"), host.is_null() ? std::nullopt : std::optional<ObjectId>(host.get<std::string>())));
         return json::object();
       }},
      {"create_wall",
       "Walls along a plan polyline: 'points' are [x, y] (mm) or grid crossings like \"X1/Y1\"; repeat the "
       "first point at the end for a closed outline. One wall per segment, corners butt-joined (exact at "
       "right angles), 'thickness' and 'height' (mm) from 'base' (default 0). 'justification': center "
       "(default), left or right of the line, looking along it. Length, thickness and height stay editable "
       "(width / height / op0.distance). Walls get attribute kind=wall. One undo step. Timber walls on the "
       "column centre line: 'type' instead of thickness = exterior_siding, exterior_metal, "
       "exterior_lath_mortar, exterior_lath_mortar_direct or interior_board (layers outside -> inside around "
       "the 'core', default 105 = column width); the outside is on the left of the line ('outside': right "
       "swaps), a closed outline turns so it faces out. Layer thicknesses are usual drawing values, not "
       "product specifications. 'mitre' (default true, as the wall tool) mitres the corners (as mitre_wall_corners, also "
       "with walls already mitred where they meet); false butt-joins them. Where the "
       "run meets walls already there: a point on a free end makes a corner, on a wall's line a T; at the "
       "point where two or more walls already meet (a corner, two walls in one line) those stay and the "
       "new wall starts where it comes out of them (mitred walls: cut by their faces); a segment across a "
       "wall is two walls, one to each of its faces, so 'ids' can be more than the segments; a bend under "
       "about 14.5 degrees is joined end to end (mitred on its bisector).",
       SCHEMA({"type": "object", "properties": {
         "points": {"type": "array"}, "thickness": {"type": "number"}, "height": {"type": "number"},
         "base": {"type": "number"}, "justification": {"enum": ["center", "left", "right"]},
         "type": {"type": "string"}, "core": {"type": "number"}, "outside": {"enum": ["left", "right"]},
         "mitre": {"type": "boolean"}},
         "required": ["points", "height"]}),
       [](doc::Modeler& m, const json& a) {
         const GridLookup grid(m.document());
         // docs/177; smallfix5 (owner 2026-12-04: 「標準を止めにしておく方が良い」, docs/lanes/sillwall.md): mitred
         // corners unless 'mitre': false, as the wall tool; the setting is put back whatever happens.
         struct Mitre {
           doc::Modeler& m;
           bool was;
           ~Mitre() { m.setMitreNewWalls(was); }
         } keep{m, m.mitreNewWalls()};
         m.setMitreNewWalls(a.value("mitre", true));
         const double base = numberOr(a, "base", 0.0);
         std::vector<gp_Pnt> pts;
         const json& list = arg(a, "points");
         if (!list.is_array()) throw ApiError("'points' must be an array");
         for (const json& p : list) pts.push_back(grid.point(p, base));
         if (a.contains("type")) {
           const std::string side = textOr(a, "outside", "left");
           if (side != "left" && side != "right") throw ApiError("outside: left or right");
           return idsResult(must(m.createTypedWalls(pts, number(a, "height"), text(a, "type"),
                                                    numberOr(a, "core", 105.0), side == "right")));
         }
         if (!a.contains("thickness")) throw ApiError("create_wall needs 'thickness' or 'type'");
         const std::string j = textOr(a, "justification", "center");
         if (j != "center" && j != "left" && j != "right") throw ApiError("justification: center, left or right");
         return idsResult(must(m.createWalls(pts, number(a, "thickness"), number(a, "height"),
                                             j == "left" ? -1 : j == "right" ? 1 : 0)));
       }},
      {"set_wall_type",
       "Give walls already drawn ('ids', kind = wall) a timber build-up ('type' as in create_wall, 'core' "
       "column width, default 105): each keeps the line it was drawn on and gets the layers around it. "
       "'outside': auto (default: a typed wall keeps its outside, otherwise the side away from the middle "
       "of the walls given), left or right of the line, or flip (the other side from auto). Corners and T "
       "joints with neighbouring walls are "
       "fitted again; openings move to the new faces. Returns every wall changed. 'loads_note' (when given): what became of "
       "the loads entered for the walls' build-up before (set_load_inputs): tell the person. One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "type": {"type": "string"}, "core": {"type": "number"}, "outside": {"enum": ["auto", "left", "right", "flip"]}},
               "required": ["ids", "type"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string loads = doc::loadsForBuildUp(m.document(), ids(a, "ids"), text(a, "type")).note;  // lane guidefix1
         json out = idsResult(must(m.setWallType(ids(a, "ids"), text(a, "type"), numberOr(a, "core", 105.0),
                                                 textOr(a, "outside", "auto"))));
         if (!loads.empty()) out["loads_note"] = loads;
         return out;
       }},
      {"set_roof_tiles", "docs/lanes/smallrules.md (A8-6): a tile roof's 桟瓦 for 昭和46年建設省告示第109号 第1 第3号ニ (the 平部 against the region's 基準風速 V0): 'ids' roofs, 'shape' J / S / F (the 桟瓦's form) and 'nails' \"1\" (one くぎ等 per 平部 tile) or \"2\" (2 or more); keys not given stay, \"\" takes one away. Read back with roof_info (tile_shape, tile_nails, tile_fastening {state, text, v0_mps}); permit stage 6 (屋根・庇・バルコニー) gives the roof's row 瓦の留め付け（平部）. As the roof's properties 瓦の形 / 平部のくぎ等. One undo step. Returns how many roofs changed.", SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "shape": {"type": "string", "enum": ["J", "S", "F", ""]}, "nails": {"type": "string", "enum": ["1", "2", ""]}}, "required": ["ids"]}), [](doc::Modeler& m, const json& a) {
         const auto opt = [&](const char* key) { return a.contains(key) ? std::optional<std::string>(text(a, key)) : std::nullopt; };
         return json{{"changed", must(m.setRoofTiles(ids(a, "ids"), opt("shape"), opt("nails")))}};
       }},
      {"roof_types", "docs/lanes/rooflayers.md (A8-6): the roof build-ups to choose (set_roof_type): id, name, roofing (屋根ふき材の種別), layers top down {name, thickness, role} (thicknesses are values to draw with), fixing (屋根ふき材の取付け, 令39条2項・告示109号 第1). Read only.", SCHEMA({"type": "object", "properties": {}}), [](doc::Modeler&, const json&) { return json::parse(construction::roofTypesJson()); }},
      {"set_roof_type", "docs/lanes/rooflayers.md (A8-6): roofs 'ids' take a build-up 'type' (an id of roof_types; \"\" takes it off): registered as a roof type of its name with its layers (define_type), the roofs get that type name and its thickness; the eave detail's table shows the layers, the roofing and how it is fixed. As the roof's properties 屋根の構成. Lane nobori4: every build-up on 垂木 also comes as \"<id>_nobori\" (登り梁＋野地直張り: no 垂木 layer; the roof's underside, where the 登り梁's top goes, is the 野地板's). One undo step. Returns how many roofs changed, and 'loads_note' (when given): what became of the load entered for the roof before (set_load_inputs) - carried over, or 未入力 now: tell the person.", SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "type": {"type": "string"}}, "required": ["ids", "type"]}), [](doc::Modeler& m, const json& a) {
         const std::string loads = doc::loadsForBuildUp(m.document(), ids(a, "ids"), text(a, "type")).note;  // lane guidefix1
         json out = {{"changed", must(m.setRoofType(ids(a, "ids"), text(a, "type")))}};
         if (!loads.empty()) out["loads_note"] = loads;
         return out;
       }},
      {"set_roof_rafter_layer", "Lane nobori4 (docs/lanes/nobori4.md, frameinputs 聞く事 6): the 垂木 layer (role core) of the roofs' build-up (set_roof_type) made 'depth' mm thick, or, with no depth, as deep as the generated frame's 垂木 under the roof (else the timber guide's default 垂木 section with the drawing's overrides). The registered build-up changes, so every roof of it does (roof_info layers). One undo step. Returns the depth taken.", SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "depth": {"type": "number"}}, "required": ["ids"]}), [](doc::Modeler& m, const json& a) { return json{{"depth", must(m.fitRoofRafterLayer(ids(a, "ids"), a.contains("depth") ? std::optional<double>(number(a, "depth")) : std::nullopt))}}; }},
      {"create_roof",
       "A roof as one solid over a plan 'outline' ([x, y] or \"X1/Y1\" points: right-angled ones (rectangles, L, T, "
       "U shapes) or with slanted sides (docs/108, docs/138, docs/160: up to four inward corners; "
       "gable: 'gable_sides', 0-based side numbers, side i from corner i to i+1, default the shorter pair of "
       "parallel opposite sides, with inward corners the ends of the wings). 'sides': [{side, pitch, eave}] gives "
       "sides a pitch / an overhang of their own (the overhang of a gable side is its verge; with 'sides' a "
       "right-angled outline is worked out like a slanted one: an L's outer corner gets a hip); 'wall_sides': side "
       "numbers, or \"auto\", where the roof ends against a wall standing higher (a lower roof at the upper "
       "storey's wall, docs/161: upright there, no overhang, for every kind)) or 'grid' {x: [..2 names], y: [..2 names]}. 'kind': gable (切妻, default), "
       "hip (寄棟) or shed (片流れ). 'height' (mm): z of the roof's underside above the outline (the top of the "
       "walls / plates). 'pitch': rise per 10 of run (寸勾配, default 4). 'eave': overhang at eaves in plan "
       "(default 600); 'gable_eave': at gable ends (default 300; shed: at the sloping sides). 'thickness' at "
       "right angles to the slope (default 100). gable over one rectangle: 'ridge' long (default) or short. "
       "shed: 'fall' [x, y], the plan direction it falls towards (default [0, -1]). L / T shapes get valleys. "
       "Attribute kind=roof; sizes stay changeable (change_roof). Made at a level's height it follows that "
       "level. Wall tops are not cut to it. 'cut_by_upper_storey': true cuts it at once by the storey standing "
       "higher inside its outline (as cut_roof_by_upper_storey; 'cut': how many roofs it became, 0 when there was "
       "nothing to cut it by; a roof cut this way and still one roof is cut again when that storey's walls are "
       "moved or erased). Lane wallsfirst2: a gable roof over an L, T or U answers gable_ends {sides, crossed_corners, try}: where "
       "two gables stand at one corner of the plan, 'try' has the gable_sides that make a hip of that corner. One undo step.",
       SCHEMA({"type": "object", "properties": {
         "outline": {"type": "array"}, "grid": {"type": "object"}, "kind": {"enum": ["gable", "hip", "shed"]},
         "height": {"type": "number"}, "pitch": {"type": "number"}, "eave": {"type": "number"},
         "gable_eave": {"type": "number"}, "thickness": {"type": "number"}, "ridge": {"enum": ["long", "short"]},
         "cut_by_upper_storey": {"type": "boolean"},
         "fall": {"type": "array"}, "gable_sides": {"type": "array", "items": {"type": "integer"}}, "sides": {"type": "array", "items": {"type": "object"}}, "wall_sides": {}, "holes": {"type": "array"}}, "required": ["height"]}),
       [](doc::Modeler& m, const json& a) {
         const GridLookup grid(m.document());
         geom::RoofSpec spec;
         if (a.contains("grid")) {
           const json& g = a.at("grid");
           const auto xs = ObjectFilter::strings(g, "x"), ys = ObjectFilter::strings(g, "y");
           if (xs.size() != 2 || ys.size() != 2) throw ApiError("'grid' needs two x and two y line names");
           const std::string &x0 = *xs.begin(), &x1 = *xs.rbegin(), &y0 = *ys.begin(), &y1 = *ys.rbegin();
           spec.outline = {grid.crossing(x0, y0), grid.crossing(x1, y0), grid.crossing(x1, y1), grid.crossing(x0, y1)};
         } else {
           for (const json& p : arg(a, "outline")) spec.outline.push_back(grid.point(p, 0.0));
         }
         roofArgs(a, spec);
         wallSidesAuto(m, a, spec);
         std::size_t cut = 0;
         const bool cutNow = a.value("cut_by_upper_storey", false);
         const std::string id = cutNow ? must(m.createRoofCutByUpperStorey(spec, &cut)) : must(m.createRoof(spec));
         json result = roofJson(must(m.roofInfo(id)));
         result["id"] = id;
         if (cutNow) result["cut"] = cut;
         if (const doc::Object* o = m.document().find(id))
           if (const json seen = roofGableEnds(spec, o->shape); !seen.empty()) result["gable_ends"] = seen;  // lane wallsfirst2
         return result;
       }},
      {"sloped_beams",
       "Lane nobori1 (docs/406 その 22): the 登り梁 (role sloped_beam) of the generated frames, or of the one holding "
       "`frame` (its group or any part of it): per frame its roof_framing (wagoya | noboribari, per zone main / lower) "
       "and noboribari choices; per 登り梁 its id, frame key, section, pitch_sun (寸), run_mm, the tops of its two cut "
       "ends (low_end_top / high_end_top, world mm: 天端) and what each end meets (eave, ridge, hip, valley, wall, edge), "
       "the 仕口 forms (eave_joint, ridge_joint) and products given. mark_prefix: the letters of their marks (G by "
       "default; set_construction_overrides roles.entries.sloped_beam.mark_prefix chooses them per drawing set). "
       "Make or change them with generate_frame {inputs:{roof_framing, noboribari}}; a single one's section with "
       "set_frame_member_sections. Their supports, level frame, 振れ止め and joints are checked by check_frame NOB-01..06.",
       SCHEMA({"type": "object", "properties": {"frame": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         return json::parse(construction::slopedBeams(m.document(), a.value("frame", std::string())));
       }},
      {"roof_info",
       "A roof made by create_roof as it stands ('id'; left out: the only roof there is, with more the refusal lists them): kind, outline, height, pitch, eave, gable_eave, thickness, ridge, "
       "fall, plan_area / slope_area (m2, overhangs included; slope_area is its upper surface), ridge_height, "
       "eave_height (mm), level. Refused for a roof reshaped by hand or tilted.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}}),
       [](doc::Modeler& m, const json& given) {
         json a = given;
         a["id"] = idOrOnly(m, given, "roof", "屋根");
         json result = roofJson(must(m.roofInfo(text(a, "id"))));
         result["id"] = text(a, "id");
         // docs/lanes/smallrules.md: the build-up and a tile roof's tiles (set_roof_type, set_roof_tiles) read back.
         if (const doc::Object* o = m.document().find(text(a, "id"))) {
           const auto attr = [&](const char* key) {
             const auto it = o->attributes.find(key);
             return it == o->attributes.end() ? std::string() : it->second;
           };
           result["roof_type"] = attr("roof_type");
           result["tile_shape"] = attr("tile_shape");
           result["tile_nails"] = attr("tile_nails");
           // lane nobori4: the layers as registered (set_roof_rafter_layer changes the 垂木 layer's thickness), top down
           if (const auto usage = doc::Modeler::layerUsage(m.document(), *o); usage && !usage->layers.empty()) {
             json layers = json::array();
             for (const auto& l : usage->layers) layers.push_back({{"name", l.name}, {"thickness", l.thickness}});
             result["layers"] = layers;
           }
           const doc::TileFastening tiles = doc::tileFastening(m.document(), *o);
           if (tiles.tile)
             result["tile_fastening"] = {{"state", tiles.state}, {"text", tiles.text},
                                         {"v0_mps", tiles.v0 > 0 ? json(tiles.v0) : json(nullptr)}};
         }
         return result;
       }},
      {"change_roof",
       "Change sizes of a roof made by create_roof (any of kind, outline, height, pitch, eave, gable_eave, "
       "thickness, ridge, fall); the rest stays. The same object. One undo step.",
       SCHEMA({"type": "object", "properties": {
         "id": {"type": "string"}, "outline": {"type": "array"}, "kind": {"enum": ["gable", "hip", "shed"]},
         "height": {"type": "number"}, "pitch": {"type": "number"}, "eave": {"type": "number"},
         "gable_eave": {"type": "number"}, "thickness": {"type": "number"}, "ridge": {"enum": ["long", "short"]},
         "fall": {"type": "array"}, "gable_sides": {"type": "array", "items": {"type": "integer"}}, "sides": {"type": "array", "items": {"type": "object"}}, "wall_sides": {}, "holes": {"type": "array"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         const GridLookup grid(m.document());
         geom::RoofSpec spec = must(m.roofInfo(text(a, "id"))).spec;
         if (a.contains("outline")) {
           spec.outline.clear();
           for (const json& p : a.at("outline")) spec.outline.push_back(grid.point(p, 0.0));
         }
         roofArgs(a, spec);
         wallSidesAuto(m, a, spec);
         must(m.changeRoof(text(a, "id"), spec));
         json result = roofJson(must(m.roofInfo(text(a, "id"))));
         result["id"] = text(a, "id");
         return result;
       }},
      {"cut_roof_by_upper_storey",
       "A lower roof drawn under the upper storey (its outline overlapping it in plan) is cut by that storey's "
       "shape: what walls standing higher than the roof enclose, on their lines (the walls of docs/161: reaching 500 "
       "above the roof's bearing height, starting no more than 1000 above it). The outline becomes what is left; "
       "the cut sides become wall_sides (upright, no overhang; the other sides' planes rise to the wall); sides that "
       "were not cut keep their pitch, overhang and gables; a shed roof stays in its plane. Left in several parts, "
       "the further parts become roofs of their own. A storey standing free inside the outline (roof all round it) "
       "becomes a hole of the roof ('holes' in roof_info / create_roof / change_roof: outlines whose sides are all "
       "against walls: the roof without them, with what stands there taken out upright). Returns 'roofs' (as roof_info, the first the "
       "roof itself). Refused when nothing is to cut, nothing is left, or a part cannot be roofed. One undo step.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         json roofs = json::array();
         for (const std::string& id : must(m.cutRoofByUpperStorey(text(a, "id")))) {
           json one = roofJson(must(m.roofInfo(id)));
           one["id"] = id;
           roofs.push_back(one);
         }
         return json{{"roofs", roofs}};
       }},
      {"join_roofs",
       "Roofs that run into each other (ridges at different heights, a lower wing into a higher roof's slope, an eave "
       "that would pass through a lower roof) are joined: each becomes the roof its sizes make without what is hidden "
       "under the others, so their faces meet (valleys) and none passes through another; where two slabs cross, that "
       "stretch stays with the higher roof. 'ids': the roofs; one id: with every roof whose slab passes through its "
       "own. They stay roofs (change_roof, move: joined again; 'joined_with' in roof_info; plan_area / slope_area are "
       "then of what is left of the roof: its faces that look up). A roof only under another's eave is not changed. Returns 'roofs' (ids). Refused "
       "when they do not run into each other or one would lose everything. One undo step. 'release': true takes "
       "the joins of 'ids' away (whole roofs again).",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "release": {"type": "boolean"}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         if (a.value("release", false)) {
           must(m.releaseRoofJoins(ids(a, "ids")));
           return json{{"roofs", json::array()}};
         }
         return json{{"roofs", must(m.joinRoofs(ids(a, "ids")))}};
       }},
      {"flash_roof",
       "The flashing (雨押さえ) where roof 'id' ends against walls standing higher: along its wall_sides and round "
       "its holes, a sheet with a strip of 'width' (default 150, in plan from the wall's line) lying on the roof and an "
       "upstand of 'rise' (default 120, above the roof's upper surface) at the wall's line. An object of its own (kind "
       "roof_flashing) that follows the roof: made again when the roof changes, moves or is joined, gone with the roof "
       "or when it has no side against a wall any more; delete it like any object. A roof that has one: that one "
       "with these sizes. Returns 'flashing' (id), 'length' (m, along the roof's edge at the walls, sloping stretches "
       "at their true length), 'level_length' / 'sloping_length' (m: at the top of a slope / up the slope); the same "
       "under 'flashing' in roof_info. A roof joined to others (join_roofs): where its upper faces end on another's "
       "slope (a lower wing run into a higher roof), the same object has a sheet lying in those valleys, 'width' to "
       "either side in plan ('valley_length', m; ask for it on the lower roof). Eave and verge drips are not made. "
       "Refused when the roof has no side against a wall and no valley. One undo step. 'remove': true takes the roof's flashing away.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "rise": {"type": "number"}, "width": {"type": "number"},
                                                "remove": {"type": "boolean"}},
               "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string roof = text(a, "id");
         if (a.value("remove", false)) {
           must(m.removeRoofFlashing(roof));
           return json{{"flashing", nullptr}};
         }
         const auto had = m.roofFlashing(roof);
         must(m.flashRoof(roof, a.value("rise", had ? had->rise : 120.0), a.value("width", had ? had->width : 150.0)));
         return flashingJson(*m.roofFlashing(roof));
       }},
      {"add_roof_part",  // docs/lanes/roofparts1.md
       "docs/lanes/roofparts1.md: a part on roof 'roof', an object of its own that goes with the roof (made again when it is "
       "changed, moved, joined; gone with it). 'kind': roof_gutter 軒樋 / downspout 竪樋 / snow_guard 雪止め / skylight トップライト / "
       "ridge_vent 換気棟. 'at' [x, y] (mm, world): the part goes to the nearest line that suits it (gutter, downspout, guard: an "
       "eave; vent: a ridge, or a shed's high edge: 'line' eave / high / ridge to say which), a skylight's centre. 'all': true "
       "(gutter, guard): every eave of the roof that has none. Sizes in mm, defaults for drawing only (no law's or product's "
       "value): roof_gutter 'shape' half 半丸 (default) / box 角, 'width' 105, 'height' 90 (box), 'start' / 'end' kept off the "
       "eave's ends (corners between two gutters are mitred); downspout 'shape' round / square, 'width' 60, 'offset' in from the "
       "eave's edge (default: to the wall it finds), down to the ground or onto a lower roof under it; snow_guard 'shape' angle / "
       "clip, 'width' 50, 'height' 50, 'up' 400 from the eave along the slope, 'rows' 1, 'row_pitch' 1000, 'spacing' 455 (clips), "
       "'start', 'end'; skylight 'width' 780 (across the fall), 'length' 980 (along the slope), 'height' 80, cut out of the roof, "
       "wholly on one slope; ridge_vent 'length' 1820 (0: all the ridge), 'width' 150 each side, 'height' 60, 'vent_area_cm2' "
       "(有効開口, as its papers give it). 'mark', 'product', 'note': words. A skylight's daylight is counted only with both "
       "'room' (id, or a name only one room has) and 'daylight_factor' (0-3.0, 令第20条第2項, worked out by the person): width x "
       "length x factor. A downspout to the ground is one of set_site_drainage's 竪樋: placed within 300 mm of one given there it "
       "takes it over; 'from_drainage': true makes all of those parts (no 'roof', 'at'). Drawn on the 屋根伏図, elevations, sections, "
       "the 特記仕様書. Refused with the reason, nothing placed, when it has no place. One undo step. Returns 'parts'.",
       SCHEMA({"type": "object", "properties": {"kind": {"type": "string", "enum": ["roof_gutter", "downspout", "snow_guard", "skylight", "ridge_vent"]},
               "roof": {"type": "string"}, "at": {"type": "array", "items": {"type": "number"}}, "all": {"type": "boolean"},
               "from_drainage": {"type": "boolean"}, "line": {"type": "string", "enum": ["eave", "high", "ridge"]},
               "shape": {"type": "string"}, "width": {"type": "number"}, "height": {"type": "number"}, "length": {"type": "number"},
               "start": {"type": "number"}, "end": {"type": "number"}, "up": {"type": "number"}, "rows": {"type": "integer"},
               "row_pitch": {"type": "number"}, "spacing": {"type": "number"}, "offset": {"type": "number"},
               "mark": {"type": "string"}, "product": {"type": "string"}, "note": {"type": "string"}, "room": {"type": "string"},
               "daylight_factor": {"type": "number"}, "vent_area_cm2": {"type": "number"}}, "required": ["kind"]}),
       [](doc::Modeler& m, const json& a) { return roofparts::add(m, a); }},
      {"change_roof_part",
       "docs/lanes/roofparts1.md: the part on a roof 'id' with the keys given changed (those of add_roof_part for its kind; the rest "
       "stay; null takes offset, daylight_factor, vent_area_cm2, mark, product, note, room away). 'at': moved there, to the nearest "
       "line that suits it. One undo step. Returns the part as roof_parts gives it.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "at": {"type": "array", "items": {"type": "number"}},
               "line": {"type": "string", "enum": ["eave", "high", "ridge"]}, "shape": {"type": "string"}, "width": {"type": "number"},
               "height": {"type": "number"}, "length": {"type": "number"}, "start": {"type": "number"}, "end": {"type": "number"},
               "up": {"type": "number"}, "rows": {"type": "integer"}, "row_pitch": {"type": "number"}, "spacing": {"type": "number"},
               "offset": {"type": ["number", "null"]}, "mark": {"type": ["string", "null"]}, "product": {"type": ["string", "null"]},
               "note": {"type": ["string", "null"]}, "room": {"type": ["string", "null"]},
               "daylight_factor": {"type": ["number", "null"]}, "vent_area_cm2": {"type": ["number", "null"]}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) { return roofparts::change(m, a); }},
      {"remove_roof_part",
       "docs/lanes/roofparts1.md: the part on a roof 'id' (or 'ids') taken away; a skylight's opening in the roof closes. One undo step.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "ids": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) { return roofparts::remove(m, a); }},
      {"roof_parts",
       "docs/lanes/roofparts1.md: the parts on the roofs as they stand (of 'roof' when given): 'parts' [the keys add_roof_part takes "
       "(world), id, name, roof, label, text, length_mm, foot and to_ground (竪樋), daylight (トップライト: whether it is counted), "
       "placed; 'problem' why it has no place on its roof any more (then it is not drawn on the 屋根伏図)] and 'roofs' [{id, name, "
       "lines [{line eave / high / ridge, from, to, length_mm}]}]: where parts can go. Read only.",
       SCHEMA({"type": "object", "properties": {"roof": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) { return roofparts::list(m.document(), a); }},
      {"roof_members",
       "docs/lanes/roofmat1.md: the 野地板・鼻隠し・けらばの腕木 a wooden frame has on each roof (of 'roof' when given): 'roofs' [{id, name, frame, "
       "sheathing {thickness, material, finish, fixing}, fascia {thickness, depth, material, finish, fixing}, verge_arms {section, spacing, back, "
       "hardware} (null: not made; a key left out: not entered), own (the parts with values of this roof alone), open (what is not entered yet), made "
       "(how many stand)}], 'without_frame' (roofs no frame follows), 'candidates' (words often written, to offer the person: never a "
       "recommendation, never to be put in unasked). Read only.",
       SCHEMA({"type": "object", "properties": {"roof": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         json out = construction::roofMembers(m.document(), a.value("roof", std::string()));
         for (const auto& [part, keys] : {std::pair<const char*, std::vector<const char*>>{"sheathing", {"thickness", "material", "finish", "fixing"}},
                                          {"fascia", {"thickness", "depth", "material", "finish", "fixing"}}, {"verge_arms", {"hardware"}}})
           for (const char* key : keys) out["candidates"][part][key] = construction::roofMemberCandidates(part, key);
         return out;
       }},
      {"set_roof_members",
       "docs/lanes/roofmat1.md: 材料・厚さ・仕上げ・留め方 of the 野地板 (sheathing), 鼻隠し (fascia) and けらばの腕木 (verge_arms) of the frame over one roof "
       "('roof'), some ('roofs' [ids]) or every roof ('all': true; needed to choose when there are two or more). Only the keys given change; null or "
       "\"\" empties one (材料 未入力); a part null or false is not made on that roof. fascia needs thickness and depth, verge_arms section and spacing "
       "when newly made (sizes and words are the person's: ask, never make them up). 'like': a roof id whose values are taken whole. Words alone are "
       "written on the parts as they stand; a size makes the frame again (on_modified ask | preserve when parts were changed by hand, as in "
       "generate_frame). One undo step. Returns 'changed' (roof ids), frame_made_again, not_made (asked for, and why it does not stand) and the roofs as roof_members gives them. The 腕木's 材料 is a 構造材's: "
       "set_structural_materials.",
       SCHEMA({"type": "object", "properties": {"roof": {"type": "string"}, "roofs": {"type": "array", "items": {"type": "string"}}, "all": {"type": "boolean"},
               "sheathing": {"type": ["object", "null", "boolean"], "properties": {"thickness": {"type": ["number", "null"]}, "material": {"type": ["string", "null"]},
                 "finish": {"type": ["string", "null"]}, "fixing": {"type": ["string", "null"]}}},
               "fascia": {"type": ["object", "null", "boolean"], "properties": {"thickness": {"type": "number"}, "depth": {"type": "number"},
                 "material": {"type": ["string", "null"]}, "finish": {"type": ["string", "null"]}, "fixing": {"type": ["string", "null"]}}},
               "verge_arms": {"type": ["object", "null", "boolean"], "properties": {"section": {"type": "string"}, "spacing": {"type": "number"},
                 "back": {"type": ["number", "null"]}, "hardware": {"type": ["string", "null"]}}},
               "like": {"type": "string"}, "on_modified": {"type": "string", "enum": ["ask", "preserve"]},
               "expected_revision": {"type": "integer"}}}),
       [](doc::Modeler& m, const json& a) { return construction::setRoofMembers(m, a); }},
      {"create_stair",
       "A stair along 'path': its walking line in plan ([x, y] or \"X1/Y1\" points), the middle of its width, from "
       "the foot of the first riser to the edge of the upper floor. Two points: a straight stair; more: it turns "
       "(right angles only; a U-turn is two turns, the part between them at least 'width' long, exactly 'width' for "
       "a turn about one point). 'base' (z of the lower floor, default 0) and 'rise' (floor to floor) or 'top' (z). "
       "'width' (default 800). 'turns': how each turn's corner square is made, one value for all or a list in "
       "order: 1 or \"landing\" = a flat landing (two in a row with nothing between, or under 150 for a wall between the "
       "flights, = one half landing), 2 = two "
       "triangular winders (45 degrees), 3 = three (30 degrees, default), up to 6. 'risers': their number, or 0 "
       "(default) = as few as keep each within 'riser_limit' (default 200), worked out again when the rise changes. "
       "Straight treads are shared out over the flights so that the goings are as even as the line allows. 'style': "
       "block (one stepped solid, default) or boards (tread boards only); 'thickness' (default 30). 'open_floor': "
       "true also opens the slabs over it (open_floor_for_stair). Attribute kind=stair; sizes stay changeable "
       "(change_stair); foot and top at levels' heights follow those levels. 'handrail': none (default), left, right "
       "or both (looking up), 'handrail_height' above the treads (default 850, 600-1200). 'stringer': side boards "
       "(none default, left, right, both) just outside the width, 'stringer_thickness' (default 36, 15-100); their top "
       "50 over the nosings, deep enough to hold the treads; 'stringer_style' side (default) or cut (ささら桁: inside "
       "the width, under the treads, its top cut in steps). 'riser_boards' (boards style; 'riser_thickness' default 15) "
       "and 'newels' (posts with the side boards at their foot and at the inside of turns; 'newel_size' default 105) "
       "(docs/135). 'nosing' 0-50 (段鼻の出, docs/137; goings are measured without it). 'shape' spiral (らせん, docs/139): "
       "'path' is then [centre, foot of the walking line] and 'sweep' the degrees it turns going up (positive "
       "counter-clockwise, 90-720, default 270); a round post inside. Returns riser, goings, 'tread_least' (the smallest tread, "
       "winders at 300 from the narrow end), 'why_not_ok' (each size out of its limit, in words, and what to change) and 'checks' "
       "against the sizes for a house's stair (see checks_basis; not_evaluated is never a pass).",
       SCHEMA({"type": "object", "properties": {
         "path": {"type": "array"}, "base": {"type": "number"}, "rise": {"type": "number"}, "top": {"type": "number"},
         "width": {"type": "number"}, "turns": {}, "risers": {"type": "integer"}, "riser_limit": {"type": "number"},
         "style": {"enum": ["block", "boards"]}, "thickness": {"type": "number"}, "open_floor": {"type": "boolean"},
         "handrail": {"enum": ["none", "left", "right", "both"]}, "handrail_height": {"type": "number"},
         "stringer": {"enum": ["none", "left", "right", "both"]}, "stringer_thickness": {"type": "number"},
         "stringer_style": {"enum": ["side", "cut"]}, "riser_boards": {"type": "boolean"}, "riser_thickness": {"type": "number"},
         "newels": {"type": "boolean"}, "newel_size": {"type": "number"}, "nosing": {"type": "number"},
         "shape": {"enum": ["line", "spiral"]}, "sweep": {"type": "number"}},
         "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         const GridLookup grid(m.document());
         geom::StairSpec spec;
         for (const json& p : arg(a, "path")) spec.path.push_back(grid.point(p, 0.0));
         stairArgs(a, spec);
         const bool open = a.contains("open_floor") && a.at("open_floor").is_boolean() && a.at("open_floor").get<bool>();
         if (open) m.history().beginGroup("Stair");
         const auto made = m.createStair(spec);
         if (open && made) {
           if (const auto opened = m.openFloorForStair(*made); !opened) {
             m.history().abortGroup();
             throw ApiError(opened.error() + " (the stair was not made: call without open_floor to make it alone)");
           }
         }
         if (open) made ? m.history().endGroup() : m.history().abortGroup();
         const std::string id = must(made);
         json result = stairJson(must(m.stairInfo(id)));
         result["id"] = id;
         return result;
       }},
      {"stair_info",
       "A stair made by create_stair as it stands ('id'; left out: the only stair there is, with more the refusal lists them): path, base, rise, width, risers (as built), risers_automatic, "
       "riser, treads, going_min / going_max (straight treads), winder_going (300 from the narrow end), walk_length, "
       "flights, landings, winders, turns, style, thickness, base_level, top_level, opened_slabs and checks. Refused "
       "for a stair reshaped by hand or tilted.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         const std::string id = idOrOnly(m, a, "stair", "階段");
         json result = stairJson(must(m.stairInfo(id)));
         result["id"] = id;
         return result;
       }},
      {"change_stair",
       "Change sizes of a stair made by create_stair (any of path, base, rise or top, width, turns, risers, "
       "riser_limit, style, thickness, handrail, handrail_height, stringer, stringer_thickness, stringer_style, riser_boards, "
       "riser_thickness, newels, newel_size, nosing, shape, sweep); the rest stays. The same object; floors opened for it are opened again. "
       "One undo step.",
       SCHEMA({"type": "object", "properties": {
         "id": {"type": "string"}, "path": {"type": "array"}, "base": {"type": "number"}, "rise": {"type": "number"},
         "top": {"type": "number"}, "width": {"type": "number"}, "turns": {}, "risers": {"type": "integer"},
         "riser_limit": {"type": "number"}, "style": {"enum": ["block", "boards"]}, "thickness": {"type": "number"},
         "handrail": {"enum": ["none", "left", "right", "both"]}, "handrail_height": {"type": "number"},
         "stringer": {"enum": ["none", "left", "right", "both"]}, "stringer_thickness": {"type": "number"},
         "stringer_style": {"enum": ["side", "cut"]}, "riser_boards": {"type": "boolean"}, "riser_thickness": {"type": "number"},
         "newels": {"type": "boolean"}, "newel_size": {"type": "number"}, "nosing": {"type": "number"},
         "shape": {"enum": ["line", "spiral"]}, "sweep": {"type": "number"}},
         "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         const GridLookup grid(m.document());
         geom::StairSpec spec = must(m.stairInfo(text(a, "id"))).spec;
         if (a.contains("path")) {
           spec.path.clear();
           for (const json& p : a.at("path")) spec.path.push_back(grid.point(p, 0.0));
         }
         stairArgs(a, spec);
         must(m.changeStair(text(a, "id"), spec));
         json result = stairJson(must(m.stairInfo(text(a, "id"))));
         result["id"] = text(a, "id");
         return result;
       }},
      {"open_floor_for_stair",
       "Opens the floors over a stair (slabs made by create_slab): the plan of every tread with less than "
       "'headroom' (default 2000) up to the slab's underside. 'slabs': ids, or omit for every slab whose thickness "
       "holds the stair's top. Where a timber frame has its own hole over the stair (floor_openings, or the one it made), the slab is "
       "opened as that hole is, whole: the framing plan, the plans, the ceiling and the slab have one opening, and it goes with the "
       "frame when that is made again. The slab stays a slab; the opening follows the stair and the slab, and closes when "
       "the stair is deleted. Refused when no such slab lies over it. One undo step.",
       SCHEMA({"type": "object", "properties": {"stair": {"type": "string"}, "slabs": {"type": "array", "items": {"type": "string"}},
                                                "headroom": {"type": "number"}}, "required": ["stair"]}),
       [](doc::Modeler& m, const json& a) {
         const std::vector<doc::ObjectId> slabs = a.contains("slabs") ? ids(a, "slabs") : std::vector<doc::ObjectId>{};
         return json{{"stair", text(a, "stair")},
                     {"slabs", must(m.openFloorForStair(text(a, "stair"), slabs, numberOr(a, "headroom", 2000.0)))}};
       }},
      {"close_floor_for_stair",
       "Closes the floors opened for 'stair' (open_floor_for_stair). One undo step.",
       SCHEMA({"type": "object", "properties": {"stair": {"type": "string"}}, "required": ["stair"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.closeFloorForStair(text(a, "stair")));
         return json{{"stair", text(a, "stair")}};
       }},
      {"mitre_wall_corners",
       "Mitre the corners of walls (docs/159): 'walls' (ids, default all) are marked; where exactly two marked "
       "walls meet at a corner both end on the diagonal of the corner (inner to outer corner point) instead of "
       "one butting against the other: no seam on the faces, no gap / overlap at corners that are not right "
       "angles. The walls stay walls (lengths, joins, openings, rooms as before) and are mitred again when they "
       "or their neighbours change. 'on': false takes the mark off: the corners are butted again (one wall runs "
       "on to the other's outer face, the other ends on its inner face; at corners that are not right angles "
       "their ends are cut along those faces, so nothing is open or doubled either way). T-junctions and corners "
       "of three walls stay as they are. One undo step. Returns 'corners': those mitred now.",
       SCHEMA({"type": "object", "properties": {"walls": {"type": "array", "items": {"type": "string"}}, "on": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         const std::vector<doc::ObjectId> walls = a.contains("walls") ? ids(a, "walls") : std::vector<doc::ObjectId>{};
         return json{{"corners", must(m.mitreWallCorners(walls, a.value("on", true)))}};
       }},
      {"fit_walls_to_roof",
       "Walls made by create_wall stand up to the underside of 'roof' (create_roof): made tall enough, then cut "
       "to it (gable-end walls get their triangle). 'walls': ids, or omit for the walls on the roof's outline (lane "
       "persona1a: the outer and gable-end walls, their line within 300 mm of an outline side, starting below its bearing "
       "height, not fitted to a higher roof already; the partitions inside stay at their height unless named). They stay walls (length, type, openings "
       "editable) and are fitted again when the roof or the wall changes or moves. Refused, with nothing "
       "changed, for a wall reshaped by hand or wholly above the roof. One undo step.",
       SCHEMA({"type": "object", "properties": {"roof": {"type": "string"}, "walls": {"type": "array", "items": {"type": "string"}}},
               "required": ["roof"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string roof = text(a, "roof");
         const std::vector<doc::ObjectId> walls = a.contains("walls") ? ids(a, "walls") : m.wallsUnderRoof(roof);
         if (walls.empty()) throw ApiError("No walls made by create_wall stand under this roof");
         must(m.fitWallsToRoof(walls, roof));
         return json{{"roof", roof}, {"walls", walls}};
       }},
      {"fit_walls_to_sill",
       "docs/lanes/sillwall.md: outer walls (walls of an outer type) standing over a frame's 土台 get their outer layers "
       "(what lies outside the core: 面材・胴縁・仕上げ) carried down past the sill to its underside (the top of the "
       "foundation), with a 水切り at the foot: the sill and the floor frame are no longer bare in elevations and "
       "sections. 'walls': ids, or omit for every outer wall. The wall stays the wall as drawn (its foot, height, "
       "openings, rooms and every area as before); the skirt is made again when the wall changes. Outer walls drawn "
       "by create_wall over sills get it from the start; walls drawn before the frame need this command. Returns per "
       "wall: status fitted | no_sill | not_outer | nothing_to_lower | not_a_wall, drop_mm, text. Refused when none of "
       "the walls named can be fitted. One undo step. wall_sill_fits reads it back.",
       SCHEMA({"type": "object", "properties": {"walls": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         const auto fits = must(m.fitWallsToSill(a.contains("walls") ? ids(a, "walls") : std::vector<doc::ObjectId>{}));
         json list = json::array();
         int fitted = 0;
         for (const auto& f : fits) {
           list.push_back({{"id", f.wall}, {"name", f.name}, {"status", f.status}, {"drop_mm", f.drop}, {"text", f.text}});
           if (f.status == "fitted") ++fitted;
         }
         return json{{"fitted", fitted}, {"walls", list}};
       }},
      {"release_walls_from_sill",
       "docs/lanes/sillwall.md: the skirt past the sill (fit_walls_to_sill) taken away again: 'walls' ids, or omit for "
       "every wall that has one. One undo step.",
       SCHEMA({"type": "object", "properties": {"walls": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         must(m.releaseWallsFromSill(a.contains("walls") ? ids(a, "walls") : std::vector<doc::ObjectId>{}));
         return json{{"released", true}};
       }},
      {"wall_sill_fits",
       "docs/lanes/sillwall.md: every outer wall and its foot: status fitted (its outer layers come down past the sill "
       "to the foundation's top, with the 水切り; drop_mm), open (a sill under it, not fitted yet: the sill shows from "
       "outside; use fit_walls_to_sill), no_sill, nothing_to_lower, not_a_wall; text for a person; counts. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         json list = json::array(), counts = json::object();
         for (const auto& f : doc::Modeler::wallSillFits(m.document())) {
           list.push_back({{"id", f.wall}, {"name", f.name}, {"status", f.status}, {"drop_mm", f.drop}, {"text", f.text}});
           counts[f.status] = counts.value(f.status, 0) + 1;
         }
         return json{{"walls", list}, {"counts", counts}};
       }},
      {"make_earth_floor",
       "docs/lanes/doma.md (docs/428 P0'): a room of the lowest storey, or a part of it, made an earth floor (土間: a 玄関's, "
       "its floor under the storey's FL by a step) as a shape in the model, the frame, the foundation and the drawings. "
       "'room': the room's id (create_room). 'outline' [[x, y], ...] (plan mm): a part of the room (a 玄関 that is one "
       "room with its ホール); omit for the whole room. 'floor_offset': the earth floor's top from the FL in mm, 0 or "
       "less (e.g. -180); omit to keep the one given before / the room's 床の高さ. 'thickness': the 土間コンクリート (mm, "
       "default 150: a size for drawing, no design value). 'fill' (default true: the fill under the concrete), 'step' "
       "(default true: 上がり框), 'frame' / 'foundation' (default true: make them again), 'doors' (default true: the outer walls' "
       "doors onto it let down from the FL to its top, sizes kept; doors_lowered). 'finish' (lane refcompare5): the finish of an "
       "earth floor that is a part of a room (its own row on the construction set's 仕上げ表; the whole room's is set_room_finish "
       "floor); {room, finish} alone changes only the words of the one there is, \"\" takes them away. What it does, in one undo "
       "step (refused as a whole when a part fails): keeps the earth floor on the room (the whole room: also its "
       "床の高さ); opens the floors made by create_slab over it; makes again each timber frame whose grid the outline "
       "lies on with inputs.earth_floors (no 大引・根太・床板・床束 inside, a 土台 on every side) and each foundation "
       "made from that frame with inputs.earth_floors (the 土間コンクリート between the stems, which now stand all round "
       "it, and the fill under it); puts a 上がり框 (kind entrance_step) along each side inside the room and across each "
       "door of an inner wall on the outline. The envelope's 土間床等 (envelope_inputs) takes its area, perimeter and "
       "height from this earth floor. Returns outline, top_z, floors_opened, frames [{frame, status remade | unchanged | "
       "off_grid | left, text}], foundations [{foundation, status remade | unchanged | left, text}], steps, notes and a "
       "text; what could not be done (an outline off the frame's grid, a foundation edited by hand, no foundation yet) is "
       "told there, not refused. Call it again after the walls, the frame or the foundation change. earth_floors reads "
       "it back; remove_earth_floor takes it away.",
       SCHEMA({"type": "object", "properties": {"room": {"type": "string"}, "outline": {"type": "array"},
               "floor_offset": {"type": "number"}, "thickness": {"type": "number"}, "fill": {"type": "boolean"},
               "step": {"type": "boolean"}, "frame": {"type": "boolean"}, "foundation": {"type": "boolean"},
               "doors": {"type": "boolean"}, "finish": {"type": "string"}}, "required": ["room"]}),
       [](doc::Modeler& m, const json& a) { return json::parse(must(doc::makeEarthFloor(m, a.dump()))); }},
      {"remove_earth_floor",
       "docs/lanes/doma.md: the earth floor of 'room' (make_earth_floor) taken away: the floors closed, the frames and "
       "the foundations made again without it, the 上がり框 gone. The room's 床の高さ stays. One undo step.",
       SCHEMA({"type": "object", "properties": {"room": {"type": "string"}}, "required": ["room"]}),
       [](doc::Modeler& m, const json& a) { return json::parse(must(doc::removeEarthFloor(m, a.dump()))); }},
      {"set_earth_floor_finish",
       "docs/lanes/housefix2.md: the finish of the earth floor that is a part of 'room' (make_earth_floor with an outline): 'finish' (e.g. "
       "磁器質タイル 300角) and 'skirting' (巾木), one line each, \"\" takes one away; the 仕上げ表's row 「室名（土間）」 (未入力 until given). "
       "A whole room's earth floor takes the room's own finish (set_room_finish). One undo step.",
       SCHEMA({"type": "object", "properties": {"room": {"type": "string"}, "finish": {"type": "string"},
               "skirting": {"type": "string"}}, "required": ["room"]}),
       [](doc::Modeler& m, const json& a) { return json::parse(must(doc::setEarthFloorFinish(m, a.dump()))); }},
      {"earth_floors",
       "docs/lanes/doma.md: the earth floors (土間) of the model as they are now: 'earth_floors' [{room, name, whole, "
       "outline, floor_offset, top_z, thickness, area_m2, floors_opened, floor_framing_inside (a frame's floor members "
       "still in it), concrete (the foundation's 土間コンクリート, or null), steps (上がり框), problems [text]}] and "
       "'candidates' [{room, name, why}]: rooms of the lowest storey that look like one (a 玄関 by its kind, or a floor "
       "under the FL) with no earth floor yet; text. The problems are also counted by check_drawing_set (model, kind "
       "earth_floor_not_shaped). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::earthFloorsJson(m.document())); }},
      {"lower_floor",
       "docs/lanes/refbuild3.md: a room of the lowest or the second storey with its timber floor let down (a sunken living room), as a shape in the "
       "model, the frame, the foundation and the drawings, in one undo step (refused as a whole when a part fails). 'room': the "
       "room's id; a part of a room is parted first with divide_room (its area, ceiling height and finishes are then its own). "
       "'drop': mm under the storey's FL (positive). 'keep_ceiling' (default true: the ceiling stays where it is, the room's "
       "ceiling height grows by the drop; false: the height given stays, so the ceiling and its board go down with the floor). 'step' (default true: the 上がり框 over the room line and "
       "the upright boards round the drop), 'frame' / 'foundation' (default true: make them again). The floors made by create_slab "
       "are opened over the room and a floor like them is laid lower; the frame gets a 土台 round the room and, inside, 大引 on 床束 "
       "and thick boards of its own (inputs.low_floors); the foundation gets the stems under those 土台. 'dig' (default "
       "false; docs/lanes/refbuild6.md): the foundation's bottom under the room goes down too: true = as much as the floor (the usual "
       "height under it stays), or mm; the slab or the footings and the 防湿コンクリート, their 根入れ部, the walls between the heights and "
       "the sloped concrete (foundation_step), the digging's quantity; kept for the next call; false takes it away. Without it a drop "
       "whose 大引 would reach the concrete is refused with the largest drop. A room of the second storey "
       "(docs/lanes/upperfloor1.md) needs 'method', a person's choice, never taken by itself: 'beams' (床梁を下げる: the beams, joists "
       "and boards inside the room lower, framed into the sides of the beams round it), 'hung' (梁の間に根太で落とし込む: no beam in the "
       "room, joists on 受け材 between the beams round it) or 'layers' (梁はそのままで床の層を薄くする: the joists left out or the finish "
       "thinner). Without it nothing changes and the answer is {status: 'needs_input', choices: [{method, name, text, possible, "
       "why}]}: ask the person. The fixtures in the room go down with it; 'misfits' [text] (and 納まらない所) tells what does not follow: "
       "the ceiling below, beams too shallow to carry the lower ones, a wall below, a stair, pipes. The floor's diaphragm is 要確認 "
       "there, never enough. Not made yet, so refused: a third storey, an upper room off the frame's grid or with the beams of a "
       "balcony running through it or with a floor opening in it, a floor over the FL, two lowered rooms parted only by a room line. An outline off the frame's grid leaves "
       "the frame as it is, told as off_grid (未評価). Returns top_z, area_m2, floor, frames, foundations, steps, checks [{item, "
       "status 要確認 | 未評価, text}] (段差, 床束の高さ, 戸の所の段差...), problems, notes, text; with 'dig' also underfloor "
       "{passages_before, passages_after (人通口 made by themselves), passages_over_the_floor (given ones that come out beside or over the lowered floor), parts, hatches, unreached [{rooms, at, area_m2, dug, new}], text}: "
       "the underfloor nobody gets into, each to have a 床下点検口 (place_device floor_hatch). Call it again after the walls, the "
       "frame or the foundation change. 'on_modified' as generate_frame: with a part of the frame changed by hand it is refused (requires_decision) "
       "until 'preserve' (those parts stay as they are). lowered_floors reads it back; restore_floor takes it away.",
       SCHEMA({"type": "object", "properties": {"room": {"type": "string"}, "drop": {"type": "number"},
               "keep_ceiling": {"type": "boolean"}, "step": {"type": "boolean"}, "frame": {"type": "boolean"},
               "foundation": {"type": "boolean"}, "dig": {"type": ["boolean", "number"]},
               "method": {"type": "string", "enum": ["beams", "hung", "layers"]},
               "on_modified": {"type": "string", "enum": ["ask", "preserve"]}}, "required": ["room"]}),
       [](doc::Modeler& m, const json& a) { return json::parse(must(doc::lowerFloor(m, a.dump()))); }},
      {"restore_floor",
       "docs/lanes/refbuild3.md: the lowered floor of 'room' (lower_floor) back at the storey's FL: its 床の高さ and ceiling height as "
       "before, the floors closed, the frames and foundations made again without it. One undo step. A room that is gone while the frame still "
       "has its lowered floor (lowered_floors: room_gone) is given by the same id. 'on_modified' as lower_floor. "
       "Parts of the floor changed by hand that are left at another height than the plan's now are told in 'notes' (they are never "
       "deleted: delete them or bring them to the height).",
       SCHEMA({"type": "object", "properties": {"room": {"type": "string"}, "on_modified": {"type": "string", "enum": ["ask", "preserve"]}}, "required": ["room"]}),
       [](doc::Modeler& m, const json& a) { return json::parse(must(doc::restoreFloor(m, a.dump()))); }},
      {"lowered_floors",
       "docs/lanes/refbuild3.md: the rooms whose timber floor was let down (lower_floor) as they are now: 'lowered_floors' [{room, name, "
       "drop, dig (mm the foundation's bottom is lower there, 0 = not), top_z, outline, area_m2, floor, girders, posts, steps, checks [{item, status, text}], problems [text], method and misfits [text] of an upper room, room_gone (true: the room was "
       "deleted, only the frame still has it; restore_floor with that id)}] and "
       "'not_shaped' [{room, name, text, by_hand (ids: parts changed by hand while the floor was down, left there after restore_floor, or "
       "at another height than the plan's)}]: rooms with a 床の高さ no shape is made for (an upper room not let down yet, a raised floor), whose "
       "floor is still drawn at the FL; with a foundation dug down also deep_work [{foundation, bars, earth}] (inputs of generate_foundation deep_work); text. The problems and what is 未評価 are also told by check_drawing_set (model, kind "
       "lowered_floor). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::loweredFloorsJson(m.document())); }},
      {"make_porch",  // docs/lanes/porch.md
       "docs/lanes/porch.md (docs/428 §4 の 6・8): a porch (ポーチ) in front of an entrance door, or steps on the ground in "
       "front of a door (外の段: a 勝手口's), as one solid (attribute kind=porch): its floor from the ground up to its top, "
       "the steps in front of it, and posts / wing walls standing on it up to the canopy. 'host': the wall, 'opening': the "
       "door (id or number); or 'at' [x, y]: the door (an opening down to its wall's foot) nearest to that plan point, "
       "within 1500 (of 'host' when given). 'type': canopy (ひさし型, default: under the canopy over the same door, or open to the sky when "
       "there is none), recessed (寄り付き型: in a recess of the outer walls) or ground (地面の段: no roof, posts or walls). "
       "'width' along the wall (default the door's width + 600; ground + 200), 'depth' out from the wall's face (default "
       "910; ground 600), 'shift' (its middle from the door's middle, along the wall, + to the right seen from outside), "
       "'top' (z of its floor; default the earth floor's (土間) just behind the door, else the door's foot - 180; ground: "
       "one rise under the door's foot), 'ground' (z; default the ground at the door by the site's measured points (set_site_ground), else the level named GL, else 0), 'steps' (treads in front; "
       "default as many as keep each rise at 180 or less), 'tread' (300), 'posts': front_corners, none or [[along, out], "
       "...] (from its middle and the wall's face; [along, out, true] a wing wall from the face out to 'out'), "
       "'wing_walls': left / right / both / none (袖壁 along its sides), 'post_size' (105), 'wall_thickness' (120), "
       "'enclosed' (シャッター・扉・囲い等を常設: counted as floor), 'recess' {width, depth} (寄り付き型's b and a, the depth "
       "from the wall's centre line; default the porch's own), 'canopy': a canopy's id, or {depth, thickness, extra, "
       "above} to make one over the door in the same step (as make_canopy), 'finish' (タイル), 'name'. Posts and wing walls "
       "need a canopy, or (lane porch2) the house's roof over them: with no canopy they stand up to the roof's underside "
       "(posts: front_left / front_right too, or {at: [x, y]}); porches and slopes under the roof along one wall line count "
       "together (the posts' and the building's walls' centre lines with the wall's: 令2条1項2号, 図2-9). 'type': slope "
       "makes a slope (see make_slope). The sizes are for drawing, not a law's values. How it counts (area_table, permit_checks stages 3 "
       "and 6; 神奈川県建築基準法取扱基準 p11-12・p48-49, 住指発第115号 1(2), 令2条1項2号): floor area none unless enclosed, a "
       "recessed porch's part deeper than wide (a:b = 1:1 を超える部分 c×b); building area: recessed within the walls' "
       "lines, under a canopy the lines 1 m back from its ends with the posts' centre lines as walls (図2-9); steps and "
       "terraces with no roof, posts or walls are not counted (法2条1号の読み). Drawn on the site plan (outline, GL+), the "
       "plans (its words, the steps' way up), elevations and sections. One undo step. Returns {id} and the porch as "
       "porches reads it.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"}, "opening": {"type": ["string", "integer"]},
               "type": {"type": "string"}, "width": {"type": "number"}, "depth": {"type": "number"}, "shift": {"type": "number"},
               "top": {"type": "number"}, "ground": {"type": "number"}, "steps": {"type": "integer"}, "tread": {"type": "number"},
               "posts": {}, "wing_walls": {"type": "string"}, "post_size": {"type": "number"}, "wall_thickness": {"type": "number"},
               "enclosed": {"type": "boolean"}, "recess": {"type": "object"}, "canopy": {}, "finish": {"type": "string"},
               "name": {"type": "string"}, "at": {"type": "array"}, "roof": {"type": "string"}, "landing": {"type": "string"},
               "side": {"type": "string"}, "length": {"type": "number"}, "gradient": {}, "offset": {"type": "number"},
               "rails": {"type": "string"}, "rail_height": {"type": "number"}, "non_slip": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         json args = a;
         if (a.value("type", std::string()) == "slope" || a.contains("landing")) {  // lane porch2
           args["type"] = "slope";
           const std::string id = must(doc::makePorch(m, must(doc::porchSpecFromJson(args.dump()))));
           json out = json::parse(doc::porchesJson(m.document()));
           json made{{"id", id}};
           for (const json& p : out.at("porches"))
             if (p.value("id", std::string()) == id) made["porch"] = p;
           return made;
         }
         if (!a.contains("opening")) {
           if (!a.contains("at")) throw ApiError("Give 'host' and 'opening', or 'at' [x, y]");
           const gp_Pnt atPoint = planAt(a.at("at"), "at", "Give 'host' and 'opening', or 'at' [x, y] (or a point reference)");  // lane pointref
           const double x = atPoint.X(), y = atPoint.Y();
           double best = 1500.0;
           for (const doc::Object& o : m.document().objects()) {
             const auto kind = o.attributes.find("kind");
             if (kind == o.attributes.end() || kind->second != "wall" || (a.contains("host") && o.id != text(a, "host"))) continue;
             const auto list = doc::Modeler::openingsIn(m.document(), o.id);
             if (!list) continue;
             for (const auto& op : *list) {
               const double d = std::hypot(op.center.X() - x, op.center.Y() - y);
               if (op.sill < 1.0 && std::abs(op.normal.Z()) < 1e-6 && d < best) {
                 best = d;
                 args["host"] = o.id;
                 args["opening"] = op.id;
               }
             }
           }
           if (!args.contains("opening")) throw ApiError("No door within 1500 of 'at'");
         }
         if (!args.contains("host")) throw ApiError("Give 'host'");
         const int openBefore = m.history().groupDepth();
         m.history().beginGroup("Porch");
         try {
           if (a.contains("canopy") && a.at("canopy").is_object()) {
             const auto which = openingNumbers(m, json{{"host", text(args, "host")}, {"openings", json::array({args.at("opening")})}});
             if (which.size() != 1) throw ApiError("'opening': one opening");
             const json& c = a.at("canopy");
             doc::Modeler::CanopySpec spec;
             spec.depth = numberOr(c, "depth", spec.depth);
             spec.thickness = numberOr(c, "thickness", spec.thickness);
             spec.extra = numberOr(c, "extra", spec.extra);
             spec.above = numberOr(c, "above", spec.above);
             args["canopy"] = must(m.makeCanopy(text(args, "host"), which.front(), spec));
           }
           const doc::PorchSpec spec = must(doc::porchSpecFromJson(args.dump()));
           const std::string id = must(doc::makePorch(m, spec));
           m.history().endGroup();
           json out = json::parse(doc::porchesJson(m.document()));
           json made{{"id", id}};
           for (const json& p : out.at("porches"))
             if (p.value("id", std::string()) == id) made["porch"] = p;
           return made;
         } catch (...) {
           m.history().abortTo(openBefore);
           throw;
         }
       }},
      {"change_porch",  // docs/lanes/porch.md
       "docs/lanes/porch.md: a porch (make_porch) made again with other values: 'id', and any of make_porch's values "
       "(the others kept; 'top' / 'ground' null: back to the defaults). It stays the same object (its name and id). One undo step.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         const doc::Object* o = m.document().find(text(a, "id"));
         if (!o) throw ApiError("Object not found");
         const auto info = doc::porchOf(m.document(), *o);
         if (!info) throw ApiError("It is not a porch made by make_porch");
         json args = a;
         args.erase("id");
         // Lane mcpaudit2: a canopy's sizes were passed over without a word.
         if (a.contains("canopy") && a.at("canopy").is_null()) args["canopy"] = "";
         else if (a.contains("canopy") && !a.at("canopy").is_string())
           throw ApiError(info->canopy.empty() ? "change_porch の canopy は庇の id です。このポーチの戸に庇を付けるのは make_canopy、そのあと change_porch です"
                                               : "change_porch の canopy は庇の id です。庇の寸法は change_canopy {id: \"" + info->canopy + "\", …} で変えます");
         const doc::PorchSpec spec = must(doc::porchSpecFromJson(args.dump(), info->spec));
         return json{{"id", must(doc::changePorch(m, text(a, "id"), spec))}};
       }},
      {"make_slope",  // docs/lanes/porch2.md
       "docs/lanes/porch2.md (例題I 抜-7): a slope (スロープ) going down from a porch (make_porch, its landing) to the ground, "
       "as one solid (kind=porch, type slope): its ramp, its rails (手摺) and its posts (独立柱, up to the roof's or a "
       "canopy's underside). 'porch': the landing's id. 'side': right / left (along the wall from the landing, seen from "
       "outside; default right) or front (out from the landing's front). 'width' (across; default the landing's depth, front: "
       "its width), 'offset' (right / left: its near edge out from the wall's face; front: its middle along), 'gradient' "
       "(12, \"1/12\" or 0.0833; default 12) or 'length' (its run; then the gradient is rise / length), 'top' / 'ground' "
       "(z; default the landing's), 'rails': none / outer / wall / both (front: none / left / right / both), 'rail_height' "
       "(800), 'non_slip' (粗面・滑りにくい仕上げ: true / false, for 令26条1項二号), 'posts': high / low / ends (the outer "
       "corner at that end; front: both sides), [{from_low: mm}] (on the outer edge), [{at: [x, y]}], 'post_size' (105), "
       "'finish', 'name'. The sizes are for drawing (1/12 is バリアフリー法施行令19条's, not a house's duty). Counts: floor "
       "area none; building area, under the roof, what its posts enclose with the wall's and the building's centre lines "
       "(together with the porch's: 令2条1項2号, 図2-9); with no roof nothing (法2条1号の読み). Stage 10 adds its law row "
       "(令26条: 1/8 以下・粗面, 令23条: 幅 60 cm (屋外), 令25条: 手すり (高さ 1 m 以下は適用しない); バリアフリー法 for "
       "reference; the region's 福祉のまちづくり条例 when its data has it). Drawn on the site plan, the plans (its gradient, "
       "the way up), elevations and sections. change_porch changes it; a landing made again takes its slopes along. One "
       "undo step. Returns {id, porch}.",
       SCHEMA({"type": "object", "properties": {"porch": {"type": "string"}, "side": {"type": "string"}, "width": {"type": "number"},
               "offset": {"type": "number"}, "gradient": {}, "length": {"type": "number"}, "top": {"type": "number"},
               "ground": {"type": "number"}, "rails": {"type": "string"}, "rail_height": {"type": "number"},
               "non_slip": {"type": "boolean"}, "posts": {}, "post_size": {"type": "number"}, "finish": {"type": "string"},
               "name": {"type": "string"}}, "required": ["porch"]}),
       [](doc::Modeler& m, const json& a) {
         json args = a;
         args["type"] = "slope";
         if (!args.contains("finish")) args["finish"] = "コンクリート";
         const std::string id = must(doc::makePorch(m, must(doc::porchSpecFromJson(args.dump()))));
         json out = json::parse(doc::porchesJson(m.document()));
         json made{{"id", id}};
         for (const json& p : out.at("porches"))
           if (p.value("id", std::string()) == id) made["porch"] = p;
         return made;
       }},
      {"porches",  // docs/lanes/porch.md
       "docs/lanes/porch.md: the porches and outside steps (make_porch) as they are: 'porches' [{id, name, type, "
       "type_label, host, opening, width, depth, shift, top_z, ground_z, gl_offset, fl_offset, steps, rise, tread, posts, "
       "post_size, wall_thickness, enclosed, recess, canopy (the canopy over it), finish, floor_area {counted_m2, text}, "
       "building_area {counted_m2, text}, look_at [text], problems [text]}] and a text. How they count is the area "
       "table's (area_table) and permit_checks stages 1, 3, 6 and 10. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::porchesJson(m.document())); }},
      {"make_bay_window",  // docs/lanes/baywindow.md
       "docs/lanes/baywindow.md (docs/428 §4 の 5): a bay window (出窓) built round a window opening of a wall, out from "
       "the wall's outer face, as one solid (attribute kind=baywindow): its base (台: its top at the opening's foot), its "
       "walls with the holes of their windows, and its roof. 'host': the wall, 'opening': the opening (id or number); or "
       "'at' [x, y]: the opening nearest to that plan point, within 1500 (of 'host' when given; 'z' picks among openings "
       "one over another). The wall's opening stays: the hole from the room into the bay and the carrier of the front "
       "window's fitting, mark, product (set_opening_sash), daylight factor, performance and 防火設備 - its fitting is "
       "drawn at the bay's front. To change the base's height or the window's size, change the opening first "
       "(set_opening_size / move_opening). 'shape': box (箱, default), trapezoid (台形: the sides run in by 'inset', "
       "default as much as the depth) or triangle (三角: two faces meeting 'depth' out). 'depth' (d, from the wall's "
       "outer face to the bay's outermost face, default 400), 'thickness' (its walls, 90), 'base_thickness' (100), "
       "'ceiling_above' (its ceiling above the opening's head, 0), 'roof': lean_to (下屋, default) / flat / integrated "
       "(runs up into the building's roof: counted as floor), 'roof_rise' (150), 'roof_thickness' (40), 'roof_overhang' "
       "(50), 'under': open (default) / storage (地袋 under it: counted as floor), 'shelf': a width or {width, side "
       "left/right} (棚等: a part that is a shelf of its own, counted as floor), 'front' / 'left' / 'right': true / false "
       "or {window, width (0: the face's clear length), height (0: up to the ceiling), sill (above the base's top), "
       "product (words)} - the sides seen from outside; default: the front a window, the sides windows for trapezoid / "
       "triangle and walls for box ('sides_given' false: 'left' / 'right' go back to that default). 'room_ceiling': the room's ceiling above its floor (default: the room's own from "
       "its finish), 'name'. The sizes but d and the base's height are for drawing, not a law's values. How it counts "
       "(area_table, permit_checks stages 3, 4, 6, 9, 10; 住指発第115号 1(10), 神奈川県建築基準法取扱基準 p34-35・p57): not "
       "floor nor building area when イ the base's top is 300 or more above the floor, ロ d is under 500, ハ the windows "
       "are half or more of its 見付け面積 (its outline's vertical projection), and its ceiling is under the room's, it "
       "has a roof of its own and no cupboard under it; else all of it (within the walls' centre lines) is added to its "
       "storey's floor area and the building area. One undo step. Returns {id} and the bay window as bay_windows reads it.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"}, "opening": {"type": ["string", "integer"]},
               "at": {"type": "array"}, "z": {"type": "number"}, "shape": {"type": "string"}, "depth": {"type": "number"},
               "inset": {"type": "number"}, "thickness": {"type": "number"}, "base_thickness": {"type": "number"},
               "ceiling_above": {"type": "number"}, "roof": {"type": "string"}, "roof_rise": {"type": "number"},
               "roof_thickness": {"type": "number"}, "roof_overhang": {"type": "number"}, "under": {"type": "string"},
               "shelf": {}, "front": {}, "left": {}, "right": {}, "room_ceiling": {"type": ["number", "null"]},
               "name": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         json args = a;
         if (!a.contains("opening")) {
           if (!a.contains("at")) throw ApiError("Give 'host' and 'opening', or 'at' [x, y]");
           const gp_Pnt atPoint = planAt(a.at("at"), "at", "Give 'host' and 'opening', or 'at' [x, y] (or a point reference)");  // lane pointref
           const double x = atPoint.X(), y = atPoint.Y();
           double best = 1500.0;
           for (const doc::Object& o : m.document().objects()) {
             const auto kind = o.attributes.find("kind");
             if (kind == o.attributes.end() || kind->second != "wall" || (a.contains("host") && o.id != text(a, "host"))) continue;
             const auto list = doc::Modeler::openingsIn(m.document(), o.id);
             if (!list) continue;
             for (const auto& op : *list) {
               double d = std::hypot(op.center.X() - x, op.center.Y() - y);
               if (a.contains("z")) d += std::abs(op.bottom + op.height / 2 - a.at("z").get<double>()) * 0.01;
               if (std::abs(op.normal.Z()) < 1e-6 && d < best) {
                 best = d;
                 args["host"] = o.id;
                 args["opening"] = op.id;
               }
             }
           }
           if (!args.contains("opening")) throw ApiError("No opening within 1500 of 'at'");
         }
         if (!args.contains("host")) throw ApiError("Give 'host'");
         args.erase("at");
         args.erase("z");
         const doc::BayWindowSpec spec = must(doc::bayWindowSpecFromJson(args.dump()));
         const std::string id = must(doc::makeBayWindow(m, spec));
         json made{{"id", id}};
         const json all = json::parse(doc::bayWindowsJson(m.document()));  // kept: a loop over a part of what is gone reads freed memory
         for (const json& b : all.at("bay_windows"))
           if (b.value("id", std::string()) == id) made["bay_window"] = b;
         return made;
       }},
      {"change_bay_window",  // docs/lanes/baywindow.md
       "docs/lanes/baywindow.md: a bay window (make_bay_window) made again with other values: 'id', and any of "
       "make_bay_window's values (the others kept; 'room_ceiling' null: back to the room's own). After its opening or "
       "wall changed, 'id' alone builds it again on the opening as it is now. It stays the same object (its name and id). One "
       "undo step.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         const doc::Object* o = m.document().find(text(a, "id"));
         if (!o) throw ApiError("Object not found");
         const auto info = doc::bayWindowOf(m.document(), *o);
         if (!info) throw ApiError("It is not a bay window made by make_bay_window");
         json args = a;
         args.erase("id");
         const doc::BayWindowSpec spec = must(doc::bayWindowSpecFromJson(args.dump(), info->spec));
         const std::string id = must(doc::changeBayWindow(m, text(a, "id"), spec));
         json made{{"id", id}};
         const json all = json::parse(doc::bayWindowsJson(m.document()));  // kept: a loop over a part of what is gone reads freed memory
         for (const json& b : all.at("bay_windows"))
           if (b.value("id", std::string()) == id) made["bay_window"] = b;
         return made;
       }},
      {"bay_windows",  // docs/lanes/baywindow.md
       "docs/lanes/baywindow.md: the bay windows (出窓, make_bay_window) as they are: 'bay_windows' [{id, name, host, "
       "opening, shape, depth, inset, thickness, base_thickness, ceiling_above, roof, roof_rise, roof_thickness, "
       "roof_overhang, under, shelf, outer_width, opening_width, floor_level, sill_z, ceiling_z, bottom_z, top_z, "
       "windows [{face, width, height, sill, projected_width, product, drawn_by_opening}], judgement {h, d, face_m2, "
       "window_m2, window_ratio, height_ok, depth_ok, window_ok, ceiling_ok (null: the room's ceiling is not known), "
       "bay_ceiling, room_ceiling, roof_ok, under_ok, counted, shelf_m2, state, text, note}, floor_area {counted_m2, "
       "level, state}, building_area {counted_m2}, envelope {side_windows_m2, walls_m2, base_m2, roof_m2, "
       "in_envelope_table}, look_at [text], problems [text]}] and a text. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::bayWindowsJson(m.document())); }},
      {"release_walls_from_roof",
       "Walls fitted to a roof get flat tops again at the height they had before. 'walls': ids, or 'roof' for "
       "every wall fitted to it. One undo step.",
       SCHEMA({"type": "object", "properties": {"roof": {"type": "string"}, "walls": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         const std::vector<doc::ObjectId> walls = a.contains("walls") ? ids(a, "walls") : m.wallsFittedToRoof(text(a, "roof"));
         if (walls.empty()) throw ApiError("No walls are fitted to this roof");
         must(m.releaseWallsFromRoof(walls));
         return json{{"walls", walls}};
       }},
      {"create_room",
       "A room: a marker (its name as a text note, attribute kind=room) at plan point 'at' ([x, y] or \"X1/Y1\") "
       "on the floor at 'base' (mm, default 0). The room is the region the walls made by create_wall enclose "
       "there (walls a plan cut 1100 above the floor meets). Refused when the place is not enclosed (the error "
       "names it; nothing is closed for you: see room_at for the loose wall ends) or already has a room. "
       "Areas are read from the walls whenever asked (list_rooms): they follow moved walls. One undo step.",
       SCHEMA({"type": "object", "properties": {"at": {}, "base": {"type": "number"}, "name": {"type": "string"}},
               "required": ["at", "name"]}),
       [](doc::Modeler& m, const json& a) {
         const GridLookup grid(m.document());
         return idResult(must(m.createRoom(grid.point(arg(a, "at"), numberOr(a, "base", 0.0)), text(a, "name"))));
       }},
      {"divide_room",
       "Lane refbuild2: parts a room where no wall stands (LD and K, a room and its alcove) by a line on the floor at 'base' "
       "(mm, default 0): 'points' ([x, y] or \"X1/Y1\", 2 or more) from wall to wall or to another such line; ends within a "
       "wall's thickness reach it. 'name' puts a room in the part left without a marker ('at': a point in it, needed when "
       "both parts have none). Refused when the line parts nothing. Each part is a room of its own for areas, finishes and "
       "schedules; for daylight, ventilation, smoke and the interior finish limits the parts are ONE room (no wall between: "
       "list_rooms one_space_with), and not evaluated while a part has no room (without_room: a point in each: create_room). "
       "Delete the line's object to join them again. One undo step.",
       SCHEMA({"type": "object", "properties": {"points": {"type": "array"}, "base": {"type": "number"}, "name": {"type": "string"},
               "at": {}}, "required": ["points"]}),
       [](doc::Modeler& m, const json& a) {
         const GridLookup grid(m.document());
         const double base = numberOr(a, "base", 0.0);
         if (!a.at("points").is_array()) throw ApiError("'points' must be an array of points");
         std::vector<gp_Pnt> line;
         for (const json& p : a.at("points")) line.push_back(grid.point(p, base));
         std::optional<gp_Pnt> at;
         if (a.contains("at")) at = grid.point(a.at("at"), base);
         const auto made = must(m.divideRoom(line, a.value("name", std::string()), at));
         json out{{"id", made.line}};
         if (!made.room.empty()) out["room"] = made.room;
         json open = json::array();
         for (const gp_Pnt& p : made.unnamed) open.push_back({p.X(), p.Y()});
         out["without_room"] = open;
         return out;
       }},
      // Lane layout1 (docs/lanes/layout1.md): a storey from its rooms' outlines.
      {"layout_storey",
       "Lane layout1: one storey's walls, openings and rooms from its rooms' outlines, in ONE undo step (as a person's "
       "edits: every piece goes through create_wall / place_openings / create_room / set_room_finish / set_room_daylight / "
       "set_room_ventilation and is refused and taken back whole when any is). The storey: 'level' (name or id, get_levels) "
       "or 'base' (mm); the walls go up to the next level, or 'height'. 'rooms': [{name, rect: [x0, y0, x1, y1] (mm or grid "
       "line names) | rect: {x: [X1, X5], y: [Y1, Y4]} | rects: [rect, ...] touching, one room of them all (an L) | points: right-angled outline, use (用途), finish {floor, wall, "
       "ceiling, ceiling_height, ... as set_room_finish}, daylight {kind, ventilation, ... as set_room_daylight}, ventilation "
       "{... as set_room_ventilation}, at (the room's point, default its middle), room: false (a space walled round but no "
       "room: a stairwell), openings: [{side: south|north|east|west (an outer wall), to: <room name> (the wall to that room), "
       "kind window|door (default window outside, door inside), at (x on a south / north side, y on east / west, mm or a grid line's name; default "
       "the middle of the longest stretch) or offset (from the stretch's west / south end), width, height, sill (from the "
       "floor), fitting (as set_opening_fittings) or sash (as place_openings: a catalog product), no_fitting (an open doorway: no "
       "door or window put in it, by this alone), name}]}]. A point: [x, y], [\"X1\", \"Y1\"] or \"X1/Y1\". "
       "Rooms side by side, never overlapping. Walls: an outer wall round each outline (outside on the outer side), ONE "
       "inner wall on each line two rooms share (never two on one line), none inside a room; 'walls': [{points, type}] adds "
       "walls of your own (a stub, a counter's end); 'split_at': points where a straight wall is two walls end to end (where "
       "the part under a lower roof starts, to fit it to that roof alone). Wall types: 'exterior_type' / 'interior_type' / 'core', else the most "
       "used ones of the project's walls, else exterior_siding / interior_board, core 105. On a storey with walls already: "
       "the plan's walls that stand there are kept (kept_walls), only the missing ones drawn; a room already there is kept "
       "(its finish set if given; its name made the plan's: renamed_from); walls of the storey not in the plan (not_in_plan, perhaps drawn by hand) are never "
       "removed unasked: apply is refused until 'others': keep | remove (or 'remove': ids). 'preview': true changes nothing "
       "and answers the plan (walls, kept_walls, not_in_plan, question, openings, rooms with area_m2). The answer: walls "
       "(exterior, points, type, ids: one per side in order), openings (room, side, to, at, host, number), rooms (name, "
       "id, at), issues (rooms not closed, members in openings).",
       SCHEMA({"type": "object", "properties": {
         "level": {"type": "string"}, "base": {"type": "number"}, "height": {"type": "number"},
         "rooms": {"type": "array", "items": {"type": "object", "properties": {
           "name": {"type": "string"}, "rect": {}, "rects": {"type": "array"}, "points": {"type": "array"}, "use": {"type": "string"},
           "finish": {"type": "object"}, "daylight": {"type": "object"}, "ventilation": {"type": "object"}, "at": {},
           "room": {"type": "boolean"},
           "openings": {"type": "array", "items": {"type": "object", "properties": {
             "side": {"enum": ["south", "north", "east", "west"]}, "to": {"type": "string"}, "kind": {"enum": ["window", "door"]},
             "at": {"type": ["number", "string"]}, "offset": {"type": "number"}, "width": {"type": "number"}, "height": {"type": "number"},
             "sill": {"type": "number"}, "fitting": {"type": "object"}, "sash": {"type": "object"}, "no_fitting": {"type": "boolean"},
             "name": {"type": "string"}}}}}}},
         "walls": {"type": "array", "items": {"type": "object"}}, "split_at": {"type": "array"},
         "exterior_type": {"type": "string"}, "interior_type": {"type": "string"}, "core": {"type": "number"},
         "others": {"enum": ["keep", "remove"]}, "remove": {"type": "array", "items": {"type": "string"}},
         "preview": {"type": "boolean"}}, "required": ["rooms"]}),
       [](doc::Modeler& m, const json& a) { return layoutStorey(m, a); }},
      {"room_at",
       "The region plan point 'at' is in on the floor at 'base' (default 0), without making a room: closed, "
       "areas (m2: area_centre within wall lines 壁芯, area_inner within wall faces 内法 or null when the faces "
       "give no simple outline - not evaluated, never a guess), walls, and when not closed the nearest "
       "loose_ends of walls.",
       SCHEMA({"type": "object", "properties": {"at": {}, "base": {"type": "number"}}, "required": ["at"]}),
       [](doc::Modeler& m, const json& a) {
         const GridLookup grid(m.document());
         return roomJson(m.roomAt(grid.point(arg(a, "at"), numberOr(a, "base", 0.0))));
       }},
      {"set_opening_mark",
       "Give openings of 'host' a mark of your own ('mark', e.g. \"AW-1\") and / or a product number ('product'): "
       "used by opening_schedule and the plan tags instead of the worked-out mark, and kept when openings are "
       "added, resized or removed. 'openings': ids or indices (all when omitted). A 'mark' without 'product' leaves the product "
       "numbers as they are (\"\" takes them away), a 'product' without 'mark' the mark; both empty: back to the worked-out mark. "
       "One undo step.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "openings": {"type": "array", "items": {"type": ["string", "integer"]}}, "mark": {"type": "string"},
               "product": {"type": "string"}}, "required": ["host"]}),
       [](doc::Modeler& m, const json& a) {
         const std::vector<std::size_t> which = openingNumbers(m, a);
         const std::string host = text(a, "host"), mark = textOr(a, "mark", "");
         if (a.contains("product") || mark.empty()) {
           std::optional<std::string> given = mark;
           if (!a.contains("mark") && a.contains("product")) given.reset();  // lane fuzz2: a product alone leaves the mark as it is
           must(m.setOpeningMarks(host, which, given, textOr(a, "product", "")));
           return json::object();
         }
         // Lane drawreview5: a mark alone leaves each opening its product number (例題J WT1: the catalog's was lost).
         std::map<std::string, std::vector<std::size_t>> byProduct;
         std::map<std::size_t, std::string> kept;
         for (const doc::OpeningRow& r : doc::openingSchedule(m.document()).rows)
           if (r.host == host) kept[r.index] = r.product;
         if (which.empty())
           for (const auto& o : must(m.openings(host))) byProduct[kept[o.index]].push_back(o.index);
         else
           for (const std::size_t i : which) byProduct[kept[i]].push_back(i);
         if (byProduct.size() < 2) {
           must(m.setOpeningMarks(host, which, mark, byProduct.empty() ? std::string() : byProduct.begin()->first));
           return json::object();
         }
         auto& history = m.history();
         const int openBefore = history.groupDepth();
         history.beginGroup("Set Opening Mark");
         try {
           for (const auto& [product, openings] : byProduct) must(m.setOpeningMarks(host, openings, mark, product));
           history.endGroup();
         } catch (...) {
           history.abortTo(openBefore);
           throw;
         }
         return json::object();
       }},
      {"set_joinery_spec",
       "Lane refcompare5: what the person ordering the 建具 needs beyond size, product and glass, for all openings of 'marks' "
       "(as in opening_schedule, e.g. [\"AW1\", \"WD2\"]) and / or 'openings' (ids from list_openings; 'host': the wall, needed "
       "when a copied wall has the same id): 'material' 材質, 'finish' 仕上げ・色, 'hardware' 金物 (錠・取っ手・丁番 …, one line), "
       "'screen' 網戸 (\"yes\" / \"no\"), 'note' 備考; lane fitout1: 'handle_height' 引手・取っ手の高さ (mm from the floor), "
       "'clear_width' 有効幅 (mm; as measured or from the maker, never worked out here; not given: not shown), 'lock' 錠の種類. Only the keys given change; \"\" takes one away (未入力 again). Never "
       "filled in from the product. Kept on the openings (copied and removed with them), drawn on the construction set's "
       "建具の姿図 and 建具表. Read back: list_openings and opening_schedule ('joinery'). One undo step.",
       SCHEMA({"type": "object", "properties": {"marks": {"type": "array", "items": {"type": "string"}},
               "openings": {"type": "array", "items": {"type": "string"}}, "host": {"type": "string"},
               "material": {"type": "string"}, "finish": {"type": "string"}, "hardware": {"type": "string"},
               "screen": {"enum": ["yes", "no", ""]}, "note": {"type": "string"}, "lock": {"type": "string"},
               "handle_height": {"type": ["number", "string"]}, "clear_width": {"type": ["number", "string"]}}}),
       [](doc::Modeler& m, const json& a) {
         const doc::OpeningSchedule schedule = doc::openingSchedule(m.document());
         std::vector<std::pair<ObjectId, std::size_t>> which;
         const std::string host = textOr(a, "host", "");
         const auto add = [&](const doc::OpeningRow& r) {
           if (std::find(which.begin(), which.end(), std::pair{r.host, r.index}) == which.end()) which.push_back({r.host, r.index});
         };
         for (const char* key : {"marks", "openings"}) {
           if (!a.contains(key)) continue;
           const bool marks = std::string(key) == "marks";
           for (const json& given : a.at(key)) {
             if (!given.is_string()) throw ApiError(std::string("'") + key + "' is a list of texts");
             const std::string name = given.get<std::string>();
             std::set<ObjectId> hosts;
             for (const doc::OpeningRow& r : schedule.rows)
               if ((marks ? r.mark : r.openingId) == name && (host.empty() || r.host == host)) add(r), hosts.insert(r.host);
             if (hosts.empty()) throw ApiError((marks ? "建具表に無い符号です: " : "壁の開口に無い id です: ") + name);
             if (!marks && hosts.size() > 1) throw ApiError("同じ id の開口が " + std::to_string(hosts.size()) + " 枚の壁にあります（写した壁）。host で壁を指定します: " + name);
           }
         }
         doc::JoineryChange change;
         for (const auto& [key, to] : {std::pair{"material", &change.material}, std::pair{"finish", &change.finish}, std::pair{"hardware", &change.hardware},
                                       std::pair{"screen", &change.screen}, std::pair{"note", &change.note}, std::pair{"handle_height", &change.handleHeight},
                                       std::pair{"clear_width", &change.clearWidth}, std::pair{"lock", &change.lock}})
           if (a.contains(key)) *to = a.at(key).is_number() ? std::to_string(std::llround(a.at(key).get<double>())) : text(a, key);
         must(m.setJoinerySpec(which, change));
         return json{{"openings", which.size()}};
       }},
      {"fix_opening_marks",
       "Lane persona3a (K-08): keep the openings' marks as they are now (drawings already given out): every opening "
       "without a mark of its own gets its worked-out mark, kept as 'fixed'. Afterwards an opening added that is the same "
       "as a fixed mark's (kind, inner / outer, size, fitting, fire) takes that mark, other new ones are numbered after "
       "the fixed ones (nothing already drawn moves). 'release': true takes the fixed marks away again (marks given by "
       "hand with set_opening_mark stay). Returns the number of openings changed. One undo step.",
       SCHEMA({"type": "object", "properties": {"release": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         return json{{"changed", must(m.fixOpeningMarks(a.value("release", false)))}};
       }},
      {"set_opening_daylight",
       "docs/203: what you worked out for openings of 'host' ('openings': ids or indices, all when omitted): 'factor' "
       "the daylight factor (採光補正係数, 令 20 条, 0 to 3) with 'basis' (one line: how it was worked out), and / or "
       "'ventilation_m2' the area that opens for ventilation (法 28 条 2 項), and / or 'glass_m2' the area of the glass, counted "
       "for daylight instead of the whole opening (a door with panels). Keys not given stay; a value below 0 "
       "takes it away. Used by "
       "room_opening_inputs and the permit workflow's stage 4. One undo step. Lane calls1: 'items': [{host, openings, factor, "
       "basis, ventilation_m2, glass_m2}] sets many walls' openings in ONE call and ONE undo step (all or none; a refused one named by "
       "its number).",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "openings": {"type": "array", "items": {"type": ["string", "integer"]}}, "factor": {"type": "number"},
               "basis": {"type": "string"}, "ventilation_m2": {"type": "number"}, "glass_m2": {"type": "number"},
               "items": {"type": "array", "items": {"type": "object"}}}}),
       [](doc::Modeler& m, const json& a) { return setOpeningDaylights(m, a); }},
      {"set_energy_route",
       "docs/210: the route the energy documents follow ('route': spec 仕様基準 / performance 性能基準 / other / \"\"), "
       "the 'region' (1-8, 0: not given) and 'source'; one not given stays as it is. Kept on the site outline (needs the site boundary). One undo step.",
       SCHEMA({"type": "object", "properties": {"route": {"enum": ["spec", "performance", "other", ""]}, "region": {"type": "integer"},
               "source": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         kept::setEnergyRoute(m, a);
         return json::object();
       }},
      {"set_insulation",
       "docs/210: the insulation of walls, slabs, roofs and (docs/lanes/energy3.md) foundation stems (基礎壁) 'ids': "
       "'material' (\"\" takes it away), 'thickness_mm', "
       "'conductivity' (λ, W/(m·K)) and / or 'resistance' (R, m²·K/W), 'placement' (fill 充填 / outside 外張り / inside), "
       "'source' (catalogue, specification). Ceilings: 'position' ceiling (天井断熱, a layer on the board) or beam_top (桁上断熱, "
       "on the 桁: 外張断熱, placement outside). One undo step. Not compared with any standard. Lane energyext: 'exposure' for "
       "floors (slabs) and foundation stems: outside_air (外気に接する部分: a floor over outside air, 跳ね出し・ピロティ上; a stem "
       "with outside air on its other side) or other (その他の部分), \"\" not given, as 告示第266号 1(2)ロ(イ) tells the parts "
       "apart; kept with or without insulation. Given without 'material', only what is given changes (e.g. thickness_mm alone; the rest of the insulation stays). "
       "The 断熱仕様表, the 仕様基準 checklist and the 設計内容説明書 compare each part with its own value. 'warning' (lane "
       "energyfix): 充填 thicker than the layer it goes in (垂木, 柱 ...), kept as given.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "material": {"type": "string"},
               "thickness_mm": {"type": "number"}, "conductivity": {"type": "number"}, "resistance": {"type": "number"},
               "placement": {"enum": ["fill", "outside", "inside", ""]}, "source": {"type": "string"},
               "position": {"enum": ["ceiling", "beam_top", ""]}, "exposure": {"enum": ["outside_air", "other", ""]}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {  // docs/lanes/rooflayers.md (A3-4): 'position' for ceilings
         kept::setInsulation(m, a);
         json result = json::object();  // lane energyfix
         if (const std::string over = doc::insulationDepthWarning(m.document(), ids(a, "ids")); !over.empty()) result["warning"] = over;
         return result;
       }},
      {"set_opening_performance",
       "docs/210: the performance of openings of 'host' ('openings': ids or indices, all when omitted): 'u_value' heat "
       "transmittance (W/(m²·K); below 0 takes it away), 'glass', 'source', 'solar_gain' 日射熱取得率 η (0-1, docs/227; "
       "omitted: not given). One undo step. Not compared with any standard. docs/396: 'glass_solar_gain' ガラスの日射熱取得率 "
       "(0-1, JIS R 3106) and 'shading' 付属部材 (shoji 紙障子 / blind 外付けブラインド / other), the other ways of the "
       "仕様基準's solar shading (告示第266号 1(3)ロ).",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "openings": {"type": "array", "items": {"type": ["string", "integer"]}}, "u_value": {"type": "number"},
               "glass": {"type": "string"}, "source": {"type": "string"}, "solar_gain": {"type": "number"},
               "glass_solar_gain": {"type": "number"}, "shading": {"type": "string"}},
               "required": ["host", "u_value"]}),
       [](doc::Modeler& m, const json& a) {
         if (number(a, "u_value") < 0 && (a.contains("solar_gain") || a.contains("glass_solar_gain") || !textOr(a, "shading", "").empty()))  // lane mcpaudit2
           throw ApiError("u_value を 0 未満にすると、その開口の性能をまとめて外します（solar_gain・glass_solar_gain・shading も残りません）。"
                          "η・付属部材を入れる時は u_value と source も渡します。外す時は u_value だけにします");
         const std::vector<std::size_t> which = openingNumbers(m, a);
         must(m.setOpeningPerformance(text(a, "host"), which, number(a, "u_value"), textOr(a, "glass", ""), textOr(a, "source", ""),
                                      numberOr(a, "solar_gain", -1.0), numberOr(a, "glass_solar_gain", -1.0),
                                      textOr(a, "shading", "")));
         return json::object();
       }},
      {"set_opening_fire_equipment",
       "docs/335: openings of 'host' ('openings': ids or indices, all when omitted) that are 防火設備: 'spec' as written "
       "(\"アルミサッシ＋複層ガラス A12（網入厚6.8含）\"; empty takes it away), 'certification' (認定番号 or the 告示 it follows) "
       "and 'source' (required with a spec). Drawn on plans as 防 by the opening, listed in the legend, and shown in the "
       "延焼 check of openings. A record: whether it is needed, or the product certified, is not judged. One undo step.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "openings": {"type": "array", "items": {"type": ["string", "integer"]}}, "spec": {"type": "string"},
               "certification": {"type": "string"}, "source": {"type": "string"}},
               "required": ["host", "spec"]}),
       [](doc::Modeler& m, const json& a) {
         const std::vector<std::size_t> which = openingNumbers(m, a);
         must(m.setOpeningFireEquipment(text(a, "host"), which, text(a, "spec"), textOr(a, "certification", ""), textOr(a, "source", "")));
         return json::object();
       }},
      {"set_site_zone",
       "docs/205: the group of use zones the site is in, for the daylight factor (令 20 条 2 項): 'zone' residential "
       "(第一種・第二種低層住居専用, 第一種・第二種中高層住居専用, 第一種・第二種住居, 準住居, 田園住居), industrial "
       "(準工業, 工業, 工業専用) or commercial (近隣商業, 商業, 用途地域の指定のない区域); \"\" takes it away. 'source': "
       "the document it was read from (required with a zone). Needs the site boundary. One undo step.",
       SCHEMA({"type": "object", "properties": {"zone": {"enum": ["residential", "industrial", "commercial", ""]},
               "source": {"type": "string"}}, "required": ["zone"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.setSiteZone(text(a, "zone"), textOr(a, "source", "")));
         return json::object();
       }},
      {"set_fire_compartment_boundary",
       "Register selected wall or slab ids as the design boundary of a fire compartment. Use a common 'mark' "
       "for its parts and record the adopted provision and project evidence in 'source'. Use 'clear': true to remove the boundary record. "
       "The required equipment category must be checked in the design documents.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
         "mark": {"type": "string"}, "kind": {"enum": ["area", "shaft", "mixed_use", "other"]},
         "requirement": {"enum": ["unknown", "fire", "specific", "no_openings"]}, "source": {"type": "string"},
         "clear": {"type": "boolean"}}, "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         doc::FireCompartmentBoundary boundary;
         if (!a.value("clear", false)) boundary = {text(a, "mark"), text(a, "kind"), text(a, "requirement"), text(a, "source")};
         must(m.setFireCompartmentBoundary(ids(a, "ids"), boundary));
         return json::object();
       }},
      {"set_fire_compartment_equipment",
       "Record the installed or specified equipment for a wall opening using the stable opening_id from "
       "fire_compartment_review. Add its recognition number or prescribed specification and source in 'reference'. "
       "An empty kind with no reference clears the record.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"}, "opening_id": {"type": "string"},
                   "kind": {"enum": ["", "fire", "specific"]}, "reference": {"type": "string"}},
               "required": ["host", "opening_id", "kind"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.setFireCompartmentEquipment(text(a, "host"), text(a, "opening_id"),
                                            {text(a, "kind"), textOr(a, "reference", "")}));
         return json::object();
       }},
      {"fire_compartment_review",
       "Read registered fire-compartment walls and slabs, wall openings and closed holes in slab top faces. "
       "Statuses compare records and indicate what to review. One row per boundary or opening.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         using Part = doc::FireCompartmentRow::Part;
         auto rows = json::array();
         for (const auto& r : doc::fireCompartmentReview(m.document())) {
           const auto& b = r.boundary;
           rows.push_back({{"part", r.part == Part::Boundary ? "boundary" : r.part == Part::WallOpening ? "wall_opening" : "floor_opening"},
               {"host", r.host}, {"host_name", r.hostName}, {"level", r.level}, {"mark", b.mark}, {"kind", b.kind},
               {"requirement", b.requirement}, {"source", b.source}, {"opening_id", r.openingId}, {"opening_mark", r.openingMark},
               {"equipment", r.equipment.kind}, {"reference", r.equipment.reference}, {"status", r.status}, {"attention", r.attention}});
         }
         // docs/391: the site's region's building ordinance ("" with none), and the layer it came from.
         const doc::Region* region = doc::regionOf(m.document());
         return json{{"rows", rows}, {"law", doc::kFireCompartmentLaw}, {"ordinance", doc::fireCompartmentOrdinance(m.document())},
                     {"ordinance_from", region ? region->layerOf("building_ordinance") : std::string()}};
       }},
      {"set_fire_spread_conditions",
       "Register survey-confirmed ordinary neighbor boundary edges ({start,end}: [x, y] or [x, y, z], in world mm; each a whole edge of "
       "the site boundary) for the exterior fire spread study. "
       "Use parallel_road_confirmed only when the registered width is verified and the straight road center is parallel "
       "to the site/road boundary at half that width. Source required. Empty boundaries with false clears the record.",
       SCHEMA({"type": "object", "properties": {
         "boundaries": {"type": "array", "items": {"type": "object", "properties": {
           "start": {"type": "array"}, "end": {"type": "array"}}, "required": ["start", "end"]}},
         "parallel_road_confirmed": {"type": "boolean"}, "source": {"type": "string"}}, "required": ["boundaries"]}),
       [](doc::Modeler& m, const json& a) {
         const auto& document = m.document();
         const auto& site = document.settings().siteBoundary;
         if (!site) throw ApiError("Register the site boundary first");
         const auto geometry = must(document.siteBoundaryGeometry(site->outline));
         doc::FireSpreadConditions conditions;
         conditions.parallelRoad = a.value("parallel_road_confirmed", false);
         conditions.source = textOr(a, "source", "");
         for (const auto& edge : confirmedNeighborEdges(document, a)) {
           const auto match = geometry.matchEdge(edge[0], edge[1]);
           if (!match) throw ApiError("Each neighbor edge must match one entire site boundary edge");
           const auto start = std::find_if(geometry.vertices.begin(), geometry.vertices.end(), [&](const gp_Pnt& p) {
             return p.Distance((*match)[0]) <= tolerance::kLinear;
           });
           if (start == geometry.vertices.end()) throw ApiError("Could not locate the neighbor edge");
           conditions.neighbors.push_back(static_cast<std::size_t>(start - geometry.vertices.begin()));
         }
         must(m.setFireSpreadConditions(conditions));
         return json::object();
       }},
      // docs/lanes/smallfix4.md (A2-4): the 住宅用防災機器 exemption (a sprinkler's / automatic fire alarm system's
      // effective range) on rooms or stairs, and the read of the places with what was given.
      {"set_home_fire_alarm_exemption",
       "docs/lanes/smallfix4.md: mark rooms (their name marker ids, list_rooms) or stairs as in the effective range of "
       "equipment that the region's fire prevention ordinance lets stand in for 住宅用防災警報器 (横浜市 第35条の5, "
       "東京都 第55条の5の4第2項). equipment: sprinkler | auto_fire_alarm | alternative | special | other, or \"\" to take it "
       "away; source: the drawing or document it is read from (one line, optional). Stage 3's row tells the places "
       "exempted and stays 要確認 (the effective range is read from the equipment's drawings). One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
         "equipment": {"type": "string"}, "source": {"type": "string"}}, "required": ["ids", "equipment"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.setHomeFireAlarmExemption(ids(a, "ids"), textOr(a, "equipment", ""), textOr(a, "source", "")));
         return json::object();
       }},
      {"home_fire_alarms",
       "docs/lanes/smallfix4.md: the places stage 3 asks a 住宅用防災機器 for (bedrooms, stair tops, the region's own: "
       "台所 / 各居室), the smoke and heat detectors counted in each, its state and note, the exemption given "
       "(set_home_fire_alarm_exemption) and the equipment codes, the region's exemption rule in words, and the row. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const doc::HomeFireAlarms h = doc::homeFireAlarms(m.document());
         json places = json::array();
         for (const auto& p : h.places) {
           json row = {{"what", p.what}, {"basis", p.basis}, {"target", p.target}, {"smoke", p.smoke}, {"heat", p.heat},
                       {"state", p.state}, {"note", p.note}, {"exemption", p.exemption}};
           if (const doc::Object* o = m.document().find(p.target)) {
             const auto s = o->attributes.find(doc::kHomeAlarmExemptionSourceKey);
             row["exemption_source"] = s == o->attributes.end() ? std::string() : s->second;
           }
           places.push_back(row);
         }
         json codes = json::array();
         for (const auto& c : doc::homeFireAlarmExemptionCodes())
           codes.push_back({{"code", c.first}, {"label", doc::homeFireAlarmExemptionLabel(m.document(), c.first)}});
         const doc::PermitCheck row = doc::homeFireAlarmCheck(m.document());
         return json{{"places", places}, {"smoke", h.smoke}, {"heat", h.heat}, {"notes", h.notes},
                     {"exemption_codes", codes}, {"exemption_rule", doc::homeFireAlarmExemptionRule(m.document())},
                     {"row", {{"item", row.item}, {"state", row.state}, {"details", row.details}}}};
       }},
      {"fire_spread_review",
       "Read the model's configured exterior fire spread study and opening review. Distances are horizontal millimetres "
       "from an opening edge to a studied line. Equipment review is a candidate under the recorded conditions.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto study = doc::fireSpreadStudy(m.document(), false);
         auto bases = json::array(), openings = json::array();
         for (const auto& b : study.bases)
           bases.push_back({{"kind", b.road ? "road_center" : "neighbor"}, {"start", toJson(b.visibleLine[0])},
                            {"end", toJson(b.visibleLine[1])}});
         for (const auto& r : study.openings)
           openings.push_back({{"host", r.row.host}, {"opening_id", r.row.openingId}, {"mark", r.row.mark},
               {"level", r.row.level}, {"product", r.row.product}, {"status", doc::fireSpreadStatus(r.status)},
               {"distance_mm", r.distance ? json(*r.distance) : json(nullptr)}, {"basis", r.basis}, {"note", r.note}});
         return json{{"configured", study.configured}, {"basis_changed", study.changed}, {"issue", study.issue},
                     {"source", study.conditions.source}, {"bases", bases}, {"openings", openings},
                     {"law", doc::kFireSpreadLaw}, {"handling", doc::fireSpreadHandling(m.document())}};
       }},
      {"set_site_height_conditions",
       "Set the confirmed zoning district, height district and supporting source on the selected site boundary. "
       "Use site_height_conditions for the accepted codes. Empty choices clear their fields; both empty clear the record. "
       "This does not assess building height.",
       SCHEMA({"type": "object", "properties": {"zone": {"type": "string"}, "district": {"type": "string"},
               "source": {"type": "string"}}, "required": ["zone", "district"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.setSiteHeightConditions(text(a, "zone"), text(a, "district"), textOr(a, "source", "")));
         return json::object();
       }},
      {"site_height_conditions",
       "Read the saved site height conditions and the available zoning and height district codes.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto conditions = doc::siteHeightConditions(m.document());
         return json{{"zone", conditions.zone}, {"district", conditions.district}, {"source", conditions.source},
                     {"zones", doc::heightZoneChoices()}, {"districts", doc::heightDistrictChoices()}};
       }},
      {"wall_setback",  // lane sitedraw (docs/lanes/sitedraw.md): 法54条
       "Read only: the 外壁の後退距離 (建築基準法 第54条・令第135条の22) of the model: 'state' (対象外 / 未評価 / 未入力 / "
       "参考値内 / 要確認 / 規定外), 'limit_mm' from the project outline item wall_setback (set_project_outline: \"1.0\", "
       "\"1.5\" or \"none\"; the city plan's value, never guessed) in a 第一種・第二種低層住居専用地域 / 田園住居地域 "
       "(set_site_height_conditions zone), 'closest' (the walls' and columns' nearest face to a boundary line, a 2項 road "
       "under 4 m by its setback line), 'under' (parts nearer than the limit: walls, columns, bay windows, balconies, porch "
       "posts and wing walls), 'under_length_mm' (令135条の22 第一号: the walls' centre lines nearer than the limit), "
       "'limit_line' (the line drawn on the site plan) and 'summary' / 'lines'. Stage 10 has the same row.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::wallSetbackJson(m.document())); }},
      {"site_info",  // docs/lanes/mcp-thick.md: the read-back of the site's set_* commands
       "Read only (docs/lanes/mcp-thick.md): what the site's commands keep, each under its command's name and with the "
       "keys it takes: 'boundary' (set_site_boundary: outline, source; area_m2, vertices), 'roads' (set_site_road: start, "
       "end, kind, source, width_m, frontage_m; 'first' the 前面道路), 'north' (set_site_north: angle, source, checked_on), "
       "'zone' (set_site_zone: zone, source), 'height_conditions' (set_site_height_conditions), 'energy_route' "
       "(set_energy_route: route, region, source), 'ground' (set_site_ground: outline, datum, source, samples, building, "
       "datum_z, zones as set_ground_zones), 'drainage' (set_site_drainage, as given), 'fences' (set_site_fences, as "
       "given; the comparison in permit_checks stage 1), 'exterior' (set_exterior_works, as given), 'passage' (set_site_passage, as given), 'markers' (the boundary's points and sides with their 境界標, as set_site_markers answers), 'fire_spread_conditions' "
       "(set_fire_spread_conditions, as fire_spread_conditions) and 'vicinity_map' (set_vicinity_map). null: not given.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return siteInfoJson(m.document()); }},
      {"fire_spread_conditions",  // docs/lanes/mcp-thick.md
       "Read only (docs/lanes/mcp-thick.md): the base lines of the exterior fire spread study as set_fire_spread_conditions "
       "keeps them: 'boundaries' [{start, end}] (the neighbour boundary edges), 'parallel_road_confirmed', 'source'; "
       "'configured' (false: none given), 'basis_changed' (the site or roads changed since: choose again) and 'issue'. "
       "fire_spread_review gives the lines with the openings measured from them.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return fireSpreadConditionsJson(m.document()); }},
      {"yokohama_height_district_at",
       "Calculate the site's saved height district's standard limits at site XY points (mm): any region's district "
       "(docs/lanes/region-layers.md: 世田谷区's slants bend at 8 m). "
       "Uses the saved district and the supplied common ground Z. For a district with a north slant, supply confirmed ordinary neighbor "
       "edges as {start,end} and use the site's saved true north. 'slant' gives the slant's pieces (from_mm, base_mm, slope); "
       "'north_road' how a road north is measured: opposite_side (the road's far side, 世田谷区) or "
       "half_width_single_north_road (横浜市: set single_north_road_confirmed only when the saved "
       "road is a single qualifying parallel strip with confirmed width and no other adjoining open space). "
       "height_cap_mm null: no absolute height. "
       "Sites spanning districts, ground difference relief and exceptions require separate review. Read only.",
       SCHEMA({"type": "object", "properties": {
                   "boundaries": {"type": "array", "items": {"type": "object", "properties": {
                       "start": {"type": "array"}, "end": {"type": "array"}}, "required": ["start", "end"]}},
                   "points": {"type": "array", "items": {"type": "array"}},
                   "ground_z_mm": {"type": "number"}, "single_north_road_confirmed": {"type": "boolean"}},
               "required": ["boundaries", "points", "ground_z_mm"]}),
       [](doc::Modeler& m, const json& a) {
         const auto& document = m.document();
         const auto district = doc::siteHeightConditions(document).district;
         const auto positions = points(a, "points");
         const double groundZ = number(a, "ground_z_mm");
         const auto samples = must(doc::heightDistrictAt(
             document, confirmedNeighborEdges(document, a), positions, groundZ, a.value("single_north_road_confirmed", false)));
         const auto rule = doc::siteHeightDistrictRule(document);  // docs/lanes/region2.md: the slant as relieved
         auto rows = json::array();
         for (std::size_t i = 0; i < samples.size(); ++i) {
           const auto& sample = samples[i];
           rows.push_back({{"point", toJson(positions[i])}, {"status", sample.status},
                           {"slant_limit_z_mm", sample.slantLimitZMm ? json(*sample.slantLimitZMm) : json(nullptr)},
                           {"limit_z_mm", sample.limitZMm ? json(*sample.limitZMm) : json(nullptr)}});
         }
         auto slant = json::array();
         for (const auto& p : rule->slant) slant.push_back({{"from_mm", p.fromMm}, {"base_mm", p.baseMm}, {"slope", p.slope}});
         const bool cap = rule->heightCapMm > 0;
         return json{{"district", district}, {"name", rule->name}, {"region", rule->regionName},
                     {"height_cap_mm", cap ? json(rule->heightCapMm) : json(nullptr)},
                     {"height_cap_z_mm", cap ? json(groundZ + rule->heightCapMm) : json(nullptr)},
                     {"north_rise_mm", rule->northRiseMm ? json(*rule->northRiseMm) : json(nullptr)},
                     {"north_slope", rule->slant.size() == 1 ? json(rule->slant.front().slope) : json(nullptr)},
                     {"slant", std::move(slant)},
                     {"north_road", rule->roadOppositeSide ? "opposite_side" : "half_width_single_north_road"},
                     {"samples", std::move(rows)}, {"source", rule->source.url},
                     {"checked_on", rule->source.checkedOn}, {"legal_status", "未評価"}};
       }},
      {"neighbor_height_at",
       "Evaluate a neighbor-slant study at XY points in the saved site (Z of each point is ignored). "
       "Supply explicitly confirmed straight outline edges as {start, end} world points in mm. "
       "Returns the closest finite edge and its closest point, horizontal distance and limit Z. "
       "For a point outside the site the result has null height. A registered road edge cannot be selected. "
       "Ground Z, base height and slope are supplied study conditions. Does not decide applicability, "
       "setback or other relief. Read only.",
       SCHEMA({"type": "object", "properties": {
                   "boundaries": {"type": "array", "items": {"type": "object", "properties": {
                       "start": {"type": "array"}, "end": {"type": "array"}}, "required": ["start", "end"]}},
                   "points": {"type": "array", "items": {"type": "array"}}, "ground_z_mm": {"type": "number"},
                   "base_height_mm": {"type": "number"}, "slope": {"type": "number"}},
               "required": ["boundaries", "points", "ground_z_mm", "base_height_mm", "slope"]}),
       [](doc::Modeler& m, const json& a) {
         const auto confirmedEdges = confirmedNeighborEdges(m.document(), a);
         const auto positions = points(a, "points");
         const auto samples = must(doc::neighborHeightAt(m.document(), confirmedEdges, positions,
                                                        number(a, "ground_z_mm"), number(a, "base_height_mm"), number(a, "slope")));
         auto rows = json::array();
         for (std::size_t i = 0; i < samples.size(); ++i) {
           const auto& sample = samples[i];
           json row{{"point", toJson(positions[i])}, {"in_site", sample.has_value()}, {"limit_z_mm", nullptr}};
           if (sample) {
             row["boundary"] = {{"start", toJson(sample->boundary[0])}, {"end", toJson(sample->boundary[1])}};
             row["closest_boundary_point"] = toJson(sample->closestBoundaryPoint);
             row["distance_mm"] = sample->distanceMm;
             row["limit_z_mm"] = sample->limitZMm;
           }
           rows.push_back(std::move(row));
         }
         return json{{"samples", std::move(rows)}, {"legal_status", "未評価"}};
       }},
      {"north_height_at",
       "Study Building Standards Act Art. 56(1)(iii) at XY points using the site's saved true north. "
       "Supply confirmed neighbor edges as {start,end} world points. The registered road width is used for "
       "an exit over the site's road edge. Heights are in mm, rise must be 5000 or 10000, slope is 1.25. "
       "Unconfirmed exits and boundary coincidences report a review status. Read only; no applicability or local district assessment.",
       SCHEMA({"type": "object", "properties": {
                   "boundaries": {"type": "array", "items": {"type": "object", "properties": {
                      "start": {"type": "array"}, "end": {"type": "array"}}, "required": ["start", "end"]}},
                   "points": {"type": "array", "items": {"type": "array"}}, "ground_z_mm": {"type": "number"},
                   "base_height_mm": {"type": "number", "enum": [5000,10000]}},
               "required": ["boundaries", "points", "ground_z_mm", "base_height_mm"]}),
       [](doc::Modeler& m, const json& a) {
         const auto positions = points(a, "points");
         const auto samples = must(doc::northHeightAt(m.document(), confirmedNeighborEdges(m.document(), a), positions,
                                                      number(a, "ground_z_mm"), number(a, "base_height_mm")));
         auto rows = json::array();
         for (std::size_t i = 0; i < samples.size(); ++i) {
           const auto& sample = samples[i];
           json row{{"point", toJson(positions[i])}, {"status", sample.status},
                    {"limit_z_mm", sample.limitZMm ? json(*sample.limitZMm) : json(nullptr)}};
           if (sample.exitPoint) row["exit_point"] = toJson(*sample.exitPoint);
           if (sample.exitBoundary) {
             row["exit_boundary"] = {{"start", toJson((*sample.exitBoundary)[0])}, {"end", toJson((*sample.exitBoundary)[1])}};
             row["road"] = sample.road;
           }
           if (sample.referencePoint) row["reference_point"] = toJson(*sample.referencePoint);
           if (sample.distanceMm) row["distance_mm"] = *sample.distanceMm;
           rows.push_back(std::move(row));
         }
         return json{{"samples", std::move(rows)}, {"legal_status", "未評価"}};
       }},
      {"compare_yokohama_height_district",
       "Compare selected B-reps with the standard height limits of the site's single saved height district (any region's). "
       "Use the same ground and confirmed boundaries as height_district_at. "
       "Returns the maximum vertical excess and which surface controls over confirmed regions. Read only.",
       SCHEMA({"type": "object", "properties": {
                   "boundaries": {"type": "array", "items": {"type": "object", "properties": {
                      "start": {"type": "array"}, "end": {"type": "array"}}, "required": ["start", "end"]}},
                   "ids": {"type": "array", "items": {"type": "string"}}, "ground_z_mm": {"type": "number"},
                   "single_north_road_confirmed": {"type": "boolean"}},
               "required": ["boundaries", "ids", "ground_z_mm"]}),
       [](doc::Modeler& m, const json& a) {
         const auto parts = must(doc::compareHeightDistrict(m.document(), confirmedNeighborEdges(m.document(), a),
             a.at("ids").get<std::vector<doc::ObjectId>>(), number(a, "ground_z_mm"),
             a.value("single_north_road_confirmed", false)));
         auto rows = json::array();
         for (const auto& part : parts)
           rows.push_back({{"id", part.id}, {"name", part.name}, {"state", part.state}, {"needs_review", part.needsReview},
                           {"excess_mm", part.excessMm ? json(*part.excessMm) : json(nullptr)},
                           {"controlling_surface", part.excessMm ? json(part.heightCap ? "height_cap" : "north_slant") : json(nullptr)}});
         return json{{"rows", std::move(rows)}, {"legal_status", "未評価"}};
       }},
      {"compare_north_height",
       "Compare selected world-space B-reps with the north height study. Uses saved true north and road, "
       "with confirmed neighbor edges as {start,end}. Measures the maximum vertical excess over confirmed regions. "
       "Unconfirmed regions touching the part require review. This geometric study does not establish legal compliance.",
       SCHEMA({"type": "object", "properties": {
                   "boundaries": {"type": "array", "items": {"type": "object", "properties": {
                      "start": {"type": "array"}, "end": {"type": "array"}}, "required": ["start", "end"]}},
                   "ids": {"type": "array", "items": {"type": "string"}}, "ground_z_mm": {"type": "number"},
                   "base_height_mm": {"type": "number", "enum": [5000,10000]}},
               "required": ["boundaries", "ids", "ground_z_mm", "base_height_mm"]}),
       [](doc::Modeler& m, const json& a) {
         const auto parts = must(doc::compareNorthHeight(m.document(), confirmedNeighborEdges(m.document(), a),
             a.at("ids").get<std::vector<doc::ObjectId>>(), number(a, "ground_z_mm"), number(a, "base_height_mm")));
         auto rows = json::array();
         for (const auto& part : parts)
           rows.push_back({{"id", part.id}, {"name", part.name}, {"state", part.state}, {"needs_review", part.needsReview},
                           {"excess_mm", part.excessMm ? json(*part.excessMm) : json(nullptr)}});
         return json{{"rows", std::move(rows)}, {"legal_status", "未評価"}};
       }},
      {"compare_neighbor_height",
       "Compare selected world-space B-reps with a neighbor-height study using confirmed site edges. "
       "The maximum signed excess is between lower_excess_mm (null if no lower bound was found) and upper_excess_mm. "
       "exact means the bounds agree to 0.01 mm. Results are geometric and do not establish legal compliance. Read only.",
       SCHEMA({"type": "object", "properties": {
                   "boundaries": {"type": "array", "items": {"type": "object", "properties": {
                      "start": {"type": "array"}, "end": {"type": "array"}}, "required": ["start", "end"]}},
                   "ids": {"type": "array", "items": {"type": "string"}}, "ground_z_mm": {"type": "number"},
                   "base_height_mm": {"type": "number"}, "slope": {"type": "number"}},
               "required": ["boundaries", "ids", "ground_z_mm", "base_height_mm", "slope"]}),
       [](doc::Modeler& m, const json& a) {
         const auto parts = must(doc::compareNeighborHeight(m.document(), confirmedNeighborEdges(m.document(), a),
             a.at("ids").get<std::vector<doc::ObjectId>>(), number(a, "ground_z_mm"), number(a, "base_height_mm"),
             number(a, "slope")));
         auto rows = json::array();
         for (const auto& part : parts)
           rows.push_back({{"id", part.id}, {"name", part.name}, {"state", part.state}, {"exact", part.exact},
                           {"lower_excess_mm", part.lowerExcessMm ? json(*part.lowerExcessMm) : json(nullptr)},
                           {"upper_excess_mm", part.upperExcessMm}});
         return json{{"rows", std::move(rows)}, {"legal_status", "未評価"}};
       }},
      {"road_height_datum",
       "Calculate the site-side edge_height_mm for one level road and a confirmed site ground plane, before building "
       "setback. Give road-centre and site-ground heights on the same model Z datum. Applies the ordinary rule in "
       "Building Standards Act Enforcement Order Art. 2(1)(vi)(a) and Art. 135-2(1). Municipal exceptions and "
       "the choice of inputs require separate confirmation. Read only.",
       SCHEMA({"type": "object",
               "properties": {"road_center_z_mm": {"type": "number"}, "site_ground_z_mm": {"type": "number"},
                              "road_width_mm": {"type": "number"}, "slope": {"type": "number"}},
               "required": ["road_center_z_mm", "site_ground_z_mm", "road_width_mm", "slope"]}),
       [](doc::Modeler&, const json& a) {
         const auto datum = must(doc::roadHeightDatum(number(a, "road_center_z_mm"), number(a, "site_ground_z_mm"),
                                                      number(a, "road_width_mm"), number(a, "slope")));
         return json{{"ground_difference_mm", datum.groundDifferenceMm}, {"road_rise_mm", datum.roadRiseMm},
                     {"adopted_road_z_mm", datum.adoptedRoadZMm}, {"edge_height_mm", datum.edgeHeightMm},
                     {"source", doc::kRoadHeightDatumSource}, {"checked_on", doc::kRoadHeightDatumCheckedOn}};
       }},
      {"road_height_table_values",
       "Read the standard numbers in Building Standards Act Appendix 3 items 1–3 for the site's saved zoning. "
       "Enter the confirmed Article 52 floor area ratio limit as a percentage, after applicable width restrictions. "
       "For a site wholly in one zone. Special designations, high-rise residential promotion districts and "
       "multi-zone sites need a separate assessment. If wide_road_rule is true, Article 56(3)–(4) can apply "
       "when the road is at least 12 m wide. Does not determine legal compliance.",
       SCHEMA({"type": "object", "properties": {"floor_area_limit_percent": {"type": "number", "exclusiveMinimum": 0}},
               "required": ["floor_area_limit_percent"]}),
       [](doc::Modeler& m, const json& a) {
         const auto zone = doc::siteHeightConditions(m.document()).zone;
         if (zone.empty())  // lane houses5: with the command's name (計画概要の用途地域 is another input)
           throw ApiError("先に敷地の「高さ制限の条件」で用途地域を登録します（AI は set_site_height_conditions の zone。計画概要の用途地域とは別の入力です）");
         const auto row = must(doc::roadHeightTableValues(zone, number(a, "floor_area_limit_percent")));
         return json{{"zone", zone}, {"table_item", row.item}, {"slope", row.slope},
                     {"application_distance_mm", row.applicationDistanceMm}, {"wide_road_rule", row.hasWideRoadRule},
                     {"source", doc::kRoadHeightTableSource}, {"checked_on", doc::kRoadHeightTableCheckedOn}};
       }},
      {"measure_road_building_setback",
       "Measure the minimum perpendicular horizontal distance inward from the saved straight site-side road boundary "
       "to the selected world-space B-rep parts. At or beyond the line the measurement is zero. Returns the "
       "closest part id and name with distance_mm. Choose the parts to include; legal exceptions are not assessed.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         const auto measured = must(doc::measureRoadBuildingSetback(m.document(),
                                                                   a.at("ids").get<std::vector<doc::ObjectId>>()));
         return json{{"id", measured.id}, {"name", measured.name}, {"distance_mm", measured.distanceMm}};
       }},
      {"compare_road_height_plane",
       "Compare selected B-rep shapes against a single user-supplied inclined plane. Edge height is model Z "
       "at the saved site-side road boundary before setback, in mm. Slope is rise/run inward. Returns signed vertical excess "
       "by object (positive is above). To limit the comparison, give both road_width_mm (adopted width) "
       "and application_distance_mm. With these two values, optional building_setback_mm shifts the opposite "
       "boundary outward for both height and application distance. Outside rows have excess_mm=null. "
       "This is a geometric comparison, not a legal road-height assessment.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "edge_height_mm": {"type": "number"}, "slope": {"type": "number"},
               "road_width_mm": {"type": "number"}, "application_distance_mm": {"type": "number"},
               "building_setback_mm": {"type": "number", "minimum": 0}},
               "required": ["ids", "edge_height_mm", "slope"]}),
       [](doc::Modeler& m, const json& a) {
         std::optional<doc::RoadHeightPlaneRange> range;
         if (a.contains("road_width_mm") || a.contains("application_distance_mm") || a.contains("building_setback_mm"))
           range = doc::RoadHeightPlaneRange{number(a, "road_width_mm"), number(a, "application_distance_mm"),
                                            a.contains("building_setback_mm") ? number(a, "building_setback_mm") : 0};
         const auto comparison = must(doc::compareRoadHeightPlane(m.document(), a.at("ids").get<std::vector<doc::ObjectId>>(),
                                                                  number(a, "edge_height_mm"), number(a, "slope"), range));
         json result = json::array();
         for (const auto& r : comparison.rows)
           result.push_back({{"id", r.id}, {"name", r.name}, {"excess_mm", r.excessMm ? json(*r.excessMm) : json(nullptr)}});
         return json{{"rows", result}};
       }},
      {"daylight_factor_estimates",
       "docs/205: each wall opening's daylight factor (採光補正係数, 令 20 条 2 項) worked out from the model: "
       "horizontal and vertical distances (mm) of the part of the building over it that sets the smallest ratio, "
       "whether it faces the road, the factor and how it was worked out ('basis'), or 'problem' when it cannot be "
       "(no site boundary, no zone, an inner wall...). Read only; apply_daylight_factors gives them to the openings.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         json rows = json::array();
         for (const auto& e : doc::daylightFactorEstimates(m.document())) {
           json row{{"host", e.host}, {"opening", e.openingId}, {"index", e.index}, {"mark", e.mark}};
           if (e.factor >= 0) {
             row["factor"] = e.factor;
             row["ratio"] = e.ratio;
             row["horizontal_mm"] = e.horizontal;
             row["vertical_mm"] = e.vertical;
             row["faces_road"] = e.facesRoad;
             row["over"] = e.over;
             row["basis"] = e.basis;
           } else {
             row["problem"] = e.problem;
           }
           rows.push_back(std::move(row));
         }
         return json{{"openings", std::move(rows)}};
       }},
      {"overhang_checks",
       "docs/lanes/energy2.md (A3-3): ひさし、軒等 of the energy 仕様基準 (告示第266号 1(3)ロ ニ: an overhang sun shade whose depth "
       "out from the outer wall D is at least 0.3 times the height H from its lower end to the opening's lower end), "
       "worked out from the model for each window and plain opening of an outer wall: at its ends, quarters and middle "
       "the lowest part of the building above it (eave, canopy, balcony...), how far out it covers (D, mm) and the "
       "height of its underside there above the opening's bottom (H, mm). verdict: meets (every point D>=0.3H), "
       "partial (only part of the width; the notice does not say how much must be covered: to be checked), short, "
       "none, unknown (see problem). The worst point's depth_mm / height_mm / over are given. Read only; the opening "
       "specification table (開口部仕様表 beside the insulation drawings of the drawing set) uses it.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         json rows = json::array();
         for (const auto& c : doc::overhangChecks(m.document())) {
           json row{{"host", c.host}, {"opening", c.openingId}, {"index", c.index}, {"mark", c.mark}, {"verdict", c.verdict},
                    {"depth_mm", c.depth}, {"height_mm", c.height}, {"points", c.points}, {"covered", c.covered},
                    {"meeting", c.meeting}, {"over", c.over}, {"text", doc::overhangText(c)}};
           if (!c.problem.empty()) row["problem"] = c.problem;
           rows.push_back(std::move(row));
         }
         return json{{"openings", std::move(rows)}};
       }},
      {"apply_daylight_factors",
       "docs/205: give the openings the daylight factors daylight_factor_estimates works out, with their basis "
       "('openings': opening ids, all that can be worked out when omitted). Their areas for ventilation stay, unless "
       "'ventilation': true (lane wallsfirst2): the outer windows and doors with none given then get theirs too (法28条2項): half of a "
       "引違い・片引き (one side opens), the whole of a hinged 片開き・両開き; the others (すべり出し: it depends on how far it opens; FIX) are "
       "left for the person and told. One "
       "undo step. Returns how many were given and the ids that could not be; with 'ventilation' also {ventilation: {given, "
       "to_confirm, left}}.",
       SCHEMA({"type": "object", "properties": {"openings": {"type": "array", "items": {"type": "string"}}, "ventilation": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         std::vector<std::string> wanted;
         if (a.contains("openings"))
           for (const json& id : a.at("openings")) wanted.push_back(id.get<std::string>());
         json skipped = json::array();
         for (const auto& e : doc::daylightFactorEstimates(m.document()))
           if (e.factor < 0 && (wanted.empty() || std::find(wanted.begin(), wanted.end(), e.openingId) != wanted.end()))
             skipped.push_back({{"opening", e.openingId}, {"problem", e.problem}});
         const HistoryGroup group(m, "採光・換気の値");  // lane wallsfirst2
         const int given = must(doc::applyDaylightFactors(m, wanted));
         json out = {{"given", given}, {"skipped", std::move(skipped)}};
         if (a.value("ventilation", false)) {
           int put = 0;
           json left = json::array();
           const double keep = std::numeric_limits<double>::quiet_NaN();
           for (const doc::OpeningRow& o : doc::openingSchedule(m.document()).rows) {
             if (o.inner || o.ventilationM2 >= 0.0) continue;
             const bool half = o.fitting.rfind("引違い", 0) == 0 || o.fitting.rfind("片引き", 0) == 0;
             const bool whole = o.fitting.rfind("片開き", 0) == 0 || o.fitting.rfind("両開き", 0) == 0;
             if (!half && !whole) {
               left.push_back(o.mark + "（" + (o.fitting.empty() ? "建具なし" : o.fitting) + "・" + o.hostName + "）");
               continue;
             }
             const double area = (half ? doc::smallerHalfBetween(o.shape(), 0.0, o.height) : o.width * o.height) / 1e6;
             must(m.setOpeningDaylight(o.host, {o.index}, keep, "", std::floor(area * 1000) / 1000, keep));
             ++put;
           }
           out["ventilation"] = {{"given", put}, {"left", left},
                                 {"to_confirm", "引違い・片引きは片側分（幅×高さ÷2）、開き戸・開き窓は全面で入れました。枠の見付を引いていない見込みの値です。製品の寸法で人が確かめます"}};
         }
         group.keep();
         return out;
       }},
      {"set_room_ventilation",
       "docs/211: for a room ('id'): 'joined_with' the room it is one with through fusuma / shoji and the like (法 28 条 "
       "4 項; kept on both; empty string takes it away) and / or 'fan_m3h' the effective airflow of the mechanical "
       "ventilation serving it (令 20 条の 8; 0 takes it away) and / or 'fan_unit' the name of that unit (docs/213: "
       "rooms of one name share one unit, compared as the sum of their required airflows, 令 20 条の 8 第 1 項第 1 号イ"
       "（2）; an airflow given then goes to every room of the name; empty string takes it away). A2-3: 'method' the kind "
       "(type1 給気機＋排気機 / type2 給気機＋排気口 / type3 給気口＋排気機, 令 129 条の 2 の 5 第 2 項第一号), 'air_pressure' how "
       "告示274号 第1 三 is met (positive: the room's air pressure at least that of the 天井裏・小屋裏・床裏 and the like; "
       "airtight: イ continuous airtight layer / 通気止め; f3star: ロ boards and insulation F☆☆☆ or better), 'capacity' "
       "how 第1 一 is checked (calculated: with the whole pressure loss of the way; obvious: ただし書き) and "
       "'capacity_basis' its basis (one line); each goes to every room of the fan_unit, \"\" takes it away; read back "
       "in room_opening_inputs, shown as rows of permit_checks stage 3. Keys not given stay. One undo step. "
       "Per room only (not given to the unit's other rooms): 'hcho_route' how the room meets 令 20 条の 8 by 平成15年告示第273号 "
       "(n1: 第1 天井高 2.7m 以上で Vr = nAh, n 0.6…0.1, counts as 0.7 回以上 for 令 20 条の 7; n2_1: 第2一 天井高 2.9m 以上, "
       "n 0.4…0.1; n2_2: 第2二 外気に常時開放された開口部等 ≥ 床面積×15/10000, no mechanical ventilation; n2_3: 第2三 "
       "使用時に開放 (住宅等の居室では家具等の売場だけ); n2_4: 第2四 真壁造; \"\" none), 'open_area_m2' the 換気上有効な面積 "
       "of n2_2 / n2_3 in m2 (below 0 takes it away), 'shinkabe' the 真壁造 condition of n2_4 (no_boards: 天井・床に板状の"
       "材料なし; wood_frames: 外壁の建具に木製枠), 'fire_room' for 令 20 条の 3 第 1 項第二号・第三号 (kitchen 調理室 / other "
       "調理室以外 / \"\" from the room's name). Lane hdraw (docs/439): 'whole_house' whether a room that is not a 居室 is in "
       "必要換気量の計算（全体） (include / exclude; \"\" from the ventilation paths: on a 居室's way to its exhaust, it is in), "
       "this room only.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "joined_with": {"type": "string"},
               "fan_m3h": {"type": "number"}, "fan_unit": {"type": "string"},
               "method": {"enum": ["type1", "type2", "type3", ""]}, "air_pressure": {"enum": ["positive", "airtight", "f3star", ""]},
               "capacity": {"enum": ["calculated", "obvious", ""]}, "capacity_basis": {"type": "string"},
               "hcho_route": {"enum": ["n1", "n2_1", "n2_2", "n2_3", "n2_4", ""]}, "open_area_m2": {"type": "number"},
               "shinkabe": {"enum": ["no_boards", "wood_frames", ""]}, "fire_room": {"enum": ["kitchen", "other", ""]},
               "whole_house": {"enum": ["include", "exclude", ""]}},
               "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         std::string joined;
         if (a.contains("joined_with")) {
           joined = text(a, "joined_with");
         } else if (const doc::Object* marker = m.document().find(text(a, "id"))) {
           const auto it = marker->attributes.find("room_daylight");
           const json stored = it == marker->attributes.end() ? json() : json::parse(it->second, nullptr, false);
           if (stored.is_object()) joined = stored.value("joined_with", std::string());
         }
         const auto given = [&a](const char* key) {
           return a.contains(key) ? std::optional<std::string>(text(a, key)) : std::nullopt;
         };
         doc::Modeler::VentilationBasis basis{given("method"), given("air_pressure"), given("capacity"), given("capacity_basis")};
         basis.hchoRoute = given("hcho_route");
         basis.hchoShinkabe = given("shinkabe");
         basis.fireRoom = given("fire_room");
         basis.wholeHouse = given("whole_house");  // lane hdraw (docs/439)
         if (a.contains("open_area_m2")) basis.hchoOpenM2 = numberOr(a, "open_area_m2", -1.0);
         must(m.setRoomVentilation(text(a, "id"), joined, numberOr(a, "fan_m3h", std::numeric_limits<double>::quiet_NaN()),
                                   given("fan_unit"), basis));
         return json::object();
       }},
      {"envelope_inputs",  // docs/lanes/energy1.md (A3-2 段1): 外皮の入力表の読み
       "A3-2 段1: the envelope's input table for the national web programs (外皮性能・一次エネ), read from the model; "
       "nothing is worked out (no UA / ηAC) and nothing is sent anywhere. 'parts': per part (roof / ceiling / wall / floor / "
       "door / window / earth_floor) its id (an opening: its wall, with opening_id and 1-based index), name, level, direction "
       "(N NE E SE S SW W NW against 真北, top, bottom; '' not known), adjacent (a code of choices.adjacent; adjacent_given "
       "false: guessed), area_m2 (rounded to 1/100) and area_basis, insulation and method (工法・断熱の位置; method_given), "
       "for openings u_value, solar_gain, glass_solar_gain, frame, shading and for windows overhang with y1_mm, y2_mm, z_mm "
       "(建研 第三章第四節 付録B.4), for earth floors perimeter_m and height_over_ground_mm; 'missing' per part. "
       "'floor_areas': 主たる居室 / その他の居室 / 非居室 (from the rooms' kinds) and the total with 仮想居住人数. "
       "'missing': everything still to give (the same rows as permit_checks stage 9 外皮の入力表). Write with "
       "set_envelope_inputs; the sheets are export_schedule tables envelope_inputs and floor_area_classes.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::envelopeInputsJson(m.document())); }},
      {"envelope_performance",  // docs/lanes/energy2b.md (A3-2 段2): 外皮の参考計算
       "A3-2 段2: the envelope's reference calculation (UA・ηAH・ηAC) from the envelope_inputs rows, with 建研 技術情報（住宅） "
       "第三章 第二節 Ver.13・第三節 Ver.28・第四節 Ver.21 (面積比率法, 表面熱伝達抵抗, 温度差係数, 方位係数, 開口の f, 土間床等の Ψ) "
       "and compared with the 基準省令's table for the region: a reference value, never the calculation sheet (that is the "
       "national web program's; nothing is sent anywhere). 'ua' / 'eta_ac' / 'eta_ah': value (rounded as 第二節 §8), raw, "
       "standard, status (meets / exceeds / no_standard / not_compared / not_evaluated) and missing (what to give, in people's "
       "words). 'rows': the parts, the larger heat loss first (q_w_per_k = area x U x H, an earth floor perimeter x Ψ x H; "
       "share_percent), with id / opening index / input_row (the envelope_inputs row) to fix them, u and u_basis, eta_h / "
       "eta_c / nu_h / nu_c and what is missing. 'cautions' and 'sources' (the tables' versions) go with the result.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::envelopePerformanceJson(m.document())); }},
      {"energy_web_info",  // docs/lanes/energy4.md (A3-2 段3): 国の Web プログラムへ渡す XML と、その結果
       "A3-2 段3: the envelope's values as the national web program's XML (外皮の XML 仕様書 Ver.3.11.0, 住宅・住戸の外皮性能の"
       "計算プログラム), what is sent and where (url: the API for that version), the credit to show, 'rows' (per envelope_inputs "
       "row: the XML element, its Name, the values in words, u_direct when the reference calculation's U goes as it is, "
       "'missing'), 'missing' (everything to give before sending: can_send false), 'notes' (what the XML decides), 'xml' (the "
       "body sent; 'xml': false leaves it out), 'reference' (the reference calculation now) and 'last_result' (the program's "
       "UA / ηAC / ηAH with their standards, sent_at, version, whether still 'current': the model gives the same XML) and "
       "'report' (where the official PDF is, set_project_outline energy_report). Nothing is sent by this command: sending is "
       "send_envelope_xml (the app, 'confirm': true after the person saw what goes where); the file is export_envelope_xml.",
       SCHEMA({"type": "object", "properties": {"xml": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) { return json::parse(doc::energyWebJson(m.document(), a.value("xml", true))); }},
      {"export_envelope_xml",  // docs/lanes/energy4.md: the same XML in a file (nothing is sent)
       "A3-2 段3: write the envelope's XML (as energy_web_info's 'xml', with the XML declaration, UTF-8) to 'path' (.xml). "
       "Parts with inputs missing are left out and listed in 'missing' (the file is written anyway, as the app's button "
       "does after asking). Nothing is sent anywhere. The national web program's screen reads only its Excel sheet; the "
       "XML is the API's (and a record).",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string path = text(a, "path");
         if (path.size() < 4 || (path.substr(path.size() - 4) != ".xml" && path.substr(path.size() - 4) != ".XML"))
           throw ApiError("The path must end in .xml");
         const doc::EnvelopeXml xml = doc::envelopeXml(m.document());
         must(writeWholeFile(path, xml.file));
         return json{{"path", path}, {"rows_written", xml.written()}, {"rows", xml.rows.size()}, {"missing", xml.missing},
                     {"complete", xml.complete()}, {"version", doc::kEnergyWebVersion}};
       }},
      {"energy_house_info",  // docs/lanes/energy5.md: 一次エネ（住宅版）の設備・XML・結果
       "A3-2 段3: the 一次エネルギー消費量 (住宅版) for the national web program. 'fields': every input as the program's "
       "choices (key such as heating.ldk.kind, section, label, kind choice / multi / number / text, choices code -> label, "
       "value as given; only the ones that what is chosen asks for: choose first — heating.ldk.kind hotwater_floor brings "
       "heating.source.*, heating.method Central heating.central.*, shw.use / cg.use / air.use yes their own —, 'all_fields': "
       "true lists every one), 'missing' (field to give and the words; field \"\" is elsewhere: the rooms' kinds, the region, "
       "the envelope program's result), can_send, notes, floor_areas (from the rooms' kinds), the XML ('xml': false "
       "leaves it out; the envelope's values are the envelope program's result from send_envelope_xml, never the "
       "reference calculation), url, the credit and 'last_result' (BEI, 達成 / 非達成, the design and standard energy, "
       "version, sent_at, current). Nothing is sent by this command.",
       SCHEMA({"type": "object", "properties": {"xml": {"type": "boolean"}, "all_fields": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         return json::parse(doc::energyHouseJson(m.document(), a.value("xml", true), a.value("all_fields", false)));
       }},
      {"set_energy_house",  // docs/lanes/energy5.md
       "A3-2 段3: the 一次エネ equipment as the national web program's choices: 'items' {key: value} with the keys and "
       "values of energy_house_info.fields (e.g. heating.ldk.kind room_ac, heating.ldk.compressor Variable, vent.type "
       "WallMount2or3, hw.type GasLatentHeatRecovery, hw.tap.kitchen \"SavingA,SavingC\", light.main.kind LED, pv.use no, shw.use / cg.use / air.use yes). "
       "\"\" takes a value away. One undo step; refused as a whole when one key or value does not fit. Read back with "
       "energy_house_info. The free-text equipment list for the drawings stays set_equipment.",
       SCHEMA({"type": "object", "properties": {"items": {"type": "object", "additionalProperties": {"type": "string"}}},
               "required": ["items"]}),
       [](doc::Modeler& m, const json& a) {
         std::map<std::string, std::string> items;
         for (const auto& [key, value] : a.at("items").items()) {
           if (!value.is_string()) throw ApiError("'items' values are strings ('" + key + "')");
           items[key] = value.get<std::string>();
         }
         must(doc::setEnergyHouseSpec(m, items));
         return json{{"items", items.size()}};
       }},
      {"energy_house_candidates",  // docs/lanes/energy6.md: from the equipment list and the devices
       "A3-2 段3: what the 一次エネ fields can take from the model: the equipment list (set_equipment), the air conditioners, "
       "lights and switches placed, the water savers (節湯器具) and the hot water pipes (set_pipe_materials). 'candidates': "
       "field, value, text, source (which row says it), why (the input guide's rule), state new (the field is empty) / same / "
       "differs (with 'now': the two disagree; ask the person which is right). 'undecided': what the words do not settle and "
       "what would ('needs'): ask the person, never guess. 'equipment_list_lacks': the fields say it and the list for the "
       "drawings does not. Nothing is put in by this command: take_energy_house_candidates.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::houseCandidatesJson(m.document())); }},
      {"take_energy_house_candidates",  // docs/lanes/energy6.md
       "A3-2 段3: put candidates of energy_house_candidates into the 一次エネ fields, one undo step: 'fields' names them (also "
       "over a value that differs); without it every candidate whose field is still empty. Show the person the candidates "
       "with their sources first. Read back with energy_house_info.",
       SCHEMA({"type": "object", "properties": {"fields": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         std::vector<std::string> fields, taken;
         if (a.contains("fields")) {
           for (const json& f : a.at("fields")) fields.push_back(f.get<std::string>());
           if (fields.empty()) throw ApiError("'fields' is empty: name the fields, or leave it out for every empty field");
         }
         must(doc::takeHouseCandidates(m, fields, &taken));
         return json{{"taken", taken}};
       }},
      {"energy_house_history",  // docs/lanes/energy6.md §3
       "A3-2 段3: the last results of the 一次エネ as sent (up to 10, run 0 the last): when, version, BEI, the design energy by "
       "use, the equipment fields and the envelope's values of that moment. 'comparison': run 'before' (default 1) against run "
       "'after' (0): line (BEI 前回 → 今回), results, fields, conditions (before, after, change). 'stale': words when something "
       "changed after the last send — say it; the new BEI is not known before a send, never estimate it.",
       SCHEMA({"type": "object", "properties": {"before": {"type": "integer"}, "after": {"type": "integer"}}}),
       [](doc::Modeler& m, const json& a) {
         const int before = a.value("before", 1), after = a.value("after", 0);
         if (before < 0 || after < 0) throw ApiError("'before' and 'after' are run numbers (0 the last)");
         return json::parse(doc::houseHistoryJson(m.document(), static_cast<std::size_t>(before), static_cast<std::size_t>(after)));
       }},
      {"restore_energy_house",  // docs/lanes/energy6.md §3
       "A3-2 段3: put the 一次エネ equipment fields back as they were at 'run' of energy_house_history (0: the last sent), one "
       "undo step. The envelope, the rooms and the last result stay; the drawings keep the last result sent. Read back with "
       "energy_house_info.",
       SCHEMA({"type": "object", "properties": {"run": {"type": "integer"}}, "required": ["run"]}),
       [](doc::Modeler& m, const json& a) {
         const int run = a.at("run").get<int>();
         if (run < 0) throw ApiError("'run' is a run number of energy_house_history (0 the last)");
         std::string words;
         must(doc::restoreHouseRun(m, static_cast<std::size_t>(run), &words));
         return json{{"message", words}};
       }},
      {"export_house_xml",  // docs/lanes/energy5.md: the same XML in a file (nothing is sent)
       "A3-2 段3: write the 一次エネ (住宅版) XML (energy_house_info's 'xml', with the declaration, UTF-8) to 'path' (.xml). "
       "Written as it is even with inputs missing ('missing' lists them). Nothing is sent anywhere.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string path = text(a, "path");
         if (path.size() < 4 || (path.substr(path.size() - 4) != ".xml" && path.substr(path.size() - 4) != ".XML"))
           throw ApiError("The path must end in .xml");
         const doc::HouseXml xml = doc::energyHouseXml(m.document());
         must(writeWholeFile(path, xml.file));
         json missing = json::array();
         for (const auto& x : xml.missing) missing.push_back(x.words);
         return json{{"path", path}, {"complete", xml.complete()}, {"missing", missing}};
       }},
      {"set_envelope_inputs",  // docs/lanes/energy1.md (A3-2 段1): 外皮の入力
       "A3-2 段1: the envelope's inputs the shape does not give, all 'items' in one undo step (refused as a whole when one "
       "does not fit). Each item {id, ...}: for a wall, slab, ceiling or roof 'adjacent' (outside 外気 / open 外気に通じる空間 / "
       "close 外気に通じていない空間・外気に通じる床裏 / separator 住戸・同様の熱的環境の空間・外気に通じていない床裏 / "
       "separator_zero / none: not part of the envelope) and 'method' (工法・断熱の位置: wall pillar; floor floor_beam_joist, "
       "sleeper_joist, sleeper_between, rigid, flush_joist; ceiling beam; roof rafter; any part outside 外張断熱 or other); for "
       "an opening, the wall's id with 'index' (1-based) and 'frame' (wood_resin / composite / metal); for a room "
       "'earth_floor' (yes / no: 土間床等); docs/lanes/energy3.md: for a foundation's stem (envelope_inputs.foundation.stem) "
       "'foundation' (whole 基礎断熱: the lowest floor is inside and its rooms are earth floors / earth 土間床等の所だけ). "
       "\"\" puts a value back to the guess. The insulation itself is set_insulation (a stem's too: the 基礎壁), the "
       "openings' U and η set_opening_performance, the rooms' kinds set_room_finish kind. Read back with envelope_inputs.",
       SCHEMA({"type": "object", "properties": {"items": {"type": "array", "items": {"type": "object", "properties": {
                   "id": {"type": "string"}, "index": {"type": "integer"}, "adjacent": {"type": "string"},
                   "method": {"type": "string"}, "frame": {"type": "string"}, "earth_floor": {"type": "string"},
                   "foundation": {"type": "string"}},
                   "required": ["id"]}}},
               "required": ["items"]}),
       [](doc::Modeler& m, const json& a) {
         const auto edits = doc::envelopeEditsFromJson(a.at("items").dump());
         if (!edits) throw ApiError(edits.error());
         must(doc::setEnvelopeInputs(m, *edits));
         return json{{"items", a.at("items").size()}};
       }},
      {"set_ventilation_calc",  // A2-6 (docs/lanes/vent3.md): 換気能力の計算書の入力
       "A2-6: the 24-hour ventilation's capacity worked out with the whole pressure loss of the way (告示274号 第1 一), for "
       "the room 'id' and every other room of its ventilation unit (fan_unit). 'fans': the unit's fans, each {name, role "
       "(supply 給気機 / exhaust 排気機), flow_m3h (its design airflow), ducted (default true; false: wall-mounted, compared "
       "by its airflow at 0 Pa), pq [[airflow m3/h, static pressure Pa], ...] from the maker's data, pq_source (model / "
       "document), losses [{kind (straight 直管部: count in m, unit_pa per m / bend 曲がり・分岐 / terminal 端末・フード / "
       "device 諸機器 / other: count in pieces, unit_pa per piece), label, count, unit_pa (the loss at the design airflow, "
       "Pa), source, exponent (optional n of the part's ΔP = a·Q^n from the same source; with n on every part the "
       "operating point is worked out for reference, 建研 第五章 付録 D)}] of its 最大圧力損失経路; a wall fan (ducted false) "
       "may have its wall pipe (straight) and outdoor terminal (terminal) only, then compared as a ducted one (建研 付録 B.2)}. "
       "An empty list takes it away. The whole is replaced; one undo step. Checked as "
       "MLIT's answer to the notice's public comments has it: a ducted fan's static pressure at its design airflow (read "
       "on straight lines between the P-Q points) against the sum of the losses; a fan without a duct by its airflow at "
       "0 Pa; the fans' design airflows summed against Σ Vr of the 居室. Read back with ventilation_calc; the sheet is "
       "export_schedule table ventilation_capacity; the row 給気・排気能力の計算書 of permit_checks stage 3.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "fans": {"type": "array", "items": {"type": "object"}}},
               "required": ["id", "fans"]}),
       [](doc::Modeler& m, const json& a) {
         if (!a.at("fans").is_array()) throw ApiError("'fans': a list of fans");
         const auto calc = doc::ventilationCalcFromJson(json{{"fans", a.at("fans")}}.dump());
         if (!calc) throw ApiError(calc.error());
         must(doc::setVentilationCalc(m, text(a, "id"), *calc));
         return json::object();
       }},
      {"ventilation_calc",  // A2-6 (docs/lanes/vent3.md): 換気能力の計算書の読み返し
       "A2-6: per ventilation unit with a capacity calculation (or a 居室 whose capacity is to be calculated): its rooms "
       "and Σ Vr, the fans as given with the losses summed (直管部・局部・諸機器その他), the fan's static pressure at its "
       "design airflow or its airflow at 0 Pa, and the state (足りる / 不足 / 未評価 / 未入力 / 要確認: comparisons of what "
       "was given, never a pass). 'id': only the unit of that room.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         const std::string only = textOr(a, "id", "");
         json units = json::array();
         for (const doc::VentUnitCalc& u : doc::ventilationCapacityCalcs(m.document())) {
           if (!only.empty() && std::find(u.rooms.begin(), u.rooms.end(), only) == u.rooms.end()) continue;
           json fans = json::array();
           for (const doc::VentFanResult& f : u.fans) {
             doc::VentilationCalc one;
             one.fans.push_back(f.fan);
             json given = json::parse(doc::ventilationCalcJson(one)).at("fans").at(0);
             given["loss_pa"] = f.lossPa;
             given["straight_pa"] = f.straightPa;
             given["local_pa"] = f.localPa;
             given["device_pa"] = f.devicePa;
             given["fan_pa"] = f.fanPa ? json(*f.fanPa) : json(nullptr);
             given["open_flow_m3h"] = f.openFlow ? json(*f.openFlow) : json(nullptr);
             // docs/lanes/rules-struct: the operating point (reference; not the comparison).
             given["operating_flow_m3h"] = f.operating.flowM3h ? json(*f.operating.flowM3h) : json(nullptr);
             given["operating_pa"] = f.operating.pressurePa ? json(*f.operating.pressurePa) : json(nullptr);
             if (!f.operating.why.empty() && !f.fan.losses.empty()) given["operating_why"] = f.operating.why;
             given["state"] = f.state;
             given["text"] = f.text;
             fans.push_back(std::move(given));
           }
           units.push_back({{"unit", u.unit}, {"rooms", u.rooms}, {"room_lines", u.roomLines},
                            {"required_m3h", u.required ? json(*u.required) : json(nullptr)}, {"method", u.method},
                            {"capacity", u.capacity}, {"entered_m3h", u.enteredM3h}, {"supply_m3h", u.supplyM3h},
                            {"exhaust_m3h", u.exhaustM3h}, {"has_calc", u.hasCalc}, {"state", u.state}, {"text", u.text},
                            {"fans", fans}});
         }
         return json{{"units", units}};
       }},
      {"set_opening_veranda",
       "docs/211: openings of 'host' ('openings': ids or indices, all when omitted) with ('veranda': true) or without a "
       "veranda 90 cm wide or more outside them: the daylight factor worked out from the model is then x 0.7 "
       "(令 20 条 2 項). One undo step.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "openings": {"type": "array", "items": {"type": ["string", "integer"]}}, "veranda": {"type": "boolean"}},
               "required": ["host", "veranda"]}),
       [](doc::Modeler& m, const json& a) {
         const std::vector<std::size_t> which = openingNumbers(m, a);
         must(m.setOpeningVeranda(text(a, "host"), which, a.at("veranda").get<bool>()));
         return json::object();
       }},
      {"set_opening_smoke",
       "Lane smoke2 (docs/lanes/smoke2.md): for 排煙 (令116条の2第1項第二号), the part ('ratio', 0 to 1) of the opening's "
       "area inside the band (令和7年国交告第992号: 天井高 2.6 m 以下は天井から下方 80 cm 以内、超えると床から 1.8 m 以上) that "
       "opens, as read from the maker (a すべり出し窓's angle and the reading used), with its 'basis' (required). For "
       "openings of 'host' ('openings': ids or indices, all when omitted). A ratio below 0 takes it away. Without it, a "
       "すべり出し・上げ下げ・両引き・折れ戸・引込み戸・3枚引き戸・シャッター or an unknown 窓 inside the band stays 未判定 (引違い・片引き count half, 開き戸 all, "
       "FIX 0). Read back with smoke_windowless_rooms. One undo step.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "openings": {"type": "array", "items": {"type": ["string", "integer"]}}, "ratio": {"type": "number"},
               "basis": {"type": "string"}},
               "required": ["host", "ratio"]}),
       [](doc::Modeler& m, const json& a) {
         const std::vector<std::size_t> which = openingNumbers(m, a);
         must(m.setOpeningSmoke(text(a, "host"), which, a.at("ratio").get<double>(), textOr(a, "basis", "")));
         return json::object();
       }},
      {"set_room_smoke",
       "Lane smoke2: what a person decided for the 排煙設備 (令126条の2) of room 'id' when the model cannot show it: "
       "'exemption' notice1436_3i (平成12年建設省告示第1436号 第三号イ: 階数 2 以下・延べ面積 200 m² 以下の住宅の居室で、床面積の "
       "1/20 以上の換気上有効な開口部を有するもの; its conditions checked by them), equipment (排煙設備を設ける), other "
       "(another exemption: name it in the source) or \"\" (taken away); 'source' (what they read, required). A decision "
       "the model contradicts (e.g. 延べ面積 over 200 m²) shows 要確認. One undo step.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "exemption": {"type": "string"},
               "source": {"type": "string"}}, "required": ["id", "exemption"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.setRoomSmoke(text(a, "id"), text(a, "exemption"), textOr(a, "source", "")));
         return json::object();
       }},
      {"smoke_windowless_rooms",
       "Lane smoke2: each 居室 against 排煙上の無窓居室 (令116条の2第1項第二号): the band of the wall (令和7年国交告第992号), each "
       "outer opening's height inside it, the part that opens and how it was read (or the input missing), the area "
       "counted against 1/50 of the floor (壁芯), and the state 無窓 / 無窓でない / 未判定 with the reason; for a room that is "
       "or may be 無窓, the 排煙設備 (令126条の2): 'handling' what the designer decided with its source (未入力: not given; ask, never "
       "choose the exemption yourself), and whether the model meets 告示1436号 第三号イ (for reference), and "
       "'interior_restricted' (令128条の3の2第一号: 無窓 and over 50 m²). 'not_done' lists the checks that depend on it "
       "which SketchBRep does not make. A comparison, never a pass. Areas m2, lengths mm.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::smokeWindowlessJson(m.document())); }},
      {"set_opening_no_fitting",
       "Lane smallfix8 (docs/444): openings of 'host' ('openings': ids or indices, all when omitted) decided to have no "
       "fitting ('no_fitting': true; 建具なし, e.g. a passage without a door), or not decided (false). Such an opening "
       "is not '要確認' at the permit stage 3 (開口) and the energy documents' list. Only an opening without a fitting "
       "(set_opening_fittings type none) can be marked; setting a fitting later takes the mark away. list_openings "
       "shows it as 'no_fitting'. One undo step.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"},
               "openings": {"type": "array", "items": {"type": ["string", "integer"]}}, "no_fitting": {"type": "boolean"}},
               "required": ["host", "no_fitting"]}),
       [](doc::Modeler& m, const json& a) {
         const std::vector<std::size_t> which = openingNumbers(m, a);
         must(m.setOpeningNoFitting(text(a, "host"), which, a.at("no_fitting").get<bool>()));
         return json::object();
       }},
      {"set_room_daylight",
       "docs/203: a room's ('id', from create_room) 'kind' for daylight: dwelling (住宅の居住のための居室), other "
       "(another kind of 居室), none (not a 居室) or \"\" (not given); and 'ventilation': window or equipment "
       "(換気設備, 法 28 条 2 項ただし書き) or \"\". Not given: stays as it is. One undo step.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"},
               "kind": {"enum": ["dwelling", "other", "none", ""]}, "ventilation": {"enum": ["window", "equipment", ""]}},
               "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         kept::setRoomDaylight(m, a);
         return json::object();
       }},
      {"set_type_name",
       "Name the type of slabs and roofs (docs/134): 'ids', 'name' (e.g. \"F1\", \"R1\"; empty: no type). Those of one "
       "name are one type: change_type changes them all. Other objects are refused. One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "name": {"type": "string"}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.setTypeName(ids(a, "ids"), textOr(a, "name", "")));
         return json::object();
       }},
      {"change_type",
       "Change a type of slabs / roofs (set_type_name, docs/134): every one named 'name' takes 'thickness' (slabs: "
       "the top kept; roofs: across the slope), and roofs 'pitch' (寸), 'eave', 'gable_eave', whichever are given. "
       "Or 'like': an id: the others of its name take its values. All or nothing, one undo step. Returns how "
       "many changed.",
       SCHEMA({"type": "object", "properties": {"name": {"type": "string"}, "thickness": {"type": "number"},
               "pitch": {"type": "number"}, "eave": {"type": "number"}, "gable_eave": {"type": "number"},
               "like": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         if (a.contains("like")) return json{{"changed", must(m.matchElementType(text(a, "like")))}};
         doc::Modeler::ElementTypeChange change;
         if (a.contains("thickness")) change.thickness = number(a, "thickness");
         if (a.contains("pitch")) change.pitch = number(a, "pitch");
         if (a.contains("eave")) change.eave = number(a, "eave");
         if (a.contains("gable_eave")) change.gableEave = number(a, "gable_eave");
         return json{{"changed", must(m.changeElementType(text(a, "name"), change))}};
       }},
      {"define_type",
       "Register a floor / roof type (docs/149), kept with the model: 'name', 'part' (floor | roof), 'thickness' "
       "(floor: the only value), roofs 'pitch' (寸), 'eave', 'gable_eave', whichever are given. Floors may have "
       "'layers' (docs/151): [{name, thickness}] top to bottom; the thickness is their sum, and sections draw a "
       "line where two meet ([] takes them off). Or 'like': an id: its type name and values. Every slab / roof "
       "of that name takes the values; set_type_name with a registered name gives them too. All or nothing, one "
       "undo step. Returns how many changed.",
       SCHEMA({"type": "object", "properties": {"name": {"type": "string"}, "part": {"type": "string", "enum": ["floor", "roof"]},
               "thickness": {"type": "number"}, "pitch": {"type": "number"}, "eave": {"type": "number"},
               "gable_eave": {"type": "number"}, "like": {"type": "string"},
               "layers": {"type": "array", "items": {"type": "object", "properties": {"name": {"type": "string"},
                          "thickness": {"type": "number"}}, "required": ["name", "thickness"]}}}}),
       [](doc::Modeler& m, const json& a) {
         if (a.contains("like")) return json{{"changed", must(m.registerElementType(text(a, "like")))}};
         doc::Modeler::ElementTypeChange change;
         if (a.contains("thickness")) change.thickness = number(a, "thickness");
         if (a.contains("pitch")) change.pitch = number(a, "pitch");
         if (a.contains("eave")) change.eave = number(a, "eave");
         if (a.contains("gable_eave")) change.gableEave = number(a, "gable_eave");
         std::optional<std::vector<doc::Modeler::TypeLayer>> layers;
         if (a.contains("layers")) {
           if (!a.at("layers").is_array()) throw std::runtime_error("'layers' must be an array");
           layers.emplace();
           for (const json& l : a.at("layers"))
             layers->push_back({l.value("name", std::string()), l.value("thickness", 0.0)});
         }
         return json{{"changed", must(m.defineElementType(text(a, "name"), text(a, "part"), change, layers))}};
       }},
      {"list_types",
       "The registered floor / roof types (define_type, docs/149): name, part, values given, and how many slabs / "
       "roofs have the name.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         json out = json::array();
         for (const auto& t : m.elementTypes()) {
           int count = 0;
           for (const auto& o : m.document().objects()) {
             const auto it = o.attributes.find("type_name");
             count += it != o.attributes.end() && it->second == t.name;
           }
           json row{{"name", t.name}, {"part", t.part}, {"count", count}};
           if (t.values.thickness) row["thickness"] = *t.values.thickness;
           if (t.values.pitch) row["pitch"] = *t.values.pitch;
           if (t.values.eave) row["eave"] = *t.values.eave;
           if (t.values.gableEave) row["gable_eave"] = *t.values.gableEave;
           if (!t.layers.empty()) {
             row["layers"] = json::array();
             for (const auto& l : t.layers) row["layers"].push_back({{"name", l.name}, {"thickness", l.thickness}});
           }
           out.push_back(row);
         }
         return json{{"types", out}};
       }},
      {"remove_type",
       "Take a type off the register (docs/149): 'name'. The slabs / roofs keep their name and sizes. One undo step.",
       SCHEMA({"type": "object", "properties": {"name": {"type": "string"}}, "required": ["name"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.removeElementType(text(a, "name")));
         return json::object();
       }},
      {"change_canopy",
       "Change a canopy's sizes (docs/154): 'id', and any of 'depth', 'thickness', 'extra', 'above' (as make_canopy; "
       "the others kept). Made again over its opening, its name kept. One undo step. Returns its (new) id.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "depth": {"type": "number"},
               "thickness": {"type": "number"}, "extra": {"type": "number"}, "above": {"type": "number"}},
               "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         doc::Modeler::CanopySpec spec = must(m.canopySpec(text(a, "id")));
         if (a.contains("depth")) spec.depth = number(a, "depth");
         if (a.contains("thickness")) spec.thickness = number(a, "thickness");
         if (a.contains("extra")) spec.extra = number(a, "extra");
         if (a.contains("above")) spec.above = number(a, "above");
         return json{{"id", must(m.changeCanopy(text(a, "id"), spec))}};
       }},
      {"make_canopy",
       "A canopy (庇, docs/147) over an opening: a board out from the face the opening was cut from. 'host', "
       "'opening' (id or number), 'depth' (out from the face, default 600), 'thickness' (60), 'extra' (longer at "
       "each side than the opening, 150), 'above' (its underside over the opening's head, 100). Attribute "
       "kind=canopy. Canopies standing out 1 m or more from the wall's line count in the building area "
       "(area_table). One undo step. Returns its id.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"}, "opening": {"type": ["string", "integer"]},
               "depth": {"type": "number"}, "thickness": {"type": "number"}, "extra": {"type": "number"},
               "above": {"type": "number"}}, "required": ["host", "opening"]}),
       [](doc::Modeler& m, const json& a) {
         const auto which = openingNumbers(m, json{{"host", text(a, "host")}, {"openings", json::array({a.at("opening")})}});
         if (which.size() != 1) throw ApiError("'opening': one opening");
         doc::Modeler::CanopySpec spec;
         spec.depth = numberOr(a, "depth", spec.depth);
         spec.thickness = numberOr(a, "thickness", spec.thickness);
         spec.extra = numberOr(a, "extra", spec.extra);
         spec.above = numberOr(a, "above", spec.above);
         return json{{"id", must(m.makeCanopy(text(a, "host"), which.front(), spec))}};
       }},
      {"create_balcony",
       "A balcony (バルコニー, docs/163) on a wall made by create_wall: a floor out from one face with a rail on "
       "its three other sides, one solid (attribute kind=balcony). 'host': the wall; left out, the wall at 'at' and 'top' "
       "(give both: a point in the wall or up to 1 m out from it, on the side the balcony stands out). 'at': [x, y] near where its "
       "middle goes (put onto the wall's line; the side of the wall the point is on is the side the balcony "
       "stands out on), or 'along' (mm from the wall's start) and 'side' (1 left of the line, -1 right). 'width' "
       "(2730), 'depth' (out from the face, 910), 'top' (z of its floor, default the wall's foot), 'thickness' "
       "(150), 'rail': wall (a parapet, default), bars or none, 'rail_height' (1100). 'floor_area': count, "
       "exclude or \"\" (default: by the notice 住指発第 115 号 1 (4)(5), docs/175 - open 1.1 m or more and half "
       "its ceiling height or more: only beyond 2 m from the wall's centre line counts; else all). 1 m or more out from the wall's line it counts in the building area (back 1 m "
       "from its end; on posts, up to their centre line). 'posts': 0 (default) or 2 to 6 under its front edge, "
       "'post_size' (105 square), from the next level below its floor (docs/167). 'wrap': \"start\" or \"end\" takes "
       "it round the outer corner where its wall meets another at that end (an L: along its wall from the far side "
       "of 'width' up to the corner, then 'wrap_length' (1820) along the other wall; posts at its far corners; "
       "docs/168), \"\" straight. It goes with its wall(s). In IFC: "
       "a slab BALCONY, a railing, its posts columns. One undo step.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"}, "at": {"type": "array"}, "along": {"type": "number"},
               "side": {"type": "integer"}, "width": {"type": "number"}, "depth": {"type": "number"}, "top": {"type": "number"},
               "thickness": {"type": "number"}, "rail": {"type": "string"}, "rail_height": {"type": "number"},
               "floor_area": {"type": "string"}, "posts": {"type": "integer"}, "post_size": {"type": "number"}, "wrap": {"type": "string"}, "wrap_length": {"type": "number"},
               "waterproof": {"type": "string"}, "drain": {"type": "string"}}}),  // lane persona3a: waterproof, drain
       [](doc::Modeler& m, const json& a) {
         doc::Modeler::BalconySpec spec = must(m.defaultBalcony(a.contains("host") ? text(a, "host") : balconyHostAt(m, a)));
         balconyArgs(m, a, spec);
         const std::string id = must(m.createBalcony(spec));
         return balconyJson(id, must(m.balconySpec(id)));
       }},
      {"change_balcony",
       "A balcony made by create_balcony with other sizes or on another place of its wall: any of the words of "
       "create_balcony but 'host'; and (lane persona3a) 'waterproof' (防水, e.g. FRP防水 2層) and 'drain' (排水, e.g. ドレン・"
       "オーバーフロー管), words as given, said on the plans and by the permit checks' stage 6. It is made again as the same object (its name and id kept). One undo step.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "at": {"type": "array"}, "along": {"type": "number"},
               "side": {"type": "integer"}, "width": {"type": "number"}, "depth": {"type": "number"}, "top": {"type": "number"},
               "thickness": {"type": "number"}, "rail": {"type": "string"}, "rail_height": {"type": "number"},
               "floor_area": {"type": "string"}, "posts": {"type": "integer"}, "post_size": {"type": "number"}, "wrap": {"type": "string"}, "wrap_length": {"type": "number"},
               "waterproof": {"type": "string"}, "drain": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         doc::Modeler::BalconySpec spec = must(m.balconySpec(text(a, "id")));
         balconyArgs(m, a, spec);
         const std::string id = must(m.changeBalcony(text(a, "id"), spec));
         return balconyJson(id, must(m.balconySpec(id)));
       }},
      {"balcony_info",
       "A balcony made by create_balcony as it stands: host, along, side, width, depth, top, thickness, rail, "
       "rail_height, floor_area.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) { return balconyJson(text(a, "id"), must(m.balconySpec(text(a, "id")))); }},
      {"define_fitting_type",
       "A fitting type (docs/171): a door's or window's kind and sizes ('fitting' as set_opening_fittings: type, "
       "frame, leaf, glass; hands are left out) under 'name'. set_opening_fittings with fitting {\"type_name\": name} "
       "(and its own hinge / swing / slide) gives an opening that kind and those sizes. Defined again, every fitting "
       "of that name in every wall changes, the hands kept. Optional opening_size {width, height, sill} in mm "
       "sets the placement defaults without resizing any existing opening. One undo step.",
       SCHEMA({"type": "object", "properties": {"name": {"type": "string"}, "fitting": {"type": "object"},
               "opening_size": {"type": "object", "properties": {"width": {"type": "number"}, "height": {"type": "number"}, "sill": {"type": "number"}},
                                "required": ["width", "height", "sill"]}}, "required": ["name", "fitting"]}),
       [](doc::Modeler& m, const json& a) {
         if (!a.contains("fitting") || !a.at("fitting").is_object()) throw ApiError("'fitting' is an object");
         std::optional<doc::Modeler::FittingOpeningSize> openingSize;
         if (a.contains("opening_size")) {
           const auto& size = a.at("opening_size");
           openingSize = doc::Modeler::FittingOpeningSize{number(size, "width"), number(size, "height"), number(size, "sill")};
         }
         const auto name = text(a, "name");
         return json{{"name", name}, {"changed", must(m.defineFittingType(name, a.at("fitting").dump(), {}, 0, openingSize))}};
       }},
      {"list_fitting_types",
       "The fitting types registered (define_fitting_type): name, fitting and opening_size if saved. 'choices': every kind there "
       "is, as the screen offers them (label, fitting as set_opening_fittings takes it).",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         json out = json::array();
         for (const auto& [name, fitting] : m.fittingTypes()) {
           json row = {{"name", name}, {"fitting", json::parse(fitting)}};
           if (const auto size = m.fittingOpeningSize(name))
             row["opening_size"] = {{"width", size->width}, {"height", size->height}, {"sill", size->sill}};
           out.push_back(std::move(row));
         }
         json choices = json::array();  // lane fittings1
         for (const auto& c : draw::fittingChoices()) choices.push_back({{"label", c.label}, {"fitting", json::parse(c.fitting)}});
         return json{{"types", out}, {"choices", choices}};
       }},
      {"layer_quantities",
       "The quantities of the layers of walls (of a build-up), floors and roofs (of a registered type with layers), "
       "docs/172: per part and layer name and thickness, how many elements, area (m2: each element's volume over "
       "its thickness, openings out, roofs along the slope) and volume (m3). An estimate: corners' differences "
       "between the outer and inner layers are not looked at. 'sheet_metal' (when roofs have flashings, flash_roof): "
       "雨押さえ and 谷板金 by their sizes, how many roofs and length_m along the roof. A roof's 野地板 layer and the 野地板 of a frame made with "
       "roof_parts.sheathing (take_off role roof_sheathing) are the same boards: count one of them (told in notes). include_csv adds UTF-8 CSV (BOM).",
       SCHEMA({"type": "object", "properties": {"include_csv": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         const doc::LayerQuantities q = doc::layerQuantities(m.document());
         json rows = json::array();
         for (const auto& r : q.rows)
           rows.push_back({{"part", r.part}, {"layer", r.name}, {"thickness", r.thickness}, {"elements", r.elements},
                           {"area", r.area / 1e6}, {"volume", r.volume / 1e9}});
         json result{{"rows", rows}, {"without_layers", q.withoutLayers}, {"notes", q.notes}};
         // Lane modeler-c (C1-1): the roofs' sheet metal (flash_roof), by length.
         if (!q.sheetMetal.empty()) {
           json metal = json::array();
           for (const auto& r : q.sheetMetal) metal.push_back({{"name", r.name}, {"sizes", r.sizes}, {"roofs", r.roofs}, {"length_m", r.length / 1000.0}});
           result["sheet_metal"] = metal;
         }
         if (a.value("include_csv", false)) result["csv"] = doc::tableCsv(doc::scheduleTable(m.document(), 5));
         return result;
       }},
      {"remove_fitting_type",
       "Removes a fitting type: the fittings of that name stay as they are, without the name. One undo step.",
       SCHEMA({"type": "object", "properties": {"name": {"type": "string"}}, "required": ["name"]}),
       [](doc::Modeler& m, const json& a) { return json{{"name", text(a, "name")}, {"unnamed", must(m.removeFittingType(text(a, "name")))}}; }},
      {"change_opening_type",
       "Change a kind of opening (docs/133): every opening with 'mark' in opening_schedule (given by hand or worked "
       "out), in every wall, takes 'width' / 'height' (centre and sill kept), 'fitting' (an object as "
       "set_opening_fittings; {\"type\":\"none\"} for none) and 'product', whichever are given. Or 'like': "
       "{host, opening}: the others of that opening's mark take its size, fitting and product. All or nothing "
       "(refused where one would not fit), one undo step. Returns how many changed. "
       "Lane comparefix1: 'type_name' (list_fitting_types; or fitting {type_name} without a type) gives them a registered type "
       "with its size and product: a type named after a catalog product puts that product on whole (size, 品番, performance, "
       "防火設備), another type its registered size; 'said' tells the sizes before and after, also of a size typed by hand. "
       "'only': {host, opening}: that opening alone, in place of 'mark' (with type_name). 'misfits': where type, size and "
       "catalog product do not agree afterwards.",
       SCHEMA({"type": "object", "properties": {"mark": {"type": "string"}, "type_name": {"type": "string"},
               "only": {"type": "object"}, "width": {"type": "number"},
               "height": {"type": "number"}, "fitting": {"type": "object"}, "product": {"type": "string"},
               "like": {"type": "object"}}}),
       [](doc::Modeler& m, const json& a) {
         if (a.contains("like")) {
           const json& like = a.at("like");
           if (!like.is_object()) throw ApiError("'like': {host, opening}");
           const std::string host = text(like, "host");
           const auto which = openingNumbers(m, json{{"host", host}, {"openings", json::array({like.value("opening", json())})}});
           if (which.size() != 1) throw ApiError("'like': one opening");
           return json{{"changed", must(m.matchOpeningType(host, which.front()))}};
         }
         // Lane comparefix1: which openings, by id (their mark can change with the type).
         std::vector<std::pair<ObjectId, std::string>> which;
         if (a.contains("only")) {
           const json& only = a.at("only");
           if (!only.is_object() || a.contains("mark")) throw ApiError("'only': {host, opening}, in place of 'mark'");
           const std::string host = text(only, "host");
           const auto numbers = openingNumbers(m, json{{"host", host}, {"openings", json::array({only.value("opening", json())})}});
           const auto list = m.openings(host);
           if (numbers.size() != 1 || !list) throw ApiError("'only': one opening");
           for (const auto& o : *list)
             if (o.index == numbers.front()) which.emplace_back(host, o.id);
         } else {
           const std::string mark = text(a, "mark");
           for (const auto& r : doc::openingSchedule(m.document()).rows)
             if (r.mark == mark) which.emplace_back(r.host, r.openingId);
         }
         const auto answer = [&](json out) {
           json misfits = json::array();
           for (const auto& f : doc::openingProductMisfits(m.document()))
             if (std::find(which.begin(), which.end(), std::pair<ObjectId, std::string>(f.host, f.openingId)) != which.end()) misfits.push_back(f.text);
           if (!misfits.empty()) out["misfits"] = misfits;
           return out;
         };
         const bool named = a.contains("fitting") && a.at("fitting").is_object() && a.at("fitting").contains("type_name") && !a.at("fitting").contains("type");
         if (a.contains("type_name") && a.contains("fitting")) throw ApiError("Give 'type_name' or 'fitting', not both");
         if (named || a.contains("type_name")) {
           if (which.empty()) throw ApiError("No openings have the mark '" + text(a, "mark") + "'");
           doc::FittingTypeGiven given;
           if (a.contains("width")) given.width = number(a, "width");
           if (a.contains("height")) given.height = number(a, "height");
           if (a.contains("product")) given.product = text(a, "product");
           if (named) given.hands = a.at("fitting").dump();
           std::string said;
           if (const Status s = doc::applyFittingType(m, which, named ? text(a.at("fitting"), "type_name") : text(a, "type_name"), given, &said); !s)
             throw ApiError(s.message());
           return answer(json{{"changed", which.size()}, {"said", said}});
         }
         if (a.contains("only")) throw ApiError("'only' goes with 'type_name'");
         doc::Modeler::OpeningTypeChange change;
         if (a.contains("width")) change.width = number(a, "width");
         if (a.contains("height")) change.height = number(a, "height");
         if (a.contains("fitting")) change.fitting = a.at("fitting").dump();
         if (a.contains("product")) change.product = text(a, "product");
         return answer(json{{"changed", must(m.changeOpeningType(text(a, "mark"), change))}});
       }},
      {"opening_schedule",
       "The door and window schedule read from the walls as they are now. 'types': one line per mark (AW1.. "
       "windows and AD1.. doors in outer walls (walls without a build-up count as outer), WW1.. / WD1.. in inner "
       "ones (interior build-ups), O1.. plain openings, docs/176; the same mark for the same kind, side, fitting, "
       "width and height) "
       "with count and the sill heights among them; 'openings': every opening with its mark, host wall, id, "
       "index, level, width, height, sill (mm). A fitting with its sill on the floor is a door, any other "
       "fitting a window. Marks are worked out again each time (they are the ones drawn on plans) unless given "
       "by hand (set_opening_mark: own_mark true; they stay, and worked-out numbers skip them). 'mixed' true: "
       "openings given one mark by hand differ in kind, fitting, size or product (the line shows the first). "
       "Lane persona3a: 'fixed' marks kept by fix_opening_marks; 'products': a worked-out mark over openings of "
       "different product numbers (or some without), as 'product (count)'. An outer wall's opening with a room of its "
       "storey on both sides is inner (WD / WW). 'for_stair': openings cut in an inner wall for a stair's landing or treads to go "
       "through (no fitting, no mark): no mark and no line; set_opening_mark makes one an ordinary opening. "
       "include_csv: true adds UTF-8 CSV (BOM) with Japanese headings.",
       SCHEMA({"type": "object", "properties": {"include_csv": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         const doc::OpeningSchedule s = doc::openingSchedule(m.document());
         json types = json::array(), openings = json::array();
         int total = 0;
         for (const auto& t : s.types) {
           types.push_back({{"mark", t.mark}, {"kind", t.kind}, {"fitting", t.fitting}, {"width", t.width},
                            {"height", t.height}, {"count", t.count}, {"sills", t.sills}, {"own_mark", t.ownMark},
                            {"product", t.product}, {"mixed", t.mixed},
                            // lane persona3a: K-08 fixed marks, K-09 the products of a worked-out mark when they differ
                            {"fixed", t.fixedMark}, {"products", t.products}});
           if (t.shape().raked()) types.back()["top"] = {{"left", t.shape().leftHeight()}, {"right", t.shape().rightHeight()}};  // lane slopewin1
           total += t.count;
         }
         json forStair = json::array();  // lane detailrest2
         std::vector<doc::OpeningRow> rows;
         for (const auto& r : s.rows)
           if (r.forStair) forStair.push_back({{"host", r.host}, {"host_name", r.hostName}, {"id", r.openingId}, {"index", r.index}});
           else rows.push_back(r);
         for (const auto& r : rows)
           openings.push_back({{"mark", r.mark}, {"kind", r.kind}, {"fitting", r.fitting}, {"width", r.width},
                               {"height", r.height}, {"sill", r.sill}, {"host", r.host}, {"host_name", r.hostName},
                               {"id", r.openingId}, {"index", r.index}, {"level", r.level}, {"own_mark", r.ownMark},
                               {"product", r.product}, {"fixed", r.fixedMark},
                               {"center", {r.center.X(), r.center.Y(), r.center.Z()}}});
         for (std::size_t i = 0; i < rows.size(); ++i)  // lane refcompare5: as set_joinery_spec takes it, only where given
           for (const auto& [key, words] : {std::pair{"material", &rows[i].material}, std::pair{"finish", &rows[i].finish}, std::pair{"hardware", &rows[i].hardware},
                                            std::pair{"screen", &rows[i].screen}, std::pair{"note", &rows[i].joineryNote},
                                            std::pair{"handle_height", &rows[i].handleHeight}, std::pair{"clear_width", &rows[i].clearWidth}, std::pair{"lock", &rows[i].lock}})
             if (!words->empty()) openings[i]["joinery"][key] = *words;
         json result{{"types", types}, {"openings", openings}, {"count", total}};
         if (!forStair.empty()) result["for_stair"] = forStair;
         if (a.value("include_csv", false)) result["csv"] = doc::openingScheduleCsv(s);
         return result;
       }},
      {"set_room_finish",
       "A room's (create_room) use and finishes (docs/115): any of 'use' (用途, e.g. 居間), 'floor', 'wall', "
       "'ceiling' (words as on a finish schedule, e.g. フローリング t15) and 'ceiling_height' (mm from the floor, "
       "1000 to 10000; 0 takes it away). Keys not given stay; an empty word takes it away. Shown in room_schedule "
       "and the finish schedule (export_schedule table finishes). 'ratio_part' (docs/162): the room is a part left "
       "out of the floor area the floor area ratio (容積率) is worked out from: garage (自動車車庫等, up to 1/5 of "
       "the total floor area), stockpile (備蓄倉庫, 1/50), battery (蓄電池, 1/50), generator (自家発電設備, 1/100), "
       "water_tank (貯水槽, 1/100), delivery_box (宅配ボックス, 1/100), elevator (エレベーターの昇降路, all), "
       "common_hall (共同住宅等の共用の廊下・階段, all), basement_dwelling (地階の住宅等, 1/3, only in a basement whose "
       "ceiling is 1 m or less above the level named GL; docs/166); empty: counted. Whether the room really is such a part is "
       "not checked. 'floor_offset' (docs/321): the room's floor from its storey's FL in mm (e.g. -180 for an entrance, 0 "
       "for level; null takes it away); the plans then write (FL±0) / (FL-180) under the room's name. 'use_code' and "
       "'use_name' (docs/324): for a building of more than one use, the room's 用途の区分 (the form's five digits, e.g. "
       "08010) and 具体的な用途の名称, both or neither (empty strings take them away); 第五面 7.用途別床面積 sums the rooms "
       "per use and gives the rest of the storey to the outline's main use. 'kind' (docs/lanes/energy2.md): what kind of room it is, "
       "for the energy rules (告示第266号 2 ただし書き: 浴室等・台所・洗面所; 2(4): 非居室): bath (浴室), washroom "
       "(洗面所・脱衣室), kitchen (台所), toilet (便所), living (居間・食堂), bedroom (寝室・個室), entrance (玄関), hall "
       "(廊下・ホール・階段), storage (収納・納戸), other_habitable (その他の居室), other (その他の室); an empty string goes "
       "back to guessing it from the name and use (room_schedule gives kind and kind_given). 'no_ceiling' "
       "(docs/lanes/smallrules.md): true for a room with no ceiling, e.g. a store under a stair (give 'ceiling_height': 0 with it): the 住宅用防災機器 row (stage 3) "
       "then reads the roof's underside above a detector as its ceiling (総務省令第138号 第7条第2号) and says 要確認. Lane sheetnotes: "
       "'floor_base', 'wall_base', 'ceiling_base' (下地, e.g. 構造用合板 t24 / PB t12.5), 'skirting' (巾木), 'cornice' (廻り縁): the "
       "finish schedule's columns (shown only when some room has one). Lane hlast: 'fittings' (建具の室内側の材料, e.g. "
       "木製フラッシュ戸 F☆☆☆☆, a name given in set_interior_materials for its class): the 使用建築材料表's row 建具 (令第20条の7 "
       "counts the fittings' inner side in the room's interior); empty: 未入力 there. Lane nobori4: 'ceiling_shape' \"flat\" "
       "(水平, the default) or \"sloped\" (勾配天井: make_ceilings lays the ceiling along the roof over the room: under its 登り梁 "
       "(their top on the roof's underside less their plumb depth), or under the roof's underside where there are none; "
       "a ceiling_height given as well is then the highest it goes, flat above that). The room's ceiling height for the rules "
       "(令21条 2.1 m, 令20条の8 の気積) is then the average (volume under it / floor area; room_schedule sloped_ceiling, "
       "sloped_ceiling). Not with no_ceiling. Lane fitout1: 'floor_direction' / 'ceiling_direction': the way the boards of the floor / "
       "a boarded ceiling run: \"x\" (図の左右), \"y\" (図の上下) or degrees from x against the clock (0 to 180); 'floor_start' / "
       "'ceiling_start': where the laying starts: bottom_left, bottom_right, top_left, top_right (the room's corner as the plan "
       "is seen) or center (室の芯から振り分け); \"\" takes one away. Arrows on the construction set's 平面詳細図・天井伏図. One undo step. 'ids' in place of 'id': the same given to several rooms (returns items).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "ids": {"type": "array", "items": {"type": "string"}}, "use": {"type": "string"}, "floor": {"type": "string"},
               "floor_base": {"type": "string"}, "wall_base": {"type": "string"}, "ceiling_base": {"type": "string"},
               "skirting": {"type": "string"}, "cornice": {"type": "string"}, "fittings": {"type": "string"},
               "wall": {"type": "string"}, "ceiling": {"type": "string"}, "ceiling_height": {"type": "number"},
               "ratio_part": {"type": "string"}, "floor_offset": {"type": ["number", "null"]},
               "use_code": {"type": "string"}, "use_name": {"type": "string"}, "kind": {"type": "string"},
               "no_ceiling": {"type": "boolean"}, "ceiling_shape": {"type": "string", "enum": ["flat", "sloped"]},
               "floor_direction": {"type": ["string", "number"]}, "ceiling_direction": {"type": ["string", "number"]},
               "floor_start": {"enum": ["bottom_left", "bottom_right", "top_left", "top_right", "center", ""]},
               "ceiling_start": {"enum": ["bottom_left", "bottom_right", "top_left", "top_right", "center", ""]}}}),
       [](doc::Modeler& m, const json& a) {
         if (!a.contains("ids")) return setRoomFinishOne(m, a);
         json items = json::array();  // lane guidefix1 (不具合 12): the same finishes to several rooms, one undo step
         for (const json& id : a.at("ids")) {
           items.push_back(a);
           items.back().erase("ids");
           items.back()["id"] = id;
         }
         return json{{"items", eachItem(m, json{{"items", items}}, "items", "Room finishes", setRoomFinishOne)}};
       }},
      {"sloped_ceiling",
       "Lane nobori4 (docs/lanes/nobori4.md): how a room's sloped ceiling (set_room_finish ceiling_shape \"sloped\") follows "
       "the roofs over it, worked out as they stand: average (mm from the floor: 令21条2項 平均の高さ = volume / area), "
       "lowest, highest, area_m2, volume_m3, uncovered_m2 (under no roof and with no ceiling height: no ceiling there), "
       "under_beams (some part under 登り梁), pieces (per roof plane: roof, drop = the 登り梁's plumb depth taken off the "
       "roof's underside, flat, area_m2, mean, outline [[x, y]...], plane {a, b, c}: z = a x + b y + c), notes. The roofs "
       "looked at bear above the room's floor and below the next floor level. Read only.",
       SCHEMA({"type": "object", "properties": {"room": {"type": "string"}}, "required": ["room"]}),
       [](doc::Modeler& m, const json& a) {
         const doc::Object* marker = m.document().find(text(a, "room"));
         if (!marker) throw ApiError("Object not found");
         if (!doc::roomFinishOf(*marker).slopedCeiling)
           throw ApiError("この室は勾配天井ではありません（set_room_finish の ceiling_shape \"sloped\" で選びます）");
         const auto c = doc::slopedCeilingOfRoom(m.document(), text(a, "room"));
         if (!c) throw ApiError("勾配天井を出せません：室が閉じていないか、室の上に屋根がありません（roof_info）");
         json pieces = json::array();
         for (const auto& p : c->pieces) {
           json outline = json::array();
           for (const auto& q : p.outline) outline.push_back({std::round(q.X() * 10) / 10, std::round(q.Y() * 10) / 10});
           pieces.push_back({{"roof", p.roof}, {"drop", std::round(p.drop * 10) / 10}, {"flat", p.flat},
                             {"area_m2", p.area / 1e6}, {"mean", std::round(p.mean)}, {"outline", outline},
                             {"plane", {{"a", p.a}, {"b", p.b}, {"c", p.c}}}});
         }
         return json{{"room", text(a, "room")}, {"average", std::round(c->average)}, {"lowest", std::round(c->lowest)},
                     {"highest", std::round(c->highest)}, {"area_m2", c->area / 1e6}, {"volume_m3", c->volume / 1e9},
                     {"uncovered_m2", c->uncovered / 1e6}, {"under_beams", c->underBeams}, {"pieces", pieces},
                     {"notes", c->notes},
                     {"basis", "令第21条（居室の天井の高さ 2.1 m 以上。一室で天井の高さの異なる部分がある場合は平均の高さ）、"
                               "e-Gov 法令検索 で 2026-12-09 に読んだ（令和8年11月24日施行の版）。平均＝天井の下の容積÷床面積"}};
       }},
      {"make_ceilings",
       "Ceilings as boards (docs/123): for each room ('rooms': ids; default all) with a ceiling height "
       "(set_room_finish) and an outline within its wall faces, a board 10 thick whose underside is at that "
       "height above the room's floor (attribute kind=ceiling, room=id). A room's ceiling made before is made "
       "again (call again after moving walls or changing the height). Lane nobori4: a room with ceiling_shape \"sloped\" "
       "gets a board along the roof (sloped_ceiling; attribute ceiling_shape=sloped), made again only by calling this "
       "again (after the roof or the frame changes). Rooms left are named. One undo step.",
       SCHEMA({"type": "object", "properties": {"rooms": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         const auto made = must(m.makeCeilings(a.contains("rooms") ? ids(a, "rooms") : std::vector<doc::ObjectId>{}));
         return json{{"ids", made.made}, {"left", made.left}};
       }},
      {"room_schedule",
       "The room schedule as the walls are now: per room name, level, closed, counted (closed and not sharing "
       "its region), problem, area_centre / area_inner (m2; area_inner null = not evaluated), inner_perimeter "
       "(mm), tag (what is written at its marker on screen and on drawings); totals of the counted rooms "
       "(total_area_inner null when a room's inner area is not evaluated). Not a legal floor area. "
       "include_csv: true adds UTF-8 CSV (BOM).",
       SCHEMA({"type": "object", "properties": {"include_csv": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         const doc::RoomSchedule s = doc::roomSchedule(m.document());
         json rooms = json::array();
         for (const auto& r : s.rows) {
           json row{{"id", r.id}, {"name", r.name}, {"level", r.level}, {"closed", r.closed}, {"counted", r.counted},
                    {"problem", r.problem}, {"tag", doc::roomTagText(r)}, {"use", r.use}, {"floor", r.floor},
                    {"wall", r.wall}, {"ceiling", r.ceiling}, {"ceiling_height", r.ceilingHeight},
                    {"no_ceiling", r.noCeiling},  // docs/lanes/smallrules.md
                    {"ceiling_shape", r.ceilingSloped ? "sloped" : "flat"},  // lane nobori4
                    {"kind", r.kind}, {"kind_given", r.kindGiven},  // A3-5 (docs/lanes/energy2.md)
                    {"daylight_kind", r.daylightKind}, {"daylight_kind_given", r.daylightKindGiven}};  // A3-5 (docs/lanes/intake.md)
           if (r.ceilingSloped)  // lane nobori4: ceiling_height is then the average (令21条2項)
             row["sloped_ceiling"] = {{"average", r.ceilingHeight}, {"lowest", r.ceilingLowest}, {"highest", r.ceilingHighest},
                                      {"volume_m3", r.ceilingVolume / 1e9}};
           if (r.closed) {
             row["area_centre"] = r.centreArea / 1e6;
             row["area_inner"] = r.innerKnown ? json(r.innerArea / 1e6) : json(nullptr);
             row["inner_perimeter"] = r.innerKnown ? json(r.innerPerimeter) : json(nullptr);
           }
           rooms.push_back(row);
         }
         json result{{"rooms", rooms}, {"total_area_centre", s.centreTotal / 1e6},
                     {"total_area_inner", s.innerMissing == 0 ? json(s.innerTotal / 1e6) : json(nullptr)},
                     {"inner_not_evaluated", s.innerMissing}, {"not_counted", s.notCounted}};
         if (a.value("include_csv", false)) result["csv"] = doc::roomScheduleCsv(s);
         return result;
       }},
      {"room_opening_inputs",
       "Read room data and geometrically associated wall-opening candidates for daylight and ventilation review. "
       "Candidates are opening rectangles next to a room's wall segment that face outside air; openings in inner walls "
       "(doors to the next room or the hall) are listed apart as 'not_facing_outside_air' and not counted. Effective areas, "
       "ventilation equipment, and compliance remain unevaluated. Area is m2; dimensions are mm.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto data = doc::roomOpeningInputs(m.document());
         const auto openingJson = [](const doc::OpeningRow& o) {
           return json{{"id", o.openingId}, {"host", o.host}, {"mark", o.mark}, {"kind", o.kind},
                       {"fitting", o.fitting}, {"wall_tagged_inner", o.inner}, {"width_mm", o.width},
                       {"height_mm", o.height}, {"sill_mm", o.sill},
                       {"daylight_factor", o.daylightFactor >= 0 ? json(o.daylightFactor) : json(nullptr)},
                       {"daylight_basis", o.daylightBasis},
                       {"ventilation_m2", o.ventilationM2 >= 0 ? json(o.ventilationM2) : json(nullptr)},
                       {"glass_m2", o.glassM2 >= 0 ? json(o.glassM2) : json(nullptr)},
                       {"veranda", o.veranda},
                       // smallfix5: why it is left out of the daylight (a door without glass); empty: counted
                       {"no_daylight", o.noDaylight}};
         };
         json rooms = json::array(), unmatched = json::array();
         for (const auto& entry : data.rooms) {
           const auto& room = entry.room;
           const doc::RoomDaylightCheck check = doc::roomDaylightCheck(entry);
           json candidates = json::array();
           for (std::size_t index : entry.openingIndices) candidates.push_back(openingJson(data.openings[index]));
           json inner = json::array();  // docs/lanes/permit-gaps.md: doors to the next room / hall, not counted
           for (std::size_t index : entry.innerIndices) inner.push_back(openingJson(data.openings[index]));
           rooms.push_back({{"id", room.id}, {"name", room.name}, {"level", room.level}, {"use", room.use},
               {"closed", room.closed}, {"problem", room.problem},
               {"inner_area_m2", room.counted && room.innerKnown ? json(room.innerArea / 1e6) : json(nullptr)},
               {"ceiling_height_mm", room.ceilingHeight > 0 ? json(room.ceilingHeight) : json(nullptr)},
               {"opening_candidates", std::move(candidates)}, {"not_facing_outside_air", std::move(inner)},
               {"daylight_kind", room.daylightKind}, {"daylight_kind_given", room.daylightKindGiven},  // A3-5
               {"ventilation", room.ventilation},
               {"daylight_comparison", {{"state", check.daylightState}, {"text", check.daylightText}}},
               {"ventilation_comparison", {{"state", check.ventilationState}, {"text", check.ventilationText}}},
               {"mechanical_comparison", {{"state", check.mechanicalState}, {"text", check.mechanicalText}}},
               {"joined_with", room.joinedWith}, {"fan_m3h", room.fanM3h > 0 ? json(room.fanM3h) : json(nullptr)},
               {"fan_unit", room.fanUnit}, {"method", room.ventMethod}, {"air_pressure", room.ventPressure},
               {"capacity", room.ventCapacity}, {"capacity_basis", room.ventCapacityBasis},
               {"hcho_route", room.hchoRoute}, {"open_area_m2", room.hchoOpenM2 >= 0 ? json(room.hchoOpenM2) : json(nullptr)},
               {"shinkabe", room.hchoShinkabe}, {"fire_room", room.fireRoom}, {"whole_house", room.wholeHouse},
               {"kitchen", doc::isKitchenRoom(room)}});
         }
         for (std::size_t index : data.unmatched) unmatched.push_back(openingJson(data.openings[index]));
         return json{{"rooms", std::move(rooms)}, {"unmatched_openings", std::move(unmatched)},
                     {"daylight", "未評価"}, {"natural_ventilation", "未評価"}, {"mechanical_ventilation", "未評価"}};
       }},
      {"permit_checks",
       "Rows of a permit workflow stage (docs/194) read from the model: 'stage' 2 (通り芯: levels, grids, walls "
       "on levels and on the grid, columns and beams on the grid) or 3 (平面: enclosed regions and rooms per "
       "storey, rooms that do not close or share, walls reshaped by hand, openings without a fitting) or 5 (階段, docs/197: "
       "each stair against the sizes for a house's own stair, 令 23-25 read on e-Gov 2026-11-20, the basis and what is not "
       "compared) or 6 (屋根・庇・バルコニー, docs/198: roofs' shape, pitch, eaves and walls standing up to them, canopies, "
       "balconies, the building area) or 7 (耐力壁, docs/199: the wall-quantity comparison and quarter-division balance "
       "per storey and direction, as check_wall_quantity) or 8 (基礎, docs/200: foundation plans and whether they are "
       "current, sills and columns found on supports, as check_foundation and check_foundation_supports), 9 (省エネ・設備, "
       "docs/201: wall build-ups and insulation layers, typed floors and roofs, what is not in the model yet) or 10 "
       "(立面・断面, docs/201: GL, the highest point above it, section cuts, the elevations' orientation), 11 (一式の突合せ, "
       "docs/202: rows left per stage, unlike openings under one hand-given mark, rooms sharing a name) or 12 (申請用出力, "
       "docs/202: the permit output on hold and why, and the stages a person marked), 1 (敷地: boundary, north, road, "
       "ground, zone) or 4 (居室: per room the daylight, ventilation and mechanical comparison; docs/212). Each row: "
       "item, state (未入力 / 入力済み / 要確認 / 要修正 / 階待ち / 通り芯待ち), details, targets (object ids), "
       "attention. 'confirmation' (docs/212): a person's mark on the stage, state 未確認 / 確認済み / 要再確認 (the "
       "rows changed since; 'changed' names them), on, by, note. What is found or missing only; never a legal judgement. "
       "Lane calls1: 'stages': [1, 2, ...] (instead of 'stage') answers {stages: [one answer per stage, as above]} in ONE call. "
       "Lane mcpwalk1: no arguments = every stage, the rows left to do only (as brief). 'title' names the stage; a row's 'command' "
       "is the command that answers it (find_commands {names} describes it).",
       SCHEMA({"type": "object", "properties": {"stage": {"type": "integer", "minimum": 1, "maximum": 12},
               "stages": {"type": "array", "items": {"type": "integer", "minimum": 1, "maximum": 12}}}}),
       [](doc::Modeler& m, const json& a) { return permitChecksRows(m, a); }},
      {"ground_level_table",
       "docs/288: the ground level (地盤面, 建築基準法施行令 第2条第2項 read on e-Gov 2026-11-26) from the measured "
       "contact perimeter (set_site_ground): per edge the horizontal length, the heights at its ends (from the datum), "
       "their average and length x average; 'level_m' = sum(L x h) / sum(L). 'state' 未入力 / 要確認 (perimeter, points or "
       "placement do not hold: 'problem') / 算出 / 区分が必要 (the heights differ by more than 3 m: the division into "
       "parts within 3 m is the designer's; 'level_m' is then the whole average, for reference). A4-1: with the "
       "designer's parts (set_ground_zones) the state is 区分ごとに算出, 区分の高低差が 3 m を超える (a part over 3 m) or "
       "区分を確認 (the parts no longer fit: 'problem'), and 'zones' gives each part's name, state, spans, length_m, "
       "low_m, high_m, range_m and level_m (when within 3 m), level_z_mm with datum_z; 'zones_unused' when the whole "
       "is within 3 m. How the heights use the parts' levels is not settled (permit_checks stage 10: 未評価). Also as 'csv'; the "
       "drawing set carries it as the sheet 地盤面算出表 after the site plan. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto study = doc::groundLevelStudy(m.document());
         const auto table = doc::groundLevelTable(study);
         json out = {{"state", study.state}, {"problem", study.problem}, {"datum", study.datum}, {"source", study.source},
                     {"rows", table.rows}, {"notes", table.notes}, {"csv", doc::tableCsv(table)},
                     {"basis", doc::kGroundLevelLaw}};
         if (study.report) {
           out["level_m"] = study.levelMm / 1000.0;
           out["low_m"] = study.lowMm / 1000.0;
           out["high_m"] = study.highMm / 1000.0;
           out["range_m"] = study.rangeMm() / 1000.0;
           out["perimeter_m"] = study.report->lengthMm / 1000.0;
         }
         if (study.levelZ) out["level_z_mm"] = *study.levelZ;
         if (study.glZ) out["gl_z_mm"] = *study.glZ;
         if (study.levelZ && study.glZ) out["gl_minus_level_mm"] = *study.glZ - *study.levelZ;
         if (study.zoned()) {  // A4-1
           json zones = json::array();
           for (const auto& z : study.zones) {
             json row = {{"name", z.name}, {"state", z.state}, {"spans", z.spans}, {"length_m", z.lengthMm / 1000.0},
                         {"low_m", z.lowMm / 1000.0}, {"high_m", z.highMm / 1000.0}, {"range_m", z.rangeMm() / 1000.0}};
             if (z.state == "算出") row["level_m"] = z.levelMm() / 1000.0;
             if (z.levelZ) row["level_z_mm"] = *z.levelZ;
             zones.push_back(std::move(row));
           }
           out["zones"] = std::move(zones);
         }
         if (study.zonesUnused) out["zones_unused"] = true;
         return out;
       }},
      {"energy_document_review",  // docs/lanes/energy3.md (A3-2 段4)
       "Read only (A3-2 段4): the 省エネ適判's documents (建築物省エネ法施行規則 第3条第1項の表 （い）項, and （は）項 機器表 for a "
       "dwelling) held up against the drawing set made now and the model. 'rows' [{group, document 図書, matter 明示すべき事項 "
       "(the rule's words), state (shown 明示あり / missing 抜け / check 要確認 / outside アプリ外 / if_used 該当時), state_label, "
       "where (sheets, or the 機器表's 位置 under 第3条第2項), fix (what to give, in words), screen, command (the command "
       "that gives it), targets}], counts shown / missing / to_check, 'required' (false for 仕様基準: no 適判, 規則第2条第1項第1号イ; and for a 新3号 building by an architect, 法第11条第1項). "
       "Names and inputs matched only: the 判定機関 decides. Nothing is sent anywhere. It makes the whole drawing set to look at: a minute or two.",
       SCHEMA({"type": "object", "properties": {"scale": {"type": "number"}}}),
       [](doc::Modeler& m, const json& a) {
         doc::DrawingSetSpec setSpec;
         setSpec.scale = numberOr(a, "scale", 100.0);
         setSpec.cache = apiDrawingSetCache();  // lane f6: the views kept while only the papers' hand work changes
         const auto set = doc::drawingSet(m.document(), setSpec);
         json out = json::parse(doc::energyDocumentReviewJson(doc::energyDocumentReview(m.document(), set ? &*set : nullptr)));
         if (!set) out["drawing_set_error"] = set.error();
         return out;
       }},
      {"permit_intake_review",
       "docs/286: the Yokohama intake forms held up against the model. 'rows': each 図書の種類 of 様式1-2 "
       "(意匠・設備受付チェックシート, section 4) and 様式2 (構造受付チェックシート, table 2/3) with form, group "
       "(表1（い） ...), kind, need (必要 / 該当時 / 特定木造建築物を除き必要 / 構造の規定・ルートによる / 添付の協力依頼), "
       "state (図面あり / 要確認 / 図面一式にない / 該当時に確認 / アプリ外 / 図面一式を確認できない / 添付不要: a 特定木造建築物's framing plans and 軸組図, lane submitset), sheets "
       "(\"A-04 1FL 平面図\" ... from the drawing set made now; 'purpose' all / submit / keep as export_drawing_set, lane submitset), note. 'fee' (様式3): with 'whole_floor_for_fee' true "
       "(the person says a single new building's whole floor area is the application part, 第三面 11 欄イ) the "
       "area (m2, 2 decimals), the bracket and the fee in yen (①, the route-2 addition ② not included), state 未選択 / "
       "工事種別を確認 / 床面積を確認 / 候補 / 区分の境界を確認. Names matched, not contents: the sheets' boxes stay the "
       "designer's; never a legal judgement. 'source' names the form versions. Rows of 様式1-2 sections 1, 2, 5 and 6 "
       "(概要書, 消防同意, 協定等届出, 委任状, 工事監理者, 構造適判, 省エネ適判) are read from the project outline as "
       "candidates. 'drawing_list': each sheet with the 図書の種類 it stands for (様式1-2 別紙), also as CSV. "
       "docs/394: fee.inspections: the interim inspection (when the outline names a 特定工程), the completion inspection "
       "(after it or without it) and the energy review's addition for a detached house, each {item, bracket, fee_yen, "
       "applies, basis}, from the site's region's ordinance; 'change_area_m2' / 'change_added_m2' (a change of plan: the "
       "changed part and the floor area it adds) give fee.change. Lane smallfix7: 'attachment_exemption': the documents a "
       "新3号 building (法第6条第1項第3号) designed by a 建築士 need not attach (法第6条の4第1項第3号, 令第10条第3号・第4号, "
       "施行規則 第1条の3 第5項第2号 表二), {state 適用 / 候補 (class from the model only) / 要確認 / 適用しない, summary, "
       "building_class (input), building_class_from_model with model_basis (storeys, floor area), architect_designed (input), "
       "rule, reasons, plans_need_not_show, documents [{kind, state 添付不要 / 一部添付不要 / 添付が要る, basis, sheets}], "
       "citation}; set the class and the 建築士 with set_project_outline building_class (1/2/3) and architect_designed "
       "(yes/no): never guess them. The rows of those kinds carry it in their note.",
       SCHEMA({"type": "object", "properties": {"whole_floor_for_fee": {"type": "boolean"}, "scale": {"type": "number"},
               "change_area_m2": {"type": "number"}, "change_added_m2": {"type": "number"},
               "purpose": {"enum": ["all", "submit", "keep"]}}}),
       [](doc::Modeler& m, const json& a) {
         doc::DrawingSetSpec setSpec;
         setSpec.scale = numberOr(a, "scale", 100.0);
         setSpec.purpose = permitPurpose(m, a);  // lane submitset (F-20: the project's choice by default): the sheet numbers of the set chosen
         if (!doc::validDrawingSetPurpose(setSpec.purpose)) throw ApiError("'purpose': all, submit or keep");
         setSpec.cache = apiDrawingSetCache();  // lane f6: the views kept while only the papers' hand work changes
         const auto set = doc::drawingSet(m.document(), setSpec);
         const auto review = doc::intakeReview(m.document(), set ? &*set : nullptr, set ? std::string() : set.error(),
                                               a.value("whole_floor_for_fee", false));
         json rows = json::array();
         for (const auto& r : review.rows)
           rows.push_back({{"form", r.form}, {"group", r.group}, {"kind", r.kind}, {"need", r.need}, {"state", r.state},
                           {"sheets", r.sheets}, {"note", r.note}});
         const auto& f = review.fee;
         json fee = {{"state", f.state}, {"note", f.note}};
         if (f.known) {
           fee["area_m2"] = f.area;
           fee["bracket"] = f.bracket;
           fee["fee_yen"] = f.fee;
         }
         // docs/394 (A5-4)
         const auto line = [](const doc::IntakeFee::Line& l) {
           return json{{"item", l.item}, {"bracket", l.bracket}, {"fee_yen", l.fee}, {"applies", l.applies}, {"basis", l.basis}};
         };
         fee["inspections"] = json::array();
         for (const auto& l : f.inspections) fee["inspections"].push_back(line(l));
         if (a.contains("change_area_m2") || a.contains("change_added_m2")) {
           const auto change = doc::changeOfPlanFee(m.document(), numberOr(a, "change_area_m2", 0.0), numberOr(a, "change_added_m2", 0.0));
           if (!change) throw ApiError("計画の変更の手数料を出せません（敷地の地域の手数料のデータが無いか、面積が 0 以下）");
           fee["change"] = line(*change);
         }
         json list = json::array();
         for (const auto& d : review.drawingList) list.push_back({{"number", d.number}, {"name", d.name}, {"kinds", d.kinds}});
         json out = {{"rows", std::move(rows)}, {"fee", std::move(fee)}, {"source", review.source},
                     {"drawing_list", std::move(list)}, {"drawing_list_csv", doc::tableCsv(doc::intakeDrawingList(review))},
                     {"forms_url", doc::regionOf(m.document()) ? doc::regionOf(m.document())->intakeFormsSource.url : std::string()},
                     {"region", review.region}};
         if (!review.drawingError.empty()) out["drawing_error"] = review.drawingError;
         // Lane smallfix7: 新3号・建築士の設計 → the documents not to attach.
         const auto& e = review.exemption;
         json documents = json::array();
         for (const auto& d : e.documents)
           documents.push_back({{"kind", d.kind}, {"state", d.state}, {"basis", d.basis}, {"sheets", d.sheets}});
         out["attachment_exemption"] = {
             {"state", e.state}, {"summary", e.summary}, {"building_class", e.buildingClass.input},
             {"building_class_from_model", e.buildingClass.model}, {"model_basis", e.buildingClass.modelBasis},
             {"effective_class", e.effectiveClass}, {"architect_designed", e.architect}, {"rule", e.rule},
             {"reasons", e.reasons}, {"plans_need_not_show", e.notShown}, {"documents", std::move(documents)},
             {"citation", e.citation}};
         return out;
       }},
      {"intake_sheets",
       "A5-3 (docs/lanes/intake.md): the site's region's intake forms (横浜市: 受付チェックシート 様式1-2・様式2, "
       "手数料算定表 様式3) filled in from the case and compared with what goes with them. 'entries': each field as the "
       "form names it {form, field, line (where in the form's text), value (what to write), from, against (the "
       "application form's value, the drawing set's sheets), state (一致 / 記入 / 食い違い / 未記入 / 要確認), note, fix "
       "{screen, key, command, label}: where to put it right (command set_project_outline with key, set_site_region, "
       "area_table, permit_intake_review ...)}; counts mismatches / missing / to_check. 'whole_floor_for_fee' and "
       "'scale' and 'purpose' (all / submit / keep: the sheet numbers of that set, lane submitset) as permit_intake_review (the same fee and rows). A region without the forms in its data gives one 要確認 "
       "entry and the fee fields. Never a legal judgement: the forms' boxes stay the designer's.",
       SCHEMA({"type": "object", "properties": {"whole_floor_for_fee": {"type": "boolean"}, "scale": {"type": "number"},
               "purpose": {"enum": ["all", "submit", "keep"]}}}),
       [](doc::Modeler& m, const json& a) {
         doc::DrawingSetSpec setSpec;
         setSpec.scale = numberOr(a, "scale", 100.0);
         setSpec.purpose = permitPurpose(m, a);  // lane submitset (F-20: the project's choice by default)
         if (!doc::validDrawingSetPurpose(setSpec.purpose)) throw ApiError("'purpose': all, submit or keep");
         setSpec.cache = apiDrawingSetCache();  // lane f6: the views kept while only the papers' hand work changes
         const auto set = doc::drawingSet(m.document(), setSpec);
         const auto sheets = doc::intakeSheets(m.document(), set ? &*set : nullptr, set ? std::string() : set.error(),
                                               a.value("whole_floor_for_fee", false));
         json entries = json::array();
         for (const auto& e : sheets.entries)
           entries.push_back({{"form", e.form}, {"field", e.field}, {"line", e.line}, {"value", e.value}, {"from", e.from},
                              {"against", e.against}, {"state", e.state}, {"note", e.note},
                              {"fix", {{"screen", e.fix.screen}, {"key", e.fix.key}, {"command", e.fix.command},
                                       {"label", e.fix.label}}}});
         return json{{"region", sheets.region}, {"source", sheets.source}, {"forms", sheets.forms},
                     {"entries", std::move(entries)}, {"mismatches", sheets.mismatches}, {"missing", sheets.missing},
                     {"to_check", sheets.toCheck}};
       }},
      {"set_equipment",

       "docs/224: the building's equipment for the energy documents, as the person gives it (the whole list "
       "replaced; [] takes all away): 'items' [{kind: heating_cooling | ventilation | hot_water | lighting | solar | "
       "other, name (required), model, value (性能値 as the catalogue writes it, e.g. \"エネルギー消費効率区分（い）\", "
       "\"JIS効率 3.8\"), count (default 1), source}]. Only what the person said: never guess a maker, model or value. "
       "One undo step. list_equipment reads them; drawn as the 機器表 on the insulation sheets. docs/lanes/energy3.md "
       "(規則第3条 表（は）, 省エネ適判の機器表): 'location' 位置 (e.g. \"LDK 壁付け\", \"屋外 北側\") and 'control' 制御方法 "
       "(e.g. \"リモコン（温度・時間）\", \"人感センサー\", \"24時間連続運転\"); kinds solar_hot_water 太陽熱給湯 and "
       "water_saving 節湯器具 (種別・位置・数). 'differs' (lane energyfix): how the table disagrees with the devices on the "
       "plans (ventilation / hot_water: count, rooms); ask which is right. energy_document_review shows what the 適判 documents still lack.",
       SCHEMA({"type": "object", "properties": {"items": {"type": "array", "items": {"type": "object", "properties": {
                   "kind": {"enum": ["heating_cooling", "ventilation", "hot_water", "lighting", "solar", "other",
                                     "solar_hot_water", "water_saving"]},
                   "name": {"type": "string"}, "model": {"type": "string"}, "value": {"type": "string"},
                   "count": {"type": "integer"}, "source": {"type": "string"}, "location": {"type": "string"},
                   "control": {"type": "string"}}, "required": ["kind", "name"]}}},
               "required": ["items"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::Modeler::EquipmentItem> items;
         for (const auto& j : a.at("items")) {
           doc::Modeler::EquipmentItem e;
           e.kind = j.at("kind").get<std::string>();
           e.name = j.at("name").get<std::string>();
           e.model = j.value("model", std::string());
           e.value = j.value("value", std::string());
           e.source = j.value("source", std::string());
           e.count = j.value("count", 1);
           e.location = j.value("location", std::string());  // docs/lanes/energy3.md
           e.control = j.value("control", std::string());
           items.push_back(std::move(e));
         }
         must(m.setEquipment(items));
         json result{{"count", items.size()}};
         for (const auto& d : doc::equipmentMismatches(m.document())) result["differs"].push_back(d.text);  // lane energyfix
         return result;
       }},
      {"set_vicinity_map",
       "docs/233: where the vicinity map (付近見取図) of the drawing set is centred: 'lat', 'lon' (WGS84 degrees, the site; "
       "Japan only), 'zoom' (tile zoom 14-18, default 16), 'layer' (std 標準地図 / pale 淡色地図 / seamlessphoto 写真, default "
       "std); 'marks' (docs/235): landmarks [{name, lat, lon}] up to 20, written on the map (A6-4: names put where they "
       "touch no other; a road's name with a second point on the road 'lat2', 'lon2' is written along it); 'clear' true "
       "takes it away. A6-4: 'move_site_m' [east, north] (metres) moves the position so the site sits that far from where "
       "it was (the person saw it off on the map); with it, lat / lon / zoom / layer / marks not given stay as they are. "
       "Only positions the person gave: never look one up from an address or a name. The app "
       "fetches 国土地理院's tiles when it writes the drawing set (the position is sent to 国土地理院); 標準地図・淡色地図 are "
       "基本測量成果: whether an application is needed is the person's to check. One undo step.",
       SCHEMA({"type": "object", "properties": {"lat": {"type": "number"}, "lon": {"type": "number"},
               "zoom": {"type": "integer"}, "layer": {"enum": ["std", "pale", "seamlessphoto"]}, "clear": {"type": "boolean"},
               "marks": {"type": "array", "items": {"type": "object", "properties": {"name": {"type": "string"},
                         "lat": {"type": "number"}, "lon": {"type": "number"}, "lat2": {"type": "number"},
                         "lon2": {"type": "number"}}, "required": ["name", "lat", "lon"]}},
               "move_site_m": {"type": "array", "items": {"type": "number"}, "minItems": 2, "maxItems": 2}}}),
       [](doc::Modeler& m, const json& a) {
         if (a.value("clear", false)) {
           must(m.clearVicinityMap());
           return json{{"cleared", true}};
         }
         std::vector<doc::VicinityMark> marks;
         for (const auto& j : a.value("marks", json::array())) {
           doc::VicinityMark mark{j.at("name").get<std::string>(), j.at("lat").get<double>(), j.at("lon").get<double>()};
           if (j.contains("lat2") || j.contains("lon2")) {  // A6-4: a road
             mark.road = true;
             mark.lat2 = j.value("lat2", 0.0);
             mark.lon2 = j.value("lon2", 0.0);
           }
           marks.push_back(std::move(mark));
         }
         if (a.contains("move_site_m")) {  // A6-4 (docs/lanes/intake.md)
           const auto current = doc::vicinityMapOf(m.document());
           if (!current) throw ApiError("付近見取図の位置がまだありません（lat・lon で入れてから動かします）");
           const json& move = a.at("move_site_m");
           if (!move.is_array() || move.size() != 2 || !move[0].is_number() || !move[1].is_number())
             throw ApiError("move_site_m は [東へ m, 北へ m] です");
           doc::VicinityMap base = *current;
           if (a.contains("lat")) base.lat = number(a, "lat");
           if (a.contains("lon")) base.lon = number(a, "lon");
           const auto moved = doc::vicinityMoved(base, move[0].get<double>(), move[1].get<double>());
           must(m.setVicinityMap(moved.lat, moved.lon, a.value("zoom", current->zoom), textOr(a, "layer", current->layer),
                                 a.contains("marks") ? marks : current->marks));
         } else {
           must(m.setVicinityMap(number(a, "lat"), number(a, "lon"), a.value("zoom", 16), textOr(a, "layer", "std"), marks));
         }
         const auto map = doc::vicinityMapOf(m.document());
         const auto tiles = doc::vicinityTiles(*map);
         json urls = json::array();
         for (const auto& t : tiles.tiles) urls.push_back(t.url);
         return json{{"tiles", std::move(urls)}, {"metres_per_pixel", tiles.metresPerPixel},
                     {"attribution", doc::vicinityAttribution(map->layer)}};
       }},
      {"list_equipment",
       "docs/224: the equipment given with set_equipment, in order, with each kind's label.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         json out = json::array();
         for (const auto& e : doc::Modeler::equipmentOf(m.document())) {
           std::string label = e.kind;
           for (const auto& [key, text] : doc::Modeler::equipmentKinds())
             if (key == e.kind) label = text;
           out.push_back({{"kind", e.kind}, {"label", label}, {"name", e.name}, {"model", e.model}, {"value", e.value},
                          {"count", e.count}, {"source", e.source}, {"location", e.location}, {"control", e.control}});
         }
         return json{{"items", std::move(out)}};
       }},
      {"list_devices",  // docs/lanes/mcp-thick.md
       "Read only (docs/lanes/mcp-thick.md): the devices placed with place_device (detectors, fans, range hoods, vents, "
       "water heaters, hatches, undercuts, cooking appliances), each with the keys place_device / change_device take: id, "
       "kind (and its legend 'label'), position [x, y, z], airflow [x, y] or null, note, mount, fuel, heat, sealed, hood, "
       "flow_m3h, flow_source; and 'room' {id, name, level} the closed room of its storey it is in (null: none). "
       "Lane light1: the lights, switches, outlets and air conditioners also height, count, earth, weatherproof, product, front, "
       "guide (true: its height or count is still 目安), switches (a light's) and letters (イ・ロ…). "
       "'kind' filters by kind. (list_equipment is the energy documents' 機器表, set_equipment.)",
       SCHEMA({"type": "object", "properties": {"kind": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         json all = devicesJson(m.document());
         if (!a.contains("kind")) return json{{"devices", all}};
         const std::string kind = text(a, "kind");
         json some = json::array();
         for (const json& d : all)
           if (d.at("kind") == kind) some.push_back(d);
         return json{{"devices", some}};
       }},
      {"set_structural_materials",
       "docs/291: the structural timber's material and grade per member role, as the person gives them (the whole "
       "list replaced; [] takes all away): 'items' [{role (a timber role of get_construction_guide, e.g. sill, column, "
       "stud, floor_beam, brace, rafter, or 'default' for every role not given; not fascia / roof_sheathing: theirs is generate_frame roof_parts' material), material (樹種等, required), grade "
       "(等級・規格, e.g. \"E70 機械等級区分 JAS\"), moisture (含水率, e.g. \"D20\"), treatment (防腐・防蟻の措置, e.g. "
       "\"加圧注入 K3\"), source}] (docs/373: moisture and treatment). Only what the person said: never guess a species or grade. "
       "One undo step. structural_material_table reads the 使用構造材料一覧表 (also in the drawing set).",
       SCHEMA({"type": "object", "properties": {"items": {"type": "array", "items": {"type": "object", "properties": {
                   "role": {"type": "string"}, "material": {"type": "string"}, "grade": {"type": "string"},
                   "moisture": {"type": "string"}, "treatment": {"type": "string"},
                   "source": {"type": "string"}}, "required": ["role", "material"]}}}, "required": ["items"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::Modeler::StructuralMaterial> items;
         for (const auto& j : a.at("items"))
           items.push_back({j.at("role").get<std::string>(), j.at("material").get<std::string>(),
                            j.value("grade", std::string()), j.value("source", std::string()),
                            j.value("moisture", std::string()), j.value("treatment", std::string())});
         if (const auto done = m.setStructuralMaterials(items); !done) throw ApiError(done.message());
         return json{{"items", items.size()}};
       }},
      // Lane rebarloft (docs/lanes/rebarloft.md): 小屋裏物置.
      {"set_attic_storages",
       "docs/lanes/rebarloft.md: the 小屋裏物置 (attic storage, ロフト), all replaced ({} or items [] takes them away): items "
       "[{name, level (the storey it is used from: a level's name, e.g. 2FL), outline [[x,y],...] (plan mm), floor_z (its floor, world "
       "mm), h_max (最高の内法高さ mm), h_avg (内法高さの平均 mm), access ladder | fixed_stair, stair_area_m2 (a fixed stair's plan "
       "area, counted in the storage's), window_area_m2, wall_floor? (the wall quantity's storey id; else 2FL → 2F)}], eighth_zero "
       "(default true: a = 0 when the storages are 1/8 of the storey's floor area or less, 「零とすることができる」), source. One undo "
       "step. attic_storages reads them back with the checks: 住指発第682号 (1.4 m, 1/2: not a storey), the region's handling for "
       "the floor area (横浜市: 神奈川県建築基準法取扱基準 第6章: windows 1/20, fixed stair), 告示1100号 第三 第2項 (a = h/2.1 × A "
       "added to the wall quantity of its storey and the ones under it). side_parts: the 四分割法 side parts take the part of "
       "each storage over them (\"covered\", the default: the owner's reading, 2026-12-05) or the storey's whole a (\"whole\": the "
       "notice's words as they stand, on the safe side). Never guess heights.",
       // docs/lanes/rebarloft.md: side_parts (告示1100号 第四 一号の読み)
       SCHEMA({"type": "object", "properties": {"items": {"type": "array"}, "eighth_zero": {"type": "boolean"},
               "side_parts": {"type": "string", "enum": ["covered", "whole"]},
               "source": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         if (const auto done = doc::setAtticStorages(m, a.dump()); !done.ok()) throw ApiError(done.message());
         return json::parse(doc::atticStoragesJson(m.document()));
       }},
      {"set_sheet_scales",
       "Lane hfinish (docs/406 その 11 の 1): the drawing set's scale per kind of sheet or per sheet, kept with the project (one "
       "undo step; the File menu's 図面一式の縮尺 is the same). 'scales': {key: n} with key a kind (site 配置図 (default 1:200), "
       "plan 平面図, elevation 立面図, section 断面図, bracing 耐力壁配置図, column_joints 柱頭柱脚金物算定平面図, insulation "
       "断熱範囲図 (each default: the set's scale, 1:100), framing 伏図, frame_elevation 軸組図 (default 1:50; a one-storey "
       "house's 伏図 that does not fit its paper whole at 1:50: whole at 1:60 when it fits so)) or a sheet's name "
       "as the set names it (「2FL 平面図」: that sheet only, before its kind); n the scale's denominator, one of 1 2 5 10 20 30 50 60 "
       "100 150 200 250 300 400 500 600 1000; null puts the key back to its default. 'default': true puts all back first. "
       "Words and marks keep their size on the paper at any scale. A drawing that does not fit its paper at the scale chosen "
       "is drawn at the next smaller one and its sheet's notes say so (render_drawing_set's sheet notes). Returns what "
       "sheet_scales returns.",
       SCHEMA({"type": "object", "properties": {"scales": {"type": "object"}, "default": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         if (const auto done = doc::setSheetScales(m, a.dump()); !done.ok()) throw ApiError(done.message());
         return json::parse(doc::sheetScalesJson(m.document()));
       }},
      {"sheet_scales",
       "Lane hfinish: the drawing set's scales now: per kind (key, name, scale, default, given) and the sheets chosen by name, "
       "with the scales offered. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::sheetScalesJson(m.document())); }},
      {"attic_storages",
       "docs/lanes/rebarloft.md: the 小屋裏物置 put with set_attic_storages, each with its area (counted_m2 with a fixed stair), "
       "the storey's floor area, not_a_storey (住指発第682号), floor_area_handling (値の内 / 要確認 / 未評価: the region's handling), "
       "lines (the comparisons), to_check (見る事), wall {a, zeroed, basis} (告示1100号 第三 第2項). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::atticStoragesJson(m.document())); }},
      {"set_foundation_ground",
       "docs/308: the ground survey's results for the 基礎・地盤説明書, as the person gives them (all replaced; "
       "{} takes them away): survey_method (e.g. スクリューウエイト貫入試験), survey_date, soil, allowable_kn_m2 (地盤の長期許容応力度, "
       "after improvement when improved), basis (how it was found), improvement (なし or the method), frost_depth_mm, "
       "source (the survey report, required when anything is given). Never guess a bearing value. Lane ground1: sws {text (the report's table "
       "pasted, or rows [{depth_mm, wsw_kn, nsw | half_turns, sinks}]), base_depth_mm (the foundation's bottom under GL), step_cm (25)} -> read sws_study "
       "for qa and the layers that sank; settlement_review {text, source} records the 沈下の検討 a person made; improvement_detail {type "
       "surface|column|small_steel_pile|replacement, diameter_mm, length_mm, thickness_mm, depth_mm, spacing_mm, count, design (the improvement "
       "design's name; recorded, never judged)}. These three keep what is there when absent ({} takes one away). One undo step. "
       "foundation_ground_table reads the statement (also in the drawing set).",
       SCHEMA({"type": "object", "properties": {"survey_method": {"type": "string"}, "survey_date": {"type": "string"},
               "soil": {"type": "string"}, "allowable_kn_m2": {"type": "number"}, "basis": {"type": "string"},
               "improvement": {"type": "string"}, "frost_depth_mm": {"type": "number"}, "source": {"type": "string"},
               "sws": {"type": "object"}, "improvement_detail": {"type": "object"}, "settlement_review": {"type": "object"}}}),
       [](doc::Modeler& m, const json& a) {
         doc::FoundationGround g = doc::foundationGroundOf(m.document());  // lane ground1: sws / improvement_detail / settlement_review keep what is there when absent ({} takes it away)
         std::string error;
         if (a.contains("sws")) {
           g.sws = doc::normalizeSws(a.at("sws").dump(), error);
           if (!error.empty()) throw ApiError(error);
         }
         if (a.contains("improvement_detail")) {
           g.improvementDetail = doc::normalizeImprovementDetail(a.at("improvement_detail").dump(), error);
           if (!error.empty()) throw ApiError(error);
         }
         if (a.contains("settlement_review")) {
           const json& r = a.at("settlement_review");
           if (r.is_object() && !r.empty()) {
             if (!r.contains("text") || !r.at("text").is_string() || r.value("source", std::string()).empty())
               throw ApiError("settlement_review は {text（沈下の検討の記録）, source（出どころ）} です");
             g.settlementReview = json{{"text", r.at("text")}, {"source", r.at("source")}}.dump();
           } else g.settlementReview.clear();
         }
         g.surveyMethod.clear(), g.surveyDate.clear(), g.soil.clear(), g.basis.clear(), g.improvement.clear(), g.source.clear();
         g.allowableKNm2.reset(), g.frostDepthMm.reset();  // the older keys are replaced as before
         g.surveyMethod = a.value("survey_method", std::string());
         g.surveyDate = a.value("survey_date", std::string());
         g.soil = a.value("soil", std::string());
         if (a.contains("allowable_kn_m2")) g.allowableKNm2 = number(a, "allowable_kn_m2");
         g.basis = a.value("basis", std::string());
         g.improvement = a.value("improvement", std::string());
         if (a.contains("frost_depth_mm")) g.frostDepthMm = number(a, "frost_depth_mm");
         g.source = a.value("source", std::string());
         if (const auto done = m.setFoundationGround(g); !done) throw ApiError(done.message());
         return json{{"ok", true}};
       }},
      {"sws_study",
       "docs/lanes/ground1.md: the SWS (スクリューウエイト貫入試験) table given with set_foundation_ground sws {text (the report's table pasted: "
       "depth, Wsw, half turns Na per step or Nsw per metre, 自沈), base_depth_mm (the foundation's bottom under GL), step_cm (default 25)}: qa "
       "by 平13国交告第1113号 第2 (3) 式 (qa = 30 + 0.6 Nsw, Nsw the mean over the 2 m under the base, a "
       "reading over 150 counts as 150), the formula and the rows used, and the layers that sank, each with applies / why by the notice's ただし書 (within 2 m under the base at 1 kN or less, over 2 m to 5 m at "
       "500 N or less; an unknown load or base depth applies): a 沈下の検討 is then asked, 未判定 until set_foundation_ground "
       "settlement_review {text, source} records it. below: what the table does not reach of the 5 m. The qa stands in where the person "
       "gave no allowable_kn_m2 and the ground is not improved (foundation_ground_table says so). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::swsStudyJson(doc::foundationGroundOf(m.document()))); }},
      {"set_ground_stress",
       "docs/lanes/ground2.md: the inputs of the allowable stresses of the ground, the rebar and the concrete (令93・90・91条 and their notices) and "
       "of the contact pressure (接地圧). Sections, each replaced when named, kept when absent, taken away by {} or null; one with a value needs "
       "its source: ground {use given | table | soil_test | plate_test | sws (which value the pressure is compared with; \"\" = by itself: the "
       "allowable_kn_m2 of set_foundation_ground, else the only one there is), liquefaction none | possible with liquefaction_source, table {row, source} "
       "(令93条's table: ground_stress choices.ground_rows), soil_test {c_kn_m2, phi_deg, gamma1_kn_m3, gamma2_kn_m3, df_m, b_m, l_m, shape other | "
       "circle, theta_long_deg, theta_short_deg, source}, plate_test {yield_kn_m2, ultimate_kn_m2, soil dense_sand | sand | clay, gamma2_kn_m3, "
       "df_m, source}, given_short {kn_m2, source}} (its groups likewise kept when absent), rebar {grade SD295A ..., source} and concrete {fc_n_mm2, "
       "lightweight, fc_cap_n_mm2, source} (absent: the 配筋 of generate_foundation), loads {building_long_kn, building_short_kn (over the foundation), "
       "foundation_kn | concrete_unit_kn_m3, soil_kn (on a strip's footing), source, parts [{name, area_m2, long_kn, short_kn, source}]}. The SWS table is "
       "set_foundation_ground's. Never guess a test's value, a weight or a kind of ground. One undo step; answers ground_stress.",
       SCHEMA({"type": "object", "properties": {"ground": {"type": ["object", "null"]}, "rebar": {"type": ["object", "null"]},
               "concrete": {"type": ["object", "null"]}, "loads": {"type": ["object", "null"]}}}),
       [](doc::Modeler& m, const json& a) {
         const auto text = doc::groundStressText(m.document().settings().groundStress, a.dump());
         if (!text) throw ApiError(text.error());
         if (const auto done = m.setGroundStress(*text); !done) throw ApiError(done.message());
         return json::parse(doc::groundStressReport(m.document()));
       }},
      {"ground_stress",
       "docs/lanes/ground2.md: the allowable stresses, long and short, from the law's text: the ground (令93条's table, 平13国交告1113号 第2 (1)(2)(3)項 "
       "from the tests given), the rebar (令90条・平12建告2464号), the concrete (令91条・平12建告1450号), and the contact pressure (the weights / the area the "
       "model's strip or mat foundation touches the ground with) compared with the ground's: 参考値内 / 参考値を超える / 未入力 / 未評価 / 要確認 / 対象外. Rows with "
       "their basis, choices (the rows and grades to choose from), notes, sources. 参考値 only, never a verdict; the bending and shear of the "
       "slab, footing and stem are not checked. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::groundStressReport(m.document())); }},
      {"set_site_drainage",
       "docs/369 (A8-4): what the site plan (配置図) shows of the site's drainage and safety, as the person gives it (all "
       "replaced; {} takes it away): 'points' [{kind sewage_basin 汚水ます / rain_basin 雨水ます / public_basin 公共ます / "
       "manhole / downspout 竪樋 (lane rule13b), at [x, y] mm, name, note; for the work (lane refcompare5, the 外構図 and its "
       "tables only): size (words, e.g. φ150), depth_mm 地盤面からの深さ, top_mm 天端の高さ and invert_mm 管底の高さ from the drawings' ±0 (under it: "
       "less than 0; two on one route give its fall, 要確認 beside a slope that differs, or uphill; lane exterior3: one given and the routes' "
       "slopes give the others', marked （計算）), cover ふた}], 'rain_outlet' 雨水の放流先 (e.g. 道路側溝, "
       "敷地内浸透; lane rule13b: with roofs in the model, stage 1 and the site plan name the 竪樋・雨水ます・雨水管・放流先 not "
       "given as 未入力), 'routes' [{kind sewage / rain / combined, points [[x, y], ...] from upstream to "
       "downstream, pipe (e.g. VUφ100), slope (e.g. 1/100)}], 'sewers' [{points, label}] the public sewer main in the "
       "road, 'retaining_walls' [{points, height_mm, structure, existing, note}] or 'no_retaining_wall': true, and "
       "'source' (下水道台帳・現況測量図など, required with anything). 規則第1条の3 表一 配置図 (擁壁・下水管・ためます・"
       "排出経路) and 表五（三）(法31条: 排水ますと公共下水道の位置). Drawn on the site plan; not a judgement of the "
       "drainage design. One undo step. Lane septic (docs/lanes/septic.md): 'disposal' public_sewer 公共下水道 / septic "
       "浄化槽 (法第31条第2項: where the sewage does not go to a public sewer with a treatment plant) and 'septic_tanks' "
       "[{at [x, y] mm (centre), width_mm, length_mm, name, people 処理対象人員, people_method 算出方法, model 型式・認定番号, "
       "method 処理方式, bod_removal % / bod_out mg/L / coliform CFU/mL (the tank's performance as its papers give it), zone "
       "special / lenient / other (令第32条第1項の表の区域), volumes 各槽の有効容量, discharge 放流先又は放流方法, structure "
       "構造詳細図 (the drawing attached), note}] (規則第1条の3 第4項 表一（四）); route kind 'effluent' is the tank's 放流管. "
       "Given tanks make disposal septic. Read back: plumbing_info.septic (the performance against 令第32条, a reference "
       "number of people by JIS A 3302-2000) and mep_review (表一（四）の行). Nothing is filled in by guess.",
       SCHEMA({"type": "object", "properties": {"points": {"type": "array"}, "routes": {"type": "array"},
               "sewers": {"type": "array"}, "retaining_walls": {"type": "array"}, "no_retaining_wall": {"type": "boolean"},
               "rain_outlet": {"type": "string"},
               "disposal": {"type": "string", "enum": ["public_sewer", "septic", ""]},
               "septic_tanks": {"type": "array", "items": {"type": "object", "properties": {
                   "at": {"type": "array", "items": {"type": "number"}}, "width_mm": {"type": "number"},
                   "length_mm": {"type": "number"}, "name": {"type": "string"}, "people": {"type": "number"},
                   "people_method": {"type": "string"}, "model": {"type": "string"}, "method": {"type": "string"},
                   "bod_removal": {"type": "number"}, "bod_out": {"type": "number"}, "coliform": {"type": "number"},
                   "zone": {"type": "string", "enum": ["special", "lenient", "other", ""]}, "volumes": {"type": "string"},
                   "discharge": {"type": "string"}, "structure": {"type": "string"}, "note": {"type": "string"}}}},
               "source": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         if (const auto done = m.setSiteDrainage(a.dump()); !done) throw ApiError(done.message());
         return json::parse(m.document().settings().siteDrainage);
       }},
      {"set_site_fences",  // docs/lanes/fence.md
       "The site's fences (塀) for the site plan (配置図), the 仕様表 and the comparison with 令第62条の8 (補強コンクリートブロック造の"
       "塀) and 令第61条 (組積造のへい) in permit_checks stage 1 (all replaced; {} takes them away): 'fences' [{points [[x, y], "
       "...] mm (2 or more), structure reinforced_cb 補強CB造 / masonry 組積造 / fence フェンス / cb_fence 補強CB造＋フェンス, "
       "status new 新設 / existing 既存 (not compared) / remove 撤去, base_existing (cb_fence: the block part is existing), "
       "wall_height_mm (the block or masonry part, from the lower side's ground at the fence's foot; on a retaining wall from "
       "its top), fence_height_mm (the fence part; a fence alone: its height), thickness_mm, no_buttress or "
       "buttress_spacing_mm, buttress_projection_mm and buttress_height_mm (控壁), bar_diameter_mm and bar_spacing_mm (壁内の縦横の鉄筋), "
       "edge_bars (壁頂・基礎の横筋と端部・隅角部の縦筋を配置), bar_anchor hook / 40d, footing_depth_mm (基礎の丈), footing_width_mm (基礎の幅: the 塀・門の断面図 draws it), "
       "embedment_mm (根入れ; the three of the footing for a fence alone too), block_class A / B / C, calculated (令62条の8 ただし書: checked by structural calculation), "
       "on_retaining_wall, name, note}] or 'none': true (塀なし), and 'source' (optional). Sizes 0 or left out: not given "
       "(入力不足 for a new fence that needs them). A comparison with the 令's values, never a structural approval. One undo "
       "step.",
       SCHEMA({"type": "object", "properties": {"fences": {"type": "array"}, "none": {"type": "boolean"},
               "source": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         if (const auto done = m.setSiteFences(a.dump()); !done) throw ApiError(done.message());
         return json::parse(m.document().settings().siteFences);
       }},
      {"set_exterior_works",  // lane exterior1
       "The works outside the building for the construction set's 外構図, its 外構表 and its 塀・門の断面図 (with a 擁壁 of set_site_drainage given its height, 塀・門・擁壁の断面図; the 塀 of set_site_fences, an existing one in thin lines, 門柱 and "
       "門扉 by their sizes given; what is not given is 未入力); two heights near each other give the arrow of the ground's fall with 1/n (docs/lanes/exterior1.md, detailrest2.md; all replaced; "
       "{} takes them away): 'works' [{kind gate 門扉 (its two ends) / gate_post 門柱 (a line, or a closed outline) / parking "
       "駐車スペース / approach アプローチ / paving 舗装 / planting 植栽帯 / apron 犬走り (or a line along the walls with width_mm: the width goes to the right of the line's way) / carport カーポート / shed 物置 / cycle_shed サイクルポート (outlines of 3 points or more) / tree 樹木 (points, one "
       "tree each), points [[x, y], ...] mm, status new 新設 / existing 既存 / remove 撤去, finish 仕上げ・材料・樹種, height_mm "
       "(門扉・門柱・樹木・カーポート・物置), thickness_mm (門柱; 表層 of a paved surface), of a paved surface (parking, approach, paving, apron) also bed 下地 (words) and bed_mm, base 砕石 and base_mm, "
       "curb 縁石 with curb_width_mm and curb_height_mm, joint 目地 with joint_width_mm and joint_spacing_mm (the 舗装の断面図 1:10 draws and dimensions what is given alone), of a 門柱 also footing_width_mm 基礎の幅, footing_depth_mm 丈, embedment_mm 根入れ, "
       "bar_diameter_mm and bar_spacing_mm 鉄筋, spread_mm 葉張り (樹木), cars 台数 (駐車), slope (words, e.g. 2%), fall "
       "[[x, y] high, [x, y] low] the way the surface falls, name, note}], 'heights' [{at [x, y], height_mm from the "
       "drawings' ±0, existing (true: 現況, else 計画高), name}], 'slopes' [{from [x, y], to [x, y]}] two points of 'heights' whose fall is asked for (the nearest pairs are "
       "worked out anyhow, 地面の高さと勾配の表; ground falling to the building is 要確認), 'none' [kinds the person checked there is none of] and "
       "'source' (optional). Not here: 塀 (set_site_fences), ます・排水管・擁壁 (set_site_drainage), porches, steps and slopes "
       "(make_porch, make_slope), which the 外構図 draws from where they are kept; a carport, a shed or a cycle shed: whether it is a building is not judged but said to be "
       "asked (check_drawing_set too), and it is on no application's sheet nor in an area. Sizes "
       "0 or left out: 未入力 on the table. The application's drawings do not change. One undo step. Read back: site_info "
       "'exterior'.",
       SCHEMA({"type": "object", "properties": {"works": {"type": "array", "items": {"type": "object"}},
               "heights": {"type": "array", "items": {"type": "object"}}, "slopes": {"type": "array", "items": {"type": "object"}},
               "none": {"type": "array", "items": {"type": "string"}}, "source": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         if (const auto done = m.setExteriorWorks(a.dump()); !done) throw ApiError(done.message());
         return json::parse(m.document().settings().exteriorWorks);
       }},
      {"set_site_markers",  // lane refcompare2
       "The markers (境界標・杭) at the points of the registered site boundary, for the 敷地面積求積図's table of the boundary (all "
       "replaced; {} takes them away): 'points' [{point 1 = K1, 2 = K2 ... in the outline's order (or at [x, y] mm), marker concrete "
       "コンクリート杭 / stone 石杭 / plastic プラスチック杭 / metal 金属標 / nail 金属鋲 / carved 刻印 / none 境界標なし / other (say what "
       "in note), note}] and 'source' (the survey it was read from). Give only what the survey or the person says: a point left out "
       "stays 未入力. One undo step. Answers (and site_info 'markers' reads back) the points with their markers, and each side's name "
       "(隣地境界線 / 道路境界線), length and what is beyond it.",
       SCHEMA({"type": "object", "properties": {"points": {"type": "array", "items": {"type": "object"}}, "source": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         if (const auto done = m.setSiteMarkers(a.dump()); !done) throw ApiError(done.message());
         return json::parse(doc::siteMarkersJson(m.document()));
       }},
      {"site_passage",  // lane refcompare1
       "Read only (docs/lanes/refcompare1.md): 敷地内の通路 (施行令 第128条): 'given' as set_site_passage keeps it, 'review' {applies "
       "適用 / 対象外 / 未判定 by 令第127条 (use, storeys, over 1,000 m², 居室 without windows of 令第116条の2), reason, required_mm "
       "(1,500, or 900 for 3 storeys or fewer under 200 m²), state, passages}, 'main_entrance' (the 玄関's outer door unless given) and "
       "'candidate_points', a line from it to the road to start from (its width is not guessed). A comparison, never a pass.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::sitePassageJson(m.document())); }},
      {"set_site_passage",  // lane refcompare1
       "The way on the site from the exits to the road (敷地内の通路, 施行令 第128条) and the main entrance's mark on the 配置図 (all "
       "replaced; {} takes them away): 'passages' [{points [[x, y], ...] mm, the middle line from the exit to the road, width_mm the "
       "clear width as the person gives it (left out: 未入力), to road / open_space (公園、広場その他の空地), note}], 'entrance' [x, y] "
       "(optional: else the 玄関's outer door) and 'source'. Start from site_passage 'candidate_points'. One undo step. Answers as site_passage.",
       SCHEMA({"type": "object", "properties": {"passages": {"type": "array", "items": {"type": "object"}},
               "entrance": {"type": "array", "items": {"type": "number"}}, "source": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         if (const auto done = m.setSitePassages(a.dump()); !done) throw ApiError(done.message());
         return json::parse(doc::sitePassageJson(m.document()));
       }},
      {"foundation_ground_table",
       "docs/308: 基礎・地盤説明書: the ground survey's results given with set_foundation_ground and the model's "
       "foundation plans (kind, stem, slab or footing, depth under GL) beside the figures of 平成12年建設省告示第1347号, "
       "each row 規定内 / 規定外 / 未入力 / 未評価 / 対象外, and 参考 rows for 令73・74・79. A comparison with the notice's figures only, "
       "not a structural check; rebar as given in generate_foundation inputs.rebar (未入力 without it), the 人通口 as made (their "
       "comparison with 申請・審査マニュアル 図3-35, a guide and not a law, is in check_drawing_set's passage_guide, passage_checks of "
       "generate_foundation and the 保存用 sheet 人通口の照合表), and an 独立基礎's 接地圧 against qa (needs inputs.pad_axial_kn). Rows, notes and CSV. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto study = doc::foundationGroundStudy(m.document());
         const auto t = doc::foundationGroundTable(study);
         return json{{"headers", t.headers}, {"rows", t.rows}, {"notes", t.notes},
                     {"has_foundation", study.hasFoundation}, {"csv", doc::tableCsv(t)}};
       }},
      {"set_structural_specs",
       "docs/311: what the 構造詳細図 of a timber building must show (規則第1条の3 表2) that the model does not hold, as "
       "the person gives it (all replaced; {} takes them away): roofing (屋根ふき材の種別, 令39条), frame_method (軸組等の"
       "構造方法, 令46条), joints (継手・仕口の構造方法, 令47条), wall_base (腐りやすい外壁の下地, 令49条1項), decay (地面から"
       "1m以内の防腐・防蟻, 令49条2項), source (required when anything is given). One line each. Never guess. One undo step. "
       "docs/397 (令22条): underfloor_vent (vents: 換気孔 / packing: 基礎パッキン), vent_spacing_mm, vent_area_cm2, "
       "packing_cm2_per_m (the product's effective area per metre), rodent_guard (ねずみの侵入を防ぐ設備); airtight: 気密パッキン "
       "(基礎断熱, no vents). Lane sheetnotes: rafter_tie (垂木と軒桁の留め付け, e.g. ひねり金物 ST-15: 接合金物の一覧), water_heater "
       "(給湯設備の転倒防止, 令129条の2の3), supply_pipe (給水・給湯管の材料), drain_pipe (排水管・桝の材料, 勾配): 仕様表 (令129条の2の4). "
       "Lane structdraw: floor_nailing (床下地合板のくぎと間隔, e.g. N75 @150: the 床伏図's note with the sheathing's kind and thickness). "
       "Lane submitset (the 仕様表 in place of the framing plans, 審査マニュアル 1-8): beam_notch (横架材の欠き込み, 令44条), "
       "brace_notch (筋かいの欠き込み, 令45条4項), floor_bracing (床組・小屋ばり組・小屋組の振れ止め, 令46条3項), column_notch (柱の欠き取り, 令43条4項). "
       "Lane housefix2: other_column_joint (how the heads and feet of the columns with no bearing wall are joined, 令47条; they are outside "
       "the N value calculation; one column's end: set_column_joints), attic_vent (小屋裏換気 of the roof space over an insulated ceiling: "
       "its way and effective area, as the design has it).",
       SCHEMA({"type": "object", "properties": {"roofing": {"type": "string"}, "frame_method": {"type": "string"},
               "joints": {"type": "string"}, "wall_base": {"type": "string"}, "decay": {"type": "string"},
               "source": {"type": "string"}, "underfloor_vent": {"type": "string"}, "vent_spacing_mm": {"type": "number"},
               "vent_area_cm2": {"type": "number"}, "packing_cm2_per_m": {"type": "number"},
               "rodent_guard": {"type": "boolean"}, "rafter_tie": {"type": "string"}, "water_heater": {"type": "string"},
               "supply_pipe": {"type": "string"}, "drain_pipe": {"type": "string"}, "floor_nailing": {"type": "string"},
               "beam_notch": {"type": "string"}, "brace_notch": {"type": "string"}, "floor_bracing": {"type": "string"},
               "column_notch": {"type": "string"}, "other_column_joint": {"type": "string"}, "attic_vent": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         doc::StructuralSpecs s;
         s.roofing = a.value("roofing", std::string());
         s.frameMethod = a.value("frame_method", std::string());
         s.joints = a.value("joints", std::string());
         s.wallBase = a.value("wall_base", std::string());
         s.decay = a.value("decay", std::string());
         s.source = a.value("source", std::string());
         s.underfloorVent = a.value("underfloor_vent", std::string());  // docs/397
         s.ventSpacingMm = a.value("vent_spacing_mm", 0.0);
         s.ventAreaCm2 = a.value("vent_area_cm2", 0.0);
         s.packingCm2PerM = a.value("packing_cm2_per_m", 0.0);
         s.rodentGuard = a.value("rodent_guard", false);
         s.rafterTie = a.value("rafter_tie", std::string());  // lane sheetnotes
         s.waterHeater = a.value("water_heater", std::string());
         s.supplyPipe = a.value("supply_pipe", std::string());
         s.drainPipe = a.value("drain_pipe", std::string());
         s.floorNailing = a.value("floor_nailing", std::string());  // lane structdraw
         s.beamNotch = a.value("beam_notch", std::string());  // lane submitset
         s.braceNotch = a.value("brace_notch", std::string());
         s.floorBracing = a.value("floor_bracing", std::string());
         s.columnNotch = a.value("column_notch", std::string());
         s.otherColumnJoint = a.value("other_column_joint", std::string());  // lane housefix2
         s.atticVent = a.value("attic_vent", std::string());
         if (const auto done = m.setStructuralSpecs(s); !done) throw ApiError(done.message());
         return json{{"ok", true}};
       }},
      {"structural_spec_table",
       "docs/311: 構造詳細図（仕様）: the items of 規則第1条の3 表2 for timber with what was given (set_structural_specs) "
       "and the columns' largest slenderness against 令43条6項. Rows, notes and CSV. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto t = doc::structuralSpecTable(m.document());
         return json{{"headers", t.headers}, {"rows", t.rows}, {"notes", t.notes}, {"csv", doc::tableCsv(t)}};
       }},
      {"interior_area_table",
       "docs/314: 令第20条の7第1項第2号 per living room that uses 第二種 / 第三種 materials (set_interior_materials): "
       "their areas (floor and ceiling the inner floor area, walls the inner perimeter times the ceiling height) times "
       "the table's figures for 住宅等の居室 or not and the air changes from the room's fan airflow, against the floor "
       "area. Rows, notes and CSV. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto t = doc::interiorAreaTable(m.document());
         return json{{"headers", t.headers}, {"rows", t.rows}, {"notes", t.notes}, {"csv", doc::tableCsv(t)}};
       }},
      {"set_height_study",
       "docs/318: the height study (高さ制限の合成) as the person gives its figures, kept with the model for the current "
       "site (used while the site's outline, zone and district stay the same): ground_z (mm, model Z), road {edge_z (the "
       "slant's height at the site-side road boundary before setback, model Z), slope, width_m, distance_m (application "
       "distance), setback_m}, neighbor {rise_m, slope}, north_rise_m (5 or 10; left out where the zone has no 北側斜線), district (bool), single_north_road (bool), "
       "boundaries [[[x,y,z],[x,y,z]], ...] (the confirmed neighbour edges). clear: true takes it away. Never guess a "
       "figure: these are the person's. What is not given stays as stored; null takes that part away. The drawing set draws the "
       "road slant from it. One undo step. "
       "docs/lanes/height2.md: on a site with two or more roads (令132条) the road slant runs per zone (road_zones); "
       "'roads' [{road (1 the first road, 2.. the others as site_info lists them), road_z (the road's centre as adopted, "
       "令135条の2, model Z; road 2..; not given: road 1's), setback_m (法56条2項; road 2..), park_m (the park / water "
       "across it, 令134条)}] and 'park_134' (bool, use 令134条2項); not given: the stored study's stay.",
       SCHEMA({"type": "object", "properties": {"ground_z": {"type": "number"}, "road": {"type": ["object", "null"]},
               "neighbor": {"type": ["object", "null"]}, "north_rise_m": {"type": ["number", "null"]}, "district": {"type": "boolean"},
               "single_north_road": {"type": "boolean"}, "boundaries": {"type": ["array", "null"]}, "clear": {"type": "boolean"},
               "roads": {"type": "array", "items": {"type": "object"}}, "park_134": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         kept::setHeightStudy(m, a);
         return json{{"ok", true}};
       }},
      {"height_study",
       "docs/318: the height study kept with the model: its figures and whether it is for the current site ('current': "
       "false when the site's outline, zone or district changed since, or (docs/lanes/heightstale.md) a road's edge, width or "
       "kind; it is then not used). 'state' none / current / site_changed / road_changed, 'changes' what differs, 'issue' the "
       "sentence the rows and the site plan show and where to open it again. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto stored = json::parse(m.document().settings().heightStudy, nullptr, false);
         const auto status = doc::heightStudyStatus(m.document());
         json out{{"stored", stored}, {"current", status.state == doc::HeightStudyState::Current},
                  {"state", doc::heightStudyStateName(status.state)}, {"changes", status.changes}};
         if (status.stale()) out["issue"] = status.issue;
         return out;
       }},
      {"compare_combined_height",  // lane mcpaudit2: 高さ制限の合成 › 照合
       "高さ制限の合成と部材の照合: the parts ('ids'; default every visible wall, roof, balcony, canopy and bay window) against all the "
       "limits of the stored height study (set_height_study) at once: per part 'excess_mm' (vertical, + is over the limit), 'limit' "
       "the one that decides it (road 道路斜線 / neighbor 隣地斜線 / north 北側斜線 / district 高度地区) and 'needs_review'; those over "
       "first. include_csv: true adds UTF-8 CSV. A geometric comparison, never a pass. For one limit with figures of your own: "
       "compare_road_height_plane, compare_neighbor_height, compare_north_height, compare_height_district. Read only.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "include_csv": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) { return reads::combinedHeight(m.document(), a); }},
      {"permit_form_transfer",  // lane mcpaudit2: the table of 確認申請のWord様式's window
       "申請書の転記表: what export_permit_form writes on the 確認申請書 (form: application, default) or the 建築計画概要書 (summary), item by "
       "item: 'value', 'from' (which input it comes from) and 'state' (転記・候補・要記入・案（未確認）...); 'states' counts them. A 案's row "
       "has 'confirm', the call that makes it the person's answer (ask them first). 'state': only the rows of that state, e.g. "
       "要記入. 'transfer_areas' as export_permit_form. Read only.",
       SCHEMA({"type": "object", "properties": {"form": {"enum": ["application", "summary"]}, "state": {"type": "string"},
               "transfer_areas": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) { return reads::permitForm(m.document(), a); }},
      {"road_zones",
       "docs/lanes/height2.md (令132条・令134条): on a site with two or more front roads, the zones the stored height "
       "study cuts the site into: per zone (区域A, B ...) the article, which roads count and at which width, its area and "
       "polygons; the roads (number, side, width, setback, road_z, park), the cut lines, what is to be confirmed "
       "(reviews) and stage 10's row ('check': the parts over the zoned road slant, their ids). 'study_state' / 'issue' "
       "(docs/lanes/heightstale.md): a stored study kept for other roads is not used (road_changed, the sentence to show). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return height2::roadZones(m.document()); }},
      {"shadow_regulation",
       "docs/lanes/height2.md (法56条の2・別表第四): whether the building is under the 日影規制: result 対象外 / 対象 (its "
       "等時間日影図 is not made: 未評価) / 要確認, the reason with the measured 軒の高さ・高さ・階数 (from the 地盤面), the "
       "ordinance's row (号, 測定面, hours), the region's exceptions to answer (candidates), what is missing and where to give "
       "it ('fix'), the parts that decide (targets). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return height2::shadowRegulation(m.document()); }},
      {"set_shadow_conditions",
       "docs/lanes/height2.md: the 日影規制's inputs on the site (the zone and height district are "
       "set_site_height_conditions'): far (容積率 of the city plan, %, 0 clears), excluded (\"yes\"/\"no\"/\"\": in an "
       "area the ordinance takes out of the 対象区域), areas {article: \"yes\"/\"no\"/\"\"} (the region's exceptions, "
       "shadow_regulation candidates), inputs {key: value} (the region's own, e.g. tokyu_toyoko_side), source. Keys not "
       "given stay. One undo step.",
       SCHEMA({"type": "object", "properties": {"far": {"type": "integer"}, "excluded": {"type": "string", "enum": ["yes", "no", ""]},
               "areas": {"type": "object"}, "inputs": {"type": "object"}, "source": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         height2::setShadowConditions(m, a);
         return height2::shadowRegulation(m.document());
       }},
      {"column_table",
       "docs/310: 構造詳細図（柱の小径・有効細長比）: the timber columns (take_off column / through_column) grouped by "
       "section and the vertical distance between the horizontal members they meet, with smaller side / distance and the "
       "effective slenderness ratio against 令第43条第6項 (150 以下). The ratio of 令第43条第1項 (告示1349号) "
       "is not compared here (未評価): the wall calculation's column_size does. Rows, notes and CSV. Lane wallrates: article43 {paragraph2 (令第43条第2項: 地階を除く階数 > 2 "
       "の 1 階の柱 13.5 cm 以上; the ただし書き not evaluated), paragraph4 (第4項: each row's 所要断面積 and its 1/3; the "
       "notches are not in the model: not_evaluated unless set_wall_calculation column_size.notch_checked + notch_basis)}. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto route = doc::columnSizeRouteOf(m.document());
         const auto t = doc::columnTable(doc::columnRows(m.document()), route);
         // Lane colsize: the way read back (第1項 notice / 第2項 actual_load, Ae, Fc and where they are from).
         json way = {{"route", route.route}, {"ae_m2", route.aeM2 ? json(*route.aeM2) : json()}, {"ae_source", route.aeSource},
                     {"fc_n_mm2", route.fcNmm2 ? json(*route.fcNmm2) : json()}, {"fc_source", route.fcSource}, {"fc_row", route.fcRow},
                     {"fc_from_materials", route.fcFromMaterials}};
         // Lane wallrates: 令第43条第2項 (3 階建ての 1 階 13.5 cm) and 第4項 (所要断面積の 1/3 の欠き取り).
         const auto art = doc::columnArticle43(m.document());
         json notches = json::array();
         for (const auto& n : art.notchRows)
           notches.push_back({{"storey", n.storey}, {"role", n.role}, {"section", n.section}, {"count", n.count},
                              {"required_mm", n.requiredMm ? json(*n.requiredMm) : json()},
                              {"required_area_mm2", n.areaMm2 ? json(*n.areaMm2) : json()},
                              {"third_mm2", n.thirdMm2 ? json(*n.thirdMm2) : json()}});
         const json article43 = {
             {"paragraph2", {{"applies", art.secondApplies}, {"storeys_above_ground", art.storeys}, {"ground_storey", art.groundStorey},
                             {"under_135", art.under135}, {"rows_under_135", art.under},
                             {"levels_overlap", art.overlap},  // lane wallrates3 (review 4)
                             {"status", !art.secondApplies ? "not_applicable" : art.levelsOverlap ? "check" : art.under135 > 0 ? "fail" : "pass"},
                             {"proviso", "ボルト締等で緊結し大臣の基準の構造計算で確かめた場合を除く（評価していない）"}}},
             {"paragraph4", {{"checked", art.notchChecked}, {"basis", art.notchBasis}, {"rows", notches}, {"through_columns", art.through},
                             {"status", art.notchChecked ? "given" : "not_evaluated"},
                             {"note", "欠き込みの形はモデルに無い。所要断面積（必要な小径の 2 乗）の 1/3 以上を欠き取る所は補強（令第43条第4項）"}}}};
         return json{{"headers", t.headers}, {"rows", t.rows}, {"notes", t.notes}, {"column_size", way}, {"article43", article43},
                     {"csv", doc::tableCsv(t)}};
       }},
      {"structural_material_table",
       "docs/291: 使用構造材料一覧表: the timber members by role and section with their count (from take_off) and "
       "the material and grade given per role (未入力 where not given). Rows, notes and CSV. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto t = doc::structuralMaterialTable(m.document());
         json given = json::array();
         for (const auto& s : doc::Modeler::structuralMaterialsOf(m.document()))
           given.push_back({{"role", s.role}, {"material", s.material}, {"grade", s.grade}, {"source", s.source},
                            {"moisture", s.moisture}, {"treatment", s.treatment}});
         return json{{"headers", t.headers}, {"rows", t.rows}, {"notes", t.notes}, {"given", given},
                     {"csv", doc::tableCsv(t)}};
       }},
      {"change_device",
       "docs/385 (U6): a placed device ('id', list_devices / get_object): 'position' [x, y, z] (world mm; z its height, "
       "e.g. FL+2100), 'airflow' [x, y] (the horizontal way its air goes; fans, vents, hoods and undercuts) and 'note' (one "
       "line; a cooking appliance's kind and heat output). Keys not given stay. One undo step. docs/395 (A2-1, 火を使用する室): "
       "a cooking appliance's 'fuel' (city_gas / lpg / kerosene / electric), 'heat' (kW; kerosene kg/h) and 'sealed' "
       "(密閉式); a range hood's 'hood' (i: イ形 / ro: ロ形 / none) and a hood's or a fan's 'flow_m3h' (effective airflow) "
       "with 'flow_source' (the maker's sheet ...). Stage 3 works out the airflow each room needs (告示第1826号 第三). "
       "A supply vent's, a fan's and a range hood's 'outside_guard': what keeps rain, rats, insects and dust out of its opening "
       "to the outside (令第129条の2の5第2項第三号), as the person gives it (深形フード・防虫網 ...; \"\" not given: the 機器表 says "
       "未入力). Lane refcompare5, for the construction set's 換気・空調図: a supply vent takes 'flow_m3h' too, and a vent, a fan "
       "or a hood its 'product' (品番) and 'duct' (its duct's or hole's diameter, \"100φ\"), as the person gives them. "
       "A detector's 'mount': ceiling (天井付け) / wall (壁付け) / \"\" (not given) (docs/lanes/smallfix.md). Lane light1: a "
       "light's, a switch's, an outlet's or an air conditioner's 'height' (above the floor), 'count', 'earth', 'weatherproof', "
       "'product', 'use' (冷蔵庫 …), 'circuit' (\"1\"), 'note', 'position' (snapped again to its wall at the same height, unless 'front' or 'snap' false), 'confirmed' "
       "(true only when the person has looked at it: the mark 案 taken off).",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "position": {"type": "array", "items": {"type": "number"}},
               "airflow": {"type": "array", "items": {"type": "number"}}, "note": {"type": "string"},
               "fuel": {"type": "string"}, "heat": {"type": "number"}, "sealed": {"type": "boolean"},
               "hood": {"type": "string"}, "flow_m3h": {"type": "number"}, "flow_source": {"type": "string"},
               "outside_guard": {"type": "string"}, "duct": {"type": "string"},
               "mount": {"type": "string", "enum": ["ceiling", "wall", ""]},
               "height": {"type": "number"}, "count": {"type": "integer"}, "earth": {"type": "boolean"}, "weatherproof": {"type": "boolean"},
               "product": {"type": "string"}, "use": {"type": "string"}, "circuit": {"type": "string"}, "front": {"type": "array", "items": {"type": "number"}}, "snap": {"type": "boolean"},
               "confirmed": {"type": "boolean"}},
               "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         json r = changeDeviceOne(m, a);
         const std::string id = text(a, "id");
         if (!a.contains("position")) return r;
         for (const auto& d : doc::Modeler::devicesIn(m.document()))  // lane houses5: moved, the room it is in now
           if (d.id == id && !doc::isLightDeviceKind(d.kind)) r.update(DevicePlaces(m.document()).of(id));
         return r;
       }},
      {"fit_devices",
       "Lane wallsfirst2: put the devices where the program's own checks want them, no coordinates needed: a 給気口・換気扇 whose hole "
       "meets a column, a stud, a brace or a window (stage 9 換気の穴) slid along its wall within its room to the nearest free place; a "
       "smoke / heat detector too near a wall, a beam or a supply vent (stage 3 住宅用防災機器) moved within its room (on a wall under the "
       "ceiling where a corridor is too narrow for the ceiling); a 室外機・給湯器・メーター on a step, a ます or a 竪樋 slid along its wall, and a downlight at a "
       "wall, a post or a beam moved within its room (check_drawing_set's outdoor_unit_meets, ceiling_light_framing; the sizes taken are the drawing's guide); one proposed at each place the 消防法施行令・the region's ordinance asks "
       "for and none is ('alarms': false leaves that out). Preview is the default: {moves: [{id, device, why, from, to}], adds: [{place, "
       "basis, device}], left: [{what, why}] (nothing found: the person's), apply}; call again with 'apply' to put them in, one undo "
       "step. 'ids': only those. Furniture, looks and a product's own conditions are not looked at: show the person.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "alarms": {"type": "boolean"},
               "preview": {"type": "boolean"}, "expected_revision": {"type": "integer"}}}),
       [](doc::Modeler& m, const json& a) {
         try {
           return construction::fitDevices(m, a);
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      {"set_joint_products",
       "docs/382 (A1-2): the product chosen per joint mark of 告示1460号 表三, optional (without one the mark's method "
       "「又はこれらと同等以上の接合方法」 stands, as the MLIT manual's sample 使用金物一覧 writes it): 'items' [{mark "
       "((い)〜(ぬ)), product (required), source (catalogue / certificate, required)}]; the whole list replaced, [] takes all "
       "away. Only what the person chose: never pick a product. One undo step. used_hardware_table reads the 使用金物一覧.",
       SCHEMA({"type": "object", "properties": {"items": {"type": "array", "items": {"type": "object", "properties": {
                   "mark": {"type": "string"}, "product": {"type": "string"}, "source": {"type": "string"}},
                   "required": ["mark", "product", "source"]}}}, "required": ["items"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::Modeler::JointProduct> items;
         for (const auto& j : a.at("items"))
           items.push_back({j.at("mark").get<std::string>(), j.at("product").get<std::string>(), j.at("source").get<std::string>()});
         if (const auto done = m.setJointProducts(items); !done) throw ApiError(done.message());
         return json{{"items", items.size()}};
       }},
      {"set_floor_post_products",
       "docs/lanes/permit-gaps.md: the 鋼製束 (steel floor posts the frame leaves as 「鋼製束・未選定」 marks) products the "
       "person chose: 'products' [{name, adjust_min_mm, adjust_max_mm (the height it adjusts over, base to head), load_kn? "
       "(its long-term allowable compressive load 長期許容圧縮耐力 as the source gives it; leave it out when the source "
       "gives only a measured maximum 最大圧縮荷重: floor_post_loads compares the post's load with it), source (catalogue / certificate the values are from: required)}] and "
       "'use' (the product for every steel floor post; \"\" none). The whole list replaced; posts given their own product "
       "keep it while it is listed. Only values from the product's documents: never make up a product or its values. One "
       "undo step. The 土台・柱の支え check (permit_checks stage 8, check_foundation_supports) then compares the height "
       "from the concrete to the 大引 with the range.",
       SCHEMA({"type": "object", "properties": {
                   "products": {"type": "array", "items": {"type": "object", "properties": {
                       "name": {"type": "string"}, "adjust_min_mm": {"type": "number"}, "adjust_max_mm": {"type": "number"},
                       "load_kn": {"type": "number"}, "source": {"type": "string"}},
                       "required": ["name", "adjust_min_mm", "adjust_max_mm", "source"]}},
                   "use": {"type": "string"}}, "required": ["products"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::Modeler::FloorPostProduct> items;
         for (const auto& j : a.at("products")) {
           if (!j.is_object()) throw ApiError("products の要素は object です");
           if (j.contains("load_kn") && !j.at("load_kn").is_null() && number(j, "load_kn") < 0)
             throw ApiError("load_kn（耐力 kN）は 0 以上です。分からない時は書きません");
           items.push_back({text(j, "name"), number(j, "adjust_min_mm"), number(j, "adjust_max_mm"),
                            j.contains("load_kn") && !j.at("load_kn").is_null() ? number(j, "load_kn") : -1.0, text(j, "source")});
         }
         if (const auto done = m.setFloorPostProducts(items, a.value("use", std::string())); !done) throw ApiError(done.message());
         return json{{"products", items.size()}, {"use", a.value("use", std::string())}};
       }},
      {"set_floor_post_product",
       "docs/lanes/permit-gaps.md: the 鋼製束 product for these steel floor posts ('ids', as the properties panel does for "
       "the selected posts); 'product' a name listed by set_floor_post_products, \"\" takes them back to the one for all. "
       "Kept by the post's place in the frame (frame_key), so it stays when the frame is made again. One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
                   "product": {"type": "string"}}, "required": ["ids", "product"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<ObjectId> ids;
         for (const auto& id : a.at("ids")) ids.push_back(id.get<std::string>());
         if (const auto done = m.setFloorPostProduct(ids, text(a, "product")); !done) throw ApiError(done.message());
         return json{{"ids", ids.size()}, {"product", text(a, "product")}};
       }},
      {"set_load_inputs",
       "docs/lanes/loads.md: which row of 建築基準法施行令 第84条 (固定荷重)・第85条 (積載荷重)'s tables each part of the "
       "model takes, or a value of the person's own with its source: 'parts' {key: {row} | {n_m2, source}}. Keys (read "
       "load_inputs first: it lists the model's parts, the rows each may take and what it takes now): roof:<roof type id>, "
       "wall_out:<wall type id>, wall_in:<wall type id>, ceiling, floor, floor_upper (lane lw1: the floors of the 2nd "
       "storey and up), floor_live, floor_live_seismic (令85条(は), default 600), purlin and floor_beam_upper (chosen "
       "instead of the row read from the frame's spacing / span). A part not named goes back to its "
       "default (a row only where the table's words name what the model has: 瓦→瓦ぶき, 金属板→薄鉄板ぶき, ラスモルタル→"
       "鉄網モルタル塗, the floor's live load→令85条(一)(い)) or to none. A value needs its source (a product's document): never "
       "make one up, and never give a row's value under another name. Lane loadsets1: rows with a source of their own (化粧スレート, "
       "サイディング, せっこうボード, ...: load_inputs table[].source / url / includes / excludes) come from public documents, not the "
       "order; load_inputs parts[].candidates names those that seem to fit: the person decides. 'keep_others': true changes "
       "only the parts named ({key: null} takes one back). Used by the lean-to's weight (check_wall_quantity "
       "quarter_balance[].lean_to_load, permit_checks stage 7), the storeys' Σwi for Lw (check_wall_quantity rows[].seismic_weight, "
       "lane lw1) and the steel floor posts' loads (floor_post_loads, stage 8). "
       "Lane wallsfirst2: 'suggested': true takes, for every part with nothing chosen, the first of its candidates (the row that fits "
       "the wall's, ceiling's layers best), what is there and 'parts' winning; the answer lists what was taken (filled, to show "
       "the person) and what is left to choose (left: the floors, with the rows they may take). "
       "One undo step.",
       SCHEMA({"type": "object", "properties": {"parts": {"type": "object"}, "keep_others": {"type": "boolean"}, "suggested": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         if (a.value("suggested", false)) {
           json parts = a.value("parts", json::object()), filled = json::array(), left = json::array();
           if (!parts.is_object()) throw ApiError("parts は {部位: {row} か {n_m2, source}} の object です");
           const json now = json::parse(doc::loadInputsReport(m.document()));
           std::map<std::string, json> rows;
           for (const json& r : now.value("table", json::array())) rows[r.value("id", std::string())] = r;
           const auto words = [&](const std::string& row) {
             const auto it = rows.find(row);
             return json{{"row", row}, {"name", it == rows.end() ? std::string() : it->second.value("name", std::string())},
                         {"n_m2", it == rows.end() ? json() : it->second.value("n_m2", json())}};
           };
           for (const json& q : now.value("parts", json::array())) {
             const std::string key = q.value("key", std::string());
             if (!q.value("choice", json()).is_null() || parts.contains(key)) continue;
             if (key == "purlin" || key == "floor_beam_upper") continue;  // read from the frame unless chosen
             const json candidates = q.value("candidates", json::array());
             if (candidates.empty()) {
               json may = json::array();
               for (const json& r : q.value("rows", json::array())) may.push_back(words(r.get<std::string>()));
               left.push_back({{"key", key}, {"label", q.value("label", std::string())}, {"rows", may}});
               continue;
             }
             const std::string row = candidates.at(0).value("row", std::string());
             parts[key] = {{"row", row}};
             json said = words(row);
             said["key"] = key, said["label"] = q.value("label", std::string());
             if (candidates.size() > 1) {
               json others = json::array();
               for (std::size_t i = 1; i < candidates.size(); ++i) others.push_back(candidates.at(i).value("row", std::string()));
               said["others"] = others;
             }
             filled.push_back(said);
           }
           const std::string text = loadChoicesText(m.document(), parts, true);
           if (const auto done = m.setLoadInputs(text); !done) throw ApiError(done.message());
           return json{{"parts", doc::loadInputsOf(m.document()).size()}, {"filled", filled}, {"left", left},
                       {"to_confirm", "filled は、壁・天井の層から読んだ候補の先頭です。実際の仕上げに合うかを人が確かめます。left は parts で選びます"}};
         }
         const std::string text = loadChoicesText(m.document(), arg(a, "parts"), a.value("keep_others", false));
         if (const auto done = m.setLoadInputs(text); !done) throw ApiError(done.message());
         return json{{"parts", doc::loadInputsOf(m.document()).size()}};
       }},
      {"load_inputs",
       "docs/lanes/loads.md: the loads' inputs as they stand: every part the model has (its roofs' and walls' types, the "
       "ceiling, the floor) with key, label, the table rows it may take, what it takes now (from: given | default | none), "
       "its N/m2 and how it reads; the table (令84条・85条, the rows for timber buildings) and where it is read from. Lane "
       "loadsets1: the table also has rows from public documents, each with source, url, includes and excludes; "
       "parts[].candidates [{row, why}] are the rows that seem to fit the model's layers (nothing is taken until "
       "set_load_inputs), candidates_note why there is none. 'try' {key: {row} | {n_m2, source} | null} (the other parts as "
       "they stand) adds 'trial': what choosing them would do to check_beams and check_upper_column_beams (now, then, "
       "settled: no longer not_evaluated) and still_missing. Read only.",
       SCHEMA({"type": "object", "properties": {"try": {"type": "object"}}}),
       [](doc::Modeler& m, const json& a) {
         json out = json::parse(doc::loadInputsReport(m.document()));
         if (a.contains("try")) out["trial"] = json::parse(doc::loadInputsTrial(m.document(), loadChoicesText(m.document(), a.at("try"), true)));
         return out;
       }},
      {"set_wind_load",
       "docs/lanes/wind1.md: the inputs of the wind pressure (令第87条・告示1454号): 'roughness' (地表面粗度区分 I, II, III or IV: "
       "only on the person's word, I / II / IV being zones of the 特定行政庁's rules; never chosen from the look of the "
       "place), 'source' (what the 区分 was read from, one line), 'split' (half: a storey takes the wind above half its "
       "height, the default; fl1350: above its floor + 1.35 m, as the wall quantity's 見付面積), 'height_m' and "
       "'eave_height_m' (above the ground, instead of the model's; null: the model's again). Keys not named stay; \"\" or "
       "null takes one away. V0 is the site's (set_site_region). One undo step. Answers as wind_load.",
       SCHEMA({"type": "object", "properties": {"roughness": {"enum": ["", "I", "II", "III", "IV", null]},
               "source": {"type": ["string", "null"]}, "split": {"enum": ["half", "fl1350", null]},
               "height_m": {"type": ["number", "null"]}, "eave_height_m": {"type": ["number", "null"]}}}),
       [](doc::Modeler& m, const json& a) {
         doc::WindLoadInputs in = doc::windLoadInputsOf(m.document());
         const auto given = [&](const char* key) { return a.contains(key) && !a.at(key).is_null(); };
         if (a.contains("roughness")) in.roughness = given("roughness") ? text(a, "roughness") : std::string();
         if (a.contains("source")) in.source = given("source") ? text(a, "source") : std::string();
         if (a.contains("split")) in.split = given("split") ? text(a, "split") : std::string("half");
         if (a.contains("height_m")) in.heightM = given("height_m") ? number(a, "height_m") : 0.0;
         if (a.contains("eave_height_m")) in.eaveM = given("eave_height_m") ? number(a, "eave_height_m") : 0.0;
         must(doc::setWindLoadInputs(m, in));
         return json::parse(doc::windLoadReport(m.document()));
       }},
      {"wind_load",
       "docs/lanes/wind1.md: the wind pressure of 令第87条 and 告示1454号 on the model, a reference, never a pass: H, Er, Gf, E, "
       "V0 (the site's), q (N/m2); 'rows' per direction (X, Y: the force along it) and storey, top storey first: area_m2, "
       "q_n_m2, cf, force_kn, shear_kn (層せん断力), the larger of the two ways the wind blows; 'sides' each way with its "
       "parts (風上・風下の壁・屋根 with their Cpe) and what goes straight to the foundation; 'roof' each roof plane's "
       "coefficients (Cpe, Cf = Cpe - Cpi) and W per m2 for the uplift (no fastening is checked). status not_evaluated with "
       "'missing' in words when the 粗度区分, V0, a height or the storeys are not known: areas are given, no force is. "
       "'reading' and 'notes' say what the law does not and what is left out: pass them on with the numbers. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::windLoadReport(m.document())); }},
      {"floor_post_loads",
       "docs/lanes/loads.md: each steel floor post's load against its product: the area it holds up (half way to the next "
       "supports along its 大引, half way to the next 大引 / 土台 across) x (the floor's fixed load + 床ばり + the live load, "
       "令84条・85条 or load_inputs) compared with the product's long-term allowable load (set_floor_post_products load_kn: "
       "長期許容圧縮耐力 only, never a measured maximum). status within | over | not_evaluated with the reason (no product, "
       "no allowable load in its source, no neighbour to measure to); the assumptions are listed. A comparison of the "
       "post only, never a pass. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::floorPostLoads(m.document())); }},
      {"set_seismic_inputs",
       "docs/lanes/seismic1.md: what the 地震力 (seismic_load) needs beyond set_load_inputs and the region's Z (set_site_region "
       "accept seismic_z). Only the keys given change; null takes one away. soil {type 1 | 2 | 3 (第一種〜第三種地盤, 告示第1793号 "
       "第二), source}: needed only when T >= 0.4 s; soft_ground: true when the site is in the 令第88条第2項 区域 the 特定行政庁 designates "
       "(C0 0.3, else 0.2); height_m: 建築物の高さ (else the wall quantity's, else the model's); heavy_snow {is, source}: 多雪区域 "
       "or not, when the region's data does not say; others {key: {value, source}}: the weight of a part the model has and no "
       "row of 令第84条 covers (read seismic_load's others: key, unit, amount): roof_frame N/m3 (桁・小屋梁・小屋束 ... by their volume), "
       "insulation_wall / _roof / _ceiling / _floor, attic_floor, attic_live, balcony, balcony_live, canopy N/m2, bay_window N each, "
       "solar kN in all; 0 with a source when it is already in another value (not for a roof whose 桁・小屋梁 are not in the model, a "
       "下屋: its 小屋組's kN goes into that storey's extra_kn, with 小屋組 in extra_source); storeys {level name: {extra_kn, extra_source, "
       "snow_kn, snow_source}}: other loads, and in a 多雪区域 the snow load of the roof the storey holds up. What the wall quantity "
       "has already (height_m, co_designated, floors extra_kn / snow_kn) is used from there: do not type it twice. Never make up "
       "a weight, a soil type or a source. One undo step. Returns seismic_load.",
       SCHEMA({"type": "object", "properties": {"soil": {"type": ["object", "null"]}, "soft_ground": {"type": ["boolean", "null"]},
               "height_m": {"type": ["number", "null"]}, "heavy_snow": {"type": ["object", "null"]}, "others": {"type": ["object", "null"]},
               "storeys": {"type": ["object", "null"]}}}),
       [](doc::Modeler& m, const json& a) {
         const auto checked = doc::seismicInputsText(m.document().settings().seismicInputs, a.dump());
         if (!checked) throw ApiError(checked.error());
         if (const auto done = m.setSeismicInputs(*checked); !done) throw ApiError(done.message());
         return json::parse(doc::seismicForceReport(m.document()));
       }},
      {"seismic_load",
       "docs/lanes/seismic1.md: the building's weight by storey and the 地震力 of 令第88条 with 昭和55年告示第1793号: Qi = Ci·ΣW, Ci = "
       "Z·Rt·Ai·C0. storeys (bottom to top): w_kn, sum_kn, alpha, ai, ci, qi_kn (the storey shear), pi_kn, parts (part, name, "
       "amount, unit weight, kn, basis: the take-off by part), missing, lines (the working); factors (z, height, t, soil, tc, rt, c0, "
       "heavy_snow: value, text, missing); others (the parts no row of 令第84条 covers: set_seismic_inputs others). A part with no "
       "weight is named and no total is given (status not_evaluated). A reference value, never a pass. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::seismicForceReport(m.document())); }},
      {"set_beam_timber",
       "docs/lanes/beamcheck.md: what the beams are made of, for the reference check of the beams that carry an upper "
       "storey's column (check_upper_column_beams, permit_checks stage 8): 'roles' {role: {row} | {fb, fs, source}, each "
       "with optional e, e_source}. role: default (every role not given), rim_beam (胴差), floor_beam (床梁), eave_beam "
       "(桁), roof_beam (小屋梁), beam, girder. row: a row of 平成12年建設省告示第1452号 (read beam_timber: its table lists "
       "them, e.g. machine/sugi/E70, visual/beimatsu/ko2, ungraded/matsu); or fb / fs (曲げ・せん断の基準強度 N/mm2) with "
       "their source, for a timber the table does not hold (集成材: its own notice). e: ヤング係数 N/mm2 with e_source "
       "(never in the law's text: from the timber's standard or the design standard the person uses); without it the "
       "たわみ is not worked out. Lane wood1: a machine grade row (machine/<species>/E50..E150) brings its E from the 製材 "
       "JAS (the range's lower limit, source in the table: e_low, e_source), a 集成材 row (glulam/sym|me|asym/E120-F330, "
       "glulam/same/E120-F375) brings Fb of 告示第1024号 第三 (lane wood2; the check multiplies it by the JAS size factor of the "
       "beam's depth) and E (e_low); its Fs is by the laminae's species: give lamina (an id of beam_timber's laminae, e.g. sugi, "
       "hinoki, spruce) and edge_joint_unrated true when 幅はぎ未評価ラミナ are in the shear plane (x 0.6). An LVL row "
       "(lvl/a/120E-450FHV, Fb of 平使い: the lower) needs fs with source (its shear table was not read). Your own fb / fs / source "
       "beside such a row win. Your own e with "
       "e_source wins over the grade's. 目視等級・無等級 rows have no E: left 未評価. Only what the person said: never guess a species, "
       "a grade or a value from a name. The "
       "whole setting is replaced ({} takes all away). One undo step.",
       SCHEMA({"type": "object", "properties": {"roles": {"type": "object"}}, "required": ["roles"]}),
       [](doc::Modeler& m, const json& a) {
         if (!a.at("roles").is_object()) throw ApiError("roles は {梁の役: {row} か {fb, fs, source}} の object です");
         std::vector<std::pair<std::string, doc::BeamTimberChoice>> choices;
         for (const auto& [role, j] : a.at("roles").items()) {
           if (!j.is_object()) throw ApiError(role + ": {row} か {fb, fs, source} の object です");
           doc::BeamTimberChoice c;
           c.row = j.value("row", std::string());
           if (j.contains("fb") && !j.at("fb").is_null()) c.fb = number(j, "fb");
           if (j.contains("fs") && !j.at("fs").is_null()) c.fs = number(j, "fs");
           c.source = j.value("source", std::string());
           if (j.contains("e") && !j.at("e").is_null()) c.e = number(j, "e");
           c.eSource = j.value("e_source", std::string());
           c.lamina = j.value("lamina", std::string());  // lane wood2
           c.edgeJointUnrated = j.value("edge_joint_unrated", false);
           choices.emplace_back(role, c);
         }
         const auto checked = doc::beamTimberText(choices);
         if (!checked) throw ApiError(checked.error());
         if (const auto done = m.setBeamTimber(*checked); !done) throw ApiError(done.message());
         return json{{"roles", choices.size()}};
       }},
      {"beam_timber",
       "docs/lanes/beamcheck.md: the beams' timber as it stands: every role (default, 胴差, 床梁, …) with whether the model "
       "has such beams, what it takes now (from: given | default | none), its Fb / Fs / E and how it reads; the table "
       "(告示第1452号 第一号・第二号・第五号, and 告示第1024号 第三 for 集成材・LVL: id, kind, species, grade, fc, ft, fb, fs, source), the laminae "
       "(id, species, fs) for a 集成材's Fs, and where it is read from. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::beamTimberReport(m.document())); }},
      {"frame_joints",
       "docs/lanes/frame238.md (B): the joints' form and fastening (継手の形・緊結, 令47条1項) and the cross braces' "
       "reinforcement (たすき掛けの補強, 令45条4項ただし書) one may choose: specs (checks.json joint_specs: id, name, use "
       "splice | cross_brace | beam_seat, roles, needs product / source / capacity_kn, status pass | not_evaluated, basis), the input (roles, members "
       "by frame_key) and, for 'ids' (members or joint marks), what each takes now and the rows it may take. Read only.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         std::vector<ObjectId> ids;
         for (const auto& id : a.value("ids", json::array())) ids.push_back(id.get<std::string>());
         return construction::frameJointsReport(m.document(), ids);
       }},
      {"set_frame_joints",
       "docs/lanes/frame238.md (B): choose a row of the joints table (read frame_joints) for members: 'ids' (members, or "
       "joint marks 継手候補 standing for their member), 'spec' (a row id; \"\" takes the choice away), 'product' and "
       "'source' when the row needs them (a hardware product and its catalogue / certificate: only what the person chose, "
       "never pick one), 'whole_role' true to set it for every member of their roles (a member's own choice comes first). "
       "Or 'input' {roles: {role: {spec, product?, source?}}, members: {frame_key: {...}}} replaces the whole input. A 継手 "
       "row (use splice) is read by COM-03 for a member longer than the stock whose joint marks cut every piece within it "
       "(no choice: not_evaluated; a pass row: pass, the strength not computed); a たすき掛け row (use cross_brace, on "
       "either brace) by COM-01's cross_brace crossings; a 受け金物 row (use beam_seat, on a column whose head stops short of the "
       "beam over it, as after lower_floor; one column at a time) by check_beams: the beam is held there and the long-term force "
       "is compared with 'capacity_kn' (長期の許容耐力 of the product's own document: never guess it). Kept by frame_key, so it stays when the frame is made again. "
       "One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "spec": {"type": "string"},
                   "product": {"type": "string"}, "source": {"type": "string"}, "capacity_kn": {"type": "number"}, "whole_role": {"type": "boolean"},
                   "input": {"type": "object"}}}),
       [](doc::Modeler& m, const json& a) {
         Result<std::string> joints = std::string();
         if (a.contains("input")) {
           joints = construction::frameJointsText(m.document(), a.at("input"));
         } else {
           if (!a.contains("ids") || !a.contains("spec")) throw ApiError("ids と spec（か input）を入れます");
           std::vector<ObjectId> ids;
           for (const auto& id : a.at("ids")) ids.push_back(id.get<std::string>());
           joints = construction::frameJointsWith(m.document(), ids, text(a, "spec"), textOr(a, "product", ""),
                                                  textOr(a, "source", ""), a.value("whole_role", false), a.value("capacity_kn", 0.0));
         }
         if (!joints) throw ApiError(joints.error());
         if (const auto done = m.setFrameJointsText(*joints); !done) throw ApiError(done.message());
         return construction::frameJointsReport(m.document(), {});
       }},
      {"add_bearing_wall",
       "Lane bearingwall (M-5, docs/lanes/bearingwall.md): put one bearing wall (耐力壁) in, as one undo step: the 筋かい of "
       "the kind (one brace, or two for たすき掛け) in the timber frame, the columns at its two ends where there are none "
       "(a brace's end always has one; on the first storey inside the plan a 土台 under it: 横架材 to 横架材), the end "
       "columns' 柱頭・柱脚 joints read by the N value (column_n_values: 告示1460号 表三, and 第二号's 表一・表二 as "
       "table_way; never a product) and the wall calculation's wall (set_wall_calculation walls, tagged bearing_wall, "
       "its 横架材上端間 height measured on the frame). Where: 'wall' (a wall drawn; its storey) and 'from'/'to' (grid "
       "crossings \"X6/Y1\" of the frame's grid, column ids, or [x, y]), or 'columns' [id, id]; 'wall' alone takes the "
       "whole wall; 'storey' (1|2) when no wall says it. 'kind': a row of the wall calculation's table (brace_30x90, "
       "brace_45x90, brace_90x90, brace_cross_45x90; lane wallrates: brace_15x90 (別表第一 (二) 1.0), brace_cross_15x90 2.0, "
       "brace_cross_30x90 3.0, brace_cross_90x90 5.0, lath_one_side 0.5 / lath_both_sides 1.0 (木ずり等, (一)(二): the wall "
       "quantity's wall only, no frame part), 面材 rows of 告示1100号 別表第二: pb_mdf_n50_75 (一) 4.3, plywood_cn50_75_9 (二) 3.7, "
       "osb_n50_75_9 (三) 3.7, plywood_n50_150 (四) 2.5, particleboard_n50_150 (五) 2.5, hardboard_n50_150 (六) 2.0, "
       "cement_board_n50_150 (七) 2.0, magnesium_board_gnf40_150 (八) 2.0, pulp_cement_gnf40_150 (九) 1.5, "
       "gypsum_structural_a_150 (十) 1.7, gypsum_structural_b_150 (十一) 1.2, gypsum_board_150 (十二) 0.9 (せっこうボード: "
       "屋外壁等以外 only; on an outer wall the inside face by default), sheathing_sn40_100 (十三) 1.0, lath_sheet_n38_150 (十四) "
       "1.0 (panel.lath_thickness_mm the メタルラス), panel.class the JIS 区分 of (六)(七); lane wallrates3, the wall "
       "quantity's wall and its end columns only, no frame part: rebar_brace_9 1.0 / rebar_brace_cross_9 2.0 (鉄筋の筋かい "
       "径9mm以上, 別表第一 (二)(六): counted without comparing with the frame's braces, the wall says frame_note), "
       "furring_n32_150 0.5 (第一第三号 胴縁), shinkabe_* (第一第四号 真壁の受け材, 別表第三 (は): pb_mdf_n50_75 4.0, "
       "plywood_cn50_75_9 / osb_n50_75_9 3.3, plywood_n50_150 / particleboard_n50_150 / pb_mdf_n50_150 2.5, "
       "lath_board_gnf32_150 / gypsum_a_150 1.5, gypsum_b_150 1.3, gypsum_board_150 1.0), nuki_* (第一第五号 貫, 別表第三 (に): "
       "plywood_n50_150 / particleboard_n50_150 1.5, lath_board_gnf32_150 1.0, gypsum_a_150 0.8, gypsum_b_150 0.7, "
       "gypsum_board_150 0.5), mud_wall_both_70 1.5 / mud_wall_both_55 1.0 / mud_wall_one_55 1.0 (第一第七号 土塗壁, 別表第五)), 'kind2' a "
       "面材 row with a brace row (併用: the sum, 7 at most, 告示1100号 第二第十三号), or with a 面材 row of 別表第二, the same or another: "
       "面材 on both faces (lane refbuild1, 別表第十一(一); 'panel2' the other face's spec, default the first's; each face its own "
       "sheets, panel_face 2), 'brace_section' / 'pattern' single|cross for a brace row the app does not know; "
       "a single brace's foot is at 'from'. 'verified' true when the person checked the wall's specification "
       "(construction, section, joints): false registers it uncounted. 'id' the wall's id (default bw1, bw2...), "
       "'height_mm' instead of the measured one, 'frame' when there are two frames. Refused, nothing changed, with "
       "{rule, reason, fix}: no frame or no wall calculation floors, an opening in the interval (G-1〜G-3, G-5: まぐさ・"
       "窓台 there), the interval not on one grid line or not on the wall, a brace or a wall-quantity wall already on it, "
       "a kind not in the table, an end column that cannot stand (G-4), and every new fail of check_structure (check_frame "
       "BRC-01/02 brace ends, COM-02/TMB-02 bearing, TMB-01 an upper column held by nothing, LAT-01 wall quantity, SUPPORT) "
       "the wall would bring (fails that making the frame again alone brings are told apart: fails_from_regeneration). "
       "Lane facepanel (M-7, docs/lanes/facepanel.md): a 面材 row makes the 面材 as frame parts (generate_frame panels): the "
       "sheets (wall_panel, sheet_width_mm x sheet_height_mm from the interval's start, 910x3030 by default) carrying "
       "material, thickness, nail and spacing; a stud (45x105) under each vertical joint with no column or stud (告示1100号 "
       "第一第二号: the joints on 柱・間柱・横架材・胴つなぎ), a stud in a sheet's field over 500 mm between supports, 受け材 "
       "(panel_blocking) under a horizontal joint off the 横架材. Where its sheets meet another bearing wall's in an inside "
       "corner (入隅) both stop at the column on a 受け材 set against it (panel_corners; the walls named there are not counted: "
       "未評価; to have them counted turn one wall's sheets to its other side). 'panel' {material (structural_plywood, "
       "decorative_structural_plywood, structural_panel, structural_particleboard, structural_mdf, particleboard), "
       "thickness_mm, grade (特類 ...), exterior, nail (N50, NZ50, CN50, CNZ50), edge_spacing_mm (外周), field_spacing_mm "
       "(その他), side (outside|inside on the outline, positive|negative inside), sheet_width_mm, sheet_height_mm}: "
       "what is not given comes from the drawn wall's 面材 layer (the wall type's 構造用合板 9 mm; exterior from the wall "
       "type), else the row's own. A spec that does not meet the row (別表第二 (い)(ろ)欄) is put in but not counted "
       "(panel_problems; check_wall_quantity 未評価 with the reasons). check_frame PNL-01 / PNL-02 check the joints and "
       "edges lie on columns / studs / 横架材 / 受け材. "
       "preview defaults true (a scratch copy: status ok|refused, braces, columns_added, the wall entry, effect "
       "{wall_quantity_before/after (the storey and direction's row and the wall's own), hardware (the end columns' "
       "joints), fails_fixed}); apply with preview:false and expected_revision from preview. on_modified as "
       "generate_frame. 'complete_when_enough' true (default false): on apply, when the storey's walls are now enough (wall "
       "quantity and quarter balance, both directions) its walls_complete is set in the same undo step (walls_complete.marked). "
       "Read back with bearing_walls; remove_bearing_wall takes it out.",
       SCHEMA({"type": "object", "properties": {
                   "wall": {"type": "string"}, "from": {}, "to": {}, "columns": {"type": "array", "items": {"type": "string"}},
                   "storey": {"type": "integer"}, "kind": {"type": "string"}, "kind2": {"type": "string"},
                   "brace_section": {"type": "string"}, "pattern": {"type": "string", "enum": ["single", "cross"]},
                   "verified": {"type": "boolean"}, "id": {"type": "string"}, "height_mm": {"type": "number"},
                   "frame": {"type": "string"}, "preview": {"type": "boolean"}, "expected_revision": {"type": "integer"},
                   "on_modified": {"type": "string", "enum": ["ask", "preserve"]}, "complete_when_enough": {"type": "boolean"},
                   "panel": {"type": "object", "properties": {
                       "material": {"type": "string"}, "thickness_mm": {"type": "number"}, "grade": {"type": "string"},
                       "exterior": {"type": "boolean"}, "nail": {"type": "string"}, "edge_spacing_mm": {"type": "number"},
                       "field_spacing_mm": {"type": "number"}, "side": {"type": "string", "enum": ["outside", "inside", "positive", "negative"]},
                       "sheet_width_mm": {"type": "number"}, "sheet_height_mm": {"type": "number"}}},
                   "panel2": {"type": "object"}},
               "required": ["kind"]}),
       [](doc::Modeler& m, const json& a) {
         try {
           return construction::addBearingWall(m, a);
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      // Lane fix1 (docs/lanes/fix1.md): proposals for the structural fails, and one column of the frame.
      {"set_column_joints",
       "Lane fix2 (docs/lanes/fix2.md): the 接合方法 of the 金物 put at column ends (a mark of 告示1460号 表三 (い)〜(ぬ)), "
       "checked against the method the N value needs (column_n_values' installed / installed_status; check_structure "
       "N-VALUE: lower fails, none given stays not evaluated). 'items': [{key: a column-joint key of the frame "
       "(column_n_values' head_key / foot_key, e.g. column/3/2/head), or at: [x, y] with floor (the wall calculation's "
       "floor id) and end: head | foot | both; mark (\"\" takes it away)}]. Merged into what is there. Only marks of the "
       "table; never a product (set_joint_products names products per mark). One undo step.",
       SCHEMA({"type": "object", "properties": {"items": {"type": "array", "items": {"type": "object"}}}, "required": ["items"]}),
       [](doc::Modeler& m, const json& a) {
         const json rows = json::parse(must(construction::columnNValues(m.document()))).value("columns", json::array());
         std::map<std::string, std::string> items;
         for (const json& it : arg(a, "items")) {
           const std::string mark = textOr(it, "mark", "");
           if (it.contains("key")) {
             items[text(it, "key")] = mark;
             continue;
           }
           if (!it.contains("at") || !it.contains("floor")) throw ApiError("each item: key, or at [x, y] with floor and end");
           const json& at = it.at("at");  // (lane fuzz2: a const array read past its end is not an exception)
           if (!at.is_array() || at.size() < 2 || !at[0].is_number() || !at[1].is_number()) throw ApiError("'at' is the column's place in plan: [x, y] (mm)");
           const double x = at[0].get<double>(), y = at[1].get<double>();
           const std::string floor = it.at("floor").is_string() ? it.at("floor").get<std::string>() : std::to_string(it.at("floor").get<int>());
           const std::string end = textOr(it, "end", "both");
           bool found = false;
           for (const json& c : rows) {
             if (c.value("floor_id", std::string()) != floor || !c.contains("at")) continue;
             if (std::hypot(c.at("at")[0].get<double>() - x, c.at("at")[1].get<double>() - y) > 1.0) continue;
             for (const char* e : {"head", "foot"})
               if ((end == "both" || end == e) && c.contains(std::string(e) + "_key")) items[c.at(std::string(e) + "_key").get<std::string>()] = mark, found = true;
           }
           if (!found) throw ApiError("no column end of floor " + floor + " at [" + std::to_string(std::llround(x)) + ", " + std::to_string(std::llround(y)) +
                                      "] (column_n_values lists the columns with their head_key / foot_key)");
         }
         must(m.setColumnJoints(items));
         return json{{"items", items.size()}, {"column_joints", json::parse(m.document().settings().columnJoints)}};
       }},
      {"add_bearing_walls",
       "Lane fix2 (docs/lanes/fix2.md): several bearing walls at once ('walls': [add_bearing_wall args...]), each planned on "
       "the model as it is, the frame made again ONCE for all and checked once (end columns, every new fail of "
       "check_structure: refused whole with the reasons). preview defaults true (on a copy: the wall quantity rows after, "
       "the end columns' joints, the fails fixed); apply with preview:false and expected_revision, one undo step. "
       "'complete_when_enough' as add_bearing_wall's, for all of them.",
       SCHEMA({"type": "object", "properties": {"walls": {"type": "array", "items": {"type": "object"}}, "frame": {"type": "string"},
                   "complete_when_enough": {"type": "boolean"},
                   "preview": {"type": "boolean"}, "expected_revision": {"type": "integer"}, "on_modified": {"type": "string", "enum": ["ask", "preserve"]}},
               "required": ["walls"]}),
       [](doc::Modeler& m, const json& a) {
         try {
           return construction::addBearingWalls(m, a);
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      {"layout_bearing_walls",
       "耐力壁の配置をまとめて決める（耐力壁の自動配置・配置の案）: lane wallsfirst2: from the walls drawn to 耐力壁 (筋かい・面材) that "
       "satisfy 必要壁量 (告示1100号 第三) and the 四分割法 (第四) on every storey and direction, in ONE call. Needs the frame, the "
       "foundation, set_load_inputs and set_wall_calculation (floors) first; what is missing is told (waiting_for). Free bays only: no "
       "opening is moved, no wall drawn, no section changed; walls there already stay. 'outer' / 'inner': the wall kinds "
       "to use, weakest first: ids of the wall tables (brace_45x90, brace_cross_45x90, panel ids) or {kind, kind2, panel, "
       "panel2} for a combined wall; 'kinds' for both (default 筋かい 45x90, crossed where one is not enough). The kinds are "
       "the person's choice: the answer's to_confirm says so. 'margin' 1..3 (default 1: times what is required), 'storeys' "
       "[1, 2], 'verified' (default true), 'complete_when_enough' (sets walls_complete). preview defaults true: walls (storey, line, "
       "from, to, kind), rows (required / existing after, both side parts), short (how much is missing where the bays do not "
       "suffice, and which openings take them), refused, hardware (N value). Apply: the same call with 'apply' of the "
       "answer (preview:false, expected_revision); one undo step. The rest one by one: add_bearing_walls, remove_bearing_wall.",
       SCHEMA({"type": "object", "properties": {"outer": {"type": "array"}, "inner": {"type": "array"}, "kinds": {"type": "array"},
                   "storeys": {"type": "array", "items": {"type": "integer"}}, "margin": {"type": "number"}, "verified": {"type": "boolean"},
                   "complete_when_enough": {"type": "boolean"}, "frame": {"type": "string"}, "preview": {"type": "boolean"},
                   "expected_revision": {"type": "integer"}, "on_modified": {"type": "string", "enum": ["ask", "preserve"]}}}),
       [](doc::Modeler& m, const json& a) {
         try {
           return construction::layoutBearingWalls(m, a);
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      {"add_frame_column",
       "Lane fix1: one column of the timber frame at a grid crossing 'at' (\"X3/Y2\" or [x, y]) in 'storey' (1|2), as the "
       "frame's own (generate_frame inputs.columns, the frame made again; the frame's column section, never a bigger one). "
       "preview defaults true: what it fixes (effect.fails_fixed) and, refused with {rule, reason, fix} and nothing changed, "
       "every new fail of check_structure it would bring or a crossing with a column already. Apply with preview:false and "
       "expected_revision. on_modified as generate_frame. One undo step.",
       SCHEMA({"type": "object", "properties": {"at": {}, "storey": {"type": "integer"}, "frame": {"type": "string"},
                   "preview": {"type": "boolean"}, "expected_revision": {"type": "integer"}, "on_modified": {"type": "string", "enum": ["ask", "preserve"]}},
               "required": ["at"]}),
       [](doc::Modeler& m, const json& a) {
         try {
           return construction::addFrameColumn(m, a);
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      {"propose_structure_fixes",
       "Lane fix1: proposals for the structural fails (NG) of the timber frame, each tried on a copy with its effect; "
       "nothing changes. 壁量 (LAT-01: a storey and direction short) and 四分割法 (LAT-02: a side's ratio under 1): a "
       "bearing wall (add_bearing_wall, verified) in a free bay of a drawn wall of that storey and direction (on the short "
       "side), of the wall kind the project's wall calculation uses most (a row of its table: 告示1100号), with the row's "
       "required / existing before and after, the fails before / after and fixed, and the end columns' 柱頭・柱脚 接合方法 "
       "(effect.hardware, N value 告示1460号 表三; never a product). check_frame's fails at a point (BRC-01, TMB-01, "
       "COM-02 / TMB-02 with no bearing): a column of the frame there (add_frame_column). Never a bigger section. What has "
       "no proposal is in not_proposed with the check's fix. 'max_per_ng' (default 3), 'max_trials' (bays tried per fail, "
       "default 6), 'kinds' (wall kinds to try). Apply with apply_structure_fixes {ids}. Lane fix2: the walls' effects are "
       "counted from the wall calculation's rows (the kind's effective length per metre on that storey; no frame made again: "
       "seconds), checked with the frame made again ONCE at apply and its preview; the N value's 金物 put lower than the "
       "method needed (set_column_joints; N-VALUE fail) get a proposal to raise them to that mark (set_column_joints; the "
       "product only when the person named one for the mark, set_joint_products).",
       SCHEMA({"type": "object", "properties": {"max_per_ng": {"type": "integer"}, "max_trials": {"type": "integer"},
                   "kinds": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         try {
           return construction::proposeStructureFixes(m, a);
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      {"apply_structure_fixes",
       "Lane fix1: put in the proposals 'ids' (f1, f2...) of the last propose_structure_fixes, in that order, as ONE undo "
       "step (all or nothing: one refused takes all back, with which and why). Refused when the model changed since the "
       "proposals (propose again). 'preview': true does it on a copy only. Answers the fails (NG) before and after, the "
       "wall quantity rows and the 四分割法 rows after.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}, "preview": {"type": "boolean"}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         try {
           return construction::applyStructureFixes(m, a);
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      {"site_fit_fixes",
       "Lane sitefix1b: what does not fit when the house is built as drawn (stage 3's 納まらない所; check_drawing_set tells the "
       "same), each with a proposal where the program can work out the value: a 床下点検口 over the framing to the nearest free "
       "place, a 人通口 with a bolt or a post in it along its stem (one the program added: the foundation, or the frame and the "
       "foundation, made again), a beam's joint under an upper post (the frame made again), a レンジフード to its wall. Each is "
       "tried on a copy (seconds each) and given only when the thing told is gone and nothing else is worse (the other things "
       "told, stage 3's rows, the structural fails, the beams over, the 人通口 guide). {revision, fits: [{fit, kind, text, todo, "
       "ids, at, proposal: {title, changes (what else changes: tell the person), commands} | null, why (no proposal)}]}. 'fit': "
       "only that one. Nothing changes. Put one in with apply_site_fit_fix {fit}. A null proposal is the person's to decide.",
       SCHEMA({"type": "object", "properties": {"fit": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         try {
           return construction::siteFitFixes(m, a);
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      {"apply_site_fit_fix",
       "Lane sitefix1b: put in the proposal of one 'fit' (site_fit_fixes), worked out and tried again on the model as it is now; "
       "one undo step, all or nothing. Refused, with why, when there is no proposal. 'preview': true changes nothing. {title, "
       "changes, commands, fits_left}. The other fits' names stay good after it while they are there.",
       SCHEMA({"type": "object", "properties": {"fit": {"type": "string"}, "preview": {"type": "boolean"}}, "required": ["fit"]}),
       [](doc::Modeler& m, const json& a) {
         try {
           return construction::applySiteFitFix(m, a);
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      {"remove_bearing_wall",
       "Lane bearingwall (M-5): take out a bearing wall put in by add_bearing_wall ('id'): its wall-quantity wall, the "
       "frame's braces, the columns and sills asked for it (a brace end's own column goes with its brace), the frame made "
       "again; one undo step. preview defaults true; apply with preview:false and expected_revision. on_modified as "
       "generate_frame. Braces after it are numbered again (brace/k): a joint choice or section kept by such a key "
       "(set_frame_joints, member_sections) may need choosing again.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "preview": {"type": "boolean"},
                   "expected_revision": {"type": "integer"}, "on_modified": {"type": "string", "enum": ["ask", "preserve"]}},
               "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         try {
           return construction::removeBearingWall(m, a);
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      {"fit_bearing_walls",
       "Lane wallmove1: put the bearing walls that the drawn walls no longer hold (check_wall_quantity's walls_off: the wall was moved, "
       "deleted, made shorter, or an opening put in it) right, in one undo step: each goes to its wall with its braces, 面材, columns, "
       "土台 and studs (on a grid line there already, the old line moved with it, or a new line), or is taken out where no wall is left. "
       "Parts put right by hand stay (on_modified preserve by default). 'walls': only these ids; 'to' {id: drawn wall's id}: which wall it "
       "goes to (when an item's action is 'choose'); 'remove': [ids] to take out instead. preview defaults true: items {id, action "
       "move|move_line|remove|choose|refused, text}, effect {rows before/after, new_fails}; apply with preview:false and expected_revision.",
       SCHEMA({"type": "object", "properties": {"walls": {"type": "array", "items": {"type": "string"}}, "to": {"type": "object"},
                   "remove": {"type": "array", "items": {"type": "string"}}, "frame": {"type": "string"}, "preview": {"type": "boolean"},
                   "expected_revision": {"type": "integer"}, "on_modified": {"type": "string", "enum": ["ask", "preserve"]}}}),
       [](doc::Modeler& m, const json& a) {
         try {
           return construction::fitBearingWalls(m, a);
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      {"bearing_walls",
       "Lane bearingwall (M-5): read back the bearing walls put in by add_bearing_wall: per wall its id, storey, from/to "
       "(grid crossings), start/end, kind (kind2), pattern single|cross|panel, brace_section, columns_added, verified, "
       "height_mm, the frame's braces made for it now (with the columns and 横架材 at their ends), wall_quantity (ratio, "
       "length, effective_m, counted or the reasons) and storey_row (existing / required / status of its storey and "
       "direction), and hardware (the end columns' 柱頭・柱脚 joints by the N value, products not chosen). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return construction::bearingWalls(m); }},
      {"check_upper_column_beams",
       "docs/lanes/beamcheck.md: a reference check (参考値: not a 構造計算書, never a pass) of each beam that carries an upper "
       "storey's column between supports (check_foundation_supports status on_beam): the column's load (the roof nearest "
       "to it + もや + ceiling, 令84条 through load_inputs), the wall on the beam, the floor on both sides (half way to "
       "the next beams; fixed + ceiling + 床ばり + live 令85条) and what the beams it carries hand down, with the walls beside it, a lower "
       "roof's end, balconies and the loads on its ends past the supports as check_beams takes them, on a beam simply "
       "held at the two supports: bending M/Z and shear 1.5Q/A against 令89条's long-term 1.1F/3 (F: 告示第1452号 through "
       "beam_timber), deflection as 告示第1459号 (not needed when D/l > 1/12; else x2 / l <= 1/250, needs e). beams[]: "
       "status within | over | not_evaluated with reason / missing (what to enter), span_mm, section, columns, loads, "
       "bending, shear, deflection, text; counts; assumptions (what is and is not counted). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::upperColumnBeamChecks(m.document())); }},
      {"check_beams",
       "docs/lanes/beams2.md: a reference check (参考値: not a 構造計算書, never a pass) of EVERY 横架材 — 床梁・胴差・大梁・梁・桁・小屋梁・"
       "母屋・棟木 (not 根太・垂木・間柱・土台), not only the beams under an upper storey's column. Members lying level are joined "
       "into runs; each is held where a column or 束 stands under it or a beam lies under it, and worked as simply supported "
       "spans between supports. Loads: the floor (half way to the next beam, fixed + 床ばり + live; a ceiling under it above the "
       "lowest floor), the roof (the nearest 母屋・棟木・桁 takes the roof surface; the top ceiling the nearest 桁・小屋梁), the "
       "walls on its line, the balconies (their weight: set_seismic_inputs others.balcony), and the reactions of the posts and beams "
       "standing on it, through a 隅木・谷木 too (令84条・85条 through load_inputs; what the "
       "table does not name is READ as the nearest row, 要確認). A load whose way is not read makes the beams there not_evaluated (floor_balance {floor_m2, short_m2: on no beam, "
       "both_ways_m2: counted twice, balanced} compares the floors' area with what the beams take); the first "
       "two assumptions say what within counts and what it does not. Bending M/Z and shear 1.5Q/A against 令89条's long-term 1.1F/3 "
       "(F: 告示第1452号 through beam_timber), deflection as 告示第1459号 for floor beams. beams[]: status within | over | "
       "not_evaluated (reason / missing names what to enter), storey, kind, section, spans, worst_span, fix (for over), text; "
       "max_span_mm the widest distance between supports, worked out or not (max_span_known); long_span when it is over 4 m and could not be "
       "worked out (told by its length, never a verdict); a run ends where another beam passes through or the depth changes; "
       "unsupported_roof_edges[]: eaves with no 桁 or post under them; "
       "joint_loss (not in status): the ratios with the 仕口 taken off: cut {loss, ratio, over} where beams butt in or posts stand, end {area_share, "
       "ratio, over} where its end butts into a beam, by the prefectures' span tables; text when only that puts it over; "
       "counts; by_kind and by_storey counts; assumptions. Nothing feeds the 壁量 judgement. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::allBeamChecks(m.document())); }},
      {"member_checks",
       "docs/lanes/member1.md: a reference check (参考値: not a 構造計算書, never a pass) of EVERY column and beam for 令第82条第二号's "
       "combinations, long-term (G+P; 多雪区域 also G+P+0.7S) and short-term (G+P+S, G+P+W, G+P+K; 多雪区域 with 0.35S), against 令第89条's "
       "allowable stresses (long 1.1F/3, short 2F/3; 積雪時 x1.3 / x0.8; 常時湿潤 x0.7). Beams: G+P and S from the model (as check_beams; S = "
       "the site's or the given 垂直積雪量 x unit weight on the horizontal projection), W and K given; bending, shear, deflection (告示第1459号). "
       "Columns: every force is given (set_member_check): compression with buckling (有効細長比 λ: 1 / 1.3-0.01λ / 3000/λ²), bending, shear, λ ≤ 150. "
       "No formula joining 圧縮 and 曲げ was found in the law's text: with both, each ratio is told and the case stays not_evaluated (over when either is over "
       "alone). members[]: group column | beam, key (for set_member_check), storey, place, section, slenderness, status within | over | not_evaluated, "
       "long_status, short_status, cases[] {label, formula, term, status, compression, bending, shear {stress, allowable, ratio}, missing}, deflection, "
       "worst (the largest ratio worked out), reason; counts; snow; column_timber; input; assumptions; basis; notice. 'group' keeps one of the two, "
       "'status' one status. Read only.",
       SCHEMA({"type": "object", "properties": {"group": {"type": "string", "enum": ["column", "beam"]},
               "status": {"type": "string", "enum": ["within", "over", "not_evaluated"]}}}),
       [](doc::Modeler& m, const json& a) {
         json all = json::parse(doc::memberChecks(m.document()));
         const std::string group = a.value("group", std::string()), status = a.value("status", std::string());
         json kept = json::array();
         for (auto& row : all.at("members"))
           if ((group.empty() || row.at("group") == group) && (status.empty() || row.at("status") == status)) kept.push_back(std::move(row));
         all["members"] = std::move(kept);
         return all;
       }},
      {"set_member_check",
       "docs/lanes/member1.md: the inputs of member_checks. Only what the person or another calculation says, with its source: never guess a force. Each part "
       "given replaces that part, null takes it away. 'snow' {region: general | heavy (多雪区域), depth_cm, unit_n_m2_cm (≥ 20; 多雪区域: the "
       "特定行政庁's), no_guards: true (no 雪止め: the slope's μb is used), source}: without it the site's region values are used. 'column_timber' {row (a "
       "beam_timber row with fc), lamina?} or {fc, fb?, fs?, source} (N/mm2): without it the 柱の小径's / 構造材料's row. 'forces' {key: {gp, s, w, k, "
       "source}}, each load {n_kn (圧縮 +), m_knm, q_kn}; gp = G+P, s = S not reduced, w = W, k = K; give 0 where there is none (a missing one is "
       "未入力). key: member:<key of member_checks> or role:<column | through_column | rim_beam | floor_beam | eave_beam | roof_beam | beam | girder | purlin | "
       "ridge>, each also with @<storey> (columns 1, 2 …; beams the level's name); the nearest key with the load wins. Beams take w and k "
       "only (m_knm, q_kn). In 'forces' each key replaces that key's, null takes it away. 'wet' [keys]: 常時湿潤状態 (x0.7). One undo step.",
       SCHEMA({"type": "object", "properties": {"snow": {"type": ["object", "null"]}, "column_timber": {"type": ["object", "null"]},
               "forces": {"type": ["object", "null"]}, "wet": {"type": ["array", "null"], "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         const auto text = doc::memberCheckText(m.document(), a.dump());
         if (!text) throw ApiError(text.error());
         if (const auto done = m.setMemberCheck(*text); !done) throw ApiError(done.message());
         return json{{"input", json::parse(*text)}};
       }},
      {"floor_post_products",
       "docs/lanes/permit-gaps.md: the 鋼製束 products listed (values and source), the one used for every steel floor post, "
       "and each steel floor post (id, frame_key, its product or none, its own or the one for all). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto all = doc::Modeler::floorPostProductsOf(m.document());
         json products = json::array(), posts = json::array();
         for (const auto& p : all.products)
           products.push_back({{"name", p.name}, {"adjust_min_mm", p.adjustMin}, {"adjust_max_mm", p.adjustMax},
                               {"load_kn", p.loadKn >= 0 ? json(p.loadKn) : json(nullptr)}, {"source", p.source}});
         int unchosen = 0;
         for (const auto& o : m.document().objects()) {
           if (!doc::Modeler::isSteelFloorPost(m.document(), o)) continue;
           const auto key = o.attributes.count("frame_key") ? o.attributes.at("frame_key") : std::string();
           const auto product = doc::Modeler::floorPostProductFor(m.document(), o);
           if (!product) ++unchosen;
           posts.push_back({{"id", o.id}, {"frame_key", key}, {"product", product ? json(product->name) : json(nullptr)},
                            {"own", all.posts.count(key) > 0}});
         }
         return json{{"products", products}, {"use", all.use}, {"posts", posts}, {"unchosen", unchosen}};
       }},
      {"used_hardware_table",
       "docs/382 (A1-2): 使用金物一覧 as the MLIT manual's sample: per mark of 告示1460号 表三 the N value, the method "
       "(同等以上), the abbreviation, the column heads and feet that take it, the product given. Rows, notes, CSV. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto t = doc::usedHardwareTable(m.document());
         return json{{"headers", t.headers}, {"rows", t.rows}, {"notes", t.notes}, {"csv", doc::tableCsv(t)}};
       }},
      {"joint_hardware_table",
       "docs/373 (A1-6): 接合金物の一覧: the frame's joints and hardware counted from the model: anchor bolts, the "
       "joints per member role, the column heads and feet per N-value joint mark (告示1460号 表三), beam-end and "
       "brace-end hardware, steel floor posts; with the specification given (継手・仕口) or 製品未選定. Rows, notes, CSV. "
       "Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto t = doc::jointHardwareTable(m.document());
         return json{{"headers", t.headers}, {"rows", t.rows}, {"notes", t.notes}, {"csv", doc::tableCsv(t)}};
       }},
      {"specification_table",
       "docs/372 (A8-5): 仕様表 (規則第1条の3 表二（一）, 特定木造建築物): the foundation's structure, sizes and material, the "
       "members' (joints included) sizes, structure and material, and the openings' shape and size, gathered from the "
       "model and what was given (the same as the drawing set's 仕様表 sheet). Rows, notes and CSV. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto t = doc::specificationTable(m.document());
         return json{{"headers", t.headers}, {"rows", t.rows}, {"notes", t.notes}, {"csv", doc::tableCsv(t)}};
       }},
      // docs/lanes/sheetnotes.md: the tables the drawing set gained (熊本県 作成例 の形), read as the sheets have them.
      {"sheet_note_tables",
       "docs/lanes/sheetnotes.md: the drawing set's tables added for the permit sheets: 'law_specification' (仕様表（建築基準法関係）: 令22・39・129条の2の3・2の4・法40), 'energy_checklist' (省エネ基準適否"
       "チェックリスト, 仕様基準 告示第266号: 断熱材の熱抵抗・開口部・設備機器 each 適/不適/要確認/該当なし), 'energy_design_statement' (設計内容説明書（省エネ基準・仕様基準）, 規則第1条の3 表二（八十五の二）: "
       "基本情報・断熱仕様 7 部位・窓・ドア・設備仕様 as 国交省 仕様表作成ツール's C 仕様表, 未入力 where not given; only with the 仕様基準 route), "
       "'ventilation_volume' "
       "(必要換気量の計算（全体）: 気積・必要有効換気量・設計換気量・0.5 回/h、機器の品番・電源周波数), 'exterior_finishes' (外部仕上表), "
       "'cover' (表紙の目的・凡例 on the sheet list), 'plan_notes' (per storey: the stairs' 有効幅・蹴上・踏面・手すり and the rooms with "
       "fire: V＝N·K·Q and 内装制限, written under the plans), 'elevation_note' (仕上げ under the elevations). Each table: headers, "
       "rows, notes (no rows: not drawn). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto table = [](const draw::Table& t) {
           return json{{"title", t.title}, {"headers", t.headers}, {"rows", t.rows}, {"notes", t.notes}};
         };
         json plans = json::array();
         std::set<long long> seen;
         for (const doc::FloorLevel& l : m.document().settings().levels) {
           if (!seen.insert(std::llround(l.elevation)).second) continue;
           const auto notes = doc::planSheetNotes(m.document(), l.elevation);
           if (!notes.empty()) plans.push_back({{"level", l.name}, {"notes", notes}});
         }
         return json{{"law_specification", table(doc::specificationLawTable(m.document()))},
                     {"energy_checklist", table(doc::energySpecChecklist(m.document()))},
                     {"energy_design_statement", table(doc::energyDesignStatement(m.document()))},  // lane energydoc
                     {"ventilation_volume", table(doc::ventilationVolumeTable(m.document()))},
                     {"exterior_finishes", table(doc::exteriorFinishTable(m.document()))},
                     {"cover", doc::coverNotes(m.document())},
                     {"plan_notes", plans},
                     {"elevation_note", doc::elevationFinishNote(m.document())}};
       }},
      {"set_interior_materials",
       "docs/292: the formaldehyde class (令 20 条の 7, read on e-Gov 2026-11-26) of the interior finish materials, per "
       "material name written exactly as on the rooms' finishes (set_room_finish), as the person gives them (the whole "
       "list replaced; [] takes all away): 'items' [{name (required), class: first (第一種, may not be used) / second "
       "(第二種) / third (第三種) / exempt (規制対象外, e.g. F☆☆☆☆ or not such a material), mark (表示, e.g. F☆☆☆☆), "
       "source}]. Never guess a class from a product name. One undo step. interior_material_table reads the 使用建築材料表. "
       "docs/lanes/fire.md (A7-1): 'fire' the material's fire class (noncombustible 不燃材料 / quasi_noncombustible 準不燃材料 / "
       "fire_retardant 難燃材料 / none), as its 告示 or 認定 says; each item needs class or fire (or both). permit_checks stage 4's "
       "row 内装制限（火を使用する室） compares the walls and ceilings of a room with fire by it.",
       SCHEMA({"type": "object", "properties": {"items": {"type": "array", "items": {"type": "object", "properties": {
                   "name": {"type": "string"}, "class": {"enum": ["first", "second", "third", "exempt", ""]},
                   "mark": {"type": "string"}, "source": {"type": "string"},
                   "fire": {"enum": ["noncombustible", "quasi_noncombustible", "fire_retardant", "none", ""]}},
                   "required": ["name"]}}},
               "required": ["items"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::Modeler::InteriorMaterial> items;
         for (const auto& j : a.at("items"))
           items.push_back({j.at("name").get<std::string>(), j.value("class", std::string()), j.value("mark", std::string()),
                            j.value("source", std::string()), j.value("fire", std::string())});
         if (const auto done = m.setInteriorMaterials(items); !done) throw ApiError(done.message());
         return json{{"items", items.size()}};
       }},
      {"set_fire_envelope",
       "docs/lanes/fire.md (A8-7・A7-1): the fire construction the person chose (the whole replaced; {} takes it away): "
       "'wall', 'eave', 'roof' each a code of fire_envelope's options (告示1359号 防火構造 第1・第2 as amended by 令和3年告示513号, "
       "1362号 準防火構造, 1365号 屋根, w_fr 耐火構造 告示1399号 (lane firezone2); *_cert codes are 大臣認定 and need 'wall_cert' / 'eave_cert' / 'roof_cert' the number), "
       "'source' (required when any is chosen), and 'kitchens' {room id: {method: standard (準不燃材料以上) / notice225 "
       "(平成21年告示225号の組合せ; since 令和2年告示1593号 any use, not the rooms 令128条の5第1〜5項 make 準不燃 nor hotel / restaurant kitchens) / notice251_5 (令和2年告示251号 第五号, 第四号 before 令和6年告示221号; the old notice251_4 is read as it: sprinklers and a 令126条の3 "
       "smoke exhaust; out of the rule but always 要確認; 'source' required), stove_zone: the finish within the こんろ zone, a name on the interior "
       "materials (set_interior_materials)}}. Never chosen from the wall's layers by guess. One undo step. permit_checks "
       "stage 10 compares them by the fire zone (法22条・法23条・法61条/令136条の2・法62条) and the elevations write them on "
       "the outer walls in the 延焼のおそれのある部分. 'building' (lane drawcheck §12): in a 防火地域 / 準防火地域, the building's "
       "construction by 令第136条の2 (a code of part building: b_107 (令第107条 耐火構造, 告示1399号) / b_108_4 第一号イ, b_107_2 (令第107条の2 準耐火構造, "
       "告示1358号) / b_109_3_1 / b_109_3_2 (令第109条の3第一号・第二号) 第二号イ, b_time 各号ロ 延焼防止時間; the old b_109_3 is "
       "read but 要確認 until one of the two is chosen); stage 10's row 建築物の防火上の構造 compares it with the 号 the "
       "storeys and the 延べ面積 give and, for the 準耐火 ones (lane firezone), each part's time and notice against the "
       "wall / eave / roof chosen (only what the choice is; the construction itself is the person's).",
       SCHEMA({"type": "object", "properties": {"wall": {"type": "string"}, "wall_cert": {"type": "string"},
               "eave": {"type": "string"}, "eave_cert": {"type": "string"}, "roof": {"type": "string"},
               "roof_cert": {"type": "string"}, "source": {"type": "string"}, "kitchens": {"type": "object"},
               "building": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         doc::FireEnvelope e;
         e.wall = a.value("wall", std::string());
         e.wallCert = a.value("wall_cert", std::string());
         e.eave = a.value("eave", std::string());
         e.eaveCert = a.value("eave_cert", std::string());
         e.roof = a.value("roof", std::string());
         e.roofCert = a.value("roof_cert", std::string());
         e.source = a.value("source", std::string());
         e.building = a.value("building", std::string());
         if (a.contains("kitchens")) {
           if (!a.at("kitchens").is_object()) throw ApiError("kitchens is an object {room id: {method, stove_zone}}");
           for (const auto& [room, k] : a.at("kitchens").items()) {
             if (!k.is_object()) throw ApiError("kitchens: each is {method, stove_zone}");
             e.kitchens[room] = {doc::kitchenMethodCode(k.value("method", std::string())), k.value("stove_zone", std::string())};
           }
         }
         if (const auto done = m.setFireEnvelope(e); !done) throw ApiError(done.message());
         return json{{"ok", true}};
       }},
      {"fire_envelope",
       "docs/lanes/fire.md: the fire construction chosen (set_fire_envelope), its options (code, part wall / eave / roof, "
       "level fire 防火構造 / quasi 準防火構造 / fr 耐火構造 (wall w_fr, lane firezone2) / roof / shielded, label, basis, certified, legacy; a 耐火・準耐火 building option also its demands: each part's time and notice, lane firezone・firezone2) and the outer walls found in the "
       "延焼のおそれのある部分 (1階 3 m・2階以上 5 m from the registered fire lines) with the rows of permit_checks stage 10. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const doc::FireEnvelope e = doc::fireEnvelopeOf(m.document());
         json options = json::array();
         for (const auto& o : doc::fireSpecOptions())
           options.push_back({{"code", o.code}, {"part", o.part}, {"level", o.level}, {"label", o.label}, {"basis", o.basis},
                              {"certified", o.certified}, {"legacy", o.legacy}});
         // lane firezone: what a 準耐火 building option asks of each part (time, notice; input compared, if any)
         for (auto& o : options)
           if (const auto demands = doc::fireBuildingDemands(o["code"].get<std::string>()); !demands.empty()) {
             json list = json::array();
             for (const auto& d : demands)
               list.push_back({{"part", d.part}, {"need", d.need}, {"method", d.method}, {"input", d.input}, {"accepts", d.accepts}});
             o["demands"] = list;
           }
         const auto spread = doc::fireSpreadWalls(m.document());
         json walls = json::array();
         for (const auto& w : spread.walls)
           walls.push_back({{"id", w.wall}, {"level", w.level}, {"distance", w.distance}, {"metres", w.metres}});
         json rows = json::array();
         for (const auto& c : doc::fireEnvelopeChecks(m.document()))
           rows.push_back({{"item", c.item}, {"state", c.state}, {"details", c.details}, {"targets", c.targets}});
         return json{{"chosen", json::parse(doc::fireEnvelopeJson(e))}, {"options", options},
                     {"fire_lines", spread.configured}, {"walls", walls}, {"rows", rows},
                     {"interior", [&] {
                        const auto c = doc::interiorFireCheck(m.document());
                        return json{{"item", c.item}, {"state", c.state}, {"details", c.details}, {"targets", c.targets}};
                      }()}};
       }},
      {"interior_material_table",
       "docs/292: 使用建築材料表: per 居室 the floor, wall and ceiling finishes with the class given per material and "
       "what 令 20 条の 7 says (第一種: may not be used; 第二種・第三種: area limited, not compared; 規制対象外). Rows, "
       "notes, CSV. Read only; never a legal judgement.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto t = doc::interiorMaterialTable(m.document());
         return json{{"headers", t.headers}, {"rows", t.rows}, {"notes", t.notes}, {"csv", doc::tableCsv(t)}};
       }},
      {"other_laws",
       "Lane otherlaw1: the applications and notices outside the permit (one checklist the designer keeps) and the scope "
       "of the app's checks. Read: no 'set'. Write: 'set' {\"apps\": {key: {status, doc, date, note} | null}, \"scope\": "
       "{key: value | \"\"}} (one undo step; nothing changes on an error). apps keys: water (給水装置工事 水道法16条), sewer "
       "(排水設備 下水道法10条), septic (浄化槽法3条の2・5条), fill (宅地造成及び特定盛土等規制法), development (都市計画法29・"
       "43条), river_basin (特定都市河川浸水被害対策法10条) — these six are 建築基準関係規定 (建築基準法施行令 第9条): not "
       "answered, the table 「その他の申請・届出」 (after the 計画概要 in the application and kept sets) prints 未入力 and the set stays 未完 — and farmland (農地法4・5条), road (道路法24条), road_use "
       "(道路交通法77条), recycle (建設リサイクル法10条), asbestos (大気汚染防止法18条の15), buried (文化財保護法93条), "
       "felling (森林法10条の8), other (its name in note). status: needed (要・未申請) / applied (申請・届出済み) / obtained "
       "(許可・受理済み) / none (該当なし); doc: the document's number, date: as written. The person's record: never decide "
       "for them whether an application is needed. scope keys: work_kind (the outline's 工事種別), use (detached / other), "
       "method (timber_frame / other), city_planning (the outline's 区域区分), farmland (no / yes), hazard (none / sediment / "
       "disaster / both). Returns 'apps' rows, 'scope' rows with their state (範囲内 / 判定の範囲外 / 未回答 / 記録が要る / "
       "入力どおり) and 'verdict' (範囲内 / 判定の範囲外 / 未回答). 判定の範囲外 is never a pass: the app's checks do not "
       "cover the building (only 新築・一戸建ての住宅・木造軸組). Lane otherlaw2: the scope also has structure_scale "
       "(建築基準法 第20条第1項: 木造で地上 3 階以上・延べ 300 m² 超 (第三号) or 地上 4 階以上・高さ 16 m 超 (第二号) needs "
       "an allowable-stress calculation: 判定の範囲外, the structure checks 壁量・四分割・N値・柱の小径・横架材 say 参考 only). "
       "set {\"structure_calc\": {title, by, date} | null}: the record of an attached structural calculation — title (its "
       "name / number), by (the structural designer and their registration), date — both title and by, copied from the "
       "engineer's book: never type them for the user. Given, the route is calculation_attached: the structure rows say "
       "構造計算書による（入力どおり）. Returns 'structure_route' {route: wall_quantity / calculation_attached (later "
       "app_allowable_stress), needs_calculation, clause, reasons, measured, calculation, text}.",
       SCHEMA({"type": "object", "properties": {"set": {"type": "object"}}}),
       [](doc::Modeler& m, const json& a) {
         if (a.contains("set")) must(m.setOtherLaws(a.at("set").dump()));
         const doc::OtherLawsState s = doc::otherLaws(m.document());
         json apps = json::array(), scope = json::array();
         for (const auto& r : s.rows)
           apps.push_back({{"key", r.item.key}, {"name", r.item.name}, {"basis", r.item.basis},
                           {"standard_related", r.item.standardRelated}, {"status", r.status}, {"doc", r.doc}, {"date", r.date},
                           {"note", r.note}, {"text", r.text()}, {"hint", r.item.hint}});
         for (const auto& q : s.scope)
           scope.push_back({{"key", q.key}, {"label", q.label}, {"value", q.value}, {"value_label", q.valueLabel},
                            {"from", q.from}, {"state", q.state}, {"basis", q.basis}});
         const doc::StructureRouteState route = doc::structureRoute(m.document());
         const json structureRoute = {
             {"route", route.routeKey()}, {"needs_calculation", route.needsCalculation}, {"clause", route.clause},
             {"reasons", route.reasons}, {"measured", route.measured}, {"state", route.rowState()}, {"text", route.sentence()},
             {"calculation", {{"title", route.calculation.title}, {"by", route.calculation.by}, {"date", route.calculation.date}}}};
         return json{{"apps", apps}, {"scope", scope}, {"verdict", s.verdict}, {"structure_route", structureRoute},
                     {"unanswered_standard_related", s.unansweredStandard}, {"source", doc::kOtherLawsCitation}};
       }},
      {"set_project_outline",
       "docs/214: items of the project outline that are not in the model, as the person gives them: 'items' "
       "{key: text}; keys (docs/231: as the application form 第二号様式 第二面・第三面) project_name (物件名, also the "
       "title block's 工事名 when the drawing set has none), client (建築主), agent (代理者), designer (設計者), "
       "supervisor (工事監理者), contractor (工事施工者), structural_review (構造計算適合性判定の申請: submitted / not_yet / "
       "not_required), energy_plan (省エネ確保計画の提出: submitted / not_yet / not_required), address (地名地番), "
       "residence (住居表示), city_planning "
       "(urbanization / control / non_divided / quasi / outside), fire_zone (fire / quasi_fire / none; article22 = "
       "指定なし（法 22 条区域）), other_zones (その他の区域、地域、地区又は街区), main_use (主要用途), use_code (主要用途の区分), "
       "work_kind (new / extension / rebuild / relocation / use_change / major_repair / major_remodel), structure (構造), "
       "permissions (許可・認定等), start_date, finish_date, specific_process (特定工程), other_matters (その他必要な事項), "
       "source (確認資料), designated_coverage (指定建蔽率 %, text such as \"60\"; no corner-lot allowance in it), designated_far "
       "(指定容積率 %, such as \"200\"); lane smallfix7: building_class (法第6条第1項の号 1 / 2 / 3), architect_designed (建築士の設計 yes / "
       "no; permit_intake_review's attachment_exemption); docs/lanes/sheetnotes.md: power_frequency (電源周波数 50 / 60), ext_foundation, ext_soffit (軒天), "
       "ext_fascia (破風・鼻隠し), ext_gutter (雨樋), ext_shutter (雨戸), ext_canopy (庇), ext_porch, ext_balcony (外部仕上表の言葉); "
       "docs/lanes/formcheck1.md: the application form's other items by form_ keys (project_outline lists every key with its label, "
       "hint and choices), among them form_structural_review_to, form_energy_plan_detail (第二面 7・8 の括弧), "
       "form_designer2_name … form_designer4_*, form_supervisor2_* …, form_consulted_* … (第二面 3〜5 のその他の者・意見を聴いた者), "
       "form_contractor_license_authority / _number, form_building_other_area / _other_floor (㎡, 同一敷地の他の建築物: counted in the "
       "建蔽率・容積率), form_specific_process_date, form_slant_exception, form_building_main_structure, form_building_article21_27, "
       "form_building_article6_4, form_building_special_ceiling, form_periodic_survey, form_periodic_fire_equipment. Which of "
       "submitted / not_required applies is the person's call: never work it out. \"\" takes one away; "
       "keys not given stay. Only what the person said: never guess a client or an address. One undo step. "
       "project_outline reads them.",
       SCHEMA({"type": "object", "properties": {"items": {"type": "object", "additionalProperties": {"type": "string"}}},
               "required": ["items"]}),
       [](doc::Modeler& m, const json& a) {
         std::map<std::string, std::string> items;
         for (const auto& [key, value] : a.at("items").items()) {
           if (!value.is_string()) throw std::runtime_error("items." + key + " must be a string");
           items[key] = value.get<std::string>();
         }
         must(m.setProjectOutline(items));
         json out = json::object();
         for (const auto& [key, value] : doc::projectOutline(m.document())) out[key] = value;
         return json{{"items", std::move(out)}};
       }},
      {"spec_inputs",  // docs/lanes/interior1.md
       "The 特記仕様書's own inputs (the construction set's sheet of specifications): what no other command keeps. 'items' "
       "[{key, work, item, words (\"\" when not given), hint, always}] (仮設工事: temp_scaffold, temp_protection, temp_power, "
       "temp_water ...; 基礎工事: ground_base 地業, ground_blinding 捨てコンクリート, ground_damp 防湿シート, also on the construction "
       "set's foundation drawings, the first two drawn when a thickness (「厚 60」) is in the words; always: 未入力 on the sheet until given, the rest is on it only when given), 'rows' [{work, item, words}] "
       "the person added, 'missing' [{work, item, words, window, command}]: every row of the sheet that still says 未入力 and "
       "where it is given (most in other commands). 'clauses' [{key, work, item, sentences [{key, text, blanks [{key, label, answer, value}], "
       "chosen}]}]: the usual items (コンクリートの試験・養生・型枠, 建方の精度, 地中の障害物, 近隣への養生, 完成図書, 保証), each said by the sentences "
       "chosen, its blanks the person's figures. Read only; set_spec_inputs changes items, rows and clauses.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return specInputsJson(m.document()); }},
      {"set_spec_inputs",  // docs/lanes/interior1.md
       "Give the 特記仕様書's own inputs: 'items' {key: words} (the keys of spec_inputs; \"\" takes one away; keys not given "
       "stay), 'rows' [{work (工事), item (項目), words (仕様)}] the rows of this house alone, the whole list (not given: they "
       "stay; []: none), 'clauses' {sentence key: {blank: words} or true (chosen), false (not)}: a blank left open is 未入力 on the "
       "sheet, a figure is never proposed as the usual one. One line, 100 characters each. A row that has a place elsewhere is refused with the command that "
       "keeps it. Only what the person said: never write a specification of your own. One undo step. Returns what spec_inputs "
       "returns.",
       SCHEMA({"type": "object", "properties": {"items": {"type": "object", "additionalProperties": {"type": "string"}},
               "rows": {"type": "array", "items": {"type": "object", "properties": {"work": {"type": "string"},
               "item": {"type": "string"}, "words": {"type": "string"}}, "required": ["work", "item", "words"]}},
               "clauses": {"type": "object"}}}),
       [](doc::Modeler& m, const json& a) {
         const doc::SpecInputs now = doc::specInputsOf(m.document());
         doc::SpecInputs asked = now;
         if (a.contains("items")) {
           if (!a.at("items").is_object()) throw ApiError("'items': {key: words}");
           for (const auto& [key, value] : a.at("items").items()) {
             if (!value.is_string()) throw ApiError("items." + key + " must be a string");
             if (value.get<std::string>().empty() && now.items.count(key)) asked.items.erase(key);
             else asked.items[key] = value.get<std::string>();
           }
         }
         if (a.contains("rows")) {
           if (!a.at("rows").is_array()) throw ApiError("'rows': a list of {work, item, words}");
           asked.rows.clear();
           for (const auto& r : a.at("rows")) {
             const auto text = [&](const char* key) {
               if (!r.is_object() || !r.contains(key) || !r.at(key).is_string()) throw ApiError(std::string("'rows': each needs '") + key + "', a string");
               return r.at(key).get<std::string>();
             };
             asked.rows.push_back({text("work"), text("item"), text("words")});
           }
         }
         if (a.contains("clauses")) changeSpecClauses(asked.clauses, a.at("clauses"));
         if (!(asked == now)) must(doc::setSpecInputs(m, asked));
         return specInputsJson(m.document());
       }},
      {"project_outline",
       "docs/214: the project outline items given (set_project_outline) with their labels, and the fields with their "
       "choices. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto given = doc::projectOutline(m.document());
         json fields = json::array();
         for (const auto& f : doc::projectOutlineFields()) {
           json field = {{"key", f.key}, {"label", f.label}};
           if (const auto it = given.find(f.key); it != given.end())
             field["value"] = it->second, field["text"] = doc::projectOutlineText(f.key, it->second);
           if (!f.choices.empty()) {
             json choices = json::object();
             for (const auto& [code, label] : f.choices) choices[code] = label;
             field["choices"] = std::move(choices);
           }
           fields.push_back(std::move(field));
         }
         return json{{"fields", std::move(fields)}};
       }},
      // docs/lanes/region-layers.md: the site's region as the person sees it on stage 1 (the same words).
      {"site_region",
       "docs/lanes/region-layers.md: which region's rules the site is checked against: 'region' (id, name, full_name; "
       "null: none), 'how' (選択 = chosen / 地名地番から = from the address / 高度地区から / 使わない（選択） / 該当なし), "
       "'layers' (国 then 都道府県, 消防, 市区町村: id, name, kind) and 'items' (each rule item: key, label, state "
       "データあり / 出典だけ / 無し（確かめ済み） / 未確認, 'from' the layer it came from, 'text' its source or what is missing), "
       "'choices' (the regions there is data for), 'prefecture' (null unless the site's town has no data: the prefecture's "
       "ordinance used in its place, id, name, municipality, items, and 'caution', which is always told to the person: the "
       "town's own ordinance is not checked). set_site_region chooses. Lane region1: 'municipality' (code, prefecture, "
       "name, how: 選択 / 地名地番から / 地域のデータ…) and 'candidates': the site's region values from the national table, "
       "each {key (seismic_z, wind_v0, energy_zone, snow m, frost mm), label, state (候補 / 確定 / 入力 / 入力と候補が違う / "
       "旧市町村が要る / 区域が要る / 入力が要る / 未確認 / 定め無し / データ無し), value (the candidate; null while undecided), confirmed, "
       "given (typed by hand: it wins), region_data, former, parts [{former, value}] (a municipality the notice divides by "
       "its former municipalities, the names as of the notice), needs, text, source, url, verification, verified, "
       "confirmable, heavy_snow (snow: in a 多雪区域 or not; null: not read or not decided)}. A candidate is used only once "
       "confirmed, and only while the site is in that municipality; 未確認 rows never. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return siteRegionJson(m.document()); }},
      {"set_site_region",
       "docs/lanes/region-layers.md: choose the site's region (the project outline's 地域のデータ) when the one found from the "
       "address is wrong: 'region' an id of site_region's choices, \"auto\" (found from the 地名地番 again) or \"none\" "
       "(the national rules only). Lane region1: 'municipality' a code (site_region's municipality.code; \"auto\": from the "
       "address again), 'former' {key: the former municipality (one of the candidate's parts), \"\" clears}, 'accept' the "
       "keys to confirm (or \"all\": every confirmable one; a key not confirmable is refused, nothing changes), 'clear' keys "
       "whose confirmation is taken back. A confirmed 省エネ region fills set_energy_route's region and a confirmed frost "
       "depth set_foundation_ground's when none was typed. Only on the person's word. One undo step. Answers as site_region "
       "does.",
       SCHEMA({"type": "object", "properties": {"region": {"type": "string"}, "municipality": {"type": "string"},
                                                "former": {"type": "object"}, "accept": {"type": ["array", "string"]},
                                                "clear": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         const bool values = a.contains("municipality") || a.contains("former") || a.contains("accept") || a.contains("clear");
         if (!a.contains("region") && !values) throw ApiError("give 'region', or 'municipality' / 'former' / 'accept' / 'clear'");
         if (a.contains("region") && values) throw ApiError("'region' is set apart from the region values (two calls)");
         if (a.contains("region")) {
           const std::string id = a.at("region").get<std::string>();
           if (id != "auto" && id != "none") {
             const doc::Region* r = doc::regionById(id);
             if (!r || !r->isSite()) throw ApiError("Unknown region: use one of site_region's choices, auto or none");
           }
           must(m.setProjectOutline({{"region", id == "auto" ? std::string() : id}}));
           return siteRegionJson(m.document());
         }
         doc::RegionValuesEdit edit;
         if (a.contains("municipality")) edit.municipality = a.at("municipality").get<std::string>();
         if (a.contains("former")) {
           if (!a.at("former").is_object()) throw ApiError("'former' is {key: former municipality}");
           for (const auto& [key, value] : a.at("former").items()) {
             if (!value.is_string()) throw ApiError("'former' values are names (\"\" clears)");
             edit.formers[key] = value.get<std::string>();
           }
         }
         if (a.contains("accept")) {
           const json& acc = a.at("accept");
           if (acc.is_string()) edit.accept.push_back(acc.get<std::string>());
           else
             for (const auto& k : acc) edit.accept.push_back(k.get<std::string>());
         }
         if (a.contains("clear"))
           for (const auto& k : a.at("clear")) edit.clear.push_back(k.get<std::string>());
         must(m.setRegionValues(edit));
         return siteRegionJson(m.document());
       }},
      // Lane change1 (docs/lanes/change1.md): changes after the 確認済証.
      {"freeze_permit_set",
       "Lane change1: freeze the permitted set when the 確認済証 is given: 'date' (its date) and 'number' (its number), as the "
       "person gives them. A snapshot of the model (objects, openings) and of the drawing set's values (height, storeys, areas, "
       "the sheets' numbers and names) is kept in the file. Refused when already frozen. One undo step. Answers as "
       "permit_changes.",
       SCHEMA({"type": "object", "properties": {"date": {"type": "string"}, "number": {"type": "string"}}, "required": ["date", "number"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.freezePermitSet(a.value("date", std::string()), a.value("number", std::string()), doc::permitSnapshot(m.document(), true)));
         return permitChangesJson(m.document());
       }},
      {"unfreeze_permit_set", "Lane change1: unfreeze the permitted set (the snapshot is dropped). One undo step. Answers as permit_changes.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         must(m.unfreezePermitSet());
         return permitChangesJson(m.document());
       }},
      {"permit_changes",
       "Lane change1: the frozen set (frozen, date, number) and every change since it, each {item, verdict (軽微な変更の見込み / "
       "計画変更が要る見込み / 未判定), article (the 号 of 規則第3条の2第1項, or why none), drawings (the frozen set's sheets), summary, "
       "note (the 号's exceptions to confirm; always that the examining body decides), ids}, and 'sheet' the 軽微な変更説明書 "
       "(title, headers 変更の項目 / 該当号 / 変更された設計図書 / 変更の概要 / 備考, rows: the 軽微 ones, notes). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return permitChangesJson(m.document()); }},
      // docs/lanes/sash.md: the sash catalog (wood-sash-library), and a product put on an opening.
      {"sash_catalog",
       "docs/lanes/sash.md: the sash catalog built in (LIXIL wood-house sashes from the wood-sash-library: the maker's "
       "catalogs, performance sheets RWG and fire-door certification list, with their sources). No arguments: the "
       "families (family, maker, series, kind, construction, mounting, products = how many shown, fire_rated). 'family': "
       "its sizes (id, label, use マド/テラス, nominal, panels, W×H frame, w×h 内法基準寸法; 'all': true also the hidden "
       "ones). 'product': its performance frames with each glass row (glass index, text, type, U, U_by_accessory, eta, "
       "eta_lattice, document, and for a 防火設備 refused_by_grade: why each grade's certificate does not take it, null "
       "when it does), fire_grades (grade, spec, certification, source, glass) and the ventilation area (m2, basis, "
       "note, source). 'common': true: the usual windows offered first when placing an opening (label, sash = the "
       "choice for place_openings' 'sash', sill, width, height, U, fire_rated, certification). Read only.",
       SCHEMA({"type": "object", "properties": {"family": {"type": "string"}, "product": {"type": "string"},
               "all": {"type": "boolean"}, "common": {"type": "boolean"}}}),
       [](doc::Modeler&, const json& a) {
         if (a.value("common", false)) return json::parse(doc::sashCommonJson());
         const std::string family = textOr(a, "family", ""), product = textOr(a, "product", "");
         json found = json::parse(doc::sashCatalogJson(family, product, a.value("all", false)));
         // Lane houses4: a name the catalog has not is a refusal with the names there are (it was an empty answer).
         if (found.contains("error") || (!family.empty() && found.value("families", json::array()).empty())) {
           std::string names;
           bool isFamily = false;
           const json every = json::parse(doc::sashCatalogJson());
           for (const json& f : every.at("families")) {
             const std::string id = f.at("family").get<std::string>();
             isFamily = isFamily || (!product.empty() && id == product);
             names += (names.empty() ? "" : "、") + id + "（" + f.value("kind", std::string()) + "）";
           }
           if (isFamily) throw ApiError("'" + product + "' は product ではなく family です：sash_catalog {family: \"" + product + "\"} の products の id が product です");
           if (!product.empty()) throw ApiError("製品 '" + product + "' はカタログにありません。sash_catalog {family: …} の products の id を書きます。family：" + names);
           throw ApiError("family '" + family + "' はカタログにありません。あるのは：" + names);
         }
         return found;
       }},
      {"set_opening_sash",
       "docs/lanes/sash.md: put a catalog product (sash_catalog) on an opening, as one undo step: the opening's size "
       "(size 'inner' = 内法基準寸法 w×h, the framing opening, default; 'outer' = frame W×H), its fitting type (named "
       "after the product; the opening's own hands kept), the 品番, the performance (U of the frame, glass row and "
       "accessory column, η or with lattice, the glass's η, source = the RWG sheet), the area open for ventilation, and "
       "for a 防火設備 the spec, 認定番号 and source of the grade (a glass its certificate does not list, or a size with "
       "no certificate, is refused, nothing changed). A non-fire product takes away a fire record the opening had. "
       "'host' wall id; 'index' (1-based) or 'opening_id'; 'product'; 'frame' / 'glass' (row) / 'grade' / "
       "'accessory' when there is more than one (the refusal names them); 'lattice'. docs/lanes/sash.md (3): a door's "
       "design group (採光なし / 採光あり / 採風) is its glass row, which names its certificate; a 室内建具 (interior: no "
       "frame, glass, U, η or 防火設備) takes the size and the kind only. 'hand' L / R: the maker's 左 / 右 (吊元・勝手) to "
       "order, put on the opening as SketchBRep's hinge / slide where the maker's 左右 is checked (ラシッサ), refused "
       "where it is not (the opening's own way is kept; the answer's 'hand_note' says so); without 'hand' the opening's "
       "way stays. 'clear': true takes the record of the product away (the values stay as typed ones). Only on the "
       "person's word. Answers as opening_sashes, with 'hand_note'.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"}, "index": {"type": "integer", "minimum": 1},
               "opening_id": {"type": "string"}, "product": {"type": "string"}, "frame": {"type": "string"},
               "glass": {"type": "integer", "minimum": 0}, "grade": {"type": "string"}, "accessory": {"type": "string"},
               "lattice": {"type": "boolean"}, "size": {"type": "string", "enum": ["inner", "outer"]},
               "hand": {"type": "string", "enum": ["L", "R"]}, "clear": {"type": "boolean"}}, "required": ["host"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string host = text(a, "host");
         std::size_t index = a.contains("index") ? a.at("index").get<std::size_t>() : 0;
         if (a.contains("opening_id")) {
           const auto found = must(m.openingIndices(host, {text(a, "opening_id")}));
           if (found.empty()) throw ApiError("no opening " + text(a, "opening_id"));
           index = found.front();
         }
         if (index == 0) throw ApiError("give the opening: 'index' (its number in list_openings, from 1) or 'opening_id'; the product and its frame / glass are "
                                          "arguments beside it (product, frame, glass), one opening a call");
         std::string said;
         if (a.value("clear", false)) {
           must(doc::clearSash(m, host, index));
         } else {
           must(doc::applySash(m, host, index, sashChoice(a), &said));
         }
         json out = json::parse(doc::openingSashesJson(m.document(), host));
         if (!said.empty()) out["hand_note"] = said;
         return out;
       }},
      {"opening_sashes",
       "docs/lanes/sash.md: read back what set_opening_sash put on a wall's openings: per opening (index, opening_id) "
       "the product, label, series, kind, product_no, the choices (frame, glass row, grade, accessory, lattice, size), "
       "the values it gave (glass_text, U, eta, ventilation_m2, certification), the RWG document and the library "
       "version; stale: the catalog no longer has it. Read only.",
       SCHEMA({"type": "object", "properties": {"host": {"type": "string"}}, "required": ["host"]}),
       [](doc::Modeler& m, const json& a) { return json::parse(doc::openingSashesJson(m.document(), text(a, "host"))); }},
      // docs/lanes/fixtures.md: the sanitary fixtures (LIXIL, sizes only), placed like a device and drawn on the plans.
      {"fixture_catalog",
       "docs/lanes/fixtures.md: the sanitary fixtures' catalog (LIXIL's standard series, sizes only, read from the maker's public "
       "catalogs: values and their sources). No arguments: the kinds (unit_bath ユニットバス / toilet 便器 / washbasin 洗面化粧台 / "
       "kitchen キッチン / laundry_pan 洗濯機パン) and the families (series, source, notes, products as 'id：label'). 'kind': its "
       "families with every product (id, label, width across the front, depth along it, height; a unit bath's inner, "
       "install_min = 据付必要寸法 (the room's inner size it needs, short × long), grid_cc, on_910_grid, types; a toilet's "
       "tank and space_min = 取付最小スペース (a guide, not a law value)). 'product': that one with its family. Read only.",
       SCHEMA({"type": "object", "properties": {"kind": {"type": "string"}, "product": {"type": "string"}}}),
       [](doc::Modeler&, const json& a) {
         try {
           return json::parse(doc::fixtureCatalogJson(textOr(a, "kind", ""), textOr(a, "product", "")));
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      {"place_fixture",
       "docs/lanes/fixtures.md: place a sanitary fixture (fixture_catalog's product id), one undo step. 'position' [x, y, z] "
       "(world mm; z the storey's FL). With 'front' [dx, dy] (the way it faces: from the wall behind it into the room; a "
       "unit bath's from the tub's end to the washing place) 'position' is its outline's centre. Without 'front' it goes "
       "as the screen's click there puts it: in the closed room around the point, a unit bath fills the room from its "
       "middle, long side along the room's longer way, tub at the end nearer the point; any other has its back to the "
       "room's inner wall nearest the point, facing into the room (outside a room: at the point, facing -Y). 'mirrored': "
       "the other hand (a kitchen's cooktop end, a bath's tub side). The plan draws its symbol at true size; stage 3 "
       "compares a unit bath with its room's inner size (据付必要寸法) and a toilet with its room's (取付最小スペース, a "
       "guide); stage 4 compares a toilet's room with 令第28条 (a window to the outside, or a fan: the proviso). Answers "
       "as list_fixtures for it (id, room, outline, check) with 'placed_as' in words. Lane calls1: 'fixtures': [{product, "
       "position, front, mirrored}] places many in ONE call and ONE undo step (all or none; 'fixtures' answers in the "
       "order given, a refused one named by its number).",
       SCHEMA({"type": "object", "properties": {"product": {"type": "string"},
               "position": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
               "front": {"type": "array", "items": {"type": "number"}, "minItems": 2, "maxItems": 2},
               "mirrored": {"type": "boolean"}, "fixtures": {"type": "array", "items": {"type": "object"}}}}),
       [](doc::Modeler& m, const json& a) { return placeFixtures(m, a); }},
      {"change_fixture",
       "docs/lanes/fixtures.md: change a placed fixture ('id', list_fixtures), one undo step: 'product' another size of the "
       "same kind (fixture_catalog; its back stays where it was), 'position' [x, y, z] its centre, 'front' [dx, dy], 'mirrored'; 'refit': true puts it "
       "again as place_fixture without 'front' does at its position (after a product change, a unit bath fills its room "
       "again); 'part_number' the product as ordered and 'accessories' (its accessories and colour), the person's own words "
       "(\"\" takes them away), for the construction set's 衛生器具表. Keys left out stay. Answers as list_fixtures for it.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "product": {"type": "string"},
               "position": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
               "front": {"type": "array", "items": {"type": "number"}, "minItems": 2, "maxItems": 2},
               "mirrored": {"type": "boolean"}, "refit": {"type": "boolean"}, "part_number": {"type": "string"},
               "accessories": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string id = text(a, "id");
         doc::FixtureChange change;
         if (a.contains("product")) change.product = text(a, "product");
         if (a.contains("position")) change.position = point(a, "position");
         if (a.contains("front")) {
           const auto f = numbersOr(a, "front");
           if (f.size() != 2 || std::hypot(f[0], f[1]) < 1e-9) throw ApiError("'front' must be [dx, dy], not zero");
           change.front = gp_Dir(f[0], f[1], 0);
         }
         if (a.contains("mirrored")) change.mirrored = a.at("mirrored").get<bool>();
         change.refit = a.value("refit", false);
         if (a.contains("part_number")) change.partNumber = textOr(a, "part_number", {});
         if (a.contains("accessories")) change.accessories = textOr(a, "accessories", {});
         std::string said;
         must(doc::changeFixture(m, id, change, &said));
         json out = json::parse(doc::fixtureJson(m.document(), id));
  sayFixtureBeforeDoor(m.document(), id, out);
         if (!said.empty()) out["placed_as"] = said;
         return out;
       }},
      {"list_fixtures",
       "docs/lanes/fixtures.md: the sanitary fixtures placed (place_fixture): id, kind, product, label, position (centre on "
       "the floor), front, mirrored, size [width, depth, height], outline, the room it is in, and its check (a unit bath: the "
       "room's inner size through its centre against 据付必要寸法; a toilet: against 取付最小スペース, a guide): state "
       "参考値内 / 要確認 / 目安より狭い / 未評価, text, room_inner. stale: the catalog no longer has its product. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::fixturesJson(m.document())); }},
      // Lane furniture1 (docs/lanes/furniture1.md): the 造作, solids in the rooms, drawn on the construction set only.
      {"furnishing_catalog",
       "docs/lanes/furniture1.md: the kinds of 造作 (built-in furniture) place_furnishing makes: entrance_storage 玄関収納 / counter "
       "カウンター / shelf 棚 / closet 押入の中段・枕棚 / hanger_pipe ハンガーパイプ / washstand 洗面台（造作） / kitchen キッチン（造作） / "
       "handrail 手すり; lane fitout1: paper_holder 紙巻器 / towel_bar タオル掛け / mirror 鏡 / laundry_bar 物干し金物 / curtain_rail "
       "カーテンレール / niche ニッチ (into its wall) / guard 手すり・柵（吹抜け） / stair_guard 手すり・柵（階段の上り口） / entrance_platform 式台 (before the 上がり框 nearest, its heights from the earth floor): label, usual (the sizes used when none are given: a guide for drawing, not law or product values), "
       "wall_to_wall, needs_backing (its wall usually needs 下地の補強), mount_is (what 'mount' measures). A maker's kitchen or "
       "washbasin is place_fixture's; a stair's own handrail is the stair's. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler&, const json&) { return json::parse(doc::furnishingCatalogJson()); }},
      {"place_furnishing",
       "docs/lanes/furniture1.md: place a 造作 (furnishing_catalog's 'kind'), one undo step: a solid drawn on the construction "
       "set's 平面詳細図, 展開図, 造作の図 and 造作表 (never on the application's drawings). 'position' [x, y, z] (world mm, z the "
       "storey's FL) is a point in a room: it goes with its back to the wall nearest it, slid along to fit (closet and "
       "hanger_pipe go from wall to wall unless 'width' is given; outside a room: at the point, facing -Y). With 'front' "
       "[dx, dy] (out of the wall) 'position' is the middle of its back on the floor. Sizes in mm, those left out are the "
       "usual ones: width (along the wall), depth (out from it; a pipe's or rail's: to its centre), height, mount (from the "
       "floor; mount_is), board (thickness; a bar's diameter), tiers (shelf boards; a cabinet's inside), doors, middle (押入 "
       "中段's top, 0 none), upper_depth (枕棚's depth, 0 none; its top is 'height'). Words: mark (造N by itself), name, "
       "material, finish, hardware, backing (the 下地's material), note: left out they are 未入力 on the drawings (do not "
       "invent them). needs_backing true/false over the kind's usual. Lane fitout1: backing_width, backing_bottom, backing_top: where "
       "the 下地 (合板・受け材) behind it is (its middle at the piece's; heights from the floor; null: 未入力), marked on the "
       "平面詳細図・展開図・天井伏図; shelf_type movable (可動) / fixed (固定); drawers (段数, a cabinet's; equal heights) and "
       "drawer_side; bars (a guard's 縦格子の本数). guard and stair_guard go along the edge of the 吹抜け's / the stair's hole in the "
       "2nd floor nearest 'position'; drawn on the 断面詳細図 too. 'furnishings': [{...}] places many in ONE call and "
       "ONE undo step (all or none). Answers as list_furnishings for it with 'placed_as' in words.",
       SCHEMA({"type": "object", "properties": {"kind": {"type": "string", "enum": ["entrance_storage", "counter", "shelf", "closet",
               "hanger_pipe", "washstand", "kitchen", "handrail", "paper_holder", "towel_bar", "mirror", "laundry_bar", "curtain_rail", "niche", "guard", "stair_guard", "entrance_platform"]},
               "position": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
               "front": {"type": "array", "items": {"type": "number"}, "minItems": 2, "maxItems": 2},
               "width": {"type": "number"}, "depth": {"type": "number"}, "height": {"type": "number"}, "mount": {"type": "number"},
               "board": {"type": "number"}, "tiers": {"type": "integer"}, "doors": {"type": "integer"}, "middle": {"type": "number"},
               "upper_depth": {"type": "number"}, "mark": {"type": "string"}, "name": {"type": "string"}, "material": {"type": "string"},
               "finish": {"type": "string"}, "hardware": {"type": "string"}, "backing": {"type": "string"}, "note": {"type": "string"},
               "needs_backing": {"type": "boolean"}, "backing_width": {"type": ["number", "null"]}, "backing_bottom": {"type": ["number", "null"]},
               "backing_top": {"type": ["number", "null"]}, "shelf_type": {"enum": ["movable", "fixed", ""]}, "drawers": {"type": "integer"},
               "drawer_side": {"enum": ["left", "right"]}, "bars": {"type": "integer"}, "furnishings": {"type": "array", "items": {"type": "object"}}}}),
       [](doc::Modeler& m, const json& a) { return placeFurnishings(m, a); }},
      {"change_furnishing",
       "docs/lanes/furniture1.md: change a 造作 ('id', list_furnishings), one undo step: any of place_furnishing's sizes and "
       "words (keys left out stay, \"\" clears a word), 'position' / 'front' its new place, 'keep' left / right / middle: which "
       "end stays when the width changes (as one faces it), 'refit': true puts its back to the wall nearest it again. One of "
       "several copies changed alone gets a mark of its own. Answers as list_furnishings for it.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"},
               "position": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
               "front": {"type": "array", "items": {"type": "number"}, "minItems": 2, "maxItems": 2},
               "width": {"type": "number"}, "depth": {"type": "number"}, "height": {"type": "number"}, "mount": {"type": "number"},
               "board": {"type": "number"}, "tiers": {"type": "integer"}, "doors": {"type": "integer"}, "middle": {"type": "number"},
               "upper_depth": {"type": "number"}, "mark": {"type": "string"}, "name": {"type": "string"}, "material": {"type": "string"},
               "finish": {"type": "string"}, "hardware": {"type": "string"}, "backing": {"type": "string"}, "note": {"type": "string"},
               "needs_backing": {"type": "boolean"}, "backing_width": {"type": ["number", "null"]}, "backing_bottom": {"type": ["number", "null"]},
               "backing_top": {"type": ["number", "null"]}, "shelf_type": {"enum": ["movable", "fixed", ""]}, "drawers": {"type": "integer"},
               "drawer_side": {"enum": ["left", "right"]}, "bars": {"type": "integer"}, "refit": {"type": "boolean"},
               "keep": {"type": "string", "enum": ["left", "right", "middle"]}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) { return changeFurnishingOne(m, a); }},
      {"list_furnishings",
       "docs/lanes/furniture1.md: the 造作 placed (place_furnishing): id, kind, label, mark (the same for copies), sizes, "
       "position (the middle of its back on the floor), front, outline, bottom / top / reach, the room it is in, needs_backing, "
       "guide (its sizes are still the usual ones), missing (the words not given: 未入力 on the drawings), problems (off its "
       "wall, before a door or window, over the ceiling, out of the room, over another). rooms_without: the 押入・クローゼット・"
       "玄関 with none. Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::furnishingsJson(m.document())); }},
      // Lane partdetail2 (docs/lanes/partdetail2.md): the materials and sizes of the 部分詳細図's parts.
      {"set_detail_inputs",
       "docs/lanes/partdetail2.md: the 納まり (materials, thicknesses, how the parts meet) of ONE part of the house for the 実施図's "
       "部分詳細図: 'id' a stair, a room with an earth floor (its 上がり框 and 土間), a balcony, or a floor that is a roof deck (parapets round it, "
       "no roof over it). 'values' {key: number | text | null}: the keys of detail_inputs (lengths in mm, slopes n of 1/n); null or \"\" takes "
       "one away; keys left out stay. What is not given is 未入力 on the drawings: do not invent it. One undo step, refused as a whole. "
       "Not read by any check of the law or the structure. Answers as detail_inputs for it.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "values": {"type": "object"}}, "required": ["id", "values"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string id = a.at("id").get<std::string>();
         if (const Status s = doc::setDetailInputs(m, id, a.at("values").dump()); !s) throw ApiError(s.message());
         return json::parse(doc::detailInputsJson(m.document(), id));
       }},
      {"detail_inputs",
       "docs/lanes/partdetail2.md: the parts of the house that have 納まり to give (set_detail_inputs): each with its fields (key, label, kind mm / "
       "ratio / choice / words, least, most, hint, choices, value, given), what the model has already (model) and what is 未入力 (missing). 'id': one only. Read only.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) { return json::parse(doc::detailInputsJson(m.document(), a.value("id", std::string()))); }},
      // Lane mep1 (docs/lanes/mep1.md): the building services drawings' inputs and their review.
      {"set_pipe_materials",
       "Lane mep1: the 配管設備の使用材料表 (規則1条の3 第4項 表一（十）「配管設備に用いる材料の種別」), the whole list "
       "replaced ([] takes all away): 'rows' [{system: service (引込み管) / water (給水管) / hot_water (給湯管) / drain "
       "(排水管) / vent (通気管) / gas (ガス管), material (材料の種別, required, e.g. 硬質ポリ塩化ビニル管), place (部位: "
       "屋外埋設・床下 …), diameter (\"20φ\"), measure (保温・防露・防食), source}], one line each. Only what the person "
       "said: never a guessed material. One undo step. Drawn as the set's 配管設備の使用材料表. plumbing_info reads it.",
       SCHEMA({"type": "object", "properties": {"rows": {"type": "array", "items": {"type": "object", "properties": {
                   "system": {"type": "string", "enum": ["service", "water", "hot_water", "drain", "vent", "gas"]},
                   "material": {"type": "string"}, "place": {"type": "string"}, "diameter": {"type": "string"},
                   "measure": {"type": "string"}, "source": {"type": "string"}}, "required": ["system", "material"]}}},
               "required": ["rows"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::PipeMaterial> rows;
         const json& list = a.at("rows");
         if (!list.is_array()) throw ApiError("'rows' is a list");
         for (const json& r : list) {
           if (!r.is_object()) throw ApiError("each row is an object");
           rows.push_back({r.value("system", std::string()), r.value("place", std::string()), r.value("material", std::string()),
                           r.value("diameter", std::string()), r.value("measure", std::string()), r.value("source", std::string())});
         }
         if (const Status done = doc::setPipeMaterials(m, rows); !done) throw ApiError(done.message());
         return json::parse(doc::plumbingInfoJson(m.document()));
       }},
      {"set_plumbing_spec",
       "Lane mep1: the 配管設備の仕様書 (規則1条の3 第4項 表一（十）), its nine items as the person writes them: 'items' "
       "{key: text} with keys corrosion (腐食防止の措置), safety_device (圧力タンク・給湯設備の安全装置の種別), backflow "
       "(水栓の逆流防止の措置), freeze (給水管の防凍の措置), tank_rust (金属製の給水タンク等のさび止め), water_hammer "
       "(ウォーターハンマー防止の措置), gas_joint (ガス栓の接合方法), gas_overflow (ガスの過流出の停止機構の種別), trap "
       "(排水トラップの深さ及び付着・沈殿しない措置). Keys given change (\"\" takes one away), the rest stay; one line, up to "
       "200 characters; an item that does not apply is written so (「該当なし（直結給水のため）」). No default is filled in "
       "(plumbing_info's spec_items show the manual's example words). One undo step.",
       SCHEMA({"type": "object", "properties": {"items": {"type": "object", "additionalProperties": {"type": "string"}}},
               "required": ["items"]}),
       [](doc::Modeler& m, const json& a) {
         const json& items = a.at("items");
         if (!items.is_object()) throw ApiError("'items' is an object {key: text}");
         std::map<std::string, std::string> given;
         for (const auto& [key, value] : items.items()) {
           if (!value.is_string()) throw ApiError("'" + key + "' is a text");
           given[key] = value.get<std::string>();
         }
         if (const Status done = doc::setPlumbingSpec(m, given); !done) throw ApiError(done.message());
         return json::parse(doc::plumbingInfoJson(m.document()));
       }},
      {"set_electrical_service",
       "Lane mep1: the electricity's supply as the person gives it (規則1条の3 第4項 表一（五）「常用の電源…の種類」): "
       "'supply' (e.g. 単相3線式 100V/200V), 'service' (how it comes in: 架空引込み・地中引込み), 'note', 'source' (the "
       "power company's papers …); the whole replaced (none given: taken away). The places are place_device's "
       "service_point / power_meter / distribution_board. Drawn on the services plans and the 電気設備の構造詳細図. One "
       "undo step.",
       SCHEMA({"type": "object", "properties": {"supply": {"type": "string"}, "service": {"type": "string"},
               "note": {"type": "string"}, "source": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         const doc::ElectricalService s{textOr(a, "supply", {}), textOr(a, "service", {}), textOr(a, "note", {}),
                                        textOr(a, "source", {})};
         if (const Status done = doc::setElectricalService(m, s); !done) throw ApiError(done.message());
         return json::parse(doc::plumbingInfoJson(m.document()));
       }},
      {"set_fixture_plumbing",
       "Lane mep1: where a sanitary fixture ('id', list_fixtures) drains to and whether it has hot water: 'drain_to' auto "
       "(the nearest 汚水ます; an upper storey's fixture: the nearest drain_stack) / basin:N (the N-th point of "
       "set_site_drainage, from 1; not a 雨水ます) / a drain_stack's id; 'hot' auto (by its kind: a unit bath, washbasin and "
       "kitchen have hot water, a toilet and a washing machine pan not) / yes / no. Lane refcompare5: where its pipes come up, "
       "from the product's own drawing (never guess: leave out what is not known, it is written 未入力): 'tap' {side_mm, "
       "back_mm, height_mm} and 'drain' {side_mm, back_mm}: side_mm from the fixture's centre, + to the right as one stands "
       "facing it, back_mm out from its back, height_mm above the floor; null takes a value (or the whole) away; "
       "a unit bath's 'reheat_outlet' {side_mm, back_mm, height_mm} (追焚きの口・循環口: the 追焚き管 runs from the heater to it); "
       "'position_source' the drawing they are from. They move, turn and are mirrored with the fixture; the construction "
       "set's services plan draws them there and its 衛生器具表 writes them. Keys not given stay. One undo step. "
       "plumbing_info reads the fixtures' connections and the system.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}, "drain_to": {"type": "string"},
               "hot": {"type": "string", "enum": ["auto", "yes", "no"]},
               "tap": {"type": ["object", "null", "string"], "properties": {"side_mm": {"type": ["number", "null"]},
                       "back_mm": {"type": ["number", "null"]}, "height_mm": {"type": ["number", "null"]}}},
               "drain": {"type": ["object", "null", "string"], "properties": {"side_mm": {"type": ["number", "null"]},
                         "back_mm": {"type": ["number", "null"]}}},
               "reheat_outlet": {"type": ["object", "null", "string"], "properties": {"side_mm": {"type": ["number", "null"]},
                         "back_mm": {"type": ["number", "null"]}, "height_mm": {"type": ["number", "null"]}}},
               "position_source": {"type": ["string", "null"]}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         std::optional<std::string> drain, hot;
         if (a.contains("drain_to")) drain = text(a, "drain_to");
         if (a.contains("hot")) hot = text(a, "hot");
         const std::string id = text(a, "id");
         m.history().beginGroup("Fixture Plumbing");
         Status done = doc::setFixturePlumbing(m, id, drain, hot);
         if (done && (a.contains("tap") || a.contains("drain") || a.contains("reheat_outlet") || a.contains("position_source"))) {  // lane refcompare5
           json given = json::object();
           for (const char* key : {"tap", "drain", "reheat_outlet", "position_source"})
             if (a.contains(key)) given[key] = a.at(key);
           done = doc::setFixtureOutlets(m, id, given.dump());
         }
         if (!done) {
           m.history().abortGroup();
           throw ApiError(done.message());
         }
         m.history().endGroup();
         return json::parse(doc::plumbingInfoJson(m.document()));
       }},
      // Lane mep1 段 2: the runs of the pipes and the cables.
      {"set_pipe_run",
       "Lane mep1 段 2: a run of a pipe or a cable (給排水衛生・電気設備図の「配管設備の種別及び配置」). Without 'id': a new run: "
       "'system' service (引込み管) / water (給水管) / hot_water (給湯管) / drain (排水管) / vent (通気管) / gas (ガス管) / power "
       "(電気配線) / duct (ダクト) / refrigerant (冷媒管; drawn from an indoor unit to its outdoor unit it says they go together) / reheat (追焚き管, 往き・戻りの 2 本を 1 本の線で), 'points' [[x,y,z]…] (world mm, 2 or more; a pipe under the floor is usually FL−300 on the lowest "
       "storey; a fall from the first point to the last is the drain's slope as drawn), and optional 'size' (\"100φ\"), "
       "'place' (床下・壁内 …), 'slope' (\"1/100\"), 'note', 'from' / 'to' (a fixture's or a device's id, or basin:N; not "
       "given: what is within 400 mm of the line's ends), 'sleeve' (\"150φ\") and 'sleeve_bars' (\"斜め 4-D13\"): the sleeve where the run goes through the "
       "foundation and the bars round it (not given: 未入力). An end joined to a fixture whose tap (a supply) or drain has its place given "
       "(set_fixture_plumbing) is put there, and goes with it when the place is changed. With 'id': the keys given change (the run is then the person's, "
       "no longer a proposal). One undo step. Drawn on the services plans only (duct and refrigerant: on the construction set's 換気・空調図 only). list_pipe_runs reads them.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"},
               "system": {"type": "string", "enum": ["service", "water", "hot_water", "drain", "vent", "gas", "power", "duct", "refrigerant", "reheat"]},
               "points": {"type": "array", "items": {"type": "array", "items": {"type": "number"}}},
               "size": {"type": "string"}, "place": {"type": "string"}, "slope": {"type": "string"}, "note": {"type": "string"},
               "from": {"type": "string"}, "to": {"type": "string"}, "sleeve": {"type": "string"}, "sleeve_bars": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         if (!a.contains("id")) {
           doc::PipeRunInput r;
           r.sleeve = textOr(a, "sleeve", {}), r.sleeveBars = textOr(a, "sleeve_bars", {});  // lane elevparts1
           r.system = text(a, "system");
           r.points = points(a, "points");
           r.size = textOr(a, "size", {});
           r.place = textOr(a, "place", {});
           r.slope = textOr(a, "slope", {});
           r.note = textOr(a, "note", {});
           r.from = textOr(a, "from", {});
           r.to = textOr(a, "to", {});
           return idResult(must(doc::addPipeRun(m, r)));
         }
         doc::PipeRunChange c;
         for (const auto& [key, field] : std::vector<std::pair<const char*, std::optional<std::string>*>>{
                  {"system", &c.system}, {"size", &c.size}, {"place", &c.place}, {"slope", &c.slope}, {"note", &c.note},
                  {"from", &c.from}, {"to", &c.to}, {"sleeve", &c.sleeve}, {"sleeve_bars", &c.sleeveBars}})
           if (a.contains(key)) *field = text(a, key);
         if (a.contains("points")) c.points = points(a, "points");
         if (const Status done = doc::changePipeRun(m, text(a, "id"), c); !done) throw ApiError(done.message());
         return idResult(text(a, "id"));
       }},
      {"propose_pipe_routes",
       "Read only (lane mep1 段 2): the routes the app would draw from the connections (plumbing_info's system): each "
       "fixture's drain to its stack or basin, a stack down and out, the water from the stop valve and the hot water from "
       "the heater to each fixture, the gas to each gas cock, the electricity to each board; square to the axes, level, "
       "under the floor. 'systems' (optional) the ones wanted. Returns runs [{system, from, to, size, points}] and notes. "
       "apply_pipe_routes writes them.",
       SCHEMA({"type": "object", "properties": {"systems": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         std::vector<std::string> systems;
         if (a.contains("systems")) systems = a.at("systems").get<std::vector<std::string>>();
         return json::parse(doc::routeProposalJson(doc::proposePipeRoutes(m.document(), systems)));
       }},
      {"apply_pipe_routes",
       "Lane mep1 段 2: propose_pipe_routes written as runs (one undo step); the runs proposed before and not changed "
       "since are taken away first (the person's stay). 'systems' as propose_pipe_routes: only those are taken away and "
       "drawn again, the other systems' runs stay. Lane sheets3 (製図レビュー3 S-1): "
       "'drain_slope' (e.g. \"1/100\", the person's choice: the law gives no figure) is given to the drain runs written "
       "(they are level as proposed: their slope was 未入力 on the 計算書). Returns the ids and notes.",
       SCHEMA({"type": "object", "properties": {"systems": {"type": "array", "items": {"type": "string"}},
                                                "drain_slope": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         std::vector<std::string> systems;
         if (a.contains("systems")) systems = a.at("systems").get<std::vector<std::string>>();
         doc::RouteProposal p = doc::proposePipeRoutes(m.document(), systems);
         if (const std::string slope = textOr(a, "drain_slope", {}); !slope.empty())
           for (doc::PipeRunInput& r : p.runs)
             if (r.system == "drain" && r.slope.empty()) r.slope = slope;
         const auto ids = must(doc::applyPipeRoutes(m, p));
         return json{{"ids", ids}, {"notes", p.notes}};
       }},
      {"set_drain_basis",
       "Lane mep1 段 2: the basis the person takes for the drain's sizes and slopes (令第129条の2の4 第3項 and 昭50建告第1597号 "
       "give no figure): 'name' (e.g. the city's 排水設備の指針), 'source' (where, which edition; required with slopes), "
       "'slopes' [{max_diameter (mm), min_slope \"1/50\"}] (each size up to max_diameter needs at least min_slope). "
       "Empty: taken away. One undo step. list_pipe_runs' drain_calculation compares each drain run (the "
       "排水のための配管設備の容量及び傾斜の計算書 of the drawing set).",
       SCHEMA({"type": "object", "properties": {"name": {"type": "string"}, "source": {"type": "string"},
               "slopes": {"type": "array", "items": {"type": "object", "properties": {"max_diameter": {"type": "number"},
                         "min_slope": {"type": "string"}}, "required": ["max_diameter", "min_slope"]}}}}),
       [](doc::Modeler& m, const json& a) {
         doc::DrainBasis b{textOr(a, "name", {}), textOr(a, "source", {}), {}};
         if (a.contains("slopes"))
           for (const json& s : a.at("slopes")) b.slopes.push_back({s.value("max_diameter", 0.0), s.value("min_slope", std::string())});
         if (const Status done = doc::setDrainBasis(m, b); !done) throw ApiError(done.message());
         return json::parse(doc::pipeRunsJson(m.document()));
       }},
      {"list_pipe_runs",
       "Read only (lane mep1 段 2): the runs (set_pipe_run / apply_pipe_routes): id, system, label, size, place, slope, "
       "note, from, to, proposed, points, length_mm, drop_mm; 'drain_calculation' (each drain run: section, size, slope, "
       "slope_drawn, fixtures draining through it, the basis's required slope, state 入力した基準の値内 / 入力した基準より"
       "緩い / 未入力 / 未評価) and 'drain_basis' (set_drain_basis). 'clashes' (lane detailrest3): where a pipe goes through the foundation's stem, "
       "a column, a beam or a bearing wall: {number, run, kind stem / column / beam / bearing_wall, member, pipe, way, what, place, height, to_decide, at, "
       "inside_mm, size_given}. No way is changed by itself and none is judged fit: move the points with set_pipe_run, or ask the structure's designer. "
       "'foundation' {sleeves [{no, part, at, place, from_ground, from_top, runs, pipes, sleeve, "
       "sleeve_bars, near}], in_concrete}: where the runs go through the foundation.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         json r = json::parse(doc::pipeRunsJson(m.document()));
         r["foundation"] = json::parse(doc::pipeSleevesJson(m.document()));  // lane elevparts1
         return r;
       }},
      {"plumbing_info",
       "Read only (lane mep1): what the services drawings are made of: 'materials' (set_pipe_materials), 'spec' and "
       "'spec_items' [{key, words (表一's), value or null, example (the MLIT manual's 作成例 words; never filled in)}] "
       "(set_plumbing_spec), 'electrical' (set_electrical_service), 'fixtures' [{id, kind, label, room, level, hot, "
       "hot_given, reheat, drain_to, drain_name, drain_given, drain_missing, tap / drain / reheat_outlet {side_mm, back_mm, height_mm, at} or "
       "null (未入力), position_source, positions_for_other_product}] (set_fixture_plumbing), 'basins' (the "
       "drainage points a fixture may drain to, key basin:N), 'system' {supply, drain, electrical: [{id, parent, kind, "
       "label, note, hot}], end (配管設備の末端の連結先), notes (what is missing)}, 'point_kinds' (place_device's services "
       "kinds) and 'pipe_systems'. The routes of the pipes are not modelled (stage 2).",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::plumbingInfoJson(m.document())); }},
      {"mep_review",
       "Read only (lane mep1): the building services drawings' 明示すべき事項 (規則1条の3 第4項 表一（三）（五）（十）, the "
       "MLIT manual's checklist 11-1〜11-5) with what is given: rows [{number, item, drawing, state 未入力 / 入力不足 / "
       "入力済み / 要確認 / 未評価, details}]. Never a pass: what the permit office accepts is theirs to say.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::mepReviewJson(m.document())); }},
      // docs/lanes/region2.md: the region's rules on the site's shape and place, as stage 1 (and 3, 10) show them.
      {"site_ordinance",
       "docs/lanes/region2.md: the region's rules that need the site's shape or address ('prefecture': null, or the prefecture whose "
       "ordinance stands in for a town without data: always tell its 'caution'), checked as the permit rows show "
       "them: 'rows' (item, state, details, targets: 路地状敷地の幅員, がけと擁壁, 角敷地の隅切り, 防火の区域（法22条区域・新たな"
       "防火規制）, and when they apply 地階の住戸の居室 and 高さの最低限度), 'inputs' (what set_site_ordinance keeps), "
       "'building_ordinance' (the region's values used: flag_lot rows, cliff, corner_cut), 'corners' (where two roads meet: "
       "angle_deg, road_widths_mm, needs_cut, cut triangle, building_inside), 'address_chome' (town, chome read from the "
       "地名地番) and 'height_relief' (the height district's relief in words). docs/lanes/regionhiro.md: 'areas' (the city's "
       "parts with wind_v0_mps, snow_depth_m, energy_zone, snow_formula, towns), 'site_area' (the part found: id, name, how "
       "入力 / 地名地番から), 'energy_zone' (zone from the region's data, basis, missing, given = the one set_energy_route "
       "holds), 'snow' (depth_m, basis, missing — e.g. the site's height above sea level is needed —, formula, by_formula) "
       "and 'cliff_rule' (the cliff rule by the building's side: above / below {height_m, inclusive (以上) or not (超), "
       "distance_factor}, sides_differ, below_from top/toe). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::siteOrdinanceJson(m.document())); }},
      {"set_site_ordinance",
       "docs/lanes/region2.md: what the person says about the site for the region's rules (one undo step; sections given "
       "are merged, keys left out stay, a number 0 or null clears it, \"\" clears a choice): 'flag_lot' {is yes/no, "
       "length_mm, width_mm (the passage's narrowest)}, 'cliff' {is yes/no, height_mm, distance_mm (from the cliff's foot "
       "to the building), side above/below, measure retaining_wall/exempt/none, "
       "place (where it is, in words: written on the 配置図 and the sections with the rest)}, 'corner' {cut yes/no: the corner's cut "
       "is made road-like}, 'height' {north_water_mm (water or railway north), north_ground_higher_mm (the ground north "
       "is higher by), minimum_area yes/no (in the minimum height's area)}, 'area' {id: the part of the city, one of "
       "site_ordinance's areas; \"\" clears (then the part is found from the 地名地番's town where the data lists it)}, "
       "'snow' {site_elevation_m: the site's height above sea level in m, for a 垂直積雪量 given as a formula of it "
       "(広島県); null clears}, 'source' (what it was read from). The cliff's distance is from its foot for a building "
       "above, and from its top for one below where the region's rule says so (cliff_rule.below_from); where the rule's "
       "heights differ by side (cliff_rule.sides_differ), give side. Only on the person's word. Answers as site_ordinance "
       "does.",
       SCHEMA({"type": "object", "properties": {
               "flag_lot": {"type": "object", "properties": {"is": {"type": "string", "enum": ["", "yes", "no"]},
                            "length_mm": {"type": ["number", "null"]}, "width_mm": {"type": ["number", "null"]}}},
               "cliff": {"type": "object", "properties": {"is": {"type": "string", "enum": ["", "yes", "no"]},
                         "height_mm": {"type": ["number", "null"]}, "distance_mm": {"type": ["number", "null"]},
                         "side": {"type": "string", "enum": ["", "above", "below"]},
                         "measure": {"type": "string", "enum": ["", "retaining_wall", "exempt", "none"]},
                         "place": {"type": "string"}}},
               "corner": {"type": "object", "properties": {"cut": {"type": "string", "enum": ["", "yes", "no"]}}},
               "height": {"type": "object", "properties": {"north_water_mm": {"type": ["number", "null"]},
                          "north_ground_higher_mm": {"type": ["number", "null"]},
                          "minimum_area": {"type": "string", "enum": ["", "yes", "no"]}}},
               "area": {"type": "object", "properties": {"id": {"type": "string"}}},
               "snow": {"type": "object", "properties": {"site_elevation_m": {"type": ["number", "null"]}}},
               "source": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         must(doc::setSiteOrdinance(m, a.dump()));
         return json::parse(doc::siteOrdinanceJson(m.document()));
       }},
      // Lane district (docs/406 その 13 の 2): 地区計画・建築協定.
      {"district_plan",
       "Lane district: 地区計画 and 建築協定 as given (set_district_plan / set_building_agreement) and the permit rows they "
       "make: 'district', 'agreement' (as kept), 'status' (unchecked / outside / inside_no_rules / inside), 'stage1_rows' "
       "(地区計画の区域, and when inside 敷地面積の最低限度・用途の制限・建蔽率容積率・届出認定の知らせ; 建築協定) and 'stage10_rows' "
       "(inside: 壁面の位置・高さの最高限度・垣又はさく), 'wall_position' (road_mm, neighbor_mm, limit_line [[x, y], ...], "
       "closest, under, under_length_mm) and 'height' (height_mm, eave_mm, north_clause chosen by the eave); 'papers' (lane "
       "district2: what the papers show: outline_row (計画概要), other_zones (第三面 5), site_plan_wall_limit, "
       "section_height_limit, check_table (地区計画の照合表), agreement_form_side2 (建築協定等手続状況届出書 第二面), submissions "
       "(提出図書)). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::districtPlanJson(m.document())); }},
      {"set_district_plan",
       "Lane district: whether the site is in a 地区計画 and, if so, the values of the city's ordinance (建築基準法 第68条の2の"
       "条例: only what the ordinance made rules is checked; the rest is 届出 only). All replaced ({} back to unchecked). "
       "'status' unchecked (確かめていない, the default: 未入力, never a pass) / outside (区域外) / inside_no_rules (区域内だが地区"
       "整備計画なし) / inside; 'name' (…地区地区計画), 'subarea' (A地区), 'ordinance' (the ordinance's name); 'source' "
       "{title, url, checked_on, version, note} (required for every answer: without it the row is 入力不足); 'items' (inside; "
       "each an object, \"none\" for 定めなし, left out for 未入力): use {text (the ordinance's words), verdict ok / ng / \"\" "
       "(the person's judgement)}, min_site_area {m2, per_unit_m2, units, exempt_text}, wall_position {road_m, neighbor_m, "
       "text, exceptions [centerline_3m, storage_2_3m_5m2, carport_2_3m], exceptions_text}, max_height {abs_m, north "
       "[{eave_max_m | eave_over_m, a, b_m}], north_ground_relief (the ordinance relieves a higher ground north: (差−1 m)/2), "
       "exempt_text, text}, max_coverage_pct, max_far_pct, fence {open_required, road_only, text}, greening_min_pct, "
       "design_text; 'notification_only' [{item, text}] (in the plan but not in the ordinance: listed as 届出で確認); "
       "'procedures' {notification done / planned / not_required, notification_month}; 'straddle' (lane district2, 条例第11条: "
       "the site across the district's edge or two subareas) {other: \"outside\" or the other subarea's name, majority this / "
       "other (where the site's greater part is), line [[x, y], ...] (mm, the line across the site, drawn on the site plan), "
       "note}. Values only from the ordinance's tables on the person's word, never guessed. One undo step. Answers as "
       "district_plan does.",
       SCHEMA({"type": "object", "properties": {
               "status": {"type": "string", "enum": ["unchecked", "outside", "inside_no_rules", "inside"]},
               "name": {"type": "string"}, "subarea": {"type": "string"}, "ordinance": {"type": "string"},
               "source": {"type": ["object", "string"]}, "items": {"type": "object"},
               "notification_only": {"type": "array"}, "procedures": {"type": "object"}, "straddle": {"type": "object"}}}),
       [](doc::Modeler& m, const json& a) {
         const auto all = doc::withDistrictSection(m.document().settings().districtPlan, "district", a.dump());
         if (!all) throw ApiError(all.error());
         must(m.setDistrictPlan(*all));
         return json::parse(doc::districtPlanJson(m.document()));
       }},
      {"set_building_agreement",
       "Lane district: whether the site is in a 建築協定 (建築基準法 第69条〜第77条). Not a permit item (not a 建築基準関係規定): "
       "kept for its state and the notice in stage 1, never compared. All replaced ({} back to unchecked). 'status' unchecked "
       "/ outside / inside, 'name' (協定名), 'consulted' done (協議済) / in_progress (協議中), 'source' {title, url, "
       "checked_on, note}. One undo step. Answers as district_plan does.",
       SCHEMA({"type": "object", "properties": {
               "status": {"type": "string", "enum": ["unchecked", "outside", "inside"]}, "name": {"type": "string"},
               "consulted": {"type": "string", "enum": ["", "done", "in_progress"]}, "source": {"type": ["object", "string"]}}}),
       [](doc::Modeler& m, const json& a) {
         const auto all = doc::withDistrictSection(m.document().settings().districtPlan, "agreement", a.dump());
         if (!all) throw ApiError(all.error());
         must(m.setDistrictPlan(*all));
         return json::parse(doc::districtPlanJson(m.document()));
       }},
      {"confirm_permit_stage",
       "docs/212: a person's mark that a permit workflow stage (1-12) was looked at. It keeps a fingerprint of the "
       "stage's rows now; when the model changes them, permit_checks shows the stage as 要再確認 with the rows that "
       "changed. 'confirmed' false takes the mark away. 'by' (who), 'note', 'on' (YYYY-MM-DD, default today). Only "
       "on the person's word: never mark a stage yourself. A record that a person looked, never a pass. One undo step.",
       SCHEMA({"type": "object", "properties": {"stage": {"type": "integer", "minimum": 1, "maximum": 12},
               "confirmed": {"type": "boolean"}, "by": {"type": "string"}, "note": {"type": "string"},
               "on": {"type": "string"}}, "required": ["stage"]}),
       [](doc::Modeler& m, const json& a) {
         const int stage = a.at("stage").get<int>();
         must(m.setPermitConfirmation(stage, a.value("confirmed", true), textOr(a, "by", ""), textOr(a, "note", ""),
                                      textOr(a, "on", "")));
         return json{{"stage", stage}, {"state", doc::permitConfirmation(m.document(), stage).state}};
       }},
      {"area_table",
       "Areas by storey measured from the model (m2): per level 'enclosed' (everything the walls standing on it "
       "enclose, within the wall lines, with or without rooms), regions, rooms, regions_without_room, room_centre, "
       "room_inner (null = not evaluated), slab (plan area of the slabs whose top lies on the level, openings "
       "taken out), slabs, unreadable_walls (walls reshaped by hand: not read), legal_floor (床面積 by the Building "
       "Standards Act Enforcement Order art. 2 (1) iii: within the wall lines where there is a floor; "
       "\"not_evaluated\" when it cannot be read). total_legal_floor (延べ面積, iv), ratio_floor_area (the total "
       "the floor area ratio is worked out from: less the rooms marked with set_room_finish ratio_part, each kind "
       "up to its share, listed in ratio_parts; docs/162) and building_area (建築面積, ii: every storey within the wall lines plus eaves "
       "beyond 1 m, back 1 m) with 'legal_notes' (the basis, what was assumed and what is not evaluated; docs/141). "
       "include_csv: true adds UTF-8 CSV (BOM).",
       SCHEMA({"type": "object", "properties": {"include_csv": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         const doc::AreaTable t = doc::areaTable(m.document());
         json rows = json::array();
         for (const auto& r : t.rows)
           rows.push_back({{"level", r.level}, {"elevation", r.elevation},
                           {"enclosed", r.enclosedKnown ? json(r.enclosedArea / 1e6) : json(nullptr)}, {"regions", r.regions},
                           {"rooms", r.rooms}, {"regions_without_room", r.regionsWithoutRoom},
                           {"room_centre", r.roomCentre / 1e6},
                           {"room_inner", r.innerMissing == 0 ? json(r.roomInner / 1e6) : json(nullptr)},
                           {"slab", r.slabArea / 1e6}, {"slabs", r.slabs}, {"unreadable_walls", r.unreadableWalls},
                           {"legal_floor", !r.enclosedKnown ? json(nullptr) : r.legalKnown ? json(r.legalFloor / 1e6) : json("not_evaluated")},
                           {"basement", r.basement}, {"ceiling", r.ceiling > 0 ? json(r.ceiling) : json(nullptr)},
                           {"basement_check", basementJson(r.judgement)}});
         bool allKnown = true;
         for (const auto& r : t.rows) allKnown = allKnown && (!r.enclosedKnown || r.legalKnown);
         json result{{"levels", rows}, {"total_enclosed", t.enclosedTotal / 1e6}, {"total_room_centre", t.roomCentreTotal / 1e6},
                     {"total_slab", t.slabTotal / 1e6},
                     {"total_legal_floor", allKnown ? json(t.legalTotal / 1e6) : json("not_evaluated")},
                     {"building_area", t.buildingKnown ? json(t.buildingArea / 1e6) : json("not_evaluated")},
                     {"ratio_floor_area", t.ratioKnown ? json(t.ratioTotal / 1e6) : json("not_evaluated")},
                     {"ground", t.groundKnown ? json(t.ground) : json("not_evaluated")},
                     {"legal_notes", t.legalNotes}};
         // docs/lanes/rebarloft.md: the 小屋裏物置 (not in the floor areas above when the handling says so).
         if (const json attic = json::parse(doc::atticStoragesJson(m.document())); !attic.at("items").empty())
           result["attic_storages"] = attic;
         // docs/lanes/porch.md: each porch / outside steps, how it counts (in legal_floor and building_area above).
         if (!t.porchAreas.empty()) {
           json porches = json::array();
           for (const auto& p : t.porchAreas)
             porches.push_back({{"id", p.id}, {"name", p.name}, {"type", p.type}, {"level", p.level}, {"floor_m2", p.floorMm2 / 1e6},
                                {"building_m2", p.buildingMm2 / 1e6},
                                {"building_added_m2", (p.buildingMm2 - p.buildingOverlapMm2) / 1e6},  // lane ifix (誤-5)
                                {"floor_text", p.floorText}, {"building_text", p.buildingText},
                                {"look_at", p.lookAt}});
           result["porches"] = porches;
         }
         // docs/lanes/baywindow.md: each bay window, how it counts (what counts is in legal_floor and building_area above).
         if (!t.bayWindowAreas.empty()) {
           json bays = json::array();
           for (const auto& b : t.bayWindowAreas)
             bays.push_back({{"id", b.id}, {"name", b.name}, {"storey", b.storey}, {"level", b.level}, {"state", b.state},
                             {"floor_m2", b.floorMm2 / 1e6}, {"building_m2", b.floorMm2 / 1e6}, {"text", b.text}, {"note", b.note},
                             {"look_at", b.lookAt}});
           result["bay_windows"] = bays;
         }
         // A4-4: the grounds the storeys were judged against, and 法52条3項's 住宅等 floor area and limit.
         json grounds = json::array();
         for (const auto& g : t.grounds.grounds) grounds.push_back({{"name", g.name}, {"z", g.z}});
         result["basement_grounds"] = {{"grounds", grounds}, {"zoned", t.grounds.zoned}, {"source", t.grounds.source},
                                       {"problem", t.grounds.problem}};
         result["dwelling_share"] = {{"state", t.dwelling.state}, {"main_use", t.dwelling.mainUse},
                                     {"area", t.dwelling.area / 1e6}, {"limit", t.dwelling.limit / 1e6},
                                     {"similar", t.dwelling.similar}, {"notes", t.dwelling.notes}};
         json parts = json::array();
         for (const auto& part : t.ratioParts)
           parts.push_back({{"part", part.code}, {"label", part.label}, {"basis", part.basis}, {"rooms", part.rooms}, {"area", part.area / 1e6},
                            {"limit", part.limit >= 0.0 ? json(part.limit / 1e6) : json(nullptr)}, {"excluded", part.excluded / 1e6}});
         result["ratio_parts"] = parts;
         if (a.value("include_csv", false)) result["csv"] = doc::areaTableCsv(t);
         return result;
       }},
      {"list_rooms",
       "Every room (create_room) with its region as the walls are now: id, name, level, closed, problem, "
       "area_centre / area_inner (m2; area_inner null = not evaluated), inner_perimeter (mm), outlines, walls; "
       "'lines' (divide_room) and 'one_space_with': the rooms no wall parts from it. "
       "A room whose walls were opened reports closed=false and no area.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         json rooms = json::array();
         double centre = 0.0;
         int open = 0;
         for (const doc::RoomInfo& r : m.rooms()) {
           rooms.push_back(roomJson(r));
           if (r.closed && r.problem.empty()) centre += r.centreArea;
           else ++open;
         }
         return json{{"rooms", rooms}, {"total_area_centre", centre / 1e6}, {"not_counted", open},
                     {"basis", "area_centre: within the lines the walls were drawn on; area_inner: within the wall faces. "
                               "Not a legal floor area (no rules on what counts are applied)."}};
       }},
      {"create_slab",
       "A floor slab: 'outline' of plan points ([x, y] or \"X1/Y1\") or 'grid' {x: [\"X1\", \"X4\"], y: "
       "[\"Y1\", \"Y3\"]} for the rectangle between those lines, widened by 'overhang' (mm). Its top is "
       "at 'top' (default 0), 'thickness' below. Attribute kind=slab. One undo step.",
       SCHEMA({"type": "object", "properties": {
         "outline": {"type": "array"}, "grid": {"type": "object"}, "overhang": {"type": "number"},
         "top": {"type": "number"}, "thickness": {"type": "number"}}, "required": ["thickness"]}),
       [](doc::Modeler& m, const json& a) {
         const GridLookup grid(m.document());
         std::vector<gp_Pnt> pts;
         if (a.contains("grid")) {
           const json& g = a.at("grid");
           const auto xs = ObjectFilter::strings(g, "x"), ys = ObjectFilter::strings(g, "y");
           if (xs.size() != 2 || ys.size() != 2) throw ApiError("'grid' needs two x and two y line names");
           const double over = numberOr(a, "overhang", 0.0);
           double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
           for (const std::string& xn : xs) {
             for (const std::string& yn : ys) {
               const gp_Pnt p = grid.crossing(xn, yn);
               x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
             }
           }
           pts = {gp_Pnt(x0 - over, y0 - over, 0), gp_Pnt(x1 + over, y0 - over, 0), gp_Pnt(x1 + over, y1 + over, 0),
                  gp_Pnt(x0 - over, y1 + over, 0)};
         } else {
           const json& list = arg(a, "outline");
           if (!list.is_array()) throw ApiError("'outline' must be an array");
           for (const json& p : list) pts.push_back(grid.point(p, 0.0));
         }
         return idResult(must(m.createSlab(pts, numberOr(a, "top", 0.0), number(a, "thickness"))));
       }},
      {"list_sections",
       "Sections for create_member. system: steel (default, legacy behavior) or timber; role filters timber roles. "
       "Read get_construction_guide first. Timber returns provenance, default_section and section objects. "
       "Sheets and unselected products cannot be swept into members. Built-in steel catalog (1,204 steel "
       "sections: H, I, BOX, PIPE, ANGLE, CHANNEL, C, CT, FB, SB, RB, HB). 'query': part of the id or name "
       "(e.g. \"400x200\", \"BCP-350\"); 'family' narrows to one family. 'exact' lists the id / name equal "
       "to the query; 'matches' the others, 'limit' (default 50) from 'offset'. A missing size is never "
       "replaced by another one. Rectangles and circles (timber, RC) need no entry: {kind: rectangle, "
       "width, depth} or {kind: circle, diameter}.",
       SCHEMA({"type": "object", "properties": {"system": {"type": "string", "enum": ["steel", "timber", "rc"]}, "role": {"type": "string"}, "query": {"type": "string"}, "family": {"type": "string"},
                                                "limit": {"type": "integer"}, "offset": {"type": "integer"}}}),
       [](doc::Modeler& m, const json& a) {
         const std::string system = textOr(a, "system", "steel"), role = textOr(a, "role", "");
         const std::string query = textOr(a, "query", ""), family = textOr(a, "family", "");
         const int limit = static_cast<int>(numberOr(a, "limit", 50)), offset = static_cast<int>(numberOr(a, "offset", 0));
         if (limit < 1 || limit > 500 || offset < 0) throw ApiError("limit: 1 to 500, offset: 0 or more");
         if (system == "timber") {
           const json data = json::parse(construction::guideData(system, constructionPatch(m, system)));
           const auto& roles = data.at("roles").at("entries");
           if (!role.empty() && !roles.contains(role)) throw ApiError("unknown timber role '" + role + "'");
           json exact = json::array(), matches = json::array();
           int total = 0;
           for (const auto& [id, s] : data.at("sections").at("entries").items()) {
             if (!role.empty()) {
               const auto& choices = roles.at(role).at("sections");
               if (std::find(choices.begin(), choices.end(), json(id)) == choices.end()) continue;
             }
             const std::string kind = s.at("kind"), name = s.at("name");
             const std::string entryFamily = kind == "rectangle" ? "TIMBER" : kind == "sheet" ? "PLYWOOD" : "PRODUCT";
             if (!family.empty() && family != entryFamily) continue;
             json e = s;
             e["id"] = id; e["family"] = entryFamily;
             e["source"] = data.at("sections").at("source");
             e["normative"] = construction::sectionNormative(data.at("sections"), id);  // lane smallfix10: per entry
             e["creatable_member"] = kind == "rectangle";
             if (kind == "rectangle") e["section"] = {{"kind", "rectangle"}, {"width", s.at("width")}, {"depth", s.at("depth")}};
             if (!query.empty() && (id == query || name == query)) { exact.push_back(e); continue; }
             if (!query.empty() && id.find(query) == std::string::npos && name.find(query) == std::string::npos) continue;
             if (total >= offset && total < offset + limit) matches.push_back(e);
             ++total;
           }
           return json{{"system", system}, {"role", role},
                       {"default_section", role.empty() ? json(nullptr) : roles.at(role).at("default_section")},
                       {"exact", exact}, {"matches", matches}, {"total_matches", total}, {"offset", offset}, {"limit", limit},
                       {"units", "mm"}, {"source", data.at("sections").at("source")},
                       {"normative", data.at("sections").at("normative")},
                       {"overrides", data.value("overrides", json::object())}, {"notice", data.at("notice")}};
         }
         if (system != "steel") throw ApiError("section catalog not implemented for system '" + system + "'");
         if (!role.empty()) throw ApiError("steel role filters are not implemented; omit role");
         auto entry = [](const geom::CatalogSection& c) {
           json dims = json::object();
           for (const auto& [k, v] : c.dimensions) dims[k] = v;
           return json{{"id", c.id}, {"name", c.name}, {"family", c.family}, {"standard", c.standard},
                       {"subtype", c.subtype}, {"material_class", c.material}, {"dimensions", dims},
                       {"width", c.section.width}, {"depth", c.section.depth}};
         };
         json exact = json::array(), matches = json::array();
         int total = 0;
         for (const geom::CatalogSection& c : geom::sectionCatalog()) {
           if (!family.empty() && c.family != family) continue;
           if (!query.empty() && (c.id == query || c.name == query)) {
             exact.push_back(entry(c));
             continue;
           }
           if (!query.empty() && c.id.find(query) == std::string::npos && c.name.find(query) == std::string::npos) continue;
           if (total >= offset && total < offset + limit) matches.push_back(entry(c));
           ++total;
         }
         return json{{"exact", exact}, {"matches", matches}, {"total_matches", total}, {"offset", offset},
                     {"limit", limit}, {"units", "mm"}, {"source", geom::sectionCatalogSource()},
                     {"own_sections", "{kind: rectangle, width, depth}, {kind: circle, diameter}, "
                                      "{kind: h, width, depth, web, flange, radius}"}};
       }},
      {"generate_foundation",
       "Plan concrete strip foundations from existing timber sills. inputs: frame (group) OR sources:[sillIds], "
       "stem_width:150,stem_height:600,footing_width:450,footing_thickness:150,packing_mm:20 (planning defaults in mm, not design values), "
       "earth_floors [{outline:[[x,y],...], top_z, thickness (default 150), fill (default true), room}] (docs/lanes/doma.md, strip and mat: an earth floor's 土間コンクリート between the stems, its top at top_z, and the fill under it; kinds foundation_earth_floor / foundation_earth_fill; make_earth_floor fills it from a room), "
       "deep_zones [{outline:[[x,y],...], depth (10 to 1500), slope (default = depth, 0 = upright; a size for drawing), room}] (docs/lanes/refbuild6.md, strip and mat: "
       "the bottom dug down under a floor let down, the outline on the stems' centre lines; lower_floor's dig fills it from a room; null takes them away; result deep_zones with excavation_m3), "
       "deep_work (docs/lanes/digdetail1.md, strip and mat; null takes it away; kept when the foundation is made again): the person's values for the places dug down, "
       "never guessed: {work_space_mm (余掘りの幅), bank (法の勾配: horizontal per 1 of height, 0 upright), wall:{vertical:{bar,pitch} or \"stem\" (as rebar.vertical), "
       "horizontal:{bar, pitch | count}, layers 1|2}, haunch:{bar,pitch} (斜めの打ち増し, mat only), anchorage (×径; else rebar.anchorage), source}. The lowered slab and "
       "footings go by rebar (slab / footing / footing_edge / bottom, with cover_base). check_foundation and lowered_floors give deep_work {bars [{part, bar, count, each_mm, "
       "total_m, how}], earth {shape_m3, excavation_m3, backfill_m3, surplus_m3, status, notes}}: what is not given is 未入力 with no count; the same rows are "
       "beside the 構造詳細図（基礎の段差の断面）; the wall's earth pressure and strength stay 未評価, "
       "docs/lanes/stepcrawl1.md: a 人通口 in the wall between two underfloors of different depths: passages [{at:[x,y] (on the stem over the step), from:\"step\", "
       "width, height (both the person's: no law gives a size), sill (its lower edge over the higher side's concrete, default 0), reinforcement:{bar, extend, over, under "
       "(横筋: how many over / under), diagonal, anchorage (mm), corner (斜め筋: how many in all), side:{bar, count (on each side)}}}]. One that does not go in is refused with "
       "the sizes that do; when the dug place moves it goes along, or stays among the inputs not made and is told. Result and check_foundation step_passages [{no, status made|off, "
       "between, clear_mm, passable (the lowered floor's boards may hang in it), concrete_less_m3, form_less_m2, form_more_m2, stem_bars_cut, text, why, moved_from}], its bars in "
       "deep_work.bars (passage: no), deep_work.ways [{zone, other, by passage|open|none, passable, clear_mm}]; whether the wall or the bars are enough is 未評価, "
       "lane floorfound: passages_auto (default true: 人通口 added on interior stems so every underfloor compartment is reached, marked auto; result underfloor_passages); "
       "a sill cut at a 玄関 door lowers the stem there under the earth floor's concrete (result entrances), "
       "inner_stem_width (60 to 600), inner_stem_height (not over stem_height): the interior stems' own sizes, "
       "porch_footings: true or {post:{width:600,depth:400}, terrace:{thickness:150,edge_width:150,edge_depth:250}, posts_only} "
       "(the porches' post footings and terrace slabs, from the porches as they are now), "
       "post_footings:[{at:[x,y],top_z,width:600,depth:400}] (footings of posts outside the house; planning sizes, not design values), "
       "damp_proof_thickness (mm, 0 or absent = none; docs/lanes/smallfix3.md): a 防湿コンクリート (土間) filling the outer outline of "
       "the stems from the footing top, the stems taken out (the sills must form one closed loop); steel floor posts stand on it. "
       "damp_proof_top_z (world mm): its top laid higher than on the footings, on a fill (deep footings, a frost depth: else the "
       "underfloor is a pit below the ground; omitted = on the footings; not together with a dug place). "
       "top_z optional world elevation; omitted = sill bottom minus packing. Sources must be horizontal, coplanar rectangular sills. "
       "Unions intersections per layer for net concrete volume. Preview by default; apply requires expected_revision or atomic proposal/batch. "
       "replace regenerates a plan; edited outputs need on_modified:replace. Identical re-runs do not duplicate a plan. "
       "For isolated pads use inputs:{type:pads,sources:[real floor_post/column IDs],width:300,depth:300,height:150,top_z?}. "
       "Pad top defaults to each source bottom; world-XY rectangle, planning dimensions only. No frame scope for pads. "
       "Coincident sources share a pad; intersecting pads or existing solids cause an atomic error. "
       "For a mat foundation (beta kiso) use inputs:{type:mat,frame OR sources,stem_width:150,stem_height:400 (rise above the slab top),"
       "slab_thickness:150,edge_width:300,edge_depth:150 (edge footing under the outer stems below the slab bottom; 0 = none),"
       "inner_width:300,inner_depth:0 (ground beams under the interior stems below the slab, clipped to the outline; 0 = none),"
       "packing_mm:20,top_z?,passages?:[{at:[x,y],width:600,height:330}]}: stems under the sills on a slab that fills "
       "the outer outline of the stems (the sills must form one closed loop). Passages cut one interior stem each; outer stems, "
       "junctions and overlaps are refused. Type cannot change on replace. "
       "Geometry only: soil, capacity, frost and ventilation remain unassessed. "
       "docs/lanes/rebarloft.md: passages also on a strip foundation (cut from the stem's top down by default; from: \"bottom\" from its "
       "bottom up, a mat's default), each with an optional reinforcement {bar:\"D13\", extend:550 (mm each side), diagonal:\"D10\", "
       "anchorage:400 (mm)} (the notice has no rule for a 人通口: each is checked against 審査マニュアル 図3-35 注1)〜6), a guide not a law, "
       "result passage_checks [{at, width, status ok|ng|undecided, items, fix, span_mm, near_mm}]; added passages sit where the guide's conditions hold and no anchor bolt stands, else say why_here). "
       "pads: pad_axial_kn + pad_axial_source (the post's long-term axial force, the designer's) and pad_unit_weight (default 24 kN/m3) give the 接地圧 row. "
       "rebar (strip and mat; null takes it away): {top:{bar,count}, bottom:{bar,count} (立上りの主筋: 上端・下部の底盤), "
       "vertical:{bar,pitch,hook} (立上りの縦の補強筋), web:{bar,count}, slab:{bar,pitch,both_ways,layers 1|2,hook} (mat), "
       "footing:{bar,pitch}, footing_edge:{bar} (strip, 第4項三号), vent:{bar} (換気口の周辺), grade (SD295), concrete_fc, slump, "
       "cover_stem, cover_base (mm), lap, anchorage (×径), bend (曲げの内法直径 ×径), hook_tail (フックの余長 ×径: these two are drawn on the section details as given, 未入力 without), "
       "corner:{bar,count,leg (mm, one leg)} (隅の補強筋), lap_shift (mm, 隣の重ねとのずらし), lap_place (words), earth_floor:{bar,pitch,cover (mm from its top)} (土間), "
       "earth_dowel:{bar,pitch} (立上りから土間への差し筋), porch_floor:{bar,pitch,cover} (docs/lanes/rebarcorner1.md: the construction set's details of the joints, "
       "sleeves and 土間 are drawn from these; what is not given is written 未入力, never a usual value), source}. A bar is \"D13\" (異形鉄筋) or \"φ9\" (丸鋼). Compared with "
       "告示1347号 第一 第3項五号〜八号・第4項三号 in foundation_ground_table and stage 8; 令73・74・79 for reference only. Never guess bars: "
       "use the drawings' or the person's values. "
       "docs/lanes/pile1.md: piles (基礎ぐい, 小口径鋼管杭) under any type: piles:{spec:{kind:steel_pipe, method, install "
       "(rotary|driven|pressed|vibrated|bored|other), approval (minister|certified|technical|none), approval_no, approval_by, pipe_d, "
       "pipe_t, steel, wing_d, wing_t, length, unit_length, joints, joint_method, tip_depth_gl, bearing_layer, allowable_kn, "
       "allowable_basis, count_spec, embed_mm, head_detail, source (needed with any value)}, at:[[x,y] | {at:[x,y], length}]} "
       "(world mm): each pile (kind foundation_pile, steel, not in the concrete volumes) hangs from the bottom of the concrete "
       "over it (+embed_mm up into it), a pipe with a wing at its tip; no diameter or length given: no shape (never a guessed "
       "size). Change the piles alone with set_foundation_piles, read them with foundation_piles.",
       SCHEMA({"type":"object","properties":{"inputs":{"type":"object"},"replace":{"type":"string"},
         "preview":{"type":"boolean"},"expected_revision":{"type":"integer"},
         "on_modified":{"enum":["ask","replace"]},"name":{"type":"string"}}}),
       [](doc::Modeler& m,const json& a) {
         if(a.contains("expected_revision") && a["expected_revision"]!=m.history().revision())
           throw ApiError("The model changed; preview the foundation again");
         if(a.value("preview",true)) {
           doc::Modeler scratch;scratch.copyFrom(m);json trial=a;trial.erase("expected_revision");
           auto result=json::parse(must(scratch.generateFoundation(trial.dump())));
           result["preview"]=true;result["revision"]=m.history().revision();
           result["apply"]={{"preview",false},{"expected_revision",m.history().revision()}};  // lane mcpwalk1: as generate_frame
           return result;
         }
         if(!a.contains("expected_revision") && !m.history().inGroup())
           throw ApiError("Preview first and supply expected_revision, or apply in a revision-checked batch/proposal");
         auto result=json::parse(must(m.generateFoundation(a.dump())));result["preview"]=false;return result;
       }},
      {"check_foundation",
       "Read-only generated strip-foundation plan status, live source changes, packing gaps and exact concrete volumes. "
       "With piles (docs/lanes/pile1.md) a plan's piles {count, shaped, ids, total_length_mm, length_unknown, count_spec}. "
       "Optional foundation scopes one plan. current is recipe/geometry freshness, not a structural safety verdict. "
       "A plan dug down under a floor let down has deep_zones and deep_work {bars, earth, ways} (generate_foundation inputs.deep_work), step_passages with a 人通口 in the wall of its step. "
       "Missing sources and edited outputs are reported; no model changes. A plan made from sills picked one by one whose frame has more "
       "sills since: needs_regeneration with added_sills (ids): generate_foundation {replace, inputs:{sources: the old ones and these}}.",
       SCHEMA({"type":"object","properties":{"foundation":{"type":"string"}}}),
       [](doc::Modeler& m,const json& a) { auto result=json::parse(must(construction::checkFoundation(m.document(),a.dump())));
         result["revision"]=m.history().revision();return result; }},
      // Lane pile1 (docs/lanes/pile1.md): the piles alone, and read back with the rows to compare them with the law.
      {"set_foundation_piles",
       "Change a foundation plan's piles (基礎ぐい: 小口径鋼管杭) without making the concrete again; one undo. "
       "{foundation (plan id), spec? (merge: a key null takes it away; keys as generate_foundation inputs.piles.spec), "
       "at? (all the places, replacing them), move? [{n: 3 | \"P3\", to:[x,y]}], remove? [n...], add? [[x,y] | {at:[x,y], length}], "
       "preview? (default false), expected_revision?}. Order: spec, at, move, remove, add; numbers are P1.. of the list before. "
       "A pile put or moved must be under the plan's concrete (its head is the concrete's bottom there). Never guess a value: "
       "leave what the drawings do not give out (未入力). Returns foundation_piles' entry for the plan.",
       SCHEMA({"type":"object","properties":{"foundation":{"type":"string"},"spec":{"type":"object"},"at":{"type":"array"},
         "move":{"type":"array"},"remove":{"type":"array"},"add":{"type":"array"},"preview":{"type":"boolean"},
         "expected_revision":{"type":"integer"}},"required":["foundation"]}),
       [](doc::Modeler& m,const json& a) {
         if(a.value("preview",false)) {
           doc::Modeler scratch;scratch.copyFrom(m);json trial=a;trial.erase("expected_revision");trial.erase("preview");
           auto result=json::parse(must(scratch.setFoundationPiles(trial.dump())));
           result["preview"]=true;result["revision"]=m.history().revision();return result;
         }
         json applied=a;applied.erase("preview");
         auto result=json::parse(must(m.setFoundationPiles(applied.dump())));result["preview"]=false;
         result["revision"]=m.history().revision();return result;
       }},
      {"foundation_piles",
       "Read the piles of the foundation plans ({foundation?} one plan; without it the plans with piles): each pile's number "
       "(P1..), place, length, head / top / tip z, what concrete it is under (under, on_stem, off_foundation), its part id "
       "(null: no shape, its size 未入力), spec as given and spec_fields (未入力 where not given), count against count_spec, "
       "total length, and checks: the rows to compare with the law (令第38条 第2項・第3項・第5項, 告示1347号 第1第2項, "
       "令第93条・告示1113号, 規則第1条の3, 新3号 from the project outline's building_class), each {item, value, state "
       "(入力済み/一致/未入力/未評価/要確認/該当/対象外/注), basis, note}, and sources (URL, version, date checked). "
       "Never a structural verdict: capacity and the head's joint are 未評価. Each pile's 'grid' is its place from the "
       "grid lines (X2+455・Y1: the distance from the nearest line). On paper (docs/lanes/pile2.md): the drawing set's "
       "杭位置図 after the 基礎・土台伏図 with the 杭の仕様表 and 杭の位置 tables, the ⊕ marks on the 基礎・土台伏図, the "
       "基礎ぐい rows of foundation_ground_table, the pile's head on the foundation's section detail, and the 杭位置図 row "
       "of permit_intake_review; export_drawing kind:framing preset:foundation pile_plan:true draws the 杭位置図 alone. "
       "candidates:true (docs/lanes/pile3.md) adds each plan's candidates [{at, why, grid}]: the places a pile is usually "
       "put, read from the plan (立上りの角・交点 on the stems, 束石・独立基礎の中心) under its concrete and "
       "not where a pile is; with grid_candidates:true (lane ifix) the grid's crossings (通り芯の交点) too. Offered, never "
       "put by themselves (no spacing rule): choose and put them with set_foundation_piles add.",
       SCHEMA({"type":"object","properties":{"foundation":{"type":"string"},"candidates":{"type":"boolean"},
               "grid_candidates":{"type":"boolean"}}}),
       [](doc::Modeler& m,const json& a) { auto result=json::parse(must(construction::foundationPiles(m.document(),a.dump())));
         result["revision"]=m.history().revision();return result; }},
      {"check_foundation_supports",
       "Read-only base-face support geometry for timber sills, vertical columns and floor posts. "
       "within/ids scope subjects; supports are searched across the document, including hidden parts. "
       "Measures actual horizontal face overlap and vertical gaps, traces column -> sill -> foundation. "
       "Partial, ambiguous, missing, gap and unsupported cases are explicit. Display-only floor posts are unassessed. "
       "An upper storey's column (row.upper) is traced down (lane supports2): a column right under the beam it stands on carries "
       "straight on (status detected); with none there the beam carries it between the nearest supports on both sides that "
       "reach the foundation, columns or crossing beams held themselves (status on_beam, carried_by the beams' ids: a way "
       "down by the shapes, the beam's size is not looked at); otherwise missing, with what is missing in reason. row.path "
       "tells the way. "
       "Generated plan freshness is separate from geometric contact. Never establishes load transfer, anchorage, capacity or soil safety.",
       SCHEMA({"type":"object","properties":{"within":{"type":"string"},"ids":{"type":"array","items":{"type":"string"}},
         "tolerance_mm":{"type":"number"},"search_depth_mm":{"type":"number"},"packing_mm":{"type":"number"},
         "pair_budget":{"type":"integer"}}}),
       [](doc::Modeler& m,const json& a) {auto result=json::parse(must(construction::foundationSupports(m.document(),a.dump())));
         result["revision"]=m.history().revision();return result;}},
      {"check_structure",
       "Read-only structural overview for an on-screen overlay: wall quantity rows (existing/required per storey and "
       "direction, with the coefficient-table caveat), designated walls with world coordinates (drawn at the nFL level), "
       "and markers from check_frame (fail / not_evaluated) and check_foundation_supports (no detected support). "
       "frame_rules optionally limits the frame rules. Quarter-division balance, N-value joints, post size and member "
       "sections are listed as unassessed, never as passing. "
       "Lane framecheck: checks answers 'does it stand' in one call: every row of check_frame (BRC-01 brace ends, COM-02/TMB-02 "
       "bearing of beams, lintels and window sills, TMB-01 upper columns, LAT-01 wall quantity, LAT-02 四分割法, ...), the N "
       "value (column_n_values: never a pass, the hardware match is not done) and check_foundation_supports, in one shape "
       "{item, rule, status pass|fail|not_evaluated, reason_code, message, fix, targets, at, count}: the fails first, each with "
       "where (at) and how to put it right (fix), then the not evaluated grouped by rule and reason, then the passes one row "
       "per rule (include_pass:true lists each). verdict: {status, fail, not_evaluated, pass, fail_items, text}. "
       "Changes nothing.",
       SCHEMA({"type":"object","properties":{"frame_rules":{"type":"array","items":{"type":"string"}},"include_pass":{"type":"boolean"}}}),
       [](doc::Modeler& m,const json& a) {auto result=json::parse(must(construction::structuralDiagnostics(m.document(),a.dump())));
         result["revision"]=m.history().revision();return result;}},
      {"overlay",
       "Lane visual1 (docs/lanes/visual1.md): what the screen lays over the model in colour (表示 › 重ねて見せる), from "
       "results the app already has, no new calculation. kind: walls (each storey and direction's bearing walls by 必要壁量 "
       "÷ 存在壁量, the 四分割 side parts by 必要 ÷ 存在), columns (each column by N ÷ its 表三 joint's limit and 必要な小径 ÷ "
       "今の小径, the worse), rooms (each 居室's region filled by 法28条's 必要 ÷ 有効 of daylight 1/7 and ventilation 1/20, "
       "as the rooms' comparison makes them), height (the stored height study's limit surfaces, and each wall / roof / "
       "balcony / canopy / bay window by its signed excess over them: over 赤, within near_mm (default 1000) 黄), fire (the "
       "延焼のおそれのある部分 bands, and each opening by its distance to the lines: in the band 赤, within near_mm 黄), permit (the permit stages' rows 未入力・要確認・規定外 by their targets). low_from (0.5-1.0, "
       "default 0.9): the usage above which a margin is 少ない. Returns title, guide (余裕の目安: never a pass), thresholds, "
       "legend [{grade, words, rgb}], items [{group, grade, label, detail, usage, targets, lines, areas}], notes. Read only.",
       SCHEMA({"type": "object", "properties": {"kind": {"enum": ["walls", "columns", "rooms", "permit", "height", "fire"]},
                                                "low_from": {"type": "number"}, "near_mm": {"type": "number"}}, "required": ["kind"]}),
       [](doc::Modeler& m, const json& a) {
         const doc::Overlay o = doc::overlayOf(m.document(), a.at("kind").get<std::string>(), a.value("low_from", 0.9),
                                               a.value("near_mm", 1000.0));
         if (o.title.empty()) throw std::runtime_error(o.notes.empty() ? "kind が違います" : o.notes.front());
         const auto point = [](const gp_Pnt& p) { return json::array({p.X(), p.Y(), p.Z()}); };
         json legend = json::array(), items = json::array();
         for (const auto& l : o.legend) legend.push_back({{"grade", l.grade}, {"words", l.words}, {"rgb", l.rgb}});
         for (const auto& i : o.items) {
           json lines = json::array(), areas = json::array();
           for (const auto& l : i.lines) lines.push_back({point(l[0]), point(l[1])});
           for (const auto& area : i.areas) {
             json pts = json::array();
             for (const auto& p : area) pts.push_back(point(p));
             areas.push_back(pts);
           }
           items.push_back({{"group", i.group}, {"grade", i.grade}, {"label", i.label}, {"detail", i.detail},
                            {"usage", i.usage ? json(*i.usage) : json(nullptr)}, {"targets", i.targets}, {"lines", lines},
                            {"areas", areas}, {"shapes", i.shapes.size()}});
         }
         json surfaces = json::array();
         for (const auto& s : o.surfaces) surfaces.push_back({{"name", s.name}, {"rgb", s.rgb}});
         return json{{"kind", o.kind}, {"title", o.title}, {"guide", o.guide}, {"thresholds", o.thresholds},
                     {"low_from", o.lowFrom}, {"legend", legend}, {"items", items}, {"surfaces", surfaces},
                     {"near_mm", o.nearMm}, {"notes", o.notes},
                     {"revision", m.history().revision()}};
       }},
      {"structure_assist",
       "Read-only figures taken from the model's shape for the designer to check before the wall calculation "
       "(docs/87): wind projected areas per storey and direction (FL + wind_cut_mm, default 1350, left out), "
       "floor-slab areas and plan extents (kind=slab within floor_band_mm below each floor level), column "
       "alignment (share of upper posts with a post below) with the posts standing on beams, and beam spans "
       "between the supports found under or at the ends of each beam with span / depth. Storeys from the "
       "levels named 1FL, 2FL... or 'storeys' [{id, fl}]. A beam is judged only against span_depth_limit "
       "with its limit_basis. suggested_wall_floors repeats the floor figures in set_wall_calculation form. "
       "The frame's and the foundation's parts are read shown or hidden; anything else hidden is left out. "
       "No loads, joints, sections or compliance. Changes nothing.",
       SCHEMA({"type":"object","properties":{"storeys":{"type":"array","items":{"type":"object"}},
         "cell_mm":{"type":"number"},"wind_cut_mm":{"type":"number"},"floor_band_mm":{"type":"number"},
         "span_depth_limit":{"type":"number"},"limit_basis":{"type":"string"}}}),
       [](doc::Modeler& m,const json& a) {auto result=json::parse(must(construction::structureAssist(m.document(),a.dump())));
         result["revision"]=m.history().revision();return result;}},
      {"generate_frame",
       "Generate a timber post_beam_2storey frame (1 or 2 storeys, gable/shed Japanese roof). "
       "Read get_construction_guide first. inputs: {x_bays:10,y_bays:8,module:910,storeys:2,roof:gable|shed, "
       "axes:{x:[0,910,...],y:[...]} (the grid lines' offsets in mm, 2 to 41 each way, increasing: instead of x_bays / y_bays / module), "
       "storey_height (1FL to 2FL), eave_height (the top storey's FL to 桁天端), foundation_top (over GL) (mm, where the project's "
       "levels do not say them), eave_projection, gable_projection (mm from the column axes), roof_braces:true|false (the 火打梁 at "
       "the corners of the 小屋ばり組; true the default), overhang_members:auto|off (balconies' 跳ね出し梁, bay windows' 持ち出し材), "
       "stair_openings:auto|grid|off (the second floor opened over a stair by itself; auto: up to a 受け梁 at the stair's own end where that is 300 mm or more short of the grid line, also for a floor_openings rectangle that is just the stair's bays, which then goes with the stair; grid: up to the grid lines), "
       "void_openings:auto|off (and where a room of the second storey is named or used as a 吹抜け; result void_openings), panels (the bearing walls' 面材: "
       "add_bearing_wall writes them), "
       "ridge_axis:x|y,roof_pitch:4 (sun),roof_angle (degrees instead),origin:[x,y,z],grid (existing id), "
       "second_floor:{x:[0,10],y:[0,8]} (zero-based grid indices) or {outline:[[0,0],...]} / {rectangles:[{x,y},...]} (an L, as first_floor),columns:[[i,j],...] (or {at:[i,j],storey:1|2} for a column in that storey only), "
       "first_floor:{outline:[[0,0],[10,0],[10,4],[6,4],[6,8],[0,8]]} or {rectangles:[{x,y},...]} (an L or other plan of whole bays, one piece, no hole; second_floor may be any such plan with bays over it, default the largest rectangle in it; the result's first_floor gives area_m2 and side_areas_m2 for check_wall_quantity), "
       "first_floor_system/second_floor_system:joist|joistless, girder_spacing:module|two_modules (lane framefix D-2: the first floor's 大引 "
       "and their 床束 on every grid line, a module apart - the default -, or every second one as before), floor_zones:[{storey, x:[i,j],y:[i,j],system}], "
       "floor_openings:[{storey:2,x:[2,4],y:[1,3]}] omits flooring/joists/beams inside grid-aligned apertures "
       "and adds missing boundary beams. Columns stay; support/joints/finished clear size unassessed. "
       "roof_fit:auto|off (auto, the default: where a roof made by create_roof stands over the frame (切妻・寄棟・片流れ, an L with its valley, a lean-to cut by the upper storey) the rafters, purlins, ridges, 隅木 (hip_rafter), 谷木 (valley_rafter) and posts follow its planes, the 桁 stay on the frame's levels; draw the roofs, then make the frame again. The result's roof_fit lists per zone (main, lower) the status fitted|same|no_roof|off, the roofs followed with their member counts and areas, and a text; what does not fit (a roof bearing at another height, bays with no roof) is in warnings), "
       "through_columns:key|perimeter|corners|[[i,j]] (which second-floor outline columns are 通し柱; the others are 管柱 and the 胴差 runs over them; a corner left out warns, 令43条5項. key, the default: the second floor's corners 出隅・入隅 and the first storey's corners on the second floor's outline; perimeter: every outline column, the default before), "
       "beam_joint_offset_mm:150 (beam joints past a support), beam_supports:auto|none (auto: a long floor/roof beam with nowhere to be joined within stock_length gets a column on a sill / on a held beam, or a 受け梁 over a door; listed in added_supports), stock_length, sill_joint_offset_mm, "
       "opening_hosts:[id] (omit_columns_in_openings:true then leaves out the columns standing in those openings, docs/343; "
       "but not a brace's end in that storey, nor a column the opening's edge only cuts into; a through column loses only "
       "the storey of the opening. Each lintel / window sill runs to the centre of the upright beside each edge: a column "
       "(its face within a column's width of the edge), else a 窓柱・戸の柱 made there with the columns' section from the sill / floor beam "
       "to the 横架材 over it (lane framefix D-1; module_exception for MOD-01), else (nothing under or over it, another opening there: "
       "opening_posts_not_made) a まぐさ受け・窓台受け with the stud's section; a door (bottom at FL) has no sill; listed in "
       "opening_framing, opening_columns. A brace's end always has a column of its storey, inside too "
       "(interior_brace_columns), and its head meets that column's top (brace_heads); lane framegen),"
       "opening_side_columns:none|auto (auto: a column each side of an opening_hosts opening wider than one module, on the half-module just clear of it, on a sill / a held 2nd-floor beam; listed in added_side_columns; the result's opening_alignment proposes moving an opening between two grid-line columns, never moves it),"
       "through_column_upper_in_openings:keep|drop (keep: a through column left out in a first-storey opening keeps its second-storey part as a 管柱; not held under it, it stands on the 胴差 and is told: kept_upper_columns, warnings, check_frame TMB-01 not_evaluated),braces:[{storey,from:[i,j],to:[i,j]}] (a brace over two grid bays or more - 1,365, 1,820 - is one bay: the columns between its ends are not made in that storey, studs stand there, column_free_bays lists them; a through_columns / columns point there is refused), "
       "secondary_axes:{x:[name|index],y:[...]} (grid lines with no column of their own - a 半間 line drawn for one wall: no column where they cross a straight side of the outline, unless a brace ends there, the point is given by columns / through_columns, or it is a corner; secondary_axis_points lists them),levels:{first_fl:height_or_id,...}, "
       "low_floors:[{x:[i,j],y:[i,j],room,drop,inset,support_z}] (docs/lanes/refbuild3.md: written by lower_floor; an upper room's {storey:2,x,y,room,drop,method:beams|hung|layers}, docs/lanes/upperfloor1.md), "
       "earth_floors:[{x:[i,j],y:[i,j]}] (docs/lanes/doma.md: first-storey earth floors, 土間: no girders, joists, boards or floor posts inside, a sill on each side; make_earth_floor fills it from a room), "
       "lane floorfound (docs/lanes/floorfound.md): a 玄関 door in a wall over an earth floor's side cuts the sill there (result entrance_cuts); "
       "bath_floors \"auto\" (default: the unit baths placed, else a room that is a bathroom alone) | false | [{x,y}] (no floor framing inside, a sill round it; result bath_floors); "
       "floor_beams main_and_secondary (default: 2nd-floor 大梁 along Y every second line and on wall lines, 小梁 across them, sections.floor_secondary_beam) | grid (the old layout); "
       "floor_buildup standard (default since lane ownerans1: the floor's layers on the 土台天端, joist or joistless, from first_floor_board / finish_thickness, else floor_type (a registered floor type's layers over the frame), else a 12 board on the joists and a 12 finish; the 1FL rises with them; a 1FL given in levels.first_fl stays and the foundation follows it; a frame made again keeps its levels and tells what does not fit) | as_given (0 when not given); result floor_buildup ""{source, levels, wanted_mm, shortfall_mm, foundation_rise_mm, layers, notes}), floor_type (name, define_type), "
       "interior_sills:[{from:[i,j],to:[i,j]}] (interior grid runs; one sill per bay; a first-floor girder on the same "
       "line gives way there), sills_under_braces (default true since lane persona1a K-03: sills under first-storey braces on interior lines; false leaves them out, told), "
       "spacing:{joist/rafter:{mode:equal_division|fixed_pitch,divisions:2,pitch:455}},sections:{role:catalog_id}, "
       "roof_framing:wagoya|noboribari or {main:…,lower:…} (lane nobori1, docs/406 その 22: per roof zone - main: the roof over the top storey, lower: the 下屋 - the 小屋組 is 和小屋 (wagoya, the default: 小屋梁・小屋束・母屋・垂木) or 登り梁 (noboribari: no 小屋梁 across and no 小屋束; 登り梁, role sloped_beam, along each roof plane's fall with their tops on the roof's underside, from the 桁 to the 棟木, the 棟木 on 束 over the 桁 at the walls and on the columns under it, raised to it; needs a roof made by create_roof over the zone, else 和小屋 and a warning). "
       "head_ties:true|false (lane framefix D-4: in a noboribari zone, the top storey's interior wall on a line across the fall (under the 棟木) with no "
       "level 横架材 at the 桁's height gets a 頭つなぎ there - role roof_beam, the 桁's section, cut at the 棟持ち柱 - so its braces, studs and 窓柱 "
       "end under it and the 束 stand on it; listed in head_ties; false leaves it out), "
       "roof_sway:{members:none|nuki|brace, when:over600|all, route:null|notice691_3} (lane sway1: the 和小屋's 振れ止め, 令46条3項: "
       "between the 小屋束 standing under each 母屋・棟木, side by side along it (the 桁行方向), a 小屋貫 roof_nuki 27×105 face to face at "
       "the middle of their common height, or a 桁行筋かい roof_sway_brace 15×90 on the posts' face from one's foot to the next's head, "
       "turning each bay, its ends N50 × 2 told on it (平28国交告691号 第三号ホ); over600: only where a post is longer than 600 mm. "
       "route notice691_3 is the person's word that the 小屋ばり組 is 第三号's: check_frame SWAY-01 then judges it. The result's "
       "roof_sway tells made, lines and skipped. Preview, then apply, like every input), "
       "roof_parts:null|{sheathing, fascia, verge_arms} (lane roofparts1: parts of the roof made only when named, for a 和小屋 and a 登り梁 frame alike, over each create_roof roof the frame follows; "
       "sizes are the person's - ask, never make them up: 公共建築木造工事標準仕様書 令和7年版 5.7.9・6.7.9・10.4.1 leave them to the 特記 -; sheathing {thickness mm (left out: the 野地板 layer of the roof's build-up, set_roof_type), "
       "material, finish, fixing (free text: 釘の種類と間隔)} 野地板, role roof_sheathing, one per roof plane with its area; fascia {thickness, depth, material, finish, fixing} 鼻隠し, role fascia, on the level eaves, plumb, jointed on the 垂木・登り梁, whose ends are cut plumb behind it "
       "(not where they stop short of the eave: told; no 破風, none on a 片流れ's high edge); verge_arms {section (TIMBER-…), spacing (along the fall, at most), back (mm from the gable wall's line into the house, at least; left out: to the next 登り梁), hardware} "
       "けらばの腕木, role verge_arm, 登り梁 roofs only: let into the top of the gable wall's 登り梁 and butted on the one inside, in place of the けらばの登り梁＋出し桁 made by default (慣行・要確認); strength, uplift and fastening not evaluated, check_frame NOB-08. "
       "by_roof {roof id: {sheathing, fascia, verge_arms}}: a roof with its own (whole values, false: none there), easier by set_roof_members (lane roofmat1). "
       "Kept by a frame made again (replace) with the roof's new shape; null takes them off. Result roof_parts per roof), "
       "noboribari:{spacing:910 (@), eave_joint:nosekake|watariago|ookire|arms (桁: 乗せ掛け / 渡り腮 / 大入れ蟻掛け / lane refbuild5 arms: the 登り梁 stop at the 桁's inner face and the eave is carried by 軒の腕木, role eave_arm, sections.eave_arm default TIMBER-45x105: one against the side of each 登り梁, on the 桁, out to the eave and back into the house; the roof's underside is then the arm's depth over the 桁, roof_adjust; strength and fastening not evaluated, check_frame NOB-07・NOB-05; result eave_arms), eave_arm_back:null|mm from the 桁芯 into the house (null: twice the reach out, 慣行の目安), eave_arm_hardware (free text), seat_depth:30 (渡り腮の欠き), eave_projection:null|mm from the 桁芯 (null: to the roof's eave edge), ridge_joint:on_ridge|butt (棟木に乗せる / 突き付け), purlins:none|middle|[grid names] (母屋 under the 登り梁; a 片流れ's top over the wall is always made), eave_hardware, ridge_hardware (free product text; the fastening 告示1460号 三号 asks for, check_frame NOB-05), diaphragm:hiuchi|roof_sheathing (lane nobori2: 火打ち at the 桁's outer corners of the zone, or none: the roof's boards, NOB-03 not evaluated), blocking:true|false (転び止め between the 登り梁 over the 桁・棟木・母屋 they sit on: the 振れ止め of 令46条3項, NOB-04), ridge_post_section:null|TIMBER-120x120 (lane nobori7: the section of the columns raised to the 棟木, 棟持ち柱; their 小径 (令43条) is asked of the longer height; one by one: member_sections)}. The result's zone tells raised_columns (with length and section), ridge_spans (per 棟木・母屋: supports, spans, max_span; a crossing between two supports is spanned, not unsupported), omitted_in_openings (a raised column left out in an opening). A 登り梁 is one 6 m piece (roles.json stock_length 6000): a joint mark only when longer: the ends are cut plumb (鉛直切り) and seated with a 水平切り over the 桁・棟木・母屋; the 棟木・母屋・隅木・谷木 take the sloped_beam section unless sections gives theirs. The result's noboribari lists each zone: roof_adjust (the roof height the 登り梁 sit on the 桁 at: change_roof {id, height}, then make the frame again), raised_columns, kept_ties (a 小屋梁 kept over a column with nothing else on it), unsupported, seat_conflicts. "
       "sill_packing:20 (mm, 基礎パッキン under the sills: 土台天端 = 基礎天端 + sill_packing + sill depth; a foundation made from the frame takes the same gap as its packing_mm; made again, the heights follow the levels and a differing value is told; with move_levels:true beside replace the 土台天端 and the frame's own levels above it (1FL, 2FL, 軒高) move by the difference first, what stands on them following, in the same undo step: the result's moved_levels), "
       "member_sections:{frame_key:catalog_id|null} (a piece's own section, e.g. one 小屋梁 105x210 or a 母屋 105x135, kept by every regeneration; the posts under it follow its underside, listed in the result's member_sections; easier: set_frame_member_sections with the pieces' ids)}. "
       "Shared component parts, six stage groups, levels and hardware (illustrative, products unselected). "
       "preview defaults true: scratch copy, no changes; returns revision. Apply with preview:false and "
       "expected_revision from preview. One undo. replace: a prior frame group; edited/added/deleted parts "
       "require a user decision; on_modified:preserve keeps them and skips their generated counterparts. "
       "A part standing where one stood, seen from the grid lines, is the same object (its id; lane sameid1: a line added or taken away "
       "beside it changes nothing, a line moved takes it along with what follows it); same_parts counts kept / new / gone, let_go names the "
       "saved selections and followers whose part is gone (also in warnings). "
       "With replace, the result's foundations lists the foundation plans made from the frame's old sills/posts "
       "(docs/lanes/smallfix4.md: by frame|sources|pads, status after, regenerable, args for generate_foundation) and a "
       "warning tells each one to make again (stage 8 says 土台が変わりました); the foundation is never remade here: "
       "ask the person, then generate_foundation {replace} with the same inputs. "
       "No section safety or wall-quantity evaluation. "
       "'from_walls' (lane wallframe, M-6; an argument beside 'inputs', read among them too): true or {walls:[ids] (default every wall), opening_side_columns, module (default 910, or 1000 when "
       "more of the walls' lines fall on it), column_pitch (interior walls' columns no farther apart, default 2 modules: "
       "慣行・要確認), interior_sills:true, interior_studs:true (lane wallframe2: the interior walls' studs, one in the middle of each bay as on the outline), size_beams:true, grid:id}: the frame is made from the walls drawn - no grid "
       "needed. The inputs are read from them: the grid (an existing grid when the walls stand on its lines, else the "
       "walls' lines and free ends filled at the module), first_floor (the cells the first storey's walls close), "
       "second_floor (a rectangle inside it), storeys, columns at interior corners / T / crosses / free ends and along "
       "long interior walls, a first-storey column under a second-storey column over a wall, no_first_storey_columns "
       "(the second storey's outline over a room: its column stands on the floor beam), upper_wall_beams (lane wallframe2: the second storey's interior walls over a room have a beam under them - along Y the floor beam of their line, made rim to rim on a half-module line that has none; along X the cross beams, which run on across a line with no floor beam; listed in upper_walls_over_rooms.carried_by), interior_studs:[{storey,from,to}], interior_sills under the "
       "first storey's interior walls, opening_hosts with omit_columns_in_openings (opening_side_columns only when given in from_walls; a side column on the half module carries module_exception, so check_frame MOD-01 takes it as the designed exception) (the "
       "rules G-1〜G-7 and one upright each side of a window, as from a grid; lane framefix D-1: that upright is a 窓柱・戸の柱 of the columns' "
       "section from the sill / floor beam to the 横架材 over it where no column stands within a column's width of the edge, the lintel and window sill "
       "running post to post; where none can stand the 30 mm 受け of before, listed in opening_posts_not_made), levels (the model's …1FL/2FL/桁天端 "
       "levels, else the walls' bottoms and top), ridge_axis. inputs given beside from_walls win key by key (roof, "
       "braces, roof_framing...; columns and interior_sills given are added to those read). The beams carrying a second storey's column over a room take the next deeper "
       "section of their role's table while check_upper_column_beams says over (needs set_beam_timber), else 要確認. "
       "The result's from_walls tells what was read from which wall and the members made on each (members by role); "
       "refused (nothing changed) with the reason and the fix when the walls do not close, the second storey is not "
       "a rectangle inside the first, or there are three storeys. Then add_bearing_wall puts the bearing walls in. "
       "Read back with frame_from_walls.",
       SCHEMA({"type":"object","properties":{"system":{"type":"string","enum":["timber"]},
         "recipe":{"type":"string","enum":["post_beam_2storey"]},"inputs":{"type":"object"},
         "preview":{"type":"boolean"},"expected_revision":{"type":"integer"},"replace":{"type":"string"},
         "on_modified":{"type":"string","enum":["ask","preserve"]},"name":{"type":"string"},
         "move_levels":{"type":"boolean"},"from_walls":{"type":["boolean","object"]}}}),
       [](doc::Modeler& m, const json& a) { return generateFrameCommand(m, a); }},
      {"frame_from_walls",
       "Lane wallframe (M-6): read back each timber frame made with generate_frame {from_walls}: its record (the grid read "
       "- each line's name, place and whether from a wall, a free end or the module fill -, the storeys' plans, the "
       "walls read with their storey, line, place outline|interior and openings, the walls skipped and why, the columns "
       "asked for at interior corners / T / crosses / ends / pitch, the second storey's columns standing on beams, the "
       "second storey's walls over rooms and what carries them, the beams sized from the table or 要確認, the levels), "
       "the members on each wall now (by role) and stale: whether the walls still read as they did (changed: which "
       "inputs). Read only.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return construction::frameFromWalls(m); }},
      {"set_frame_member_sections",
       "Lane frameinputs (例題I 抜-2): give some pieces of a generated timber frame their own section (梁ごとのせい: "
       "小屋梁 105x210 / 105x180 / 105x150 among 105x240, a 母屋 105x135), kept when the frame is made again. "
       "members: ids of generated frame pieces (one frame; from list_objects / the selection), section: a catalog id "
       "from get_construction_guide / list_sections (TIMBER-105x210), or null to give them back their role's section. "
       "The frame is made again with inputs.member_sections (generate_frame replace): the posts and studs under such a "
       "beam follow its new underside (result.member_sections). Sills, floor boards and floor posts keep their role's "
       "section (inputs.sections). Preview first (default) and apply with preview:false and expected_revision. A "
       "hand-edited frame asks for on_modified as generate_frame. change_member changes one placement only, and a "
       "regeneration keeps it as a hand edit; use this to keep the size as an input. No section safety evaluation.",
       SCHEMA({"type": "object", "properties": {
         "members": {"type": "array", "items": {"type": "string"}}, "section": {"type": ["string", "null"]},
         "preview": {"type": "boolean"}, "expected_revision": {"type": "integer"},
         "on_modified": {"type": "string", "enum": ["ask", "preserve"]}},
         "required": ["members", "section"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<ObjectId> ids;
         for (const auto& id : a.at("members")) ids.push_back(id.get<std::string>());
         std::pair<ObjectId, std::vector<std::string>> found;
         try {
           found = construction::frameMemberKeys(m.document(), ids);
         } catch (const std::exception& e) {
           throw ApiError(e.what());
         }
         json chosen = json::object();
         for (const auto& key : found.second) chosen[key] = a.at("section");
         json args = {{"replace", found.first}, {"inputs", {{"member_sections", chosen}}},
                      {"preview", a.value("preview", true)}};
         for (const char* key : {"expected_revision", "on_modified"})
           if (a.contains(key)) args[key] = a.at(key);
         json result = generateFrameCommand(m, args);
         result["frame"] = found.first;
         result["keys"] = found.second;
         return result;
       }},
      {"take_off",
       "Read-only timber quantities grouped by role, section and design length. Counts placements (not shared definitions or solids). "
       "within scopes a group, tags filters leaf tags, visible_only defaults false. stock_length overrides the reference length. "
       "Unknown or edited member sizes remain not_evaluated/null. Design volume and actual shape volume are separate. "
       "stale_frames: the frames counted whose roofs changed since they were made (check_frame MOD-03): their roof parts are the old roof's until made again. "
       "Stock equivalents/lower bounds are not cutting or procurement plans. include_csv returns UTF-8 CSV. Marks are numbered over the whole model (lane drawmarks, B-05): a member has the same mark on every drawing and in every take-off, whatever its filters.",
       SCHEMA({"type":"object","properties":{"system":{"type":"string","enum":["timber"]},"within":{"type":"string"},
         "tags":{"type":"array","items":{"type":"string"}},"visible_only":{"type":"boolean"},
         "stock_length":{"type":"number","exclusiveMinimum":0},"include_csv":{"type":"boolean"}}}),
       [](doc::Modeler& m,const json& a){
         json report=json::parse(must(construction::takeOff(m.document(),a.dump())));
         report["revision"]=m.history().revision();
         if(a.value("include_csv",false)) report["csv"]=construction::takeOffCsv(report.dump());
         return report;
       }},
        {"list_wall_bays",
         "Read-only geometric wall-bay candidates, split at existing timber post centres and rectangular openings. "
         "Optional ids selects wall hosts; elevation (world Z mm) limits walls spanning that height. "
         "Returns endpoints, t0/t1, source signatures and start/end post, bottom/top member references, "
         "real-shape joint distances and frame_geometry (touching/gaps/incomplete/ambiguous/unassessed). "
         "split_at_posts:false retains opening-only intervals. Hidden walls are omitted; hidden members are still inspected. "
         "unsupported walls/cuts are reported. Candidate IDs belong only to this snapshot. "
         "Geometric contact does not establish joint capacity or specifications. Never added to wall quantity.",
         SCHEMA({"type":"object","properties":{"ids":{"type":"array","items":{"type":"string"}},
           "elevation":{"type":"number"},"split_at_posts":{"type":"boolean"}}}),
         [](doc::Modeler& m, const json& a) {
           auto result = json::parse(must(construction::wallBayCandidates(m, a.dump())));
           result["revision"] = m.history().revision();
           return result;
         }},
        {"check_wall_quantity",
       "Read-only 1-2-storey timber wall-quantity comparison. Uses saved inputs or optional inputs draft. "
       "Returns X/Y floor rows, individual wall reasons, provenance, pinned table and date notice. "
       "include_csv:true adds UTF-8 BOM CSV. Missing loads, specifications or tables remain not_evaluated. "
       "Lane framecheck: when the model has a timber frame (inputs.frame scopes it), a brace wall (spec, or spec2, a brace "
       "entry) counts only if the frame's braces on its line in its storey fill its interval and each has a column at both "
       "ends (建築基準法施行令 第45条第3項・平12建告1460号 第一号; check_frame BRC-01); otherwise the wall has a reason "
       "(walls[].frame_braces lists those found) and its storey and direction stay not_evaluated, unless the walls counted are "
       "enough without it (any wall not counted is taken as 0): then pass, with rows[].uncounted_walls {ids, reasons, text} to be told; quarter_balance[] the same, only where both "
       "side parts are over 1 without it. Lane wallpart1: short without it is not_evaluated with to_confirm:true (要確認, not told short), "
       "shortage_m and state_text; walls_left_out {id, place, spec, reasons, text} names each such wall, and column_n_values leaves the "
       "columns at it not_evaluated. "
       "Lane wallmove1: a wall whose drawn wall was moved, deleted, made shorter or given an opening is not counted: walls_off "
       "{id, kind no_wall|opening, floor, direction, place, text} (left out when there is none). Tell it; fit_bearing_walls puts it "
       "right when the person says so. "
       "Lane gable1: brace_notices {status 要確認, scope storey|line, floor, direction, upper_end, walls, text, sheet_text, proposal {turn_walls, "
       "text}}: single braces that all lean one way (a designer's notice, no law's rule; no row's status changes). Tell it and the "
       "proposal; turn a brace only when the person says so (a wall of add_bearing_wall: remove_bearing_wall, then add_bearing_wall with "
       "from and to exchanged; else the frame's braces with from and to exchanged, generate_frame). "
       "Not a building safety or code-compliance assessment. Read get_construction_guide first.",
       SCHEMA({"type":"object","properties":{"inputs":{"type":"object"},"include_csv":{"type":"boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         auto report = json::parse(must(construction::checkWallQuantity(m.document(), a.dump())));
         report["revision"] = m.history().revision();
         if (a.value("include_csv", false)) report["csv"] = construction::wallQuantityCsv(report.dump());
         return report;
       }},
      {"column_n_values",
       "Read-only (docs/358): 柱頭・柱脚の接合方法 by the N value method (令47条1項, 平12建告1460号) for the frame's columns "
       "at the bearing walls of the saved wall calculation. Per column and direction: the wall ratios on its two sides, the "
       "frame's braces at it (head / foot / cross) and their correction (MLIT manual 表3-14), A1/B1/H1, for a first-floor "
       "column under the second floor A2/B2/H2, L and N; the larger N chooses the joint (い)-(ぬ) of 告示1460号 表三. "
       "Needs the wall calculation (walls with start/end, height_mm; floors with plan for 出隅), the frame (columns, braces) "
       "and level 2FL for two storeys; what is missing is not_evaluated with the reason. No product is chosen. "
       "Beside it each column's table_way: the 表一 (平家部分・最上階) / 表二 mark of 告示1460号 第二号ただし書きイ from the "
       "軸組の種類 at it and 出隅 (status not_applicable when 横架材の上端間 > 3.2 m); a wall table entry may carry "
       "joint_table lath|board|none for a non-brace spec whose name does not tell it, or table2_item (its 告示1100号 別表第二 "
       "item, \"4\"/\"5\" = the 構造用合板等 row with ratio 2.5; other items and other ratios: not_applicable_by spec).",
       SCHEMA({"type":"object","properties":{}}),
       [](doc::Modeler& m, const json&) { return json::parse(must(construction::columnNValues(m.document()))); }},
      {"set_wall_calculation",
       "Replace timber wall calculation inputs and pin coefficient-table snapshot in project; one undo. "
       "(floors, from the lowest up: 'id' is a name of your own, e.g. \"1\" or \"1F\"; the order says which storey it is.) "
       "inputs: {height_m,co_designated:bool,wind_coefficient_cm_m2,input_basis,frame?,"
       "floors:[{id,name,area_m2,weight_kn,weight_source? (where that Σwi is from: written on the 壁量計算表),wind_x_m2,wind_y_m2,walls_complete,plan?,side_areas_m2?,lean_to_cm_m2?,lean_to_source? (where that value is from: written on the sheets),"
       "lean_to_weight_kn?,lean_to_area_m2?,lw_cm_m2?,lw_source?,wd_n_m2?,wd_source?}] (area_m2 without the 小屋裏物置: set_attic_storages adds their 小屋裏面積 itself; "
       "lw_cm_m2: the storey's 階の床面積に乗ずる数値 Lw given as it is - from the 表計算ツール or a 早見表 - with lw_source saying where "
       "it is from: used instead of working Lw out from weight_kn, and written as the person's value; weight_kn may then be left out; "
       "wd_n_m2: the storey's Wd (N/m2) for the 柱の小径 (告示1349号 第一) given as it is, with wd_source, used by the column "
       "table instead of weight_kn / area_m2 and marked （入力）),"
       "column_size?:{route:notice|actual_load,ae_m2?,ae_source?,fc_row?|fc_n_mm2?+fc_source?} (lane colsize, docs/406 その 19: "
       "the 柱の小径 by 告示1349号 第一第1項 (notice, the default) or 第2項 (actual_load: 国住指第147号's buckling formula with Ae, "
       "the column's load-bearing area m2, with ae_source, and Fc N/mm2 - a 告示1452号 row id as beam_timber lists them, e.g. "
       "ungraded/sugi, or a value with fc_source; neither: the row the 構造材料 (column / through_column / default) names exactly, "
       "else 未入力). Whether the load is the 実況 is the person's call. column_table reads it back as column_size; lane "
       "wallrates: notch_checked + notch_basis, the person's word on 令第43条第4項 (所要断面積の 1/3 以上の欠き取りは補強; "
       "the notches are not in the model)),"
       "eccentricity?:{checked,basis,rows:[{floor,direction:X|Y,ratio}]} (lane wallrates: 告示1100号 第四 ただし書き: the "
       "偏心率 the person's structural calculation by 令第82条の6第2号ロ found, with basis; every storey both ways at 0.3 or "
       "less: the 四分割法 does not apply (quarter_balance rows pass with exempt and the basis; their side parts kept for "
       "reference); else as before with eccentricity_note. The app does not work 偏心率 out),"
       "walls:[{id,floor,direction:X|Y,spec,verified,height_mm,bay_mm?,start:[x,y],end:[x,y]}],table_snapshot?,"
       "ratio_rounding?:floor|round} (ratio_rounding, lane sectab: each wall's effective ratio cut (floor, the default) or "
       "rounded to 2 decimals, as the tables write it, before it is multiplied by its length; no law gives a rule). "
       "準耐力壁等: a wall's semi:{layers,clear_height_mm,ends_continue} counts it as one; semi_brittle_checked:true with "
       "semi_brittle_basis (one line) says the person checked that its 脆性的な破壊 is no problem when they make more than half. "
       "Floors are bottom to top; weight_kn is cumulative burden including upper floors. mm/m2/kN units. "
       "Lane lw1 (docs/lanes/lw1.md): weight_kn and area_m2 may be left out: Σwi is then worked out from the model's parts "
       "with the rows / values of set_load_inputs (令第84条, and 令第85条 (は) 600 N/m2 for the floors' live load) and Afi is "
       "the model's 法の床面積; Lw = Ai·C0·Σwi/(0.0196·Afi) (告示1100号 第三, 令和7年国交告第215号). A part with no row or value "
       "leaves Lw 未評価 with the input named (rows[].lw_model.missing). The person's lw_cm_m2, then weight_kn, win when given "
       "(rows[].lw_route given_lw | given_weight | model; rows[].lw_model shows the model's value beside them). Per floor "
       "extra_kn+extra_source (横架材・断熱材・設備 the table has no row for), snow_kn+snow_source, performance_extra_m2+"
       "performance_extra_source. lw_options {round_up, performance_area, snow}: ways that are NOT the law "
       "(法ではない（安全側の選び方）), each off by default: Lw rounded up to 1 cm/m2; the area multiplied by Lw made the 住宅性能表示 "
       "floor area (審査マニュアル 2025 p.86, guidance: porches + 0.4 x balconies + performance_extra_m2 on the 1st, 吹抜け on "
       "upper storeys); the snow given added to Σwi (when a 特定行政庁's rules ask). "
       "四分割法 side parts with no storey on them (下屋) take the single-storey value: lean_to_cm_m2 as given, else worked "
       "out from lean_to_weight_kn (the lean-to's own load as a one-storey building, given like weight_kn) and "
       "lean_to_area_m2 (default: this floor's area_m2 less the upper floor's) with Ai = 1. "
       "Alternatively wall grid+start_axes/end_axes:[xAxisId,yAxisId] follows grid edits. "
       "verified confirms full construction/connection conditions from guide; not inferred from geometry. "
       "Omitting table_snapshot selects current built-in table; null removes it; custom tables require metadata. "
       "A wall of 筋かい and 面材等 together (docs/lanes/smallfix3.md, as 告示1100号 第一第十三号・第二第十三号 write it): the wall's 'spec' and "
       "'spec2', one brace entry and one 面材等 entry of the table, or two 面材 entries of 別表第二, the same one or not (lane refbuild1: both faces, "
       "別表第十一(一); the sum, 7 at most) (the table's entries stay single); its ratio is the "
       "brace part (reduced for height) plus the 面材等 part, 7 at most; the report names it 'spec+spec2' and lists both "
       "in 'specs'; column_n_values takes the parts as they are (brace_ratio, other_ratio, not capped). The earlier form, "
       "a custom table entry with brace:true and combined:{brace,other}, is still read. "
       "Lane wallsfirst2: 'from_model': true writes the floors itself (id, name, plan, wind_x_m2 and wind_y_m2 as structure_assist reads "
       "them, no area_m2: the model's 法の床面積; wd_n_m2 for the 柱の小径 once set_load_inputs has the weights), height_m (the top above the level named GL) and input_basis, keeping the rest of what "
       "is there and the walls; 'inputs' then holds only what the model does not say (co_designated, wind_coefficient_cm_m2, ...) and "
       "wins over the model's. The answer's from_model lists what was read, to_give what only a person can say, and columns_too_thin the columns under 告示1349号's size once the weights are known. Call it "
       "again after the roof, a balcony or a porch changed. "
       "Read check_wall_quantity to see resulting report. Null inputs remain unknown, never zero. "
       "Lane mcpwalk1: wind_x_m2 / wind_y_m2 and plan of each floor come from structure_assist's suggested_wall_floors; its "
       "area_m2 is the slabs' (no 土間, bath or stair): leave area_m2 out for the model's 法の床面積. 'merge': true changes only "
       "the keys given (a floor or a wall by its id, null takes a key away) and keeps the rest; without it the whole is replaced.",
       SCHEMA({"type":"object","properties":{"inputs":{"type":"object"},"merge":{"type":"boolean"},"from_model":{"type":"boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         if (a.value("from_model", false)) {  // lane wallsfirst2
           json read;
           try {
             must(m.setWallCalculation(construction::wallInputsFromModel(m, a.value("inputs", json::object()), read).dump()));
           } catch (const std::runtime_error& e) {
             throw ApiError(e.what());
           }
           json report = json::parse(must(construction::checkWallQuantity(m.document())));
           for (json& g : read["to_give"])  // the figures of the table in force, to ask with
             if (g.value("key", std::string()) == "wind_coefficient_cm_m2" && report.value("table_snapshot", json()).is_object())
               g["table"] = report.at("table_snapshot").value("wind", json());
           report["from_model"] = read;
           report["revision"] = m.history().revision();
           return report;
         }
         const json& given = arg(a, "inputs");
         must(m.setWallCalculation((a.value("merge", false) ? mergedWallInputs(m, given) : given).dump()));
         json report = json::parse(must(construction::checkWallQuantity(m.document())));
         report["revision"] = m.history().revision();
         return report;
       }},
      {"check_frame",
       "Read-only timber diagnosis: COM-01..03, MOD-01..02, TMB-01..04, LAT-* placeholders and SEC-* outside scope. "
       "Lane framecheck: BRC-01 each brace's two ends have a column standing through its storey and touch a 横架材 "
       "(建築基準法施行令 第45条第3項: no column at either end fails; 平12建告1460号 第一号: one end without one fails too); "
       "BRC-02 the brace's ends lie within the column's height (not into the beam over it). COM-02/TMB-02 also take window "
       "sills (窓台), and a stud beside the opening carries a lintel's or window sill's end. "
       "COM-02/TMB-02: a level member's end past the outermost of two supports or more is a cantilever (pass, cantilever_end; "
       "the overhang and the span inside it told for reference). "
       "Lane nobori2, the 登り梁 (sloped_beam; only when the frames have them, or asked for by name): NOB-01 both ends carried, "
       "NOB-02 the 棟木・母屋 under them carried by two supports or more, the distance between supports judged as the loads' 令84条 もや table (4 m; longer: not_evaluated; the grid crossings between are told), NOB-03 "
       "令46条3項・平28国交告691号 一 a 火打ち at each outer corner of the 桁 (diaphragm roof_sheathing: not evaluated) plus a "
       "品確法 roof-face row for reference, NOB-04 振れ止め (a 転び止め on each), NOB-05 令47条・平12建告1460号 三号 the "
       "fastening product given at each end (none: not_evaluated), NOB-06 interior columns' load notice, NOB-07 (lane refbuild5) each "
       "軒の腕木 (eave_arm) on the 桁 and along a 登り梁's side inside (else fail), its run back under twice its reach out not_evaluated. "
       "Lane roofparts1, NOB-08 each けらばの腕木 (verge_arm) on the gable wall's 登り梁 and against the one inside (else fail; a 登り梁 let in with no arm left: fail), "
       "its run back under twice its reach out not_evaluated. "
       "Lane roofux1fix, MOD-03 a roof the frame was made to that changed since (its shape or height; with roof_parts.sheathing the 野地板's thickness or the layers "
       "under it): fail roof_changed, required.fix generate_frame {replace}; no row when they fit, nor for a frame made before this was kept. "
       "Lane sway1, SWAY-01 the 小屋組's 振れ止め (令46条3項), per frame with 小屋束 (roof_post): when the frame's inputs.roof_sway.route "
       "is notice691_3 (the person's word that the 小屋ばり組 is made as 平28国交告691号 第三号, 令和5年国交告第229号), each 小屋束 longer "
       "than 600 mm (第三号ホ: the vertical distance between the 横架材 it touches) with no 小屋貫 (roof_nuki) / 桁行筋かい "
       "(roof_sway_brace) against it fails, with required.fix (generate_frame roof_sway); otherwise one not_evaluated row "
       "(sway_show_on_drawing): show the 振れ止め on the drawings, the law gives no size - never a fail. Rows carry "
       "measured.points (world mm) to show where; the GUI lights the targets in 3D when a row is clicked. "
       "Returns four outcomes, reason codes, measurements/units, provenance and checker version. "
       "Optional frame scopes the diagnosis to one generated group; rules filters IDs or prefixes with *. "
       "COM-01 looks at every pair of members whose boxes overlap (lane frame238b: narrowed by a sweep and by the members' "
       "oriented boxes, no cap by default); an optional pair_budget caps the solid tests and the pairs past it are not_evaluated, "
       "counted in measured.unchecked_pairs. "
       "include_csv: true adds the rows as UTF-8 CSV (BOM). "
       "Geometry contact does not establish connection capacity or structural safety. No model changes, no undo.",
       SCHEMA({"type":"object","properties":{"system":{"type":"string","enum":["timber"]},"frame":{"type":"string"},
         "rules":{"type":"array","items":{"type":"string"}},"pair_budget":{"type":"integer","minimum":1},"include_csv":{"type":"boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         const bool csv = a.value("include_csv", false);  // lane mcpaudit2: as the panel's 結果をCSVに保存
         json asked = a;
         asked.erase("include_csv");
         json result=json::parse(must(construction::checkFrame(m.document(),asked.dump())));
         result["revision"]=m.history().revision();
         if (csv) result["csv"] = reads::frameCheckCsv(result);
         return result;
       }},
      {"get_construction_guide",
       "Read the construction guide before choosing sections. Returns data and Markdown generated from the "
       "same embedded tables plus this project's overrides. Timber only; steel/rc guides are not implemented. "
       "The whole guide is long (about 180 KB): 'section' gives one part of it. Start with section work_order (家を 1 棟作る順: "
       "which commands, in which order, from the site to the 申請図 and 実施図, and what goes wrong); walls_to_frame (壁だけから、柱・梁・"
       "基礎・耐力壁の成り立つ架構までの最短の手順、そのまま使える引数つき); the others: roles and "
       "sections (member roles and their sizes), presets, recipes (generate_frame), hardware, checks (check_frame's rules), "
       "outputs (take-off, framing plans), wall_tables (the 壁倍率 a wall may be given, for add_bearing_walls).",
       SCHEMA({"type": "object", "properties": {"system": {"type": "string", "enum": ["timber", "steel", "rc"]},
               "section": {"type": "string", "enum": ["work_order", "walls_to_frame", "roles", "sections", "presets", "recipes", "hardware",
                                                       "checks", "outputs", "wall_tables"]}}, "required": ["system"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string system = text(a, "system"), patch = constructionPatch(m, system);
         if (a.contains("section")) {  // lane mcpwalk1
           const std::string section = text(a, "section");
           if (section == "work_order") return json{{"section", section}, {"markdown", help::workOrderMarkdown()}};
           if (section == "walls_to_frame") return json{{"section", section}, {"markdown", help::wallsToFrameMarkdown()}};  // lane wallsfirst2
           const json data = json::parse(construction::guideData(system, patch));
           if (!data.contains(section))  // lane houses3: the ones there are, so that the next call is right
             throw ApiError("no section '" + section + "' in the guide: work_order, walls_to_frame, roles, sections, presets, recipes, hardware, "
                            "checks, outputs or wall_tables (a command's own use is in its description)");
           return json{{"section", section}, {"data", data.at(section)}};
         }
         return json{{"data", json::parse(construction::guideData(system, patch))},
                     {"markdown", construction::guideMarkdown(system, patch)}};
       }},
      {"set_construction_overrides",
       "Replace this project's construction defaults patch (saved in .sbr; one undo). system: timber. "
       "overrides: {} resets defaults, otherwise {source:{name,version,date,url},normative:user, "
       "sections/roles/presets:{entries:{id:{fields}}}}. Merge patch; invalid values change nothing. "
       "Existing members are not resized. Read get_construction_guide to see effective values and share the patch.",
       SCHEMA({"type": "object", "properties": {"system": {"type": "string"}, "overrides": {"type": "object"}}, "required": ["system", "overrides"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string system = text(a, "system");
         must(m.setConstructionOverrides(system, arg(a, "overrides").dump()));
         return json{{"data", json::parse(construction::guideData(system, constructionPatch(m, system)))}};
       }},
      {"create_member",
       "A linear member (beam, column, brace; steel, timber or RC): 'section' (a catalog id from "
       "list_sections, or {kind: rectangle, width, depth}, {kind: circle, diameter} or {kind: h, width, depth, "
       "web, flange, radius}) "
       "swept from 'start' to 'end' ([x, y, z] or a grid crossing \"X1/Y1\" at height 'base', mm), or "
       "'length' along 'direction' (default up: a column). 'anchor' {across: left|center|right, up: "
       "top|center|bottom} is the point of the section on the start-end line (left / right looking from "
       "start to end; e.g. a beam on its top edge: up=top). 'up' [x, y, z]: the section's up hint (default "
       "world up; members along it face +Y); 'roll' (deg) turns it about the member. 'role' (column, beam, "
       "brace, ...) and 'material_class' (steel, timber, rc) are optional attributes kind / material_class. "
       "A plain solid afterwards: every edit works on it. Returns the id and member_info.",
       SCHEMA({"type": "object", "properties": {
         "section": {}, "start": {}, "end": {}, "length": {"type": "number"}, "direction": {"type": "array"},
         "base": {"type": "number"}, "anchor": {"type": "object"}, "up": {"type": "array"},
         "roll": {"type": "number"}, "role": {"type": "string"}, "material_class": {"type": "string"},
         "name": {"type": "string"}},
         "required": ["section", "start"]}),
       [](doc::Modeler& m, const json& a) {
         const GridLookup grid(m.document());
         const double base = numberOr(a, "base", 0.0);
         doc::Modeler::MemberSpec spec;
         spec.section = sectionFrom(arg(a, "section"), m);
         // [x, y, z] as given; [x, y] and grid crossings at 'base'.
         auto at = [&](const json& v) {
           return v.is_array() && v.size() == 3 ? gp_Pnt(xyz(v, "point")) : grid.point(v, base);
         };
         spec.start = at(arg(a, "start"));
         if (a.contains("end")) {
           spec.end = at(a.at("end"));
         } else if (a.contains("length")) {
           spec.end = spec.start.Translated(gp_Vec(direction(a, "direction", gp::DZ())) * number(a, "length"));
         } else {
           throw ApiError("give 'end', or 'length' (and 'direction')");
         }
         if (a.contains("anchor")) spec.anchor = anchorFrom(a.at("anchor"));
         if (a.contains("up")) spec.up = direction(a, "up", gp::DZ());
         spec.roll = numberOr(a, "roll", 0.0) * M_PI / 180.0;
         spec.role = textOr(a, "role", "");
         // A catalog section brings its material class unless one is given.
         const geom::CatalogSection* entry = spec.section.catalog.empty() ? nullptr : geom::findSection(spec.section.catalog);
         spec.materialClass = textOr(a, "material_class", entry ? entry->material : (spec.section.catalog.rfind("TIMBER-", 0) == 0 ? "timber" : ""));
         spec.name = textOr(a, "name", "");
         const ObjectId id = must(m.createMember(spec));
         return memberInfoJson(must(m.memberInfo(id)));
       }},
      {"set_grid",
       "Edit a grid (the group returned by create_grid as 'grid'; get_object shows its lines): 'x' and "
       "'y' list the lines wanted, in order, each {id (to keep a line; leave out for a new one), name, "
       "position (mm from the grid's origin) or spacing (from the line before)}; lines not listed are "
       "taken away. Lines, labels and dimensions are made again; members pinned to its crossings "
       "(place_members_on_grid) follow, keeping their heights. One undo step. Returns the grid.",
       SCHEMA({"type": "object", "properties": {"grid": {"type": "string"}, "x": {"type": "array"},
               "y": {"type": "array"}, "label_offset": {"type": "number"}}, "required": ["grid"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "grid");
         const doc::GridSpec* current = m.gridSpec(id);
         if (!current) throw ApiError("'" + id + "' is not a grid");
         doc::GridSpec spec = *current;
         auto axes = [&](const char* key, std::vector<doc::GridAxis>& out) {
           if (!a.contains(key)) return;
           const json& list = a.at(key);
           if (!list.is_array()) throw ApiError(std::string("'") + key + "' must be a list of lines");
           out.clear();
           double previous = 0.0;
           for (std::size_t i = 0; i < list.size(); ++i) {
             const json& l = list[i];
             doc::GridAxis axis;
             axis.id = textOr(l, "id", "");
             if (axis.id.empty()) {
               axis.id = "a" + std::to_string(spec.nextId++);
             } else if (!current->find(axis.id)) {
               throw ApiError("no grid line with id '" + axis.id + "'");
             }
             const doc::GridAxis* was = current->find(axis.id);
             axis.name = textOr(l, "name", was ? was->name : "");
             if (l.contains("position")) {
               axis.offset = number(l, "position");
             } else if (l.contains("spacing")) {
               if (i == 0) throw ApiError("the first line needs a 'position'");
               axis.offset = previous + number(l, "spacing");
             } else if (was) {
               axis.offset = was->offset;
             } else {
               throw ApiError("a new line needs a 'position' or 'spacing'");
             }
             previous = axis.offset;
             out.push_back(axis);
           }
         };
         axes("x", spec.x);
         axes("y", spec.y);
         spec.labelOffset = numberOr(a, "label_offset", spec.labelOffset);
         must(m.setGrid(id, spec));
         return json{{"grid", id}, {"lines", gridJson(*m.gridSpec(id))}};
       }},
      {"set_site_north",
       "docs/295: the site's true north (真北) for the plans' north arrow, the site plan, the vicinity map and the "
       "sun: 'angle' (degrees clockwise from the model's +Y, as seen from above) or 'from' and 'to' ([x, y] plan "
       "points, the direction from 'from' towards 'to' is north); 'source' (the document it was read from, "
       "required) and 'checked_on' (YYYY-MM-DD; default today, as the window does). Only what the person gave: never guess north from a "
       "map. One undo step. Returns the angle.",
       SCHEMA({"type": "object", "properties": {"angle": {"type": "number"}, "from": {"type": "array"},
               "to": {"type": "array"}, "source": {"type": "string"}, "checked_on": {"type": "string"}},
               "required": ["source"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string source = text(a, "source");
         std::string checkedOn = textOr(a, "checked_on", "");
         if (checkedOn.empty()) {  // as the window does: the day it is set
           const std::time_t now = std::time(nullptr);
           std::tm local{};
#ifdef _WIN32
           localtime_s(&local, &now);
#else
           localtime_r(&now, &local);
#endif
           char day[16];
           std::strftime(day, sizeof day, "%Y-%m-%d", &local);
           checkedOn = day;
         }
         if (a.contains("from") || a.contains("to")) {
           const auto point = [&](const char* key) {
             const gp_Pnt p = planAt(a.at(key), key, (std::string("'") + key + "' is [x, y]").c_str());
             return gp_Pnt(p.X(), p.Y(), 0.0);
           };
           must(m.setSiteNorthFromPoints(point("from"), point("to"), source, checkedOn));
         } else {
           if (!a.contains("angle")) throw ApiError("give 'angle' or 'from' and 'to'");
           must(m.setSiteNorth({number(a, "angle"), source, checkedOn}));
         }
         const auto& north = m.document().settings().siteNorth;
         return json{{"angle", north ? json(north->angle) : json(nullptr)}, {"source", source}};
       }},
      {"set_site_boundary",
       "Assign a closed horizontal outline object to the draft site plan. Provide its source. "
       "A null outline clears the assignment. Saves one undo step; returns the outline and its area in m². "
       "'outline' is the id of a create_polygon; or give 'points' [[x, y], ...] (mm, the corners in order, z 0 when "
       "left out) instead and the outline (named 敷地) is made in the same step.",
       SCHEMA({"type": "object", "properties": {"outline": {"type": ["string", "null"]}, "points": {"type": "array"},
               "source": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) {
         const bool points = a.contains("points") && !a.at("points").is_null(), outline = a.contains("outline") && !a.at("outline").is_null();
         if (points && outline) throw ApiError("give 'outline' or 'points', not both");  // lane codereview2
         if (points) {  // lane mcpwalk1
           const HistoryGroup group(m, "敷地境界");
           const doc::SiteBoundary made{outlineFromPoints(m, a.at("points"), "敷地"), textOr(a, "source", {})};
           must(m.setSiteBoundary(made));
           const auto geometry = must(m.document().siteBoundaryGeometry(made.outline));
           group.keep();
           return json{{"outline", made.outline}, {"area_m2", geometry.areaMm2 / 1e6}};
         }
         if (arg(a, "outline").is_null()) {
           must(m.setSiteBoundary(std::nullopt));
           return json{{"outline", nullptr}};
         }
         const doc::SiteBoundary boundary{text(a, "outline"), text(a, "source")};
         must(m.setSiteBoundary(boundary));
         const auto geometry = must(m.document().siteBoundaryGeometry(boundary.outline));
         return json{{"outline", boundary.outline}, {"area_m2", geometry.areaMm2 / 1e6}};
       }},
      {"set_site_road",
       "Attach road facts to one outer edge of the assigned site boundary. Edge endpoints 'start' / 'end' are model points "
       "[x, y] or [x, y, z] in mm (z 0 when left out); width_m and frontage_m are confirmed measurements in metres and may be omitted. "
       "surface_z: the road surface's height at its centre (前面道路の路面の中心の高さ), model Z in mm: written on the site "
       "plan (高低差) and the sections; omitted, the height study's figure is used where it can be, else 未入力 is written. "
       "docs/369: a corner site (角地) has more than one road: 'another': true adds the road on its own edge (a road "
       "already on that edge is replaced) and keeps the first; without it the first road is set. "
       "Pass clear:true to remove the roads (with start/end: only the road on that edge). One undo step.",
       SCHEMA({"type": "object", "properties": {"start": {"type": "array"}, "end": {"type": "array"},
               "kind": {"type": "string"}, "source": {"type": "string"}, "width_m": {"type": "number"},
               "frontage_m": {"type": "number"}, "surface_z": {"type": ["number", "null"]}, "clear": {"type": "boolean"},
               "another": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& given) {
         json a = given;
         for (const char* key : {"start", "end"})  // lane mcpwalk1: as set_site_boundary's points
           if (a.contains(key) && a[key].is_array() && a[key].size() == 2) a[key].push_back(0.0);
         if (a.value("clear", false)) {
           if (a.contains("start") || a.contains("end")) must(m.clearSiteRoadAt({point(a, "start"), point(a, "end")}));
           else m.clearSiteRoad();
         } else {
           doc::SiteRoad road;
           road.kind = textOr(a, "kind", {});
           road.source = text(a, "source");
           road.widthMm = numberOr(a, "width_m", 0.0) * 1000.0;
           road.frontageMm = numberOr(a, "frontage_m", 0.0) * 1000.0;
           if (a.contains("surface_z") && !a.at("surface_z").is_null()) road.surfaceZ = number(a, "surface_z");
           must(m.setSiteRoad({point(a, "start"), point(a, "end")}, std::move(road), a.value("another", false)));
         }
         return json::object();
       }},
      {"set_site_ground",
       "Save measured heights for a selected building-to-ground perimeter, in one undo step. 'outline' is the id of a "
       "create_polygon along the building's contact with the ground (接地外周); left out, it is made from the samples' own "
       "points (named 接地外周) in the same step. "
       "Samples are [world X, world Y, height from datum] in mm, in closed perimeter order without repeating "
       "the first point. Pass building (object id) to record its placement. Review the perimeter and measurements before "
       "passing confirm_building_placement:true when the saved association or placement changes. An omitted building keeps the "
       "existing association; on the first ground, with one timber frame standing over the perimeter, that frame is related "
       "(building in the result; pass \"\" for none). Pass clear:true to remove the assignment. 'datum_z' (docs/293): the datum's height in "
       "the model (Z, mm), so that ground_level_table gives the ground level's model height and its difference from "
       "the level named GL; 'legal_status' is ground_level_table's state. 'zones' (A4-1): the parts as set_ground_zones; "
       "omitted, the saved parts are kept while they still fit the perimeter ('zones_dropped' true when they do not).",
       SCHEMA({"type": "object", "properties": {"outline": {"type": "string"}, "datum": {"type": "string"},
               "source": {"type": "string"}, "samples": {"type": "array", "items": {"type": "array",
               "minItems": 3, "maxItems": 3, "items": {"type": "number"}}}, "building": {"type": "string"},
               "confirm_building_placement": {"type": "boolean"}, "clear": {"type": "boolean"},
               "datum_z": {"type": ["number", "null"]}, "zones": {"type": "array"}}}),
       [](doc::Modeler& m, const json& a) {
         if (a.value("clear", false)) {
           m.clearSiteGround();
           return json::object();
         }
         const std::string datum = text(a, "datum"), source = text(a, "source");
         const auto& samples = arg(a, "samples");
         const HistoryGroup group(m, "接地外周");  // lane mcpwalk1: the outline made here and the heights are one step
         doc::SiteGround ground{a.contains("outline") ? text(a, "outline") : outlineFromPoints(m, samples, "接地外周"), datum, source, {}};
         if (a.contains("datum_z") && !a.at("datum_z").is_null()) ground.datumZ = number(a, "datum_z");  // docs/293
         if (!samples.is_array()) throw std::runtime_error("samples must be an array");
         for (const auto& row : samples) {
           if (!row.is_array() || row.size() != 3) throw std::runtime_error("Each sample must be [X, Y, height]");
           ground.samples.push_back(row.get<std::array<double, 3>>());
         }
         const auto report = must(m.document().siteGroundReport(ground));
         bool dropped = false;  // A4-1
         if (a.contains("zones") && !a.at("zones").is_null()) {
           ground.zones = groundZonesFromJson(report.vertices, a.at("zones"));
         } else if (const auto& site = m.document().settings().siteBoundary; site && site->ground && !site->ground->zones.empty()) {
           if (doc::groundZones(report, site->ground->zones)) ground.zones = site->ground->zones;
           else dropped = true;
         }
         // Lane guidefix1 (不具合 18): the model's one frame over the perimeter, when no building is named and none was related.
         std::string of = textOr(a, "building", {});
         if (!a.contains("building"))
           if (const auto& site = m.document().settings().siteBoundary; site && !site->ground) of = m.document().frameOnSiteGround(ground.outline);
         must(m.setSiteGround(std::move(ground), of,
                              a.value("confirm_building_placement", false)));
         const auto study = doc::groundLevelStudy(m.document());
         group.keep();
         json out{{"perimeter_mm", report.lengthMm}, {"reference_average_mm", report.averageMm()},
                  {"legal_status", study.state}};
         if (!a.contains("outline") && m.document().settings().siteBoundary && m.document().settings().siteBoundary->ground)
           out["outline"] = m.document().settings().siteBoundary->ground->outline;
         if (!of.empty()) out["building"] = of;
         if (dropped) out["zones_dropped"] = true;
         return out;
       }},
      {"set_ground_zones",
       "A4-1 (建築基準法施行令 第2条第2項, e-Gov 2026-12-01): where the contact positions differ by more than 3 m, "
       "the parts of the building, each with its ground level. The division is the designer's (never automatic). "
       "'zones': [{name, spans: [[from, to], ...]}]; a span runs along the contact perimeter in the measured points' "
       "order (P1, P2, ...) from 'from' to 'to'; a point is \"P3\" (a measured point), \"P2+3000\" (3000 mm from P2 "
       "towards P3) or [X, Y] (world mm, within 1 mm of the perimeter). The parts must cover the perimeter once, no "
       "gap or overlap; a part may have more spans (a middle part touching two sides). The line between parts inside "
       "the building is not counted as a contact position. One undo step. 'clear': true removes them. Returns "
       "ground_level_table's state and 'zones'.",
       SCHEMA({"type": "object", "properties": {"zones": {"type": "array"}, "clear": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::SiteGroundZone> zones;
         if (!a.value("clear", false)) {
           const auto& site = m.document().settings().siteBoundary;
           if (!site || !site->ground) throw std::runtime_error("先に建物の接地外周と測点の高さを入力します（set_site_ground）");
           const auto report = must(m.document().siteGroundReport(*site->ground));
           if (!a.contains("zones")) throw std::runtime_error("zones or clear is required");
           zones = groundZonesFromJson(report.vertices, a.at("zones"));
         }
         must(m.setSiteGroundZones(std::move(zones)));
         const auto study = doc::groundLevelStudy(m.document());
         json out{{"state", study.state}, {"problem", study.problem}};
         json list = json::array();
         for (const auto& z : study.zones) {
           json row = {{"name", z.name}, {"state", z.state}, {"spans", z.spans}, {"range_m", z.rangeMm() / 1000.0}};
           if (z.state == "算出") row["level_m"] = z.levelMm() / 1000.0;
           list.push_back(std::move(row));
         }
         out["zones"] = std::move(list);
         return out;
       }},
      {"get_site_ground_status",
       "Read the current contact perimeter status: unassigned, unlinked, needs_review, or ready. "
       "A previous reference average is withheld when the outline or associated building needs review.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         const auto& document = m.document();
         const auto& site = document.settings().siteBoundary;
         json result{{"state", "unassigned"}, {"legal_status", "未評価"}};
         if (!site || !site->ground) return result;
         const auto& ground = *site->ground;
         result["outline"] = ground.outline;
         if (ground.placement) result["building"] = ground.placement->building;
         const auto placement = document.checkSiteGroundPlacement(ground);
         const auto report = document.siteGroundReport(ground);
         if (!placement || !report) {
           result["state"] = "needs_review";
           result["reason"] = !placement ? placement.message() : report.error();
           return result;
         }
         result["state"] = ground.placement ? "ready" : "unlinked";
         result["reference_average_mm"] = report->averageMm();
         return result;
       }},
      {"get_sun",
       "The sun of the realistic display (docs/82): month, day, hour (local clock, 14.5 = 14:30), latitude, "
       "longitude (degrees, north / east positive), time_zone (hours from UTC), north_angle (degrees from the "
       "model's +Y to true north, clockwise from above), and where it is: altitude and azimuth (degrees, "
       "azimuth from north clockwise), toward_sun (unit vector, Z up), up (above the horizon).",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return sunJson(m.document().settings().sun); }},
      {"set_sun",
       "Set the sun's date, time, place or north (any of month, day, hour, latitude, longitude, time_zone, "
       "north_angle; the rest stay). Saved with the model, one undo step. Returns as get_sun.",
       SCHEMA({"type": "object", "properties": {"month": {"type": "integer"}, "day": {"type": "integer"},
               "hour": {"type": "number"}, "latitude": {"type": "number"}, "longitude": {"type": "number"},
               "time_zone": {"type": "number"}, "north_angle": {"type": "number"}}}),
       [](doc::Modeler& m, const json& a) {
         geom::SunSettings sun = m.document().settings().sun;
         sun.month = a.value("month", sun.month);
         sun.day = a.value("day", sun.day);
         sun.hour = a.value("hour", sun.hour);
         sun.latitude = a.value("latitude", sun.latitude);
         sun.longitude = a.value("longitude", sun.longitude);
         sun.timeZone = a.value("time_zone", sun.timeZone);
         sun.northAngle = a.value("north_angle", sun.northAngle);
         must(m.setSun(sun));
         return sunJson(m.document().settings().sun);
       }},
      {"get_levels", "The levels (GL, 1FL..., docs/45): [{id, name, elevation}] by elevation (world z, mm).",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json{{"levels", levelsJson(m)}}; }},
      {"attach_to_levels",
       "Put walls and slabs ('ids', made by create_wall / create_slab) on levels and keep them there: "
       "'base' (walls: the foot) and / or 'top' (walls: the top; slabs: the top face) name a level by id "
       "or name; null lets that end go. A wall's foot moves to 'base' (the wall keeps its height, or its "
       "top when that is on a level); its top moves to 'top' (the height changes). Afterwards set_levels "
       "moves them with their levels; openings keep their sill heights. Walls and slabs made at a "
       "level's height are attached from the start (attributes base_level / top_level hold the level "
       "ids). Refused as a whole when a wall's top would not be above its foot. One undo step.",
       SCHEMA({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}},
               "base": {"type": ["string", "null"]}, "top": {"type": ["string", "null"]}},
               "required": ["ids"]}),
       [](doc::Modeler& m, const json& a) {
         auto end = [&](const char* key) -> std::optional<std::string> {
           if (!a.contains(key)) return std::nullopt;
           if (a.at(key).is_null()) return std::string();
           if (!a.at(key).is_string()) throw ApiError(std::string("'") + key + "' must be a level id, a name or null");
           return a.at(key).get<std::string>();
         };
         must(m.attachToLevels(ids(a, "ids"), end("base"), end("top")));
         json out = json::array();
         for (const ObjectId& id : ids(a, "ids")) {
           const auto& attrs = object(m, id).attributes;
           auto level = [&](const char* key) -> json {
             const auto it = attrs.find(key);
             return it == attrs.end() ? json(nullptr) : json(it->second);
           };
           out.push_back({{"id", id}, {"base_level", level("base_level")}, {"top_level", level("top_level")}});
         }
         return json{{"objects", out}};
       }},
      {"set_levels",
       "Replace the levels: 'levels' [{id (keep a level; leave out for a new one; without it a level of the same name is kept), "
       "name, elevation (world z, mm)}]; levels not listed are taken away (refused for one a generated frame stands on). Members placed on a grid with levels (place_members_on_grid "
       "base_level / top_level) and walls / slabs on levels (attach_to_levels) move with their levels. One "
       "undo step. Returns the levels.",
       SCHEMA({"type": "object", "properties": {"levels": {"type": "array"}}, "required": ["levels"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<doc::FloorLevel> levels;
         std::set<std::string> given;
         for (const json& l : arg(a, "levels")) given.insert(textOr(l, "id", ""));
         for (const json& l : arg(a, "levels")) {
           std::string id = textOr(l, "id", "");
           // Lane fuzz1: [{name, elevation}] without ids was all new levels: the walls and the frames let go of theirs, and
           // the frame could not be made again.
           if (id.empty())
             for (const doc::FloorLevel& x : m.levels())
               if (x.name == text(l, "name") && !given.count(x.id)) id = x.id;
           const auto kept = std::find_if(m.levels().begin(), m.levels().end(), [&](const doc::FloorLevel& x) { return x.id == id; });
           if (!id.empty() && kept == m.levels().end()) throw ApiError("no level with id '" + id + "'");
           doc::FloorLevel level{id, text(l, "name"), number(l, "elevation")};
           // A4-4: a kept level keeps its basement word and ground part unless given.
           if (kept != m.levels().end()) level.basement = kept->basement, level.groundZone = kept->groundZone;
           if (l.contains("basement")) level.basement = textOr(l, "basement", "");
           if (l.contains("ground_zone")) level.groundZone = textOr(l, "ground_zone", "");
           levels.push_back(level);
         }
         must(m.setLevels(levels));
         return json{{"levels", levelsJson(m)}};
       }},
      {"set_level_basement",
       "A4-4: the designer's word on the storey of a level as a basement (令1条2号): 'level' (name or id), 'basement' "
       "\"\" (worked out from the numbers), \"yes\" (said to be one: checked against the numbers, 要確認 when they "
       "disagree) or \"no\" (not one); 'ground_zone' the part of the ground (set_ground_zones) the storey is judged "
       "against, \"\" for every part (the lowest taken). One undo step. Returns the levels and per storey the "
       "judgement with its numbers (ceiling height, depth of the floor under the ground, the ceiling over the "
       "ground) as area_table's basement_check.",
       SCHEMA({"type": "object", "properties": {"level": {"type": "string"}, "basement": {"type": "string", "enum": ["", "yes", "no"]},
               "ground_zone": {"type": "string"}}, "required": ["level"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string level = text(a, "level");
         const auto current = std::find_if(m.levels().begin(), m.levels().end(),
                                           [&](const doc::FloorLevel& l) { return l.id == level || l.name == level; });
         if (current == m.levels().end()) throw ApiError("no level '" + level + "'");
         must(doc::setLevelBasement(m, level, a.contains("basement") ? textOr(a, "basement", "") : current->basement,
                                    a.contains("ground_zone") ? textOr(a, "ground_zone", "") : current->groundZone));
         const doc::AreaTable t = doc::areaTable(m.document());
         json storeys = json::array();
         for (const auto& r : t.rows)
           if (r.enclosedKnown) storeys.push_back({{"level", r.level}, {"ceiling", r.ceiling}, {"basement_check", basementJson(r.judgement)}});
         return json{{"levels", levelsJson(m)}, {"storeys", storeys}};
       }},
      {"place_members_on_grid",
       "Columns and beams on a grid's crossings, pinned to them (when the grid is edited or moved they "
       "follow; heights kept). 'columns', 'x_beams' (on the x lines, running along the grid's Y) and "
       "'y_beams' each take a member like create_member's {section, anchor, roll, role, material_class} "
       "(role defaults: column, beam; beams default to anchor up=top). 'x' / 'y' limit to these lines "
       "(names or ids; default all). Columns stand from 'base' (mm above the grid, default 0) up "
       "'height' (default 3000); beams lie at base + height. Or 'base_level' and 'top_level' (level names "
       "or ids, see get_levels): columns between them, beams on the top level, and the ends then follow "
       "those levels. What is already pinned the same way is skipped. One undo step; returns the new ids.",
       SCHEMA({"type": "object", "properties": {"grid": {"type": "string"}, "columns": {"type": "object"},
               "x_beams": {"type": "object"}, "y_beams": {"type": "object"}, "x": {"type": "array"},
               "y": {"type": "array"}, "base": {"type": "number"}, "height": {"type": "number"},
               "base_level": {"type": "string"}, "top_level": {"type": "string"}},
               "required": ["grid"]}),
       [](doc::Modeler& m, const json& a) {
         const ObjectId id = text(a, "grid");
         const doc::GridSpec* spec = m.gridSpec(id);
         if (!spec) throw ApiError("'" + id + "' is not a grid");
         doc::Modeler::GridMemberOptions options;
         auto lines = [&](const char* key, const std::vector<doc::GridAxis>& all, std::vector<std::string>& out) {
           if (!a.contains(key)) return;
           for (const json& v : a.at(key)) {
             const std::string name = v.get<std::string>();
             const auto it = std::find_if(all.begin(), all.end(),
                                          [&](const doc::GridAxis& g) { return g.id == name || g.name == name; });
             if (it == all.end()) throw ApiError("no grid line '" + name + "' in '" + key + "'");
             out.push_back(it->id);
           }
         };
         lines("x", spec->x, options.x);
         lines("y", spec->y, options.y);
         options.base = numberOr(a, "base", 0.0);
         options.height = numberOr(a, "height", 3000.0);
         auto level = [&](const char* key) -> std::string {
           if (!a.contains(key)) return {};
           const std::string name = text(a, key);
           for (const doc::FloorLevel& l : m.levels()) {
             if (l.id == name || l.name == name) return l.id;
           }
           throw ApiError("no level '" + name + "' (get_levels)");
         };
         options.baseLevel = level("base_level");
         options.topLevel = level("top_level");
         auto member = [&](const char* key, const std::string& role, int anchorUp) -> std::optional<doc::Modeler::MemberSpec> {
           if (!a.contains(key)) return std::nullopt;
           const json& v = a.at(key);
           doc::Modeler::MemberSpec s;
           s.section = sectionFrom(arg(v, "section"), m);
           s.anchor.up = anchorUp;
           if (v.contains("anchor")) s.anchor = anchorFrom(v.at("anchor"));
           s.roll = numberOr(v, "roll", 0.0) * M_PI / 180.0;
           s.role = textOr(v, "role", role);
           const geom::CatalogSection* entry = s.section.catalog.empty() ? nullptr : geom::findSection(s.section.catalog);
           s.materialClass = textOr(v, "material_class", entry ? entry->material : (s.section.catalog.rfind("TIMBER-", 0) == 0 ? "timber" : ""));
           return s;
         };
         options.columns = member("columns", "column", 0);
         options.xBeams = member("x_beams", "beam", 1);
         options.yBeams = member("y_beams", "beam", 1);
         const auto made = must(m.placeMembersOnGrid(id, options));
         return json{{"columns", made.columns}, {"beams", made.beams}, {"skipped", made.skipped}};
       }},
      {"member_info",
       "What can be edited of a member now: section (current name, catalog id or own dimensions, and the "
       "catalog it was made from), anchor, role, material_class, and fields [{key, meaning, unit, value, "
       "basis, editable, note}] for length (measured along the axis after other edits: basis shape), "
       "width, depth (H: web, flange, radius) and roll. Values are what it is now, never the original "
       "sizes after edits. Walls (create_wall) give length, thickness, height; slabs (create_slab) "
       "thickness and top. Other objects: an error (their shape stays editable). A timber frame's member also gives "
       "frame_notes {frame, key, bearing_wall?, notes [{code, status, text}]} (lane gui2: no_head - an interior "
       "wall's stud with no 横架材 over it; upper_beam - a beam under a second storey's column or wall, sized from the "
       "table or 要確認 and why; bearing_wall - made for that bearing wall), the same the properties panel shows.",
       SCHEMA({"type": "object", "properties": {"id": {"type": "string"}}, "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         json r = memberInfoJson(must(m.memberInfo(text(a, "id"))));
         const json notes = construction::frameMemberNotes(m.document(), {text(a, "id")});  // lane gui2
         if (!notes.empty()) r["frame_notes"] = notes.front();
         return r;
       }},
      {"change_member",
       "Basic member edits in one step, checked together: 'section' (a whole new section as in create_member: "
       "a catalog id or {kind: rectangle|circle|h, ...}; axis, anchor and roll kept), 'catalog' (another catalog section; anchor, "
       "rotation and length kept), own 'width' / 'depth' (H: 'web', 'flange', 'radius'; the section "
       "becomes its own; catalog sections change size by 'catalog' only), 'diameter' (round), 'length' "
       "(absolute, mm; the start stays, a column's foot), 'roll' (deg), "
       "'anchor' {across, up} (the member stays put; only its axis line moves). Edits made to it since are "
       "redone; if they cannot be, nothing changes and the reason is returned. Same id; returns "
       "member_info. Role: set_attribute kind. Walls: 'thickness' (keep: left | right | center line, "
       "default the line it was drawn on), 'height' (foot kept), 'length' (fixed_end: start (default, the end "
       "it was drawn from stays) | end). The walls at the corner of the end that moves go with it, the walls "
       "joined to a wall made thicker follow its faces, floors drawn to its faces too ('joined_walls' as for "
       "move). Slabs: 'thickness' (keep: top (default) | bottom | center).",
       SCHEMA({"type": "object", "properties": {
         "id": {"type": "string"}, "section": {}, "catalog": {"type": "string"}, "width": {"type": "number"},
         "depth": {"type": "number"}, "web": {"type": "number"}, "flange": {"type": "number"},
         "radius": {"type": "number"}, "length": {"type": "number"}, "roll": {"type": "number"},
         "diameter": {"type": "number"}, "thickness": {"type": "number"}, "height": {"type": "number"},
         "keep": {"type": "string"}, "fixed_end": {"enum": ["start", "end"]}, "anchor": {"type": "object"}},
         "required": ["id"]}),
       [](doc::Modeler& m, const json& a) {
         doc::Modeler::MemberChange change;
         if (a.contains("section")) change.section = sectionFrom(a.at("section"), m);
         if (a.contains("catalog")) {
           const std::string id = text(a, "catalog");
           if (id.rfind("TIMBER-", 0) == 0) change.section = sectionFrom(a.at("catalog"), m);
           else change.catalog = id;
         }
         auto opt = [&](const char* key) -> std::optional<double> {
           return a.contains(key) ? std::optional<double>(number(a, key)) : std::nullopt;
         };
         change.width = opt("width");
         change.depth = opt("depth");
         change.web = opt("web");
         change.flange = opt("flange");
         change.radius = opt("radius");
         change.length = opt("length");
         change.diameter = opt("diameter");
         change.thickness = opt("thickness");
         change.height = opt("height");
         if (a.contains("keep")) change.keep = text(a, "keep");
         if (a.contains("roll")) change.roll = number(a, "roll") * M_PI / 180.0;
         if (a.contains("anchor")) change.anchor = anchorFrom(a.at("anchor"));
         if (a.contains("fixed_end")) change.fixedEnd = text(a, "fixed_end");
         json result = memberInfoJson(must(m.changeMember(text(a, "id"), change)));
         addJoinedWalls(m, result);
         return result;
       }},
      {"place_openings",
       "Cut 'count' equal openings ('width' x 'height', lower edge 'sill' above the face's bottom, mm) "
       "through a wall 'host', on its face facing 'face_normal' (horizontal, e.g. [0, -1, 0]), evenly "
       "spread along it or 'spacing' apart centre to centre around its middle; or a single one centred on "
       "the point 'at' ([x, y, z], its position along the face; count is then ignored). Same as drawing "
       "them on the face and pushing them through; one undo step. Returns the wall's id (the wall stays "
       "the same object; each new opening gets an id, see list_openings). 'fitting' (optional, as set_opening_fittings) gives the new openings their door / "
       "window symbol in the same step. docs/lanes/mcp-thick.md: with 'at' the 'host' may be left out: the wall the "
       "point is in is found (a wall made by the wall tool, within its thickness, from its bottom up to below its top: "
       "give z inside the storey, e.g. FL+1000), as a person clicks on it; refused with the reason when no wall or two "
       "walls are there. 'face_normal' may be left out with 'at' (the wall's side to the left of its line). With a "
       "'host' whose line the point is on but past its end, in another wall on the same line (walls split where they "
       "cross, docs/410), refused naming that wall. Returns 'host' and 'face_normal' used. docs/lanes/sash.md: 'sash' "
       "(as set_opening_sash: product, frame, glass, grade, accessory, lattice, size; sash_catalog 'common' lists the "
       "usual ones) puts a catalog product on each new opening in the same step: 'width' / 'height' may then be left "
       "out (the product's size); a choice the catalog refuses places nothing. Then answers also 'sashes' (as "
       "opening_sashes). Lane smallfix6: where the frame's columns or braces (generate_frame) run through a new "
       "opening, 'members_in_opening' lists it: {opening, id, members_in_opening:[{id, kind, key}], clear_bay: "
       "{direction x|y|along, shift_mm (the least move into a bay with no column or brace, as wide as it), width_mm, "
       "centre_shift_mm}, text}; the opening is placed anyway (told, never refused or moved). docs/lanes/slopewin1.md: "
       "'top_left' / 'top_right' (mm over the sill), or 'top_under' \"roof\" / \"ceiling\" with 'top_clearance': the new "
       "openings' top edge not level, as set_opening_top, in the same step ('height' may be left out with both heights).",
       SCHEMA({"type": "object", "properties": {
         "host": {"type": "string"}, "face_normal": {"type": "array", "items": {"type": "number"}},
         "count": {"type": "integer"}, "width": {"type": "number"}, "height": {"type": "number"},
         "sill": {"type": "number"}, "spacing": {"type": "number"},
         "at": {"type": "array", "items": {"type": "number"}}, "fitting": {"type": "object"},
         "top_left": {"type": "number", "minimum": 0}, "top_right": {"type": "number", "minimum": 0},
         "top_under": {"enum": ["roof", "ceiling"]}, "top_clearance": {"type": "number", "minimum": 0},
         "sash": {"type": "object", "properties": {"product": {"type": "string"}, "frame": {"type": "string"},
                  "glass": {"type": "integer", "minimum": 0}, "grade": {"type": "string"},
                  "accessory": {"type": "string"}, "lattice": {"type": "boolean"},
                  "size": {"type": "string", "enum": ["inner", "outer"]}, "hand": {"type": "string", "enum": ["L", "R"]}},
                  "required": ["product"]}}}),
       [](doc::Modeler& m, const json& sashArgs) {
        // Lane smallfix6: the openings counted before, so the frame's columns / braces in the new ones are told after.
        const std::string named = sashArgs.value("host", std::string());
        const auto had = named.empty() ? std::nullopt : std::optional<std::size_t>(m.openings(named) ? m.openings(named)->size() : 0);
        return withOpeningFrameNotes(m, had, placeOpeningsWithTop(m, sashArgs, [&m](const json& topArgs) {  // lane slopewin1
        return placeOpeningsWithSash(m, topArgs, [&m](const json& a) -> json {
         // A door / window fitting for the new openings (as set_opening_fittings), same step.
         const std::string fitting = a.contains("fitting") ? a.at("fitting").dump() : R"({"type":"none"})";
         if (a.contains("fitting") && !a.at("fitting").is_object()) throw ApiError("'fitting' must be an object");
         if (!a.contains("host") && !a.contains("at"))
           throw ApiError("give 'host' (the wall), or 'at' (a point in the wall) to find the wall there");
         std::string host = a.contains("host") ? text(a, "host") : std::string();
         // Walls whose end meets the host where an opening is (docs/118): said, not stopped.
         auto said = [&](json result) {
           json meeting = json::array();
           for (const auto& [index, wall] : m.wallsMeetingOpenings(host))
             meeting.push_back({{"opening", index}, {"wall", wall}});
           if (!meeting.empty()) result["walls_meeting_openings"] = meeting;
           return result;
         };
         if (a.contains("at")) {
           const gp_Pnt at = point(a, "at");
           const auto pointText = [&](const gp_Pnt& p) {
             char buf[96];
             std::snprintf(buf, sizeof buf, "[%.0f, %.0f, %.0f]", p.X(), p.Y(), p.Z());
             return std::string(buf);
           };
           const auto found = doc::Modeler::wallsAtPoint(m.document(), at);
           std::optional<gp_Dir> left;
           if (host.empty()) {  // docs/lanes/mcp-thick.md: the wall the point is in, as a person clicks on it
             std::vector<doc::Modeler::WallAtPoint> in;
             for (const auto& w : found)
               if (w.inside) in.push_back(w);
             if (in.empty())
               throw ApiError("点 " + pointText(at) + " を通る壁がありません（壁の道具で描いた壁の、厚みの中で、下端から上端の手前までの高さを探しました。"
                              "z を階の床から上の高さ（例：FL+1000）にするか、'host' で壁を指します）");
             if (in.size() > 1) {
               std::string names;
               for (const auto& w : in) names += (names.empty() ? "" : "・") + w.wall;
               throw ApiError("点 " + pointText(at) + " は 2 枚以上の壁（" + names +
                              "）に当たります（壁の端と端の境目か、重なった壁）。点を壁の中へずらすか、'host' で壁を指します");
             }
             host = in.front().wall;
             left = in.front().left;
           } else {
             const auto self = std::find_if(found.begin(), found.end(), [&](const auto& w) { return w.wall == host; });
             if (self != found.end()) {
               left = self->left;
               if (!self->inside)  // on the host's line past its end: in a wall split off it?
                 for (const auto& w : found)
                   if (w.inside && w.wall != host && std::abs(w.dir.Dot(self->dir)) > 1 - 1e-6)
                     throw ApiError("点 " + pointText(at) + " は壁 " + host + " に入らず、同じ線の隣の壁 " + w.wall +
                                    " の中にあります（交点で分かれた壁、docs/410）。'host' を " + w.wall +
                                    " にするか、'host' を省いて点の壁を探させます");
             }
           }
           const gp_Dir normal = a.contains("face_normal") ? direction(a, "face_normal", gp::DY()) : left ? *left : gp::DY();
           const auto made = m.placeOpeningAt(host, normal, at, number(a, "width"), number(a, "height"),
                                              numberOr(a, "sill", 0.0), fitting);
           if (!made) {
             // The opening runs past the host's end into the next wall on the same line: said with the reason.
             std::string why = made.error();
             const auto self = std::find_if(found.begin(), found.end(), [&](const auto& w) { return w.wall == host; });
             if (self != found.end() && self->inside) {
               const double half = number(a, "width") / 2;
               for (const double edge : {self->along - half, self->along + half}) {
                 if (edge >= 0.0 && edge <= self->length) continue;
                 const gp_Pnt beyond = at.Translated(gp_Vec(self->dir) * (edge - self->along));
                 for (const auto& w : doc::Modeler::wallsAtPoint(m.document(), beyond))
                   if (w.inside && w.wall != host && std::abs(w.dir.Dot(self->dir)) > 1 - 1e-6) {
                     why += "（開口の幅が壁 " + host + " の端を越えて、同じ線の隣の壁 " + w.wall +
                            " にかかります。交点で分かれた壁は 1 枚ずつ開口を置きます、docs/410）";
                     break;
                   }
               }
             }
             throw ApiError(why);
           }
           json result = said(idResult(*made));
           result["host"] = *made;
           result["face_normal"] = toJson(normal.XYZ());
           if (!a.contains("host")) result["found_by_point"] = true;
           return result;
         }
         if (host.empty()) throw ApiError("give 'host'");
         const json& count = arg(a, "count");
         if (!count.is_number_integer()) throw ApiError("'count' must be an integer");
         return said(idResult(must(m.placeOpenings(text(a, "host"), direction(a, "face_normal", gp::DY()),
                                                    count.get<int>(), number(a, "width"), number(a, "height"),
                                                    numberOr(a, "sill", 0.0),
                                                    a.contains("spacing") ? std::optional<double>(number(a, "spacing"))
                                                                          : std::nullopt,
                                                    fitting))));
        }); }));
       }},
      {"place_on_grid",
       "Copy 'source' (e.g. a column) to crossings of grid lines (from create_grid): 'x' and 'y' are line "
       "names like [\"X1\", \"X3\"] or \"all\" (default); 'skip' lists crossings like \"X2/Y1\". The "
       "bottom centre of the source lands on each crossing (its height is kept). One undo step; returns "
       "the new ids by crossing (the source itself where it already stands on one; null where the same thing stands there already). Lines with the same name twice are refused as ambiguous.",
       SCHEMA({"type": "object", "properties": {"source": {"type": "string"}, "x": {}, "y": {}, "skip": {}},
               "required": ["source"]}),
       [](doc::Modeler& m, const json& a) { return runPlaceOnGrid(m, a); }},
      {"query_objects",
       "Find objects without reading the whole model: filters (all optional, combined with AND) kind, tag, "
       "ids (string or list), name (substring), parent (direct parent id, \"\" = top level), within "
       "(any ancestor group), definition (component instances of it), visible, region {min, max} (bounds "
       "overlap), attributes {key: value, or \"*\" for any value}, material (what it shows as a whole: id or name). 'fields' picks what to return (default id, name, kind, tag; also visible, parent, color, material, "
       "bounds, volume, area, definition, history, parameters, attributes, text, or all). What a thing is (wall, roof, stair, column ...) is "
       "the attribute kind: attributes {\"kind\": \"roof\"}; the filter 'kind' takes the geometry's (solid ...) and, for a word that is no geometry's, this one. The filters may be put in 'where' as edit_each "
       "takes them; one not known is refused. Paged: limit (default 200) "
       "and next_cursor -> cursor. 'sequence' is for get_changes.",
       SCHEMA({"type": "object", "properties": {
         "kind": {}, "tag": {}, "ids": {}, "name": {"type": "string"}, "parent": {"type": "string"},
         "within": {"type": "string"}, "definition": {"type": "string"}, "visible": {"type": "boolean"}, "material": {"type": "string"},
         "region": {"type": "object"}, "attributes": {"type": "object"}, "where": {"type": "object"}, "fields": {}, "limit": {"type": "integer"},
         "cursor": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) { return queryObjects(m, a); }},
      {"aggregate",
       "Count objects and sum volumes of solids and component placements (mm3) and face areas (mm2), with the same filters as "
       "query_objects, optionally per group_by: kind, tag, definition, name, parent, material or attribute:<key>.",
       SCHEMA({"type": "object", "properties": {
         "kind": {}, "tag": {}, "ids": {}, "name": {"type": "string"}, "parent": {"type": "string"},
         "within": {"type": "string"}, "definition": {"type": "string"}, "visible": {"type": "boolean"}, "material": {"type": "string"},
         "region": {"type": "object"}, "attributes": {"type": "object"}, "where": {"type": "object"}, "group_by": {"type": "string"}}}),
       [](doc::Modeler& m, const json& a) { return aggregateObjects(m, a); }},
      {"get_changes",
       "Objects changed or removed since a 'sequence' (from query_objects or an earlier get_changes), so "
       "an agent can keep its picture of a large model current. full: true means re-query.",
       SCHEMA({"type": "object", "properties": {"since": {"type": "integer"}}, "required": ["since"]}),
       [](doc::Modeler& m, const json& a) { return changesSince(m, a); }},
      // ---- lane smalltools (docs/lanes/smalltools.md): the interference check and the selections kept by name
      {"check_interference",
       "Read-only: where solids overlap (share a volume), between 'ids' (groups: what is in them) or over the whole "
       "model. With one object, or against: \"model\", it is checked against everything else. Timber frame members "
       "against each other are left to check_structure COM-01 (covered_by_com01); pairs drawn overlapping on purpose "
       "(a wall and the members in it, hardware in the wood, a foundation's layers, ...) are left out by the table in "
       "'allowed' (each row with its reason and how many pairs it took). Each clash: a, b (ids, names, kinds), "
       "volume_mm3, center, bounds {min, max} of the overlap (sorted by volume). Overlaps below min_volume (mm3, "
       "default 1000) are touches. Hidden objects only with include_hidden. A pair whose Boolean fails is in "
       "not_evaluated. Working the overlaps out takes time_limit_s at most (default 60); pairs not reached are counted in "
       "time_limit.pairs_not_checked: not evaluated, not clear. Shape only: not a structural approval.",
       SCHEMA({"type": "object", "properties": {"ids": {}, "against": {"enum": ["selection", "model"]},
               "include_hidden": {"type": "boolean"}, "min_volume": {"type": "number"}, "limit": {"type": "integer"}, "time_limit_s": {"type": "number"}}}),
       [](doc::Modeler& m, const json& a) {
         try {
           return interference::checkInterference(m.document(), interference::optionsFromJson(a));
         } catch (const std::runtime_error& e) {
           throw ApiError(e.what());
         }
       }},
      {"saved_selections",
       "The selections kept under a name (save_selection; saved with the model): name, ids (those that still exist), "
       "count, missing (ids of objects since deleted). In the app select_saved selects one.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json{{"selections", doc::savedSelectionsJson(m.document())}}; }},
      {"save_selection",
       "Keep 'ids' under 'name' (one line, up to 60 characters) in the model; the same name is replaced. One undo "
       "step. Returns the list as saved_selections.",
       SCHEMA({"type": "object", "properties": {"name": {"type": "string"}, "ids": {}}, "required": ["name", "ids"]}),
       [](doc::Modeler& m, const json& a) {
         const auto chosen = ids(a, "ids");
         if (chosen.empty()) throw ApiError("'ids' is empty (to remove a selection use remove_saved_selection)");
         const auto next = doc::savedSelectionsWith(m.document(), text(a, "name"), chosen);
         if (!next) throw ApiError(next.error());
         must(m.setSavedSelectionsText(*next));
         return json{{"selections", doc::savedSelectionsJson(m.document())}};
       }},
      {"remove_saved_selection", "Remove the selection kept under 'name'. One undo step.",
       SCHEMA({"type": "object", "properties": {"name": {"type": "string"}}, "required": ["name"]}),
       [](doc::Modeler& m, const json& a) {
         const auto next = doc::savedSelectionsWith(m.document(), text(a, "name"), {});
         if (!next) throw ApiError(next.error());
         must(m.setSavedSelectionsText(*next));
         return json{{"selections", doc::savedSelectionsJson(m.document())}};
       }},
      {"list_tags", "List tags (layers) in use and whether each is visible.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) {
         json list = json::array();
         for (const std::string& t : m.tags()) {
           list.push_back({{"tag", t}, {"visible", !m.document().settings().hiddenTags.count(t)}});
         }
         return json{{"tags", list}};
       }},
      {"set_tag_visible", "Show or hide every object with a tag (e.g. hide 'Annotations').",
       SCHEMA({"type": "object", "properties": {"tag": {"type": "string"}, "visible": {"type": "boolean"}},
               "required": ["tag", "visible"]}),
       [](doc::Modeler& m, const json& a) {
         const json& v = arg(a, "visible");
         if (!v.is_boolean()) throw ApiError("'visible' must be true or false");
         m.setTagVisible(text(a, "tag"), v.get<bool>());
         return json::object();
       }},

      // ---- history & files
      {"undo", "Undo the last step.", SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json{{"undone", m.undo()}}; }},
      {"redo", "Redo the last undone step.", SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json{{"redone", m.redo()}}; }},
      {"save",  // docs/lanes/exchange2.md: never over another's work without a word
       "Save the project (.sbr). A file changed by someone else since it was opened or saved here is refused (their work would "
       "go): save under another name, or 'overwrite': true once the person says so. A file replaced that was not opened "
       "here, or with 'overwrite', stays beside it as <path>.bak1 ('kept').",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}, "overwrite": {"type": "boolean"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string path = text(a, "path");
         std::error_code error;
         const bool over = a.value("overwrite", false);
         const bool keep = std::filesystem::is_regular_file(std::filesystem::u8path(path), error) && (!m.fileSeen(path) || (over && m.changedOnDisk(path)));
         std::string problem;
         must(m.save(path, keep ? 1 : 0, &problem, over));
         json out = json::object();
         if (keep && problem.empty()) out["kept"] = doc::backupPath(path, 1);
         if (!problem.empty()) out["warnings"] = json::array({problem});
         return out;
       }},
      {"save_copy",
       "Save a copy of the model as a new .sbr file at 'path' (full path, the folder must exist). Never "
       "replaces a file that is there (pick another name); the user's own file and its saved state are not "
       "touched. In the app this is allowed by the menu AI 連携 > AI に別名保存を許可.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.saveCopy(text(a, "path")));
         return json{{"path", text(a, "path")}};
       }},
      {"open", "Open a project (.sbr), replacing the current model.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         std::vector<std::string> warnings;
         must(m.load(text(a, "path"), &warnings, false));
         json out{{"objects", m.document().objects().size()}};
         if (!warnings.empty()) out["warnings"] = warnings;  // lane robust1: what the file had and could not be read
         return out;
       }},
      {"new_document",  // lane mcpaudit1
       "新規: start an empty model in place of the current one. Refused while there are changes not saved, unless 'discard': "
       "true. Not undoable, as open.",
       SCHEMA({"type": "object", "properties": {"discard": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) { return newDocument(m, a); }},
      {"add_image_underlay",  // lane mcpaudit1
       "画像の下敷き: lay a picture file (PNG, JPEG, BMP, GIF; kept in the document) flat to draw over: its lower-left corner at "
       "'origin' (default [0,0,0]), 'width' mm wide (default 10000), as high as its pixels say. To real size: scale it "
       "uniformly by real distance / distance on the picture, then set_locked so it stays put. One undo step. Returns id.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"},
               "origin": {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3},
               "width": {"type": "number", "exclusiveMinimum": 0}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) { return addUnderlay(m, a); }},
      {"export_3dm", "Export visible objects (or 'ids') to a Rhino .3dm file: exact NURBS, names, colours, tags as layers.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"},
               "ids": {"type": "array", "items": {"type": "string"}}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.export3dm(text(a, "path"), a.contains("ids") ? ids(a, "ids") : std::vector<ObjectId>{}));
         return json::object();
       }},
      {"import_jww", "Import a Jw_cad drawing (.jww): lines, arcs, circles and ellipses at real size (each layer "
       "group's scale), block instances expanded, dimension lines kept; text, points and fills are not read "
       "(allow_partial to import anyway). Layers become tags 'Jw <group>/<layer>'.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}, "allow_partial": {"type": "boolean"},
               "group_by_layer": {"type": "boolean"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         geom::JwwImportOptions options;
         options.allowPartial = a.value("allow_partial", false);
         options.groupByLayer = a.value("group_by_layer", false);
         geom::JwwImportReport report;
         json out = idsResult(must(m.importJww(text(a, "path"), options, &report)));
         out["report"] = {{"imported", report.imported}, {"omitted", report.omitted}, {"version", report.version}};
         return out;
       }},
      {"import_dxf", "Import ASCII DXF model-space curves as exact editable edges/wires; layers become tags. "
       "Unsupported entities require allow_partial. unitless_scale_to_mm applies only when INSUNITS is absent/zero.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"},
               "allow_partial": {"type": "boolean"}, "group_by_layer": {"type": "boolean"}, "unitless_scale_to_mm": {"type": "number", "exclusiveMinimum": 0}},
               "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         geom::DxfImportOptions options;
         options.allowPartial = a.value("allow_partial", false);
         options.groupByLayer = a.value("group_by_layer", false);
         options.unitlessScaleToMm = a.value("unitless_scale_to_mm", 1.0);
         geom::DxfImportReport report;
         json out = idsResult(must(m.importDxf(text(a, "path"), options, &report)));
         out["report"] = {{"imported", report.imported}, {"omitted", report.omitted},
                          {"paper_space", report.paperSpace}, {"units_known", report.unitsKnown},
                          {"scale_to_mm", report.scaleToMm}, {"complete", !report.incomplete()}};
         return out;
       }},
      {"import_3dm",
       "Import the surfaces and solids of a Rhino .3dm file (units converted to mm). A file that does not "
       "come through whole (meshes, points, curves, failed or partial conversions) is refused with what was "
       "found, unless 'allow_partial'; the result's 'report' counts everything either way.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}, "allow_partial": {"type": "boolean"}},
               "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         geom::Import3dmReport report;
         json out = idsResult(must(m.import3dm(text(a, "path"), a.value("allow_partial", false), &report)));
         out["report"] = {{"objects", report.objects}, {"imported", report.imported}, {"failed", report.failed},
                          {"partial", report.partial}, {"skipped_faces", report.skippedFaces},
                          {"skipped_trims", report.skippedTrims}, {"unsupported", report.unsupported},
                          {"units", report.units}, {"scale_to_mm", report.scaleToMm},
                          {"complete", !report.incomplete()}, {"summary", report.summary()}};
         return out;
       }},
      {"import_step",  // lane exchange1: the screen had it, the AI did not
       "Import a STEP file (.step / .stp): each product an object with its name and colour, placed as in its assembly, "
       "in mm. History, tags and building information are not in STEP. One undo step.",
       SCHEMA({"type":"object","properties":{"path":{"type":"string"}},"required":["path"]}),
       [](doc::Modeler& m,const json& a){return idsResult(must(m.importStep(text(a,"path"))));}},
      {"import_brep", "Import OCCT text BRep geometry, assuming mm. Project history and materials are not imported.",
       SCHEMA({"type":"object","properties":{"path":{"type":"string"}},"required":["path"]}),
       [](doc::Modeler& m,const json& a){return idsResult(must(m.importBrep(text(a,"path"))));}},
      {"import_iges", "Import supported visible IGES geometry, normalizing units to mm. Reject incomplete root transfers.",
       SCHEMA({"type":"object","properties":{"path":{"type":"string"}},"required":["path"]}),
       [](doc::Modeler& m,const json& a){return idsResult(must(m.importIges(text(a,"path"))));}},
      {"export_brep", "Export selected or visible geometry as OCCT text BRep in model mm coordinates, without history or materials.",
       SCHEMA({"type":"object","properties":{"path":{"type":"string"},"ids":{"type":"array","items":{"type":"string"}}},"required":["path"]}),
       [](doc::Modeler& m,const json& a){must(m.exportBrep(text(a,"path"),a.contains("ids")?ids(a,"ids"):std::vector<ObjectId>{}));return json::object();}},
      {"export_iges", "Export selected or visible exact geometry as IGES B-rep in mm, without history or materials.",
       SCHEMA({"type":"object","properties":{"path":{"type":"string"},"ids":{"type":"array","items":{"type":"string"}}},"required":["path"]}),
       [](doc::Modeler& m,const json& a){must(m.exportIges(text(a,"path"),a.contains("ids")?ids(a,"ids"):std::vector<ObjectId>{}));return json::object();}},
      {"export_stl", "Export visible face/solid geometry (or ids) as binary STL in mm. Curves and materials are omitted; surfaces remain open. The canonical B-rep is unchanged.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"},
               "ids": {"type": "array", "items": {"type": "string"}},
               "linear_deflection_mm": {"type": "number", "minimum": 0.001}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         geom::StlExportOptions options; options.linearDeflection=a.value("linear_deflection_mm",0.1);
         must(m.exportStl(text(a,"path"),a.contains("ids") ? ids(a,"ids") : std::vector<ObjectId>{},options));
         return json::object();
       }},
      {"export_dae",
       "Export visible objects (or 'ids') to COLLADA (.dae) for SketchUp Pro (File > Import there): meshes in mm, "
       "Z up, each object's colours and faces painted on their own; loose lines as lines. 'deflection_mm' (default "
       "1) and 'angle_deg' (default 15): how finely curved faces are cut.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"},
               "ids": {"type": "array", "items": {"type": "string"}}, "deflection_mm": {"type": "number"},
               "angle_deg": {"type": "number"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         geom::ColladaExportOptions options;
         options.linearDeflection = numberOr(a, "deflection_mm", 1.0);
         options.angularDeflection = numberOr(a, "angle_deg", 15.0) * M_PI / 180.0;
         must(m.exportCollada(text(a, "path"), a.contains("ids") ? ids(a, "ids") : std::vector<ObjectId>{}, options));
         return json::object();
       }},
      {"export_skp",
       "Export visible objects (or 'ids') to a SketchUp file (.skp, docs/181) through the SketchUp SDK on this PC "
       "(fails, saying so, without it): each object a group named as it is, flat faces whole with their holes, "
       "curved faces as soft triangles, colours as materials, loose lines as edges; SketchUp 2021 format and later. "
       "'deflection_mm' (default 1) and 'angle_deg' (default 15): how finely curved faces are cut.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"},
               "ids": {"type": "array", "items": {"type": "string"}}, "deflection_mm": {"type": "number"},
               "angle_deg": {"type": "number"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         geom::SkpExportOptions options;
         options.linearDeflection = numberOr(a, "deflection_mm", 1.0);
         options.angularDeflection = numberOr(a, "angle_deg", 15.0) * M_PI / 180.0;
         must(m.exportSkp(text(a, "path"), a.contains("ids") ? ids(a, "ids") : std::vector<ObjectId>{}, options));
         return json{{"sdk_dll", geom::skpLibrary()}};
       }},
      {"export_gltf",
       "Export visible objects (or 'ids') to glTF 2.0 for renderers (Blender, Twinmotion, Unreal Engine): "
       "'.glb' (one binary file) or '.gltf' (text and .bin). Metres, Y up as glTF wants; each object's material "
       "colour, opacity, metallic and roughness (physically based); lines and guides left out. 'deflection_mm' "
       "(default 1) and 'angle_deg' (default 15): how finely curved faces are cut. docs/85.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"},
               "ids": {"type": "array", "items": {"type": "string"}}, "deflection_mm": {"type": "number"},
               "angle_deg": {"type": "number"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         geom::GltfExportOptions options;
         options.linearDeflection = numberOr(a, "deflection_mm", 1.0);
         options.angularDeflection = numberOr(a, "angle_deg", 15.0) * M_PI / 180.0;
         must(m.exportGltf(text(a, "path"), a.contains("ids") ? ids(a, "ids") : std::vector<ObjectId>{}, options));
         return json::object();
       }},
      {"export_drawing",
       "2D drawing (docs/50) as DXF or JWW (Jw_cad), by the path's extension. 'kind': 'plan' (cut at "
       "'cut_z' mm, default 1200, seen from above), 'section' ('point' [x,y,z] on the cut and 'look' "
       "[x,y,z] towards the viewer, horizontal), 'elevation' ('side': 0 south, 1 east, 2 north, 3 west) or "
       "'site' (draft site plan using the outline from set_site_boundary). "
       "'scale' (denominator, default 100), 'paper' (auto, A4-A1), 'frame' (default true), 'title', "
       "'project', 'number', 'author', 'date', 'hidden' (hidden lines), 'fill', 'grid', 'levels', "
       "'annotations', 'hatch' (default true: the cut layers of walls of a build-up and floors of a type with layers "
       "hatched for the scale - structural timber crossed, plywood single lines; docs/173). kind:framing with "
       "preset:foundation|first_floor|second_floor|roof makes a tag-filtered framing plan; with preset:foundation and "
       "pile_plan:true it is the 杭位置図 (the foundation's concrete, each pile's mark ⊕ and number, the distance of a pile off "
       "the grid lines; docs/lanes/pile2.md). "
       "within scopes a group; tags filters leaf tags, include_hidden includes hidden objects, member_labels adds section marks. "
       "'tables' (docs/130): any of openings, rooms, areas, finishes, types, layers, daylight (docs/207), wall_quantity, bracing_walls, quarters (docs/208), put beside the drawing on the same sheet (to its "
       "right, or under it when that takes a smaller paper; empty tables are left out). "
       "'bracing_floor' (docs/208): a plan of that storey's bracing walls. 'insulation' true (docs/216): a plan with "
       "the walls' insulation marked (a zigzag along each wall given insulation, broken at openings) and a legend "
       "(best with 'fill' and 'hatch' false); with kind section (docs/217): the walls', floors' and roofs' insulation "
       "marked in the cut (up a wall's middle, along a floor or roof at half its depth). "
       "Returns the paper chosen and notes (what did not fit or was left out).",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}, "kind": {"type": "string"},
               "cut_z": {"type": "number"}, "point": {"type": "array"}, "look": {"type": "array"}, "hatch": {"type": "boolean"},
               "side": {"type": "integer"}, "scale": {"type": "number"}, "paper": {"type": "string"},
               "frame": {"type": "boolean"}, "title": {"type": "string"}, "project": {"type": "string"},
               "number": {"type": "string"}, "author": {"type": "string"}, "date": {"type": "string"},
               "hidden": {"type": "boolean"}, "fill": {"type": "boolean"}, "grid": {"type": "boolean"},
               "levels": {"type": "boolean"}, "annotations": {"type": "boolean"}, "preset":{"type":"string"},"within":{"type":"string"},
               "tags":{"type":"array","items":{"type":"string"}},"include_hidden":{"type":"boolean"},"member_labels":{"type":"boolean"},
               "tables": {"type": "array", "items": {"enum": ["openings", "rooms", "areas", "finishes", "types", "layers", "daylight",
                                                               "wall_quantity", "bracing_walls", "quarters", "summary", "energy", "bracing_specs", "existing_walls", "ventilation_paths", "column_joints", "ventilation_capacity", "envelope_inputs", "floor_area_classes", "envelope_performance"]}},
               "bracing_floor": {"type": "string"}, "insulation": {"type": "boolean"}, "pile_plan": {"type": "boolean"}}, "required": ["path", "kind"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string kind = text(a, "kind");
         draw::ViewSpec spec;
         if (kind == "plan") {
           spec = draw::planView(numberOr(a, "cut_z", 1200.0));
         } else if (kind == "site") {
           spec = draw::sitePlanView();
           spec.title = doc::sitePlanTitle(m.document()).title;  // docs/406 4A (A8-8)
         } else if (kind == "section") {
           spec = draw::sectionView(point(a, "point"), direction(a, "look", gp_Dir(0, -1, 0)));
         } else if (kind == "elevation") {
           spec = draw::elevationView(m.document(), a.value("side", 0));
         } else if(kind=="framing") {
           spec=must(draw::framingView(m.document(),text(a,"preset"),textOr(a,"within",{}),a.value("include_hidden",false),a.value("tags",std::vector<std::string>{})));
         } else {
           throw std::runtime_error("kind must be plan, section, elevation, framing or site");
         }
         spec.within=textOr(a,"within",{});
         if(a.contains("tags") && kind!="framing") spec.tags=a.at("tags").get<std::vector<std::string>>();
         spec.includeHidden=a.value("include_hidden",false);
         spec.memberLabels=a.value("member_labels",kind=="framing");
         // Lane pile2 (docs/lanes/pile2.md): the 杭位置図 (framing preset foundation): the piles' marks, numbers and distances.
         if (a.value("pile_plan", false)) {
           if (kind != "framing" || spec.framingPreset != "foundation")
             throw std::runtime_error("pile_plan は kind framing・preset foundation の時だけです");
           spec.pilePlan = true;
           spec.memberLabels = a.value("member_labels", false);
           spec.title = "杭位置図";
         }
         spec.title = textOr(a, "title", spec.title);
         spec.hidden = a.value("hidden", spec.hidden);
         spec.fill = a.value("fill", spec.fill);
         spec.grid = a.value("grid", spec.grid);
         spec.levels = a.value("levels", spec.levels);
         spec.annotations = a.value("annotations", spec.annotations);
         spec.bracingFloor = textOr(a, "bracing_floor", "");  // docs/208: a plan of that storey's bracing walls
         spec.insulation = a.value("insulation", false);        // docs/216: the insulation marks and legend
         if (a.value("hatch", true)) spec.hatchScale = numberOr(a, "scale", 100.0);  // docs/173
         spec.paperScale = numberOr(a, "scale", 100.0);  // docs/219: the insulation marks for this scale
         const draw::View view = must(draw::makeView(m.document(), spec));
         draw::SheetSpec sheetSpec;
         sheetSpec.scale = numberOr(a, "scale", 100.0);
         sheetSpec.paper = textOr(a, "paper", "auto");
         sheetSpec.frame = a.value("frame", true);
         sheetSpec.labelPlacements = doc::labelPlacementsOf(m.document());  // docs/365
         sheetSpec.labelEdits = doc::labelEditsOf(m.document());  // lane f6
         sheetSpec.title = {textOr(a, "project", {}), spec.title, textOr(a, "number", {}), textOr(a, "author", {}),
                            textOr(a, "date", {})};
         // Lane rule13b (規則第1条の3 第1項第一号: the designer's name on each paper): a sheet written alone names the
         // designer of the 計画概要 as the set's sheets do, when no author is given.
         if (sheetSpec.title.author.empty()) sheetSpec.title.author = doc::designerOnDrawings(m.document());
         std::vector<draw::Table> tables;
         json leftOut = json::array();
         if (a.contains("tables")) {
           if (!a.at("tables").is_array()) throw ApiError("'tables': a list of openings, rooms, areas, finishes");
           for (const json& t : a.at("tables")) {
             const std::string which = t.is_string() ? t.get<std::string>() : std::string();
             const int index = which == "openings" ? 0 : which == "rooms" ? 1 : which == "areas" ? 2 : which == "finishes" ? 3 : which == "types" ? 4 : which == "layers" ? 5 : which == "daylight" ? 6 : which == "wall_quantity" ? 7 : which == "bracing_walls" ? 8 : which == "quarters" ? 9 : which == "summary" ? 10 : which == "energy" ? 11 : which == "bracing_specs" ? 12 : which == "existing_walls" ? 13 : which == "ventilation_paths" ? 14 : which == "column_joints" ? 15 : which == "ventilation_capacity" ? 16 : which == "envelope_inputs" ? 17 : which == "floor_area_classes" ? 18 : which == "envelope_performance" ? 19 : -1;
             if (index < 0) throw ApiError("'tables': openings, rooms, areas, finishes, types, layers, daylight, wall_quantity, bracing_walls, quarters, summary, energy, bracing_specs, existing_walls, ventilation_paths, column_joints, ventilation_capacity, envelope_inputs, floor_area_classes or envelope_performance");
             draw::Table table = doc::scheduleTable(m.document(), index);
             if (!doc::tableHasContent(table, index)) leftOut.push_back(which);
             else tables.push_back(std::move(table));
           }
         }
         const draw::Sheet sheet = must(draw::layoutSheetWithTables(view, tables, sheetSpec));
         const std::string path = text(a, "path");
         const std::string ext = path.size() > 4 ? path.substr(path.size() - 4) : std::string();
         if (ext == ".jww" || ext == ".JWW") must(draw::writeJww(sheet, path));
         else if (ext == ".dxf" || ext == ".DXF") must(draw::writeDxf(sheet, path));
         else if (path.size() > 7 && (path.compare(path.size() - 7, 7, ".layout") == 0 || path.compare(path.size() - 7, 7, ".LAYOUT") == 0))
           must(draw::writeLayout({sheet}, {sheet.title}, path));  // docs/185
         else throw std::runtime_error("The path must end in .dxf, .jww or .layout (PDF: from the app's File menu)");
         json notes = json::array();
         for (const json& w : leftOut) notes.push_back("The " + w.get<std::string>() + " table is empty: left out");
         for (const std::string& n : view.notes) notes.push_back(n);
         for (const std::string& n : sheet.notes) notes.push_back(n);
         return json{{"paper", sheet.paper}, {"scale", sheet.scale}, {"objects", view.objects}, {"tables", tables.size()}, {"notes", notes}};
       }},
      {"export_schedule",
       "A table on a sheet of its own as DXF or JWW (by the path's extension): 'table' openings (建具表, one "
       "line per mark), rooms (室の表), areas (面積の表), finishes (仕上げ表, set_room_finish) or types (種類の表 of floors and roofs, "
       "set_type_name), layers (層の数量), daylight (採光・換気計算表, docs/207), wall_quantity (壁量計算表), bracing_walls (耐力壁の一覧) quarters (四分割, docs/208) , summary (計画概要, docs/209) or energy (省エネ仕様の表, docs/210), read from the model as it is (as opening_schedule / "
       "room_schedule / area_table). 'paper' (auto, A4-A1), 'frame' (default true), 'project', 'number', "
       "'author', 'date' for the title block.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}, "table": {"enum": ["openings", "rooms", "areas", "finishes", "types", "layers", "daylight", "wall_quantity", "bracing_walls", "quarters", "summary", "energy", "bracing_specs", "existing_walls", "ventilation_paths", "column_joints", "ventilation_capacity", "envelope_inputs", "floor_area_classes", "envelope_performance"]},
               "paper": {"type": "string"}, "frame": {"type": "boolean"}, "project": {"type": "string"},
               "number": {"type": "string"}, "author": {"type": "string"}, "date": {"type": "string"}},
               "required": ["path", "table"]}),
       [](doc::Modeler& m, const json& a) {
         const std::string which = text(a, "table");
         const int index = which == "openings" ? 0 : which == "rooms" ? 1 : which == "areas" ? 2 : which == "finishes" ? 3 : which == "types" ? 4 : which == "layers" ? 5 : which == "daylight" ? 6 : which == "wall_quantity" ? 7 : which == "bracing_walls" ? 8 : which == "quarters" ? 9 : which == "summary" ? 10 : which == "energy" ? 11 : which == "bracing_specs" ? 12 : which == "existing_walls" ? 13 : which == "ventilation_paths" ? 14 : which == "column_joints" ? 15 : which == "ventilation_capacity" ? 16 : which == "envelope_inputs" ? 17 : which == "floor_area_classes" ? 18 : which == "envelope_performance" ? 19 : -1;
         if (index < 0) throw ApiError("'table': openings, rooms, areas, finishes, types, layers, daylight, wall_quantity, bracing_walls, quarters, summary, energy, bracing_specs, existing_walls, ventilation_paths, column_joints, ventilation_capacity, envelope_inputs, floor_area_classes or envelope_performance");
         const draw::Table table = doc::scheduleTable(m.document(), index);
         draw::SheetSpec sheetSpec;
         sheetSpec.paper = textOr(a, "paper", "auto");
         sheetSpec.frame = a.value("frame", true);
         sheetSpec.title = {textOr(a, "project", {}), table.title, textOr(a, "number", {}), textOr(a, "author", {}),
                            textOr(a, "date", {})};
         if (sheetSpec.title.author.empty()) sheetSpec.title.author = doc::designerOnDrawings(m.document());  // lane rule13b
         const draw::Sheet sheet = must(draw::tableSheet(table, sheetSpec));
         const std::string path = text(a, "path");
         const std::string ext = path.size() > 4 ? path.substr(path.size() - 4) : std::string();
         if (ext == ".jww" || ext == ".JWW") must(draw::writeJww(sheet, path));
         else if (ext == ".dxf" || ext == ".DXF") must(draw::writeDxf(sheet, path));
         else throw ApiError("The path must end in .dxf or .jww (PDF: from the tables window in the app)");
         return json{{"paper", sheet.paper}, {"rows", table.rows.size()}, {"notes", sheet.notes}};
       }},
      {"check_drawing_set",
       "docs/247: the drawing set looked over for what makes it hard to read, per sheet (number, name): words on "
       "words (text_on_text), a line through words (line_through_text; 'other' is the kind of line), a leader whose tip is on nothing drawn (leader_off_target; 'text' the words led), words beyond "
       "the paper (off_paper), words under 1.8 mm (tiny_text); each with the words and where on the paper (mm from "
       "the lower left). Estimates to look at, not a judgement. 'model' (the whole set only): what in the model shows "
       "wrongly on the sheets: frame_through_roof (rafters / hips / purlins standing through the top of the roof over "
       "them: lines on the roofing in elevations and the site plan; text, roof, members, most_mm) and wall_above_sill "
       "(outer walls over a sill not carried down past it: the sill is bare in elevations; text, walls), room_without_floor, "
       "wall_inputs_differ, mark_over_products (lane persona3a: the area table, the wall quantity's inputs and the door "
       "schedule against the model), counted in total. Lane energyfix (warnings): equipment_differs (the 機器表 against the "
       "devices on the plans: count, rooms), insulation_over_layer (充填断熱 thicker than its layer), roof_board_differs (a roof's 野地板: the frame's part and "
       "the build-up's layer say another thickness or material: set_roof_members or define_type), vent_hole_blocked "
       "(the hole of a 換気扇・給気口・レンジフード meets a column, a beam or a window in its wall: change_device), smoke_handling_missing "
       "(a 排煙上の無窓居室 with no handling given: ask the designer, then set_room_smoke). "
       "Lane sitefix1 (warnings; ids, at): what does not fit when built as drawn: column_in_passage (a post over a 人通口), "
       "bolt_beside_passage (an anchor bolt under 50 mm from its edge: a drawing's guide, not a law's value), floor_over_level (a "
       "room's floor and base thicker than the FL to the 大引・土台 under it), door_off_earth_floor (an outer door's foot not at its "
       "土間's height), sill_across_entrance (the 土台 going on under that door), kitchen_on_earth_floor. "
       "Lane sitefix3: underfloor_unreached (a part of the underfloor with no 床下点検口 in it and no 人通口 to one that has: "
       "generate_foundation's passages_auto, or a floor_hatch), underfloor_no_hatch. "
       "Lane stepcrawl1: step_passage (a 人通口 in the wall of a foundation's step that is not made any more, or that a lowered floor's boards hang in). "
       "Lane elevparts1: sleeve_near (a pipe through the foundation near a 人通口, a column or a bolt: the drawing's guide, not a law's value), "
       "pipe_in_foundation (a run that ends in the concrete or goes along in it). "
       "Lane drawfix2: the ones with 'construction_only' are on the construction set's sheets only and are not counted with purpose submit / keep; "
       "sleeve_not_on_plan (warning, per sheet): a sleeve of 基礎を貫くスリーブ whose number found no place on the foundation plan. "
       "Lane examplefix2: hatch_over_framing (a floor_hatch over a 大引・土台・床束; the nearest free place in the text), fixture_before_door, "
       "drain_under_porch, hood_off_wall (no duct given), joint_under_post (a beam's joint at the foot of an upper post: generate_frame again). "
       "Lane framefix3: column_through_beam (a column's foot under the top of a beam running on past it, mm), header_off_beam (a 受け梁 and the "
       "beam crossing over it 1-80 mm apart or in each other, no column there): generate_frame again. "
       "Lane worklist1 (construction_only; every distance and size taken is the drawing's guide, no law's nor maker's): outdoor_unit_meets (a 室外機・給湯器・"
       "メーター over a step, a porch, a ます's cover or a 竪樋), pipe_through_steps (a pipe in a porch's, a stair's or a balcony's body, or under a porch), "
       "ceiling_light_framing (a downlight by a wall's or a post's face, or right under a beam): fit_devices or site_fit_fixes proposes where the device could go. "
       "Lane upperfloor1: lowered_floor_ceiling, _beam, _column, _brace, _wall, _stair, _pipe (what a lowered floor of the second storey meets). "
       "'sheet': only that one (number such as A-15, "
       "1-based index, or name); 'limit' per sheet (default 50). 'purpose' (all / submit / keep / construction) as export_drawing_set. The vicinity map's picture is not fetched here. Lane drawcheck "
       "(docs/lanes/drawcheck.md): each finding has 'severity' (error / warning) and, for the kinds below, 'basis' (where the rule "
       "comes from); more kinds per sheet: mark_not_in_legend (a mark drawn on a structural sheet with no sample of its shape in the "
       "legend), legend_sample_unused, structure_missing (the 基礎・土台伏図's columns and anchor bolts M12 / M16, an upper 床伏図's "
       "columns below and beams' depths, the 小屋伏図's falls and pitches, the 矩計図's ground line and foundation height), "
       "statement_missing (what 施行規則 第1条の3 asks the plans / sections for: 住宅用防災機器, 階段・手すり, 床高・防湿・換気孔・"
       "ねずみよけ, 地盤面・各階の高さ・軒の出 ...; found on any sheet counts, 第6項), drawing_off_paper / drawing_off_frame (lines), "
       "scale_mismatch (one kind of drawing at different scales), small_text (under 2.5 mm, or the person's smaller choice), "
       "height_mismatch (one level - 地盤面, GL, each FL - at different heights on different sheets), daylight_factor_differs / road_setback_differs / height_ground_differs / clear_height_differs (warning: a value given that the model's dimensions do not bear out), "
       "wind_area_differs (warning, lane "
       "draw6: a 見付面積算定図 whose parts drawn sum to other than the wall calculation's 見付面積 input it gives), "
       "braces_one_way (warning, lane gable1: check_wall_quantity's brace_notices), "
       "wind_area_short (error, lane auditfix1: the same where the parts' sum turns an enough wall quantity short), "
       "member_in_opening (error, 'model', lane auditfix1: columns or braces running through a door or a window; the wall of "
       "such a brace is not counted by check_wall_quantity), "
       "pipe_material_differs (warning, lane tablefix: the pipes' materials of the structural specs, on the 仕様表, against the rows "
       "of set_pipe_materials), sheet_reference_missing (warning, lane readfix: a sheet "
        "that points at another by a name no sheet of the set has). 'model' also has "
       "over_site_boundary (a roof, canopy, balcony, bay window or wall past the site's boundary: error on a road's side, 法第44条第1項; "
       "warning on a neighbour's; part, edge, over_mm), fire_equipment_missing (warning: in a 防火地域 / 準防火地域, openings in the "
       "延焼のおそれのある部分 with no 防火設備 given, 法第61条) and fire_opening_unread (openings whose storey could not be read). "
       "'errors' and 'warnings' count them. 'content' false: only the words' checks of before. Lane forms1: with purpose submit / keep "
       "the set begins with the 確認申請書 (第一面〜第六面, 第五面 per storey) and the 建築計画概要書 (第一面〜第三面); "
       "'form_fields_missing' lists their items still 未入力 (「確認申請書（第二面）：第二面 【1．建築主】 【ニ．住所】」), filled in the "
       "project outline (set_project_outline: form_* and the rest); 'form_fields_to_give' {key of set_project_outline: {label, hint, model (what the model says)}} those not given. Lane forms2: 'form_fields_proposed' the items written as 案（未確認） "
       "(the sheets mark them 「（案）」): 第二面 3ト・5ト the drawing list, 第四面 7 法第61条 from the fire inputs, the 最高の高さ・軒の高さ "
       "from the model; each {item, value, basis, set_project_outline: {key: value}}: the person confirms one by giving those items "
       "(set_project_outline), never by the AI's own judgement. The 概要書 第三面 has the 付近見取図 beside the 配置図 (set_vicinity_map).",
       SCHEMA({"type": "object", "properties": {"sheet": {"type": ["string", "integer"]}, "limit": {"type": "integer"},
               "scale": {"type": "number"}, "content": {"type": "boolean"}, "purpose": {"enum": ["all", "submit", "keep", "construction"]}}}),
       [](doc::Modeler& m, const json& a) {
         doc::DrawingSetSpec setSpec;
         setSpec.scale = numberOr(a, "scale", 100.0);
         setSpec.purpose = textOr(a, "purpose", doc::drawingChoices(m.document()).drawingSetPurpose);  // lane submitset (F-20: the project's choice by default)
         if (!doc::validDrawingSetPurpose(setSpec.purpose)) throw ApiError("'purpose': all, submit, keep or construction");
         setSpec.cache = apiDrawingSetCache();  // lane f6: the views kept while only the papers' hand work changes  // docs/250
         const auto set = doc::drawingSet(m.document(), setSpec);
         if (!set) throw ApiError(set.error());
         std::string wanted;
         if (a.contains("sheet")) wanted = a["sheet"].is_number() ? std::to_string(a["sheet"].get<int>()) : a["sheet"].get<std::string>();
         const std::size_t limit = static_cast<std::size_t>(std::max(1, a.value("limit", 50)));
         json sheets = json::array();
         std::size_t total = 0, errors = 0, warnings = 0;
         // Lane drawcheck: the sheets' contents (marks and legend, the structural sheets, the 施行規則's statements, papers,
         // scales, words' heights), over the whole set (a scale is compared with the other sheets of its kind).
         const auto contents = a.value("content", true) ? doc::checkDrawingSetContents(m.document(), *set)
                                                        : std::vector<doc::DrawingSetFinding>{};
         const auto tally = [&](const std::string& severity) { ++(severity == "error" ? errors : warnings); };
         std::vector<char> asked(set->sheets.size(), 1);
         for (std::size_t i = 0; i < set->sheets.size(); ++i)
           asked[i] = wanted.empty() || wanted == set->numbers[i] || wanted == std::to_string(i + 1) || wanted == set->names[i];
         const auto ofSheets = draw::checkSheets(set->sheets, asked);  // lane perf7: several at once
         for (std::size_t i = 0; i < set->sheets.size(); ++i) {
           if (!asked[i]) continue;
           // Lane bugfix2 (コードレビュー 5): every finding counted (counts, errors, warnings, total); only the list is cut at
           // 'limit', the errors first (before, a sheet with 'limit' words' findings lost its contents' errors, uncounted too).
           json all = json::array(), counts = json::object();
           for (const draw::SheetFinding& f : ofSheets[i]) {
             all.push_back({{"kind", f.kind}, {"severity", doc::drawingFindingSeverity(f.kind)}, {"text", f.text}, {"other", f.other},
                            {"at", {std::round(f.at.X()), std::round(f.at.Y())}}, {"height", f.height}});
           }
           for (const doc::DrawingSetFinding& f : contents) {
             if (f.sheet != i) continue;
             json row = {{"kind", f.kind}, {"severity", f.severity}, {"text", f.text}, {"other", f.other}, {"basis", f.basis}};
             if (f.hasAt) row["at"] = {std::round(f.at.X()), std::round(f.at.Y())};
             if (f.height > 0) row["height"] = f.height;
             all.push_back(std::move(row));
           }
           for (const json& f : all) {
             const std::string kind = f.at("kind").get<std::string>();
             counts[kind] = counts.value(kind, 0) + 1;
             tally(f.at("severity").get<std::string>());
             ++total;
           }
           json findings = json::array();
           for (const bool errorsFirst : {true, false})
             for (const json& f : all)
               if ((f.at("severity") == "error") == errorsFirst && findings.size() < limit) findings.push_back(f);
           sheets.push_back({{"index", i + 1}, {"number", set->numbers[i]}, {"name", set->names[i]}, {"counts", counts},
                             {"findings", findings}});
           if (all.size() > findings.size()) sheets.back()["more"] = all.size() - findings.size();
         }
         if (!wanted.empty() && sheets.empty()) throw ApiError("no sheet '" + wanted + "' in the set");
         // Lane roofdraw: what in the model shows wrongly on the sheets (not a sheet's words): the roof frame's
         // members standing through the roof over them (lines on the roofing in elevations and the site plan).
         json model = json::array();
         // Lane bugfix2 (コードレビュー 6): what the contents' check finds of the set as a whole (no sheet to put it on: a set
         // with no section, no plan): here, counted (before, no sheet took it and it was lost).
         if (wanted.empty())
           for (const doc::DrawingSetFinding& f : contents) {
             if (f.sheet != doc::DrawingSetFinding::kWholeSet) continue;
             model.push_back({{"kind", f.kind}, {"severity", f.severity}, {"text", f.text}, {"other", f.other}, {"basis", f.basis}});
             tally(f.severity);
             ++total;
           }
         // Lane effects1: what is found of the model alone, with no sheet looked at: the same list for the effects of an edit.
         if (wanted.empty()) {
           const json found = json::parse(doc::drawingSetModelFindings(m.document()));
           for (const json& f : found) {
             // Lane drawfix2: what is for the work is on no sheet of the application's: not counted there ('all': the whole house's).
             if (f.value("construction_only", false) && (setSpec.purpose == "submit" || setSpec.purpose == "keep")) continue;
             tally(f.at("severity").get<std::string>());
             ++total;
             model.push_back(f);
           }
         }
         json result{{"sheets", sheets}, {"model", model}, {"total", total}, {"errors", errors}, {"warnings", warnings},
                     {"unfinished", set->unfinished}, {"unfinished_sheets", set->unfinishedSheets}};  // lane submitset (S-1)
         // Lane forms1: the 確認申請書・建築計画概要書's items still 未入力 (the application and kept sets print the forms).
         if (setSpec.purpose == "submit" || setSpec.purpose == "keep") {
           // Lane forms2: the 案 apart from the 未入力 (each with the set_project_outline items that confirm it). The sheets'
           // names as the forms were made of them (the forms' own left out).
           std::vector<std::string> sheetNames;
           for (const auto& n : set->names)
             if (n.rfind("確認申請書", 0) != 0 && n.rfind("建築計画概要書", 0) != 0) sheetNames.push_back(n);
           json missing = json::array(), proposed = json::array();
           const auto faces = doc::permitApplicationFaces(m.document(), sheetNames, setSpec.purpose);
           for (const doc::PermitFormFace& face : faces) {
             for (const auto& item : face.missing) missing.push_back(face.title + "：" + item);
             for (const auto& p : face.proposed)
               proposed.push_back({{"item", face.title + "：" + p.item}, {"value", p.value}, {"basis", p.basis},
                                   {"set_project_outline", {{p.key, p.keyValue}}}});
           }
           // Lane wallsfirst2: which set_project_outline keys those items are made of, with what the model says where it does.
           json give = json::object();
           const auto measured = doc::shadowMeasure(m.document());
           for (const doc::PermitFormFace& face : faces)
             for (const std::string& key : face.missingKeys)
               for (const auto& field : doc::projectOutlineFields()) {
                 if (field.key != "form_" + key && field.key != key && "detail_" + field.key != key) continue;
                 json row = {{"label", field.label}};
                 if (!field.hint.empty()) row["hint"] = field.hint;
                 if (key == "building_above" && measured.storeys > 0) row["model"] = std::to_string(measured.storeys);
                 give[field.key] = row;
                 break;
               }
           if (!give.empty()) result["form_fields_to_give"] = give;
           result["form_fields_missing"] = missing;
           result["form_fields_proposed"] = proposed;
         }
         // Lane otherlaw1: the scope of the checks and the 建築基準関係規定 not answered (warnings: the person's to answer).
         if (wanted.empty()) {
           const doc::OtherLawsState laws = doc::otherLaws(m.document());
           json scope = json::array();
           for (const auto& q : laws.scope)
             scope.push_back({{"key", q.key}, {"label", q.label}, {"value", q.valueLabel}, {"state", q.state}, {"basis", q.basis}});
           result["check_scope"] = {{"verdict", laws.verdict}, {"questions", scope}};
           if (laws.verdict != "範囲内") {
             std::string list;
             for (const auto& q : laws.scope)
               if (q.state != "範囲内" && q.state != "入力どおり")
                 list += (list.empty() ? "" : "、") + q.label + "（" + q.state + (q.valueLabel.empty() ? "" : "：" + q.valueLabel) + "）";
             const bool out = laws.verdict == "判定の範囲外";
             result["model"].push_back(
                 {{"kind", out ? "check_scope_out" : "check_scope_unanswered"}, {"severity", "warning"},
                  {"text", out ? "判定の範囲外：アプリの照合は新築・一戸建ての住宅・木造軸組だけです。" + list +
                                     "。照合の結果は、この建物の合格を表しません（申請 › その他の申請・届出と照合の範囲）。"
                               : "照合の範囲の問いに答えていません：" + list + "（申請 › その他の申請・届出と照合の範囲）。"}});
             result["warnings"] = result["warnings"].get<int>() + 1;
             result["total"] = result["total"].get<int>() + 1;
           }
           if (!laws.unansweredStandard.empty()) {
             std::string list;
             for (const auto& n : laws.unansweredStandard) list += (list.empty() ? "" : "・") + n;
             result["model"].push_back(
                 {{"kind", "other_law_unanswered"}, {"severity", "warning"}, {"items", laws.unansweredStandard},
                  {"text", "建築基準関係規定（建築基準法施行令 第9条）の申請・届出 " + std::to_string(laws.unansweredStandard.size()) +
                               " 件が未入力です：" + list + "。要・申請済み・許可済み・該当なしを入れます（提出用の表「その他の申請・届出」に「未入力」と出ます）。"},
                  {"basis", "建築基準法施行令 第9条"}});
             result["warnings"] = result["warnings"].get<int>() + 1;
             result["total"] = result["total"].get<int>() + 1;
           }
         }
         return result;
       }},
      {"drawing_labels",
       "docs/365 (U4), 392 (U5): the words on the drawing set that can be moved by hand (members' marks, bracing and "
       "opening marks, the N値 joints' marks, rooms' names on bracing plans; grid bubbles, levels' names with their "
       "heights, dimensions' values, and tables by their titles), per sheet: 'key' (for set_label_position), the "
       "words, where they are and the point they name (paper mm from the lower left), 'offset' (where they are from that "
       "point, paper mm) and 'moved' (true: placed by hand, false: placed automatically). 'sheet': only that one (number "
       "such as A-35, 1-based index, or name). Lane f6: every word is listed: 'kind' (member, mark, room, opening, grid, "
       "level, dimension, table, airflow, text: the drawing's other words, note: the paper's notes and captions, cell: "
       "tables' cells and the title block, view: a drawing's caption, which moves the drawing on its paper), 'by_hand' "
       "(moved, broken into lines, or its leader changed), and what was changed ('angle', 'side', 'leader', 'order'; 'text' "
       "with its line feeds). Filters: 'kind', 'contains' (part of the words), 'by_hand' true (only those). Each sheet's "
       "'by_hand': how many of its words are by hand. Read only.",
       SCHEMA({"type": "object", "properties": {"sheet": {"type": ["string", "integer"]}, "scale": {"type": "number"},
               "kind": {"type": "string"}, "contains": {"type": "string"}, "by_hand": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) {
         doc::DrawingSetSpec setSpec;
         setSpec.scale = numberOr(a, "scale", 100.0);
         setSpec.cache = apiDrawingSetCache();  // lane f6: the views kept while only the papers' hand work changes
         const auto set = doc::drawingSet(m.document(), setSpec);
         if (!set) throw ApiError(set.error());
         const auto placed = doc::labelPlacementsOf(m.document());
         const auto edits = doc::labelEditsOf(m.document());  // lane f6
         const std::string kindWanted = textOr(a, "kind", {}), containsWanted = textOr(a, "contains", {});
         const bool byHandOnly = a.value("by_hand", false);
         std::string wanted;
         if (a.contains("sheet")) wanted = a["sheet"].is_number() ? std::to_string(a["sheet"].get<int>()) : a["sheet"].get<std::string>();
         const auto mm = [](double v) { return std::round(v * 10) / 10; };
         json sheets = json::array();
         for (std::size_t i = 0; i < set->sheets.size(); ++i) {
           if (!wanted.empty() && wanted != set->numbers[i] && wanted != std::to_string(i + 1) && wanted != set->names[i]) continue;
           const auto& sheet = set->sheets[i];
           const double s = sheet.scale > 0 ? sheet.scale : 1.0;
           json labels = json::array();
           int byHand = 0;
           for (const auto& item : sheet.items) {
             if (item.labelKey.empty() || item.points.empty()) continue;
             // Lane f6: words broken into lines are one word (its first line's place); a leader is not a word.
             if (item.labelLine > 0 || (item.kind != draw::Item::Kind::Text && doc::labelKeyKind(item.labelKey) != "airflow")) continue;
             const bool hand = placed.count(item.labelKey) > 0 || edits.count(item.labelKey) > 0;
             byHand += hand ? 1 : 0;
             const std::string kind = doc::labelKeyKind(item.labelKey);
             if ((!kindWanted.empty() && kind != kindWanted) || (byHandOnly && !hand)) continue;
             if (!containsWanted.empty() && doc::labelKeyWords(item.labelKey).find(containsWanted) == std::string::npos &&
                 item.text.find(containsWanted) == std::string::npos)
               continue;
             // A2-2 (docs/lanes/drawsmall.md): an airflow arrow is moved by its line: its words are its key's.
             std::string words = item.text;
             if (words.empty()) {
               const auto k1 = item.labelKey.find('|'), k2 = k1 == std::string::npos ? k1 : item.labelKey.find('|', k1 + 1);
               const auto k3 = k2 == std::string::npos ? k2 : item.labelKey.find('|', k2 + 1);
               if (k3 == std::string::npos) continue;
               words = item.labelKey.substr(k2 + 1, k3 - k2 - 1);
             }
             const gp_Pnt2d at = item.points.front();
             json label = {{"key", item.labelKey}, {"kind", kind}, {"text", words},
                           {"at", {mm(at.X() / s), mm(at.Y() / s)}},
                           {"names", {mm(item.labelAnchor.X() / s), mm(item.labelAnchor.Y() / s)}},
                           {"offset", {mm((at.X() - item.labelAnchor.X()) / s), mm((at.Y() - item.labelAnchor.Y()) / s)}},
                           {"moved", placed.count(item.labelKey) > 0},
                           {"by_hand", hand}};
             // Lane f6: the words the key was made of, where the paper writes them otherwise (a frame's name left off):
             // 'text' with line feeds is checked against these.
             if (const std::string keyWords = doc::labelKeyWords(item.labelKey); !keyWords.empty() && keyWords != words)
               label["words"] = keyWords;
             if (const auto e = edits.find(item.labelKey); e != edits.end()) {  // lane f6
               if (!e->second.text.empty()) label["text"] = e->second.text;
               if (e->second.angle) label["angle"] = e->second.angle;
               if (e->second.side) label["side"] = e->second.side == 1 ? "left" : "right";
               if (e->second.leader) label["leader"] = e->second.leader == 1 ? "on" : "off";
               if (e->second.order) label["order"] = e->second.order;
             }
             labels.push_back(std::move(label));
           }
           sheets.push_back({{"index", i + 1}, {"number", set->numbers[i]}, {"name", set->names[i]}, {"by_hand", byHand},
                             {"labels", labels}});
         }
         if (!wanted.empty() && sheets.empty()) throw ApiError("no sheet '" + wanted + "' in the set");
         return json{{"sheets", sheets}};
       }},
      {"set_drawing_pen",  // A6-2 (docs/lanes/drawsmall.md)
       "The project's pen for a kind of line on the drawings (kept with the project, one undo step). 'line' "
       "insulation: the 断熱ライン of the 断熱範囲図 (plans and sections), drawn as one thick line along the insulation; "
       "'color' #RRGGBB (default #0000FF) and 'width' mm on paper (0.13 to 3.0, default 1.0); 'default' true puts it "
       "back. With none of them: what it is now.",
       SCHEMA({"type": "object", "properties": {"line": {"enum": ["insulation"]}, "color": {"type": "string"},
               "width": {"type": "number"}, "default": {"type": "boolean"}}, "required": ["line"]}),
       [](doc::Modeler& m, const json& a) {
         if (a.value("default", false)) {
           must(m.setInsulationLinePen(std::nullopt));
         } else if (a.contains("color") || a.contains("width")) {
           doc::LinePen pen = doc::insulationLinePen(m.document());
           if (a.contains("color")) {
             const auto rgb = doc::rgbFromText(text(a, "color"));
             if (!rgb) throw ApiError(rgb.error());
             pen.rgb = *rgb;
           }
           if (a.contains("width")) pen.width = number(a, "width");
           must(m.setInsulationLinePen(std::make_pair(pen.rgb, pen.width)));
         }
         const doc::LinePen now = doc::insulationLinePen(m.document());
         return json{{"line", "insulation"}, {"color", doc::rgbText(now.rgb)}, {"width", now.width}};
       }},
      {"set_text_heights",  // lane hdraw (docs/406 その 12 の 2)
       "Lane hdraw: the words' heights on the drawings by kind, mm on paper (1.8 to 7.0), kept with the project's drawing "
       "style (one undo step; the screen: 図面のペン). 'heights' {room: 室名 (3.0), level: レベルの名前 (2.5), level_value: "
       "its height after it (2.5), dimension: 寸法の値 and a room's area / ceiling height (2.5), note: 図の上の注・凡例 (2.5), "
       "mark: 符号・記号の名前 (an opening's mark on an elevation, a basin's name, a range's name: 2.5)}; a "
       "kind given null goes back to its default; 'default' true puts all back. 'leader_angle': the slant of the leaders' "
       "bent lines (引出線の折れ線の角度, degrees from the horizontal: 15, 30, 45 (default), 60 or 75; 0 the default). With "
       "none: what they are now. Returns every kind with its label, height and whether it was given, and the angle.",
       SCHEMA({"type": "object", "properties": {"heights": {"type": "object"}, "default": {"type": "boolean"},
               "leader_angle": {"type": "integer"}}}),
       [](doc::Modeler& m, const json& a) {
         std::map<std::string, double> given;
         if (a.contains("heights")) {
           if (!a.at("heights").is_object()) throw ApiError("'heights': {kind: mm}");
           for (const auto& [key, value] : a.at("heights").items()) {
             if (!value.is_null() && !value.is_number()) throw ApiError("'heights'." + key + ": mm or null");
             given[key] = value.is_null() ? std::nan("") : value.get<double>();
           }
         }
         const HistoryGroup group(m, "Text heights");  // lane codereview5: both given were two undo steps
         if (!given.empty() || a.value("default", false)) must(m.setTextHeights(given, a.value("default", false)));
         if (a.contains("leader_angle")) must(m.setLeaderAngle(a.at("leader_angle").get<int>()));
         group.keep();
         return textHeightsJson(m.document());
       }},
      {"set_drawing_choices",  // lane layout (docs/406 その 14 の 1・2)
       "Lane layout: how the drawings are drawn where the person chooses, kept with the project's drawing style (one undo "
       "step; the screen: the row 図面の描き方 above the preview of 図面を書き出す / 配置図をプレビュー). "
       "'site_outline_dims': the building's outer sizes on the site plan, 'chain' (default: one line of dimensions each way "
       "from the site's edge to the walls, at the outline's steps, on to the other edge, as 熊本の作成例 0-4) or 'overall' "
       "(the whole width and depth only). 'level_datum': the ±0 of the elevations' and sections' levels, 'site' (default: "
       "the site plan's datum, when the site ground gives its height in the model) or 'building_gl' (the GL round the "
       "building: the GL level). 'area_rounding' (lane hlast): the areas on the permit's papers (計画概要・面積の表・求積図・"
       "室の表・外壁の構成・小屋裏物置・工程の字), 'floor' (default: 小数第3位以下を切り捨て) or 'round' (四捨五入). "
       "'daylight_height' (lane ifix): where the daylight factor's vertical distance (令20条2項1号) is measured to on the "
       "parts over the opening, 'top' (default: their highest point, the roof's upper face: the safe side; the text names "
       "no face) or 'underside' (the undersides of the roof, eaves and canopies over it). "
       "'roof_framing_sheets' (lane nobori3, docs/406 その 22): a frame with 登り梁 (generate_frame roof_framing): the 小屋伏図 as "
       "'one' sheet (default) or 'split' into 小屋伏図（桁の高さ） (the members other than the roof plane's) and 小屋伏図（登り梁） "
       "(登り梁・棟木・母屋・隅木・谷木・垂木), as 西ノ島町 S-17・S-18; a frame without 登り梁 keeps one. "
       "'drawing_set_purpose' (lane submitset): the drawing set the project gives, 'all' (default), 'submit', 'keep' or 'construction' (as "
       "export_drawing_set's 'purpose'): the screen's 図面一式 and the AI's render / export / check_drawing_set and "
       "permit_intake_review / intake_sheets give it when they are not told one. "
       "'elevation_levels' (lane draw4, docs/406 その 12 の 2 ④): the levels the elevations write, 'standard' (default: GL and "
       "each floor's FL, with the eave height and the top height of their height dimensions; 基礎天端・土台天端 only on the "
       "sections and the 矩計図) or 'all' (every level of the model). "
       "'electrical_plans' (lane light1): the 電灯・コンセント図 of each storey and the table of its devices, 'off' (default) or 'on' "
       "(at the end of the whole set 'all' only, never in 'submit' or 'keep'). "
       "null or \"\" puts one back to its default. With none: what they are now. Returns "
       "drawing_choices.",
       SCHEMA({"type": "object", "properties": {"site_outline_dims": {"type": ["string", "null"]},
               "level_datum": {"type": ["string", "null"]}, "area_rounding": {"type": ["string", "null"]},
               "daylight_height": {"type": ["string", "null"]}, "roof_framing_sheets": {"type": ["string", "null"]},
               "drawing_set_purpose": {"type": ["string", "null"]}, "elevation_levels": {"type": ["string", "null"]},
               "electrical_plans": {"type": ["string", "null"]}}}),
       [](doc::Modeler& m, const json& a) {
         std::map<std::string, std::string> given;
         for (const auto& [key, value] : a.items()) {
           const auto& kinds = doc::drawingChoiceKinds();
           if (std::none_of(kinds.begin(), kinds.end(), [&](const doc::DrawingChoiceKind& k) { return k.key == key; }))
           {
             std::string keys;
             for (const doc::DrawingChoiceKind& k : kinds) keys += (keys.empty() ? "" : "・") + k.key;
             throw ApiError("選べる物は " + keys + " のどれかです（" + key + "）");
           }
         }
         for (const doc::DrawingChoiceKind& k : doc::drawingChoiceKinds()) {
           if (!a.contains(k.key)) continue;
           if (!a.at(k.key).is_null() && !a.at(k.key).is_string()) throw ApiError("'" + k.key + "': a string or null");
           given[k.key] = a.at(k.key).is_null() ? std::string() : a.at(k.key).get<std::string>();
         }
         if (!given.empty()) must(m.setDrawingChoices(given));
         return drawingChoicesJson(m.document());
       }},
      {"drawing_choices",  // lane layout
       "Read only (lane layout): the drawing choices (set_drawing_choices): each key with its label, the value now, whether "
       "the person gave it, and the values on offer with their labels.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return drawingChoicesJson(m.document()); }},
      {"text_heights",  // lane hdraw
       "Read only (lane hdraw): the words' heights on the drawings by kind (set_text_heights): kind, label, height (mm on "
       "paper), given (the person's, else the default).",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return textHeightsJson(m.document()); }},
      {"set_detail_drawings",  // A6-6 (docs/lanes/kanabakari.md)
       "Which 矩計図 (the wall section from the foundation to the eaves, 1:30 (lane ownerans1: its table on a sheet of its own when they do not fit together), after the elevations) the drawing set "
       "has, kept with the project (one undo step). 'kanabakari' false: none; true (default): drawn. 'kanabakari_walls': "
       "the ids of the walls to cut across, one 矩計図 each (straight walls made by create_wall; candidates from "
       "detail_drawings); [] : one, through the outer wall the program picks. 'elevation_rooms': the ids of the rooms "
       "(markers) to draw a 展開図 of, one sheet each after the 矩計図 with the room's four walls a, b, c, d seen from "
       "inside and its mark on the storey's plan; [] (default): none. In the construction set (purpose construction, lane "
       "interior1) these rooms, or with [] every closed room but the unit bath's, are drawn several to a sheet at 1:50 with the "
       "parts' symbols (W / FF / C), the openings' marks, the skirting and the cornice (when their words give a height, such "
       "as H60), the outlets and switches at their heights, the fixtures and the furniture. What is not given stays. Returns what "
       "detail_drawings returns.",
       SCHEMA({"type": "object", "properties": {"kanabakari": {"type": "boolean"},
               "kanabakari_walls": {"type": "array", "items": {"type": "string"}},
               "elevation_rooms": {"type": "array", "items": {"type": "string"}}}}),
       [](doc::Modeler& m, const json& a) {
         doc::DetailDrawings d = doc::detailDrawingsOf(m.document());
         if (a.contains("kanabakari")) {
           if (!a.at("kanabakari").is_boolean()) throw ApiError("'kanabakari': true or false");
           d.kanabakari = a.at("kanabakari").get<bool>();
         }
         if (a.contains("kanabakari_walls")) {
           if (!a.at("kanabakari_walls").is_array()) throw ApiError("'kanabakari_walls': a list of wall ids");
           d.kanabakariWalls.clear();
           for (const auto& id : a.at("kanabakari_walls")) {
             if (!id.is_string()) throw ApiError("'kanabakari_walls': a list of wall ids");
             d.kanabakariWalls.push_back(id.get<std::string>());
           }
         }
         if (a.contains("elevation_rooms")) {
           if (!a.at("elevation_rooms").is_array()) throw ApiError("'elevation_rooms': a list of room ids");
           d.elevationRooms.clear();
           for (const auto& id : a.at("elevation_rooms")) {
             if (!id.is_string()) throw ApiError("'elevation_rooms': a list of room ids");
             d.elevationRooms.push_back(id.get<std::string>());
           }
         }
         if (!(d == doc::detailDrawingsOf(m.document()))) must(m.setDetailDrawings(d));
         return detailDrawingsReport(m.document());
       }},
      {"work_grid",  // C9-1 (docs/lanes/ux4.md)
       "The plan's drawing grid and work axis kept with the project: {snap, pitch (mm), axis_angle (degrees, "
       "counter-clockwise from the model's X), origin [x, y], presets}. Read only; set_work_grid changes it.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return json::parse(doc::workGridReport(m.document())); }},
      {"set_work_grid",  // C9-1 (docs/lanes/ux4.md)
       "Set the plan's drawing grid and work axis (one undo step; keys not given stay). 'snap': free points in the plan "
       "snap to the grid's nodes; 'pitch': mm (910, its half 455, 303, or any 10 to 100000); 'axis_angle': turn the red / "
       "green drawing axes (and the grid) counter-clockwise from the model's X, for a site not square to the model; "
       "'origin' [x, y]: the axis' origin (a grid node); 'reset_axis' true: back to the model's axes. The model, true "
       "north and the drawings never turn. Returns what work_grid returns.",
       SCHEMA({"type": "object", "properties": {"snap": {"type": "boolean"}, "pitch": {"type": "number"},
               "axis_angle": {"type": "number"}, "origin": {"type": "array", "items": {"type": "number"}},
               "reset_axis": {"type": "boolean"}}}),
       [](doc::Modeler& m, const json& a) { return json::parse(doc::applyWorkGridArgs(m, a.dump())); }},
      {"detail_drawings",  // A6-6 (docs/lanes/kanabakari.md)
       "The 矩計図 of the drawing set as it will be drawn: 'kanabakari' {enabled, walls (those asked for; empty: the "
       "program picks), cuts [{wall, name, point [x, y] on the wall's line, outward [x, y], chosen, through_window}], "
       "candidates [{id, name, base (its foot, z), length, outward [x, y], through_window}] (the outer walls, the program's "
       "pick first)}; 'interior_elevations' {rooms (those asked for), drawings [{room, name}], candidates [{id, name, "
       "level}] (the rooms a 展開図 can be asked of)}. Read only; set_detail_drawings changes it.",
       SCHEMA({"type": "object", "properties": {}}),
       [](doc::Modeler& m, const json&) { return detailDrawingsReport(m.document()); }},
      {"set_label_position",
       "docs/365 (U4): put a drawing's word (a 'key' from drawing_labels) where the person wants it: 'offset' [dx, dy] "
       "paper mm from the point it names (as drawing_labels gives it), or 'by' [dx, dy] paper mm from where it is now; "
       "'auto' true puts it back to the automatic place. 'all' true puts every moved word back (or only those whose key "
       "starts with 'prefix', e.g. a drawing's title); 'keys' [..] puts those back in one undo step. Lane f6 (紙のレイアウトを人が"
       "仕上げる): every word on the drawings has a key (the drawing's own words kind text, the paper's notes kind note, the "
       "tables' cells and the title block kind cell), and a drawing is moved on its paper by its caption's key (kind view). "
       "'text': the same words with line feeds (\\n) where the person wants them broken (null: unbroken; other words are "
       "refused). The bent leader (￣＼): 'angle' 15, 30, 45, 60 or 75 (null: the project's), 'side' left / right: the end "
       "of the words it comes out of (null: the nearer), 'leader' on / off: drawn for a word moved that has none / not "
       "drawn (null: as the drawing decides). 'order' 1.. : a drawing's place among the drawings of a shared sheet (null: "
       "as made). A drawing's scale is set_sheet_scales (per sheet name). The place is kept with the project (saved, one "
       "undo step) and used whenever the drawings are made again.",
       SCHEMA({"type": "object", "properties": {"key": {"type": "string"}, "offset": {"type": "array", "items": {"type": "number"}},
               "by": {"type": "array", "items": {"type": "number"}}, "auto": {"type": "boolean"}, "all": {"type": "boolean"},
               "prefix": {"type": "string"}, "keys": {"type": "array", "items": {"type": "string"}},
               "text": {"type": ["string", "null"]}, "angle": {"type": ["integer", "null"]},
               "side": {"type": ["string", "null"]}, "leader": {"type": ["string", "null"]},
               "order": {"type": ["integer", "null"]}}}),
       [](doc::Modeler& m, const json& a) {
         if (a.value("all", false)) {
           must(m.clearLabelPlacements(textOr(a, "prefix", {})));
           return json{{"cleared", true}};
         }
         if (a.contains("keys")) {  // lane f6: those words back to automatic, in one undo step
           std::vector<std::string> keys;
           for (const auto& k : a.at("keys")) keys.push_back(k.get<std::string>());
           must(doc::clearLabelEdits(m, keys));
           return json{{"cleared", keys.size()}};
         }
         const std::string key = text(a, "key");
         if (a.value("auto", false)) {
           doc::LabelEditPatch all;
           all.automatic = true;
           must(doc::setLabelEdit(m, key, all));
           return json{{"key", key}, {"moved", false}, {"by_hand", false}};
         }
         // Lane f6: the line breaks, the leader, the order (each alone or with a place, one undo step).
         doc::LabelEditPatch patch;
         bool more = false;
         if (a.contains("text")) patch.text = a.at("text").is_null() ? std::string() : a.at("text").get<std::string>(), more = true;
         if (a.contains("angle")) patch.angle = a.at("angle").is_null() ? 0 : a.at("angle").get<int>(), more = true;
         if (a.contains("side")) patch.side = a.at("side").is_null() ? std::string() : a.at("side").get<std::string>(), more = true;
         if (a.contains("leader")) patch.leader = a.at("leader").is_null() ? std::string() : a.at("leader").get<std::string>(), more = true;
         if (a.contains("order")) patch.order = a.at("order").is_null() ? 0 : a.at("order").get<int>(), more = true;
         if (more && !a.contains("offset") && !a.contains("by")) {
           must(doc::setLabelEdit(m, key, patch));
           return json{{"key", key}, {"by_hand", true}};
         }
         std::pair<double, double> offset;
         if (a.contains("offset")) {
           const auto& o = a.at("offset");
           if (!o.is_array() || o.size() != 2) throw ApiError("'offset': [dx, dy] in paper mm");
           offset = {o[0].get<double>(), o[1].get<double>()};
         } else if (a.contains("by")) {
           const auto& by = a.at("by");
           if (!by.is_array() || by.size() != 2) throw ApiError("'by': [dx, dy] in paper mm");
           // From where it is now: the drawing set made to find the word's present offset.
           doc::DrawingSetSpec bySpec;
           bySpec.cache = apiDrawingSetCache();  // lane f6
           const auto set = doc::drawingSet(m.document(), bySpec);
           if (!set) throw ApiError(set.error());
           bool found = false;
           for (const auto& sheet : set->sheets)
             for (const auto& item : sheet.items)
               if (!found && item.labelKey == key && !item.points.empty()) {
                 const double s = sheet.scale > 0 ? sheet.scale : 1.0;
                 offset = {(item.points.front().X() - item.labelAnchor.X()) / s + by[0].get<double>(),
                           (item.points.front().Y() - item.labelAnchor.Y()) / s + by[1].get<double>()};
                 found = true;
               }
           if (!found) throw ApiError("no word with that key on the drawing set (drawing_labels lists them)");
         } else {
           throw ApiError("give 'offset', 'by', 'text', 'angle', 'side', 'leader', 'order', 'auto', 'keys' or 'all'");
         }
         patch.offset = std::optional<std::pair<double, double>>(offset);
         must(doc::setLabelEdit(m, key, patch));
         return json{{"key", key}, {"offset", {offset.first, offset.second}}, {"moved", true}, {"by_hand", true}};
       }},
      {"export_drawing_set",
       "A set of drawings with sheet numbers (docs/125) as DXF or JWW files in 'folder' (which must exist): a "
       "sheet list (01), a plan per storey, the four elevations and the tables, numbered 'prefix' (default A-) "
       "01, 02, ...; each file named by its number and drawing name. 'format' dxf (default) or jww; 'scale' "
       "(default 100), 'paper' (A3, the permit set's paper, docs/378; auto: each sheet the smallest that holds it), 'project', 'author', 'date'. 'tables_with_plan' true (docs/131): the tables "
       "go beside the lowest storey's plan on its sheet instead of sheets of their own. 'combine_views' true (docs/306): the "
       "storeys' plans on one sheet and the elevations and sections on another, side by side. 'sections' (default true, docs/132): "
       "sections after the plans, one per active vertical section plane (set_section) or else A-A (cut east-west, seen "
       "from the south) and B-B (cut north-south, seen from the east) through the middle; the plans mark where they are "
       "cut, with the sections' sheet numbers. Lane submitset: 'purpose' all (default: every sheet), submit (the documents "
       "attached to the 確認申請: a 特定木造建築物's framing plans and 軸組図 left out, per 施行規則 第1条の3 第1項第1号イ(2), when "
       "set_project_outline structural_method is specification and the structure is timber; a 新3号 building's documents not to "
       "attach; numbered anew) or keep (every sheet, the list's 区分 column saying 提出 / 保存のみ) or construction (lane ceiling1, 実施図: the drawings for the work: "
       "the sheets made for the application left out, the list says which and why; a 天井伏図 per storey with the ceiling heights, "
       "finishes, 天井点検口 and what is placed on the ceilings, with their distances from the walls; a 部位の構成表 giving each "
       "build-up one symbol (R roof, W wall, FS floor structure, FF floor finish, C ceiling) the 矩計図 points with; a 屋根伏図 (ridges, hips, valleys, "
       "eaves, verges, falls and pitches, overhangs, the outer walls' lines) when the model has a roof; numbered 意匠 A-, 構造 S-, 設備 "
       "M-). With submit the words still 未入力 / "
       "要確認 are counted ('unfinished', 'unfinished_sheets'; the cover and the list say 未完), and 'stop_when_unfinished' true "
       "writes nothing then (default false: written, told). Files that are there are not replaced: "
       "refused, nothing written (a set of the same prefix in the folder is refused before the set is made). (One PDF of all the sheets: from the app's File menu.) 'format' layout (docs/185): "
       "one LayOut document '<prefix>drawings.layout' in 'folder', a page per sheet named by its number and name "
       "(needs the LayOut part of the SketchUp SDK).",
       SCHEMA({"type": "object", "properties": {"folder": {"type": "string"}, "format": {"enum": ["dxf", "jww", "layout"]},
               "scale": {"type": "number"}, "paper": {"type": "string"}, "prefix": {"type": "string"},
               "project": {"type": "string"}, "author": {"type": "string"}, "date": {"type": "string"},
               "tables_with_plan": {"type": "boolean"}, "combine_views": {"type": "boolean"}, "sections": {"type": "boolean"},
               "purpose": {"enum": ["all", "submit", "keep", "construction"]}, "stop_when_unfinished": {"type": "boolean"}},
               "required": ["folder"]}),
       [](doc::Modeler& m, const json& a) {
         doc::DrawingSetSpec spec;
         spec.scale = numberOr(a, "scale", 100.0);
         spec.paper = textOr(a, "paper", "A3");  // docs/378: the permit set on A3
         spec.prefix = textOr(a, "prefix", "A-");
         spec.title.project = textOr(a, "project", {});
         spec.title.author = textOr(a, "author", {});
         spec.title.date = textOr(a, "date", {});
         spec.tablesWithPlan = a.value("tables_with_plan", false);
         spec.combineViews = a.value("combine_views", false);
         spec.sections = a.value("sections", true);
         spec.purpose = textOr(a, "purpose", doc::drawingChoices(m.document()).drawingSetPurpose);  // lane submitset (F-20: the project's choice by default)
         if (!doc::validDrawingSetPurpose(spec.purpose)) throw ApiError("'purpose': all, submit, keep or construction");
         const std::string format = textOr(a, "format", "dxf");
         if (format != "dxf" && format != "jww" && format != "layout") throw ApiError("'format': dxf, jww or layout");
         // Lane perfdrawings: the folder looked at before the set is made (making it takes a minute or more): a set of
         // this prefix there already (a file named <prefix><number>_... of this format) is refused at once.
         const std::filesystem::path folder = std::filesystem::u8path(text(a, "folder"));
         std::error_code error;
         if (!std::filesystem::is_directory(folder, error)) throw ApiError("The folder does not exist: " + folder.u8string() + ". Make it first (on the computer the app runs on), or give one that is there");
         const std::filesystem::path layoutFile = folder / std::filesystem::u8path(spec.prefix + "drawings.layout");
         if (format == "layout" && std::filesystem::exists(layoutFile, error))
           throw ApiError("'" + layoutFile.filename().u8string() + "' is there already (nothing was written)");
         if (format != "layout")
           for (const auto& entry : std::filesystem::directory_iterator(folder, error)) {
             const std::string name = entry.path().filename().u8string();
             if (entry.path().extension().u8string() != "." + format || name.rfind(spec.prefix, 0) != 0) continue;
             std::size_t at = spec.prefix.size(), digits = 0;
             while (at + digits < name.size() && std::isdigit(static_cast<unsigned char>(name[at + digits]))) ++digits;
             if (digits > 0 && at + digits < name.size() && name[at + digits] == '_')
               throw ApiError("'" + name + "' is there already: a drawing set numbered " + spec.prefix +
                              " is in the folder (nothing was written)");
           }
         spec.cache = apiDrawingSetCache();  // lane perfdrawings: the set made once for the app
         const auto set = must(doc::drawingSet(m.document(), spec));
         // Lane submitset (模擬審査 S-1): the application set with words still 未入力・要確認 is written (its cover and list say
         // 未完) unless the person asks to stop then.
         if (a.value("stop_when_unfinished", false) && set.unfinished > 0) {
           std::string where;
           for (const auto& s : set.unfinishedSheets) where += (where.empty() ? "" : "／") + s;
           throw ApiError(doc::unfinishedKinds(set.outside > 0) + "が " + std::to_string(set.unfinished) + " か所残っているので書き出しません（何も書いていません）：" + where);
         }
         if (format == "layout") {
           const std::filesystem::path& file = layoutFile;
           if (std::filesystem::exists(file, error)) throw ApiError("'" + file.filename().u8string() + "' is there already (nothing was written)");
           std::vector<std::string> names;
           json pages = json::array();
           for (std::size_t i = 0; i < set.sheets.size(); ++i) {
             names.push_back(set.numbers[i] + " " + set.names[i]);
             pages.push_back({{"number", set.numbers[i]}, {"name", set.names[i]}, {"paper", set.sheets[i].paper}});
           }
           must(draw::writeLayout(set.sheets, names, file.u8string()));
           return json{{"path", file.u8string()}, {"pages", pages}, {"notes", set.notes}, {"unfinished", set.unfinished},
                       {"unfinished_sheets", set.unfinishedSheets}};
         }
         std::vector<std::filesystem::path> paths;
         for (std::size_t i = 0; i < set.sheets.size(); ++i) {
           std::string name = set.numbers[i] + "_" + set.names[i] + "." + format;
           for (char& c : name)
             if (std::string("\\/:*?\"<>|").find(c) != std::string::npos) c = '_';
           paths.push_back(folder / std::filesystem::u8path(name));
           if (std::filesystem::exists(paths.back(), error)) throw ApiError("'" + paths.back().filename().u8string() + "' is there already (nothing was written)");
         }
         json files = json::array();
         for (std::size_t i = 0; i < set.sheets.size(); ++i) {
           const std::string path = paths[i].u8string();
           must(format == "jww" ? draw::writeJww(set.sheets[i], path) : draw::writeDxf(set.sheets[i], path));
           files.push_back({{"number", set.numbers[i]}, {"name", set.names[i]}, {"path", path}, {"paper", set.sheets[i].paper}});
         }
         // Lane dxffix1: what a DXF / JWW cannot hold is said (written 「〓」).
         json notes = set.notes;
         std::string missing;
         for (const std::string& c : draw::charactersNotWritten(set.sheets)) missing += c;
         if (!missing.empty()) notes.push_back("DXF・JWW に字の符号が無いため「〓」と書いた字：" + missing + "（PDF には出ます）");
         return json{{"sheets", files}, {"notes", notes}, {"unfinished", set.unfinished}, {"unfinished_sheets", set.unfinishedSheets}};
       }},
      {"import_dae",
       "Import a COLLADA (.dae) file (e.g. exported from SketchUp Pro): each mesh an object, triangles joined "
       "into faces, closed meshes solids, colours from the materials, units and up axis converted (mm, Z up), "
       "components placed. One undo step; 'report' says what was found.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         geom::ColladaReport report;
         json out = idsResult(must(m.importCollada(text(a, "path"), &report)));
         out["report"] = {{"units", report.units}, {"scale_to_mm", report.scaleToMm}, {"up_axis", report.upAxis},
                          {"parts", report.parts}, {"solids", report.solids}, {"faces", report.triangles},
                          {"lines", report.lines}, {"left_out", report.degenerate}, {"textured", report.textured},
                          {"unsupported", report.unsupported}, {"summary", report.summary()}};
         return out;
       }},
      {"import_skp",
       "Import a SketchUp file (.skp, docs/181) through the SketchUp SDK on this PC (fails, saying so, without it): "
       "the model's loose faces and each group / component (placed, nested) an object, faces joined, closed ones "
       "solids, colours from the materials, in mm. Hidden items are left out. One undo step; 'report' says what "
       "was found.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         geom::SkpReport report;
         json out = idsResult(must(m.importSkp(text(a, "path"), &report)));
         out["report"] = {{"groups", report.groups}, {"instances", report.instances}, {"faces", report.faces},
                          {"lines", report.lines}, {"parts", report.parts}, {"solids", report.solids},
                          {"left_out", report.leftOut}, {"hidden", report.hidden}, {"textured", report.textured},
                          {"summary", report.summary()}, {"sdk_dll", geom::skpLibrary()}};
         return out;
       }},
      {"sync_skp",
       "Bring back a SketchUp file written by export_skp and changed in SketchUp (docs/186): groups / components "
       "carrying an object's id are compared with it. Moved or turned in SketchUp with its shape as it was: the "
       "object is moved the same way (walls stay walls, their joins follow). Shape changed: listed in 'edited', or "
       "with 'replace_edited' true the object takes the shape from SketchUp ('replaced'; it is then a plain shape). "
       "Drawn anew in SketchUp: added ('added'). Written but gone from the file: listed in 'missing', or removed "
       "with 'remove_missing' true ('removed'). One undo step.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}, "replace_edited": {"type": "boolean"},
               "remove_missing": {"type": "boolean"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         const auto s = must(m.syncSkp(text(a, "path"), a.value("replace_edited", false), a.value("remove_missing", false)));
         return json{{"moved", s.moved}, {"unchanged", s.unchanged}, {"edited", s.edited}, {"replaced", s.replaced},
                     {"added", s.added}, {"missing", s.missing}, {"removed", s.removed}, {"locked", s.locked},
                     {"summary", s.report.summary()}};
       }},
      {"export_ifc",
       "Export the building as IFC4 (.ifc) for other BIM software: storeys from the levels; walls (create_wall) "
       "with their openings as voids, and a window / door for each opening with a fitting (a fitting with its "
       "sill on the floor is a door); slabs; roofs; stairs; ceiling boards (make_ceilings) as ceilings of their rooms; canopies (make_canopy) as slabs of type CANOPY connected to their walls; columns, beams and members with their section, axis line and timber (set_structural_materials); wall, floor and window types with their layers; "
       "insulation, U values, glass and fire specs as given; bearing walls; foundations, sheathing and hardware as what they are; rooms as spaces with their areas and what is around them; "
       "the site's outline, address, north and place; fixtures, devices, pipes and cables by their places and lines; colours; "
       "grids; other solids as proxies. Lengths in mm. Element ids stay the same when exported again. Returns "
       "counts and 'notes' (what was assumed or left out). Lines, faces and notes are not exported.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         const doc::IfcSummary s = must(doc::exportIfc(m, text(a, "path")));
         return json{{"storeys", s.storeys}, {"walls", s.walls}, {"slabs", s.slabs}, {"roofs", s.roofs}, {"stairs", s.stairs}, {"columns", s.columns},
                     {"beams", s.beams}, {"members", s.members}, {"openings", s.openings}, {"windows", s.windows},
                     {"doors", s.doors}, {"spaces", s.spaces}, {"grids", s.grids}, {"proxies", s.proxies}, {"piles", s.piles},
                     {"ceilings", s.coverings}, {"canopies", s.canopies}, {"balconies", s.balconies}, {"railings", s.railings}, {"layer_sets", s.layerSets},
                     {"plates", s.plates}, {"footings", s.footings}, {"hardware", s.hardware}, {"others", s.others}, {"sections", s.sections}, {"types", s.types},
                     {"bearing_walls", s.bearingWalls}, {"boundaries", s.boundaries}, {"fixtures", s.fixtures}, {"devices", s.devices}, {"pipes", s.pipes}, {"skipped", s.skipped}, {"notes", s.notes}};
       }},
      {"export_step", "Export visible objects (or 'ids') to STEP with names and colours.",
       SCHEMA({"type": "object", "properties": {"path": {"type": "string"},
               "ids": {"type": "array", "items": {"type": "string"}}}, "required": ["path"]}),
       [](doc::Modeler& m, const json& a) {
         must(m.exportStep(text(a, "path"), a.contains("ids") ? ids(a, "ids") : std::vector<ObjectId>{}));
         return json::object();
       }},
  });
  return table;
}

#undef SCHEMA

bool isFileCommand(const std::string& name) {
  return name == "save" || name == "save_copy" || name == "open" || name == "new_document" || name == "add_image_underlay" || name == "export_ifc" || name == "export_step" || name == "export_stl" || name == "export_3dm" ||
         name == "import_step" || name == "import_brep" || name == "export_brep" || name == "import_iges" || name == "export_iges" ||
         name == "import_3dm" || name == "import_dxf" || name == "import_jww" || name == "set_material_texture" || name == "export_dae" ||
         name == "import_dae" || name == "export_skp" || name == "import_skp" || name == "sync_skp" || name == "export_drawing" || name == "export_schedule" || name == "export_drawing_set" || name == "export_gltf" ||
         name == "export_envelope_xml" ||  // docs/lanes/energy4.md
         name == "export_house_xml" ||  // docs/lanes/energy5.md
         name == "export_permit_form";  // lane mcpaudit1 (the app's command)
}

CommandApi::Effect builtinEffect(const std::string& name) {
  using E = CommandApi::Effect;
  if (name == "list_objects" || name == "get_object" || name == "list_tags" || name == "describe" || name == "measure" ||
      name == "preview" || name == "query_objects" || name == "aggregate" || name == "get_changes" ||
      name == "list_openings" || name == "list_materials" || name == "material_at" ||
      name == "placement_parameters" || name == "list_sections" || name == "get_construction_guide" ||
      name == "get_sun" || name == "get_site_ground_status" || name == "room_opening_inputs" || name == "smoke_windowless_rooms" || name == "permit_checks" || name == "permit_intake_review" || name == "ground_level_table" || name == "structural_material_table" || name == "foundation_ground_table" || name == "column_table" || name == "height_study" || name == "interior_area_table" || name == "structural_spec_table" || name == "specification_table" || name == "sheet_note_tables" || name == "joint_hardware_table" || name == "used_hardware_table" || name == "interior_material_table" || name == "check_drawing_set" || name == "project_outline" || name == "daylight_factor_estimates" ||
      name == "overhang_checks" ||  // docs/lanes/energy2.md
      name == "detail_drawings" ||  // docs/lanes/kanabakari.md
      name == "work_grid" ||  // docs/lanes/ux4.md
      name == "text_heights" ||  // lane hdraw
      name == "drawing_choices" ||  // lane layout
      name == "intake_sheets" ||  // A5-3 (docs/lanes/intake.md)
      name == "fire_compartment_review" || name == "fire_spread_review" || name == "site_height_conditions" || name == "yokohama_height_district_at" || name == "compare_yokohama_height_district" ||
      name == "height_district_at" || name == "compare_height_district" ||  // docs/lanes/smallfix3.md
      name == "neighbor_height_at" || name == "north_height_at" || name == "compare_north_height" || name == "compare_neighbor_height" || name == "road_height_datum" || name == "road_height_table_values" || name == "measure_road_building_setback" || name == "compare_road_height_plane" || name == "check_frame" || name == "take_off" || name == "check_wall_quantity" || name == "list_wall_bays" || name == "check_foundation" || name == "check_foundation_supports" || name == "foundation_piles" || name == "check_structure" || name == "overlay" || name == "structure_assist") {
    return E::Read;
  }
  // docs/lanes/mcp-thick.md: reads that were left out above (so the AI's client asked before each), and the new
  // read-backs.
  static const std::set<std::string> reads = {
      "permit_changes" /* lane change1 */, "compare_combined_height", "permit_form_transfer" /* lane mcpaudit2 */, "roof_types", "roof_info", "sloped_beams" /* lane nobori1 */, "sloped_ceiling" /* lane nobori4 */, "stair_info", "room_at", "ventilation_calc", "list_types", "balcony_info",
      "list_fitting_types", "layer_quantities", "opening_schedule", "room_schedule", "list_equipment", "fire_envelope",
      "area_table", "list_rooms", "column_n_values", "get_levels", "member_info", "drawing_labels",
      "site_info", "site_passage", "fire_spread_conditions", "list_devices", "get_section",
      "bearing_walls",  // lane bearingwall (M-5)
      "propose_structure_fixes",  // lane fix1
      "site_fit_fixes",  // lane sitefix1b
      "frame_from_walls",  // lane wallframe (M-6)
      "wall_setback",  // lane sitedraw
      "site_region",  // docs/lanes/region-layers.md
      "site_ordinance",  // docs/lanes/region2.md
      "district_plan",  // lane district
      "sash_catalog", "opening_sashes",  // docs/lanes/sash.md
      "fixture_catalog", "list_fixtures",  // docs/lanes/fixtures.md
      "furnishing_catalog", "list_furnishings",  // lane furniture1
      "detail_inputs",  // lane partdetail2
      "room_device_proposal",  // lane light1
      "house_device_proposal",  // lane refcompare4
      "list_circuits", "circuit_proposal",  // lane refcompare5
      "plumbing_info", "mep_review", "list_pipe_runs", "propose_pipe_routes",  // lane mep1
      "envelope_inputs",  // docs/lanes/energy1.md
      "floor_post_products",  // docs/lanes/permit-gaps.md
      "load_inputs", "floor_post_loads",  // docs/lanes/loads.md
      "wind_load",  // docs/lanes/wind1.md
      "home_fire_alarms",  // docs/lanes/smallfix4.md
      "beam_timber", "check_upper_column_beams", "check_beams",  // docs/lanes/beamcheck.md, beams2.md
      "seismic_load",  // docs/lanes/seismic1.md
      "member_checks",  // docs/lanes/member1.md
      "sws_study",  // docs/lanes/ground1.md
      "ground_stress",  // docs/lanes/ground2.md
      "frame_joints",  // lane frame238 (B)
      "wall_sill_fits",  // docs/lanes/sillwall.md
      "earth_floors",  // docs/lanes/doma.md
      "lowered_floors",  // docs/lanes/refbuild3.md
      "porches",  // docs/lanes/porch.md
      "roof_parts",  // docs/lanes/roofparts1.md
      "roof_members",  // docs/lanes/roofmat1.md
      "bay_windows",  // docs/lanes/baywindow.md
      "attic_storages",  // docs/lanes/rebarloft.md
      "sheet_scales",  // lane hfinish
      "road_zones", "shadow_regulation",  // docs/lanes/height2.md
      "envelope_performance",  // docs/lanes/energy2b.md
      "energy_document_review",  // docs/lanes/energy3.md
      "energy_web_info",  // docs/lanes/energy4.md
      "energy_house_info",  // docs/lanes/energy5.md
      "energy_house_candidates", "energy_house_history",  // docs/lanes/energy6.md
      "spec_inputs",  // docs/lanes/interior1.md
      "finish_materials", "beam_holes",  // lane finishspec1
      "check_interference", "saved_selections"};  // lane smalltools
  if (reads.count(name)) return E::Read;
  if (isFileCommand(name)) return E::ExternalIo;
  if (name == "copy_to_clipboard") return E::ViewWrite;  // lane mcpaudit1: the model stays as it is
  return E::ModelWrite;
}

// docs/lanes/mcp-thick.md: for every command that writes the model, the command that reads back what it wrote
// (shown in describe as 'read_back' and in the MCP tool's description). A writing command missing here fails
// tests/test_mcp_thick.cpp. "set_drawing_pen" reads itself (given none of its keys, it says what the pen is).
const std::map<std::string, std::string>& readBacks() {
  static const std::map<std::string, std::string> table = {
      {"add_roof_part", "roof_parts"}, {"change_roof_part", "roof_parts"}, {"remove_roof_part", "roof_parts"},  // docs/lanes/roofparts1.md
      {"set_roof_members", "roof_members"},  // docs/lanes/roofmat1.md
      // shapes, edits of shapes and their placement: the object as it is now
      {"create_rectangle", "get_object"}, {"create_circle", "get_object"}, {"create_regular_polygon", "get_object"},
      {"create_arc", "get_object"}, {"create_dimension", "get_object"}, {"create_guide", "get_object"},
      {"create_text", "get_object"}, {"set_text", "get_object"}, {"create_polygon", "get_object"},
      {"create_curve", "get_object"}, {"create_box", "get_object"}, {"extrude", "get_object"},
      {"push_pull", "get_object"}, {"face_from_loop", "get_object"}, {"create_line", "get_object"},
      {"split_face", "get_object"}, {"delete_faces", "get_object"}, {"fill_holes", "get_object"},
      {"reverse_faces", "get_object"}, {"set_locked", "get_object"}, {"erase_edge", "get_object"},
      {"move_vertices", "get_object"}, {"set_edges_hidden", "get_object"}, {"show_hidden_edges", "get_object"},
      {"erase_line", "get_object"}, {"set_parameter", "get_object"}, {"offset", "get_object"}, {"move", "get_object"},
      {"rotate", "get_object"}, {"scale", "get_object"}, {"copy_array", "list_objects"}, {"boolean", "get_object"},
      {"revolve", "get_object"}, {"loft", "get_object"}, {"follow_me", "get_object"}, {"sweep", "get_object"},
      {"sweep2", "get_object"}, {"edge_surface", "get_object"}, {"patch", "get_object"},
      {"fillet_edges", "get_object"}, {"chamfer_edges", "get_object"}, {"fillet_corners", "get_object"},
      {"fillet_lines", "get_object"}, {"add_edge_points", "get_object"}, {"trim", "get_object"},
      {"extend", "get_object"} /* lane trimedit */, {"mirror", "get_object"}, {"distribute", "list_objects"},
      {"array_grid", "list_objects"} /* lane mirror */, {"stretch", "get_object"} /* lane stretch */, {"intersect_faces", "get_object"},
      {"soften_edges", "get_object"}, {"unsoften_edges", "get_object"} /* lane intersect */, {"shell", "get_object"}, {"group", "list_objects"}, {"ungroup", "list_objects"},
      {"explode", "list_objects"}, {"rename_definition", "placement_parameters"}, {"paste", "list_objects"},  // lane mcpaudit1
      {"set_visible", "get_object"}, {"set_curve_points", "get_object"}, {"change_section", "get_section"},
      {"remove_section", "get_section"}, {"set_section_display", "get_section"}, {"change_scene", "list_scenes"}, {"add_preset_material", "preset_materials"},
      {"make_component", "get_object"}, {"set_definition_parameter", "placement_parameters"},
      {"set_placement_parameter", "placement_parameters"}, {"clear_placement_parameters", "placement_parameters"},
      {"make_unique", "get_object"}, {"mirror_placement", "get_object"}, {"set_component_axes", "get_object"},
      {"rename", "get_object"}, {"set_tag", "get_object"}, {"set_tag_visible", "list_tags"}, {"delete", "list_objects"},
      {"hide", "get_object"}, {"unhide_all", "list_objects"}, {"clear_guides", "list_objects"},
      {"set_attribute", "get_object"}, {"set_follow", "get_object"}, {"align", "get_object"},
      {"assign_levels", "get_object"}, {"attach_to_levels", "get_object"}, {"place_on_grid", "get_object"},
      {"pin_to_grid", "get_object"}, {"unpin_from_grid", "get_object"}, {"copy_storey", "list_objects"},
      {"create_grid", "get_object"}, {"set_grid", "get_object"}, {"set_section", "get_section"}, {"set_section_drawing", "get_section"},
      {"go_to_scene", "list_scenes"}, {"undo", "get_changes"}, {"redo", "get_changes"},
      // materials
      {"paint", "get_object"}, {"create_material", "list_materials"}, {"update_material", "list_materials"},
      {"duplicate_material", "list_materials"}, {"delete_material", "list_materials"}, {"assign_material", "get_object"},
      {"paint_faces", "material_at"}, {"clear_face_materials", "material_at"},
      // building elements
      {"create_wall", "get_object"}, {"set_wall_type", "get_object"}, {"mitre_wall_corners", "get_object"},
      {"fit_walls_to_roof", "get_object"}, {"release_walls_from_roof", "get_object"},
      {"fit_walls_to_sill", "wall_sill_fits"}, {"release_walls_from_sill", "wall_sill_fits"},  // docs/lanes/sillwall.md
      {"set_detail_inputs", "detail_inputs"},  // docs/lanes/partdetail2.md
      {"make_earth_floor", "earth_floors"}, {"remove_earth_floor", "earth_floors"}, {"set_earth_floor_finish", "earth_floors"},  // docs/lanes/doma.md, housefix2
      {"lower_floor", "lowered_floors"}, {"restore_floor", "lowered_floors"},  // docs/lanes/refbuild3.md
      {"make_porch", "porches"}, {"change_porch", "porches"}, {"make_slope", "porches"},  // docs/lanes/porch.md, porch2
      {"make_bay_window", "bay_windows"}, {"change_bay_window", "bay_windows"},  // docs/lanes/baywindow.md
      {"set_insulation", "get_object"},
      {"create_slab", "get_object"}, {"set_type_name", "list_types"}, {"change_type", "list_types"},
      {"define_type", "list_types"}, {"remove_type", "list_types"},
      {"create_roof", "roof_info"}, {"change_roof", "roof_info"}, {"set_roof_type", "roof_info"}, {"set_roof_rafter_layer", "roof_info"}, {"set_roof_tiles", "roof_info"},
      {"cut_roof_by_upper_storey", "roof_info"}, {"join_roofs", "roof_info"}, {"flash_roof", "roof_info"},
      {"create_stair", "stair_info"}, {"change_stair", "stair_info"}, {"open_floor_for_stair", "stair_info"},
      {"close_floor_for_stair", "stair_info"}, {"create_balcony", "balcony_info"}, {"change_balcony", "balcony_info"},
      {"make_canopy", "get_object"}, {"change_canopy", "get_object"}, {"make_ceilings", "list_objects"},
      {"create_member", "member_info"}, {"change_member", "member_info"}, {"place_members_on_grid", "list_objects"},
      {"generate_frame", "check_frame"}, {"set_frame_member_sections", "check_frame"}, {"generate_foundation", "check_foundation"}, {"set_foundation_piles", "foundation_piles"},  // docs/lanes/pile1.md
      {"place_device", "list_devices"}, {"change_device", "list_devices"},
      {"place_device_row", "list_devices"}, {"apply_room_devices", "list_devices"}, {"set_light_switches", "list_devices"},  // lane light1
      {"confirm_devices", "list_devices"},  // lane refcompare4
      {"set_circuits", "list_circuits"}, {"apply_circuit_proposal", "list_circuits"}, {"confirm_circuits", "list_circuits"},  // lane refcompare5
      {"place_fixture", "list_fixtures"}, {"change_fixture", "list_fixtures"},  // docs/lanes/fixtures.md
      {"place_furnishing", "list_furnishings"}, {"change_furnishing", "list_furnishings"},  // lane furniture1
      {"set_pipe_materials", "plumbing_info"}, {"set_plumbing_spec", "plumbing_info"},  // lane mep1
      {"set_electrical_service", "plumbing_info"}, {"set_fixture_plumbing", "plumbing_info"},
      {"set_pipe_run", "list_pipe_runs"}, {"apply_pipe_routes", "list_pipe_runs"}, {"set_drain_basis", "list_pipe_runs"},  // 段 2
      // openings
      {"place_openings", "list_openings"}, {"set_opening_size", "list_openings"}, {"set_opening_top", "list_openings"}, {"copy_opening", "list_openings"},
      {"move_opening", "list_openings"}, {"delete_openings", "list_openings"}, {"point_opening_fitting", "list_openings"},
      {"set_opening_fittings", "list_openings"}, {"change_opening_type", "list_openings"},
      {"define_fitting_type", "list_fitting_types"}, {"remove_fitting_type", "list_fitting_types"},
      {"set_opening_mark", "list_openings"}, {"set_joinery_spec", "opening_schedule"}, {"set_opening_daylight", "list_openings"}, {"fix_opening_marks", "opening_schedule"},  // lane persona3a
      {"set_opening_veranda", "list_openings"}, {"set_opening_no_fitting", "list_openings"},
      {"set_opening_performance", "list_openings"},
      {"set_opening_smoke", "smoke_windowless_rooms"}, {"set_room_smoke", "smoke_windowless_rooms"},  // lane smoke2
      {"set_opening_fire_equipment", "list_openings"}, {"apply_daylight_factors", "list_openings"},
      // rooms
      {"create_room", "list_rooms"}, {"divide_room", "list_rooms"}, {"layout_storey", "list_rooms"}, {"set_room_finish", "room_schedule"}, {"set_room_daylight", "room_opening_inputs"},
      {"set_room_ventilation", "room_opening_inputs"}, {"set_ventilation_calc", "ventilation_calc"},
      {"set_envelope_inputs", "envelope_inputs"},  // docs/lanes/energy1.md
      {"send_envelope_xml", "energy_web_info"},  // docs/lanes/energy4.md (the app's command: keeps the result)
      {"take_energy_house_candidates", "energy_house_info"}, {"restore_energy_house", "energy_house_info"},  // docs/lanes/energy6.md
      {"set_energy_house", "energy_house_info"}, {"send_house_xml", "energy_house_info"},  // docs/lanes/energy5.md
      // site
      {"set_site_boundary", "site_info"}, {"set_site_road", "site_info"}, {"set_site_north", "site_info"},
      {"set_site_zone", "site_info"}, {"set_site_ground", "site_info"}, {"set_ground_zones", "site_info"},
      {"set_site_drainage", "site_info"}, {"set_site_fences", "site_info"}, {"set_exterior_works", "site_info"}, {"set_site_passage", "site_passage"}, {"set_site_markers", "site_info"}, {"set_energy_route", "site_info"}, {"set_vicinity_map", "site_info"},
      {"set_fire_spread_conditions", "fire_spread_conditions"}, {"set_site_height_conditions", "site_height_conditions"},
      {"set_height_study", "height_study"}, {"set_sun", "get_sun"}, {"set_levels", "get_levels"},
      {"set_shadow_conditions", "shadow_regulation"},  // docs/lanes/height2.md
      {"set_level_basement", "get_levels"},
      {"set_work_grid", "work_grid"},  // C9-1 (docs/lanes/ux4.md), joined at the merge (docs/414)
      // project's inputs for the permit documents
      {"other_laws", "other_laws"},  // lane otherlaw1: reads itself (given no set, it only reads)
      {"set_project_outline", "project_outline"}, {"set_site_region", "site_region"}, {"confirm_permit_stage", "permit_checks"},
      {"freeze_permit_set", "permit_changes"}, {"unfreeze_permit_set", "permit_changes"},  // lane change1
      {"set_equipment", "list_equipment"}, {"set_structural_materials", "structural_material_table"},
      {"set_foundation_ground", "foundation_ground_table"}, {"set_structural_specs", "structural_spec_table"},
      {"set_joint_products", "used_hardware_table"}, {"set_interior_materials", "interior_material_table"},
      {"set_floor_post_products", "floor_post_products"}, {"set_floor_post_product", "floor_post_products"},
      {"set_frame_joints", "frame_joints"},  // lane frame238 (B)
      {"add_bearing_wall", "bearing_walls"}, {"remove_bearing_wall", "bearing_walls"}, {"fit_bearing_walls", "check_wall_quantity"}, {"add_frame_column", "check_frame"}, {"set_column_joints", "column_n_values"}, {"add_bearing_walls", "bearing_walls"}, {"layout_bearing_walls", "bearing_walls"}, {"fit_devices", "list_devices"}, {"apply_site_fit_fix", "site_fit_fixes"}, {"apply_structure_fixes", "check_structure"},  // lane bearingwall (M-5)
      {"set_load_inputs", "load_inputs"},  // docs/lanes/loads.md
      {"set_wind_load", "wind_load"},  // docs/lanes/wind1.md
      {"set_ground_stress", "ground_stress"},  // docs/lanes/ground2.md
      {"set_home_fire_alarm_exemption", "home_fire_alarms"},  // docs/lanes/smallfix4.md
      {"set_beam_timber", "beam_timber"},  // docs/lanes/beamcheck.md
      {"set_seismic_inputs", "seismic_load"},  // docs/lanes/seismic1.md
      {"set_member_check", "member_checks"},  // docs/lanes/member1.md
      {"set_attic_storages", "attic_storages"},  // docs/lanes/rebarloft.md
      {"set_sheet_scales", "sheet_scales"},  // lane hfinish
      {"set_fire_envelope", "fire_envelope"}, {"set_fire_compartment_boundary", "fire_compartment_review"},
      {"set_fire_compartment_equipment", "fire_compartment_review"}, {"set_wall_calculation", "check_wall_quantity"},
      {"set_construction_overrides", "get_construction_guide"},
      {"set_site_ordinance", "site_ordinance"},  // docs/lanes/region2.md
      {"set_district_plan", "district_plan"}, {"set_building_agreement", "district_plan"},  // lane district
      {"set_opening_sash", "opening_sashes"},  // docs/lanes/sash.md
      // drawings
      {"set_drawing_pen", "set_drawing_pen"}, {"set_text_heights", "text_heights"}, {"set_drawing_choices", "drawing_choices"}, {"set_detail_drawings", "detail_drawings"}, {"set_spec_inputs", "spec_inputs"}, {"set_finish_materials", "finish_materials"}, {"set_beam_holes", "beam_holes"},
      {"set_label_position", "drawing_labels"},
      {"save_selection", "saved_selections"}, {"remove_saved_selection", "saved_selections"},  // lane smalltools
  };
  return table;
}

std::string readBackOf(const std::string& name) {
  const auto it = readBacks().find(name);
  return it == readBacks().end() ? std::string() : it->second;
}

struct Context {
  doc::Modeler& modeler;
  const CommandApi::Options& options;
  const std::vector<CommandApi::Extension>& extensions;
  const CommandApi& api;
};

json run(const Context& c, const json& request, int depth);

// The number at the start of `text` (digits); one longer than any list is when it has too many of them (lane fuzz2).
std::size_t referenceNumber(const std::string& text) {
  const std::size_t digits = std::min(text.find_first_not_of("0123456789"), text.size());
  return digits > 9 ? 999999999u : std::stoul(text.substr(0, digits));
}

// Inside a batch, a string "$2.id" (or "$2.ids.0", "$2" ...) is replaced by that field of
// step 2's result, so later steps can use objects created earlier in the same batch.
json resolveRefs(const json& v, const json& results) {
  if (v.is_string()) {
    const std::string s = v.get<std::string>();
    if (s.size() < 2 || s[0] != '$' || !std::isdigit(static_cast<unsigned char>(s[1]))) return v;
    std::size_t pos = std::min(s.find_first_not_of("0123456789", 1), s.size());
    const std::size_t step = referenceNumber(s.substr(1));
    if (step < 1 || step > results.size()) throw ApiError("reference '" + s + "' points to a later step");
    if (!results[step - 1].contains("result"))  // atomic: false
      throw ApiError("reference '" + s + "': step " + std::to_string(step) + " was refused and has no result");
    const json* cur = &results[step - 1].at("result");
    while (pos < s.size()) {
      if (s[pos] != '.') throw ApiError("bad reference '" + s + "'");
      const std::size_t next = s.find('.', pos + 1);
      const std::string key = s.substr(pos + 1, next == std::string::npos ? std::string::npos : next - pos - 1);
      if (cur->is_array() && !key.empty() && std::isdigit(static_cast<unsigned char>(key[0]))) {
        const std::size_t i = referenceNumber(key);
        if (i >= cur->size()) throw ApiError("reference '" + s + "' is out of range");
        cur = &(*cur)[i];
      } else if (cur->is_object() && cur->contains(key)) {
        cur = &cur->at(key);
      } else {
        throw ApiError("reference '" + s + "' does not exist");
      }
      pos = next == std::string::npos ? s.size() : next;
    }
    return *cur;
  }
  if (v.is_array() || v.is_object()) {
    json out = v;
    for (auto it = out.begin(); it != out.end(); ++it) *it = resolveRefs(*it, results);
    return out;
  }
  return v;
}

json changesJson(const doc::ChangeSummary& s) {
  json modified = json::array();
  for (const auto& m : s.modified) modified.push_back({{"id", m.id}, {"aspects", doc::aspectNames(m.aspects)}});
  return json{{"added", s.added},
              {"removed", s.removed},
              {"modified", modified},
              {"definitions", s.definitions},
              {"materials", s.materials},
              {"settings", s.settings}};
}

json runBatch(const Context& c, const json& args, int depth) {
  doc::Modeler& m = c.modeler;
  // Applying a previewed proposal: refuse if the model changed meanwhile.
  if (args.contains("expected_revision") &&
      args.at("expected_revision").get<long long>() != m.history().revision()) {
    throw ApiError("the model changed since the proposal was previewed; preview it again");
  }
  const json& list = arg(args, "commands");
  if (!list.is_array()) throw ApiError("'commands' must be an array");
  const bool atomic = args.value("atomic", true);
  // All-or-nothing only holds for the model: a file written by an earlier
  // step stays written when a later one fails. Files are read / written
  // outside atomic batches, on a committed model (review P0-02).
  if (atomic) {
    for (std::size_t i = 0; i < list.size(); ++i) {
      if (c.api.effectOf(list[i].dump()) == CommandApi::Effect::ExternalIo) {
        throw ApiError("step " + std::to_string(i + 1) + " ('" + list[i].value("command", std::string()) +
                       "') reads or writes files, which an atomic batch could not undo; run it on its own "
                       "after the batch (or use atomic: false)");
      }
    }
  }
  const int outer = m.history().groupDepth();
  m.history().beginGroup(args.value("name", std::string("AI batch")));
  json results = json::array();
  for (std::size_t i = 0; i < list.size(); ++i) {
    const bool grouped = m.history().inGroup();  // (a step that opens a file ends the batch's own step)
    if (grouped) m.history().beginGroup("AI batch");  // lane codereview4: the step's own, so that a refused one leaves nothing behind
    json r;
    try {
      r = run(c, resolveRefs(list[i], results), depth + 1);
    } catch (const ApiError& e) {
      r = json{{"ok", false}, {"error", e.what()}};
    }
    // Lane codereview3: a group the step left open (an exception past its own clean-up) is taken back alone, not left for
    // this batch's own end to close in its place.
    if (m.history().groupDepth() > outer + 2 || (m.history().groupDepth() > outer + 1 && !(grouped && r.value("ok", false)))) {
      m.history().abortTo(outer + 1);
      if (r.value("ok", false)) r = json{{"ok", false}, {"error", "internal error: an edit was left open (reverted)"}};
    } else if (m.history().groupDepth() == outer + 2) {
      m.history().endGroup();
    }
    if (!r.value("ok", false) && atomic) {
      m.history().abortTo(outer);
      throw ApiError("step " + std::to_string(i + 1) + " failed: " + r.value("error", std::string()) +
                     " (all steps reverted)");
    }
    // Lane codereview2: the batch's own group gone with a refused step (a file that did not open): the steps before are not there.
    if (!r.value("ok", false) && grouped && !m.history().inGroup())
      throw ApiError("step " + std::to_string(i + 1) + " failed: " + r.value("error", std::string()) +
                     " (this edit takes the model back to before the batch when it is refused: all steps reverted, the later ones not run; run it on its own)");
    results.push_back(std::move(r));
  }
  const long long before = m.history().revision();
  m.history().endGroup();
  // What this batch committed, from its own undo step (empty if nothing).
  doc::ChangeSummary changes;
  if (m.history().revision() != before && m.history().lastCommand()) {
    changes = doc::summarize(*m.history().lastCommand());
  }
  if (args.value("brief", false)) {
    // base500 (docs/lanes/compare3.md): a house made in one batch answered 400 KB. The steps read each other whole, above.
    for (std::size_t i = 0; i < results.size(); ++i)
      if (results[i].contains("result")) results[i]["result"] = help::briefStep(list[i].value("command", std::string()), std::move(results[i]["result"]));
    json counts = changesJson(changes);
    for (auto& [key, value] : counts.items())
      if (value.is_array() || value.is_object()) value = value.size();
    return json{{"results", results}, {"changes", counts}, {"left_out", {"the ids of what changed (counts are kept): get_changes gives them"}}};
  }
  return json{{"results", results}, {"changes", changesJson(changes)}};
}

// "$id" / "$index" in a step become the current target's id / position.
json substituteTarget(const json& v, const std::string& id, std::size_t index) {
  if (v.is_string()) {
    if (v == "$id") return id;
    if (v == "$index") return index;
    return v;
  }
  if (v.is_array() || v.is_object()) {
    json out = v;
    for (auto it = out.begin(); it != out.end(); ++it) *it = substituteTarget(*it, id, index);
    return out;
  }
  return v;
}

doc::ChangeSummary committedChanges(doc::Modeler& m, long long before) {
  if (m.history().revision() == before || !m.history().lastCommand()) return {};
  return doc::summarize(*m.history().lastCommand());
}

// The set-based edit (performance step 5 / review §8): find the targets
// with the query_objects filter, check how many were meant, run the steps
// for each, all as one undo step that is reverted entirely on any failure.
json runEditEach(const Context& c, const json& args, int depth) {
  doc::Modeler& m = c.modeler;
  const ObjectFilter filter(ObjectFilter::known(arg(args, "where"), {}));
  const json& steps = arg(args, "commands");
  if (!steps.is_array() || steps.empty()) throw ApiError("'commands' must be a non-empty array");
  // Lane codereview4: as an atomic batch: a file opened (or a new document) could not be taken back, and the answer said nothing changed.
  for (std::size_t k = 0; k < steps.size(); ++k)
    if (c.api.effectOf(steps[k].dump()) == CommandApi::Effect::ExternalIo)
      throw ApiError("step " + std::to_string(k + 1) + " reads or writes files (or starts a new document), which edit_each could not undo; run it on its own");
  std::vector<ObjectId> targets;
  for (const doc::Object& o : m.document().objects()) {
    if (filter.matches(m.document(), o)) targets.push_back(o.id);
  }
  // Nested objects are reached through their group: only the topmost.
  const std::set<ObjectId> matched(targets.begin(), targets.end());
  std::vector<ObjectId> topmost;
  for (const ObjectId& id : targets) {
    bool nested = false;
    const doc::Object* o = m.document().find(id);
    for (int guard = 0; o && !o->parent.empty() && guard < 1000; ++guard) {
      if (matched.count(o->parent)) {
        nested = true;
        break;
      }
      o = m.document().find(o->parent);
    }
    if (!nested) topmost.push_back(id);
  }
  if (topmost.empty()) throw ApiError("no object matches 'where' (check it with query_objects)");
  if (args.contains("expect_count")) {
    const json& expected = args.at("expect_count");
    if (!expected.is_number_integer()) throw ApiError("'expect_count' must be an integer");
    if (expected.get<std::size_t>() != topmost.size()) {
      throw ApiError("'where' matches " + std::to_string(topmost.size()) + " objects, expected " +
                     std::to_string(expected.get<long long>()) + "; nothing was changed");
    }
  }
  if (topmost.size() > 10000) throw ApiError("more than 10000 targets: narrow 'where'");
  const long long before = m.history().revision();
  const int outer = m.history().groupDepth();
  m.history().beginGroup(args.value("name", std::string("Edit each")));
  for (std::size_t i = 0; i < topmost.size(); ++i) {
    for (std::size_t k = 0; k < steps.size(); ++k) {
      const json r = run(c, substituteTarget(steps[k], topmost[i], i), depth + 1);
      if (!r.value("ok", false)) {
        m.history().abortTo(outer);
        const doc::Object* o = m.document().find(topmost[i]);
        throw ApiError("step " + std::to_string(k + 1) + " failed on '" + (o ? o->name : topmost[i]) +
                       "': " + r.value("error", std::string()) + " (nothing was changed)");
      }
    }
  }
  m.history().endGroup();
  return json{{"targets", topmost}, {"changes", changesJson(committedChanges(m, before))}};
}

// Column grids: copies of 'source' at the crossings of named grid lines,
// its reference point (bottom centre of its bounds) on each crossing.
json runPlaceOnGrid(doc::Modeler& m, const json& args) {
  // Copy what is needed: copying below adds objects, which can move the
  // document's storage under a reference.
  const ObjectId sourceId = object(m, text(args, "source")).id;
  const doc::Document& d = m.document();
  const GridLookup grid(d);
  auto pick = [&](const char* key, char prefix) {
    if (!args.contains(key) || args.at(key) == "all") return grid.named(prefix);
    std::vector<std::string> names;
    for (const std::string& n : ObjectFilter::strings(args, key)) names.push_back(n);
    return names;
  };
  const std::set<std::string> skip = ObjectFilter::strings(args, "skip");
  const json b = worldBounds(d, object(m, sourceId));
  if (b.is_null()) throw ApiError("the source has no geometry");
  const gp_Pnt lo(xyz(b["min"], "min")), hi(xyz(b["max"], "max"));
  const gp_Pnt reference(0.5 * (lo.X() + hi.X()), 0.5 * (lo.Y() + hi.Y()), lo.Z());

  std::vector<std::pair<std::string, gp_Pnt>> spots;
  for (const std::string& xn : pick("x", 'X')) {
    for (const std::string& yn : pick("y", 'Y')) {
      if (skip.count(xn + "/" + yn)) continue;
      const gp_Pnt p = grid.crossing(xn, yn);
      spots.emplace_back(xn + "/" + yn, gp_Pnt(p.X(), p.Y(), reference.Z()));
    }
  }
  if (spots.empty()) throw ApiError("no crossings left to place at");
  json placed = json::object();
  m.history().beginGroup("Place on grid");
  for (const auto& [where, p] : spots) {
    gp_Trsf delta;
    delta.SetTranslation(reference, p);
    // The source standing on a crossing already is the one there (a copy
    // onto it would be the same object twice, which copy does not make).
    if (reference.Distance(p) < tolerance::kLinear) {
      placed[where] = sourceId;
      continue;
    }
    auto copy = m.copy({sourceId}, delta);
    if (!copy) {
      m.history().abortGroup();
      throw ApiError("could not place at " + where + ": " + copy.error());
    }
    // Nothing new when the same thing stands there already: that one.
    placed[where] = copy->empty() ? json(nullptr) : json(copy->front());
  }
  m.history().endGroup();
  return json{{"placed", placed}, {"count", spots.size()}};
}

// Runs a batch on a scratch copy of the model and reports what it would
// change; the real model is untouched (spec 07 §9.2).
json runPreview(const Context& c, const json& args) {
  // A preview only tries: no file is read or written, whatever the options.
  const json& steps = arg(args, "commands");
  if (steps.is_array()) {
    for (std::size_t i = 0; i < steps.size(); ++i) {
      if (c.api.effectOf(steps[i].dump()) == CommandApi::Effect::ExternalIo) {
        throw ApiError("step " + std::to_string(i + 1) + " ('" + steps[i].value("command", std::string()) +
                       "') reads or writes files; previews never touch files");
      }
    }
  }
  doc::Modeler scratch;
  scratch.copyFrom(c.modeler);
  CommandApi::Options trial = c.options;
  trial.allowFileCommands = false;
  trial.allowSaveCopy = false;
  CommandApi api(scratch, trial);
  json batch = {{"command", "batch"}, {"args", {{"commands", arg(args, "commands")}}}};
  const json outcome = json::parse(api.execute(batch.dump()));
  // The change set recorded by the trial run is the one the commit records.
  const json changes = outcome.value("ok", false) ? outcome["result"]["changes"]
                                                  : changesJson(doc::ChangeSummary{});
  json added = json::array(), removed = json::array(), changed = json::array();
  for (const json& id : changes["added"]) added.push_back(describeObject(scratch, *scratch.document().find(id), false));
  for (const json& m : changes["modified"]) {
    changed.push_back(describeObject(scratch, *scratch.document().find(m["id"].get<std::string>()), false));
  }
  for (const json& id : changes["removed"]) removed.push_back(id);
  json result = {{"would_succeed", outcome.value("ok", false)},
                 {"added", added},
                 {"changed", changed},
                 {"removed", removed},
                 {"changes", changes},
                 {"revision", c.modeler.history().revision()}};
  if (!outcome.value("ok", false)) result["error"] = outcome.value("error", std::string());
  return result;
}

// Lane mcpwalk1: what is said beside an answer (an argument the command does not know, a long answer that has a short form),
// gathered by the commands of one request; the answer's own shape stays as it is.
thread_local std::vector<std::string>* gathering = nullptr;
struct NotesScope {
  std::vector<std::string> notes;
  std::vector<std::string>* before;
  NotesScope() : before(gathering) { gathering = &notes; }
  ~NotesScope() { gathering = before; }
};
void sayBeside(const std::string& note) {
  if (gathering && std::find(gathering->begin(), gathering->end(), note) == gathering->end()) gathering->push_back(note);
}

// The arguments of a built-in command. A command that makes a thing again takes every value of the one that makes it: listed
// with its own, each also null (null puts some of them back to the default).
json argumentsOf(const CommandDef& def) {
  json schema = json::parse(def.schema);
  static const std::map<std::string, std::string> again = {{"change_porch", "make_porch"}, {"change_bay_window", "make_bay_window"}};
  const auto it = again.find(def.name);
  if (it == again.end()) return schema;
  for (const CommandDef& maker : commands()) {
    if (it->second != maker.name) continue;
    const json made = json::parse(maker.schema);
    for (const auto& [key, property] : made.at("properties").items()) {
      if (schema["properties"].contains(key)) continue;
      json one = property;
      if (one.contains("type") && one["type"].is_string()) one["type"] = json::array({one["type"], "null"});
      if (one.contains("enum")) one["enum"].push_back(nullptr);
      schema["properties"][key] = std::move(one);
    }
  }
  return schema;
}

// The answer was the short form already (permit_checks {} without 'brief' too): no note that there is one.
thread_local bool saidShort = false;

// One command with what CommandHelp does around it: 'brief' is the command's own only where it says so.
json runKnown(const std::string& name, const char* description, const json& schema, json args,
              const std::function<bool(const std::string&)>& known, const std::function<json(const json&)>& body) {
  // no arguments: every stage, short (the old answer was a refusal)
  if (name == "permit_checks" && !args.contains("stage") && !args.contains("stages")) {
    args["stages"] = json::array({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12});
    if (!args.contains("brief")) args["brief"] = true;
  }
  const bool isShort = help::hasBrief(name) && args.contains("brief");
  const bool wantsShort = isShort && args.at("brief") == true;
  if (isShort) args.erase("brief");
  for (const std::string& key : help::unknownArguments(args, schema, description))
    sayBeside("知らない引数：'" + key + "'（" + name + " の説明に無い名前です。使われていないかもしれません）。 " +
              (key.find('.') != std::string::npos ? "find_commands {names: [\"" + name + "\"]} lists the keys it takes there."
                                                  : help::argumentLine(name, schema)));
  // Lane mcpaudit2 (CommandHints.h): a value of another kind than the command takes, or an id the model does not have, was
  // passed over by some commands and the answer said ok. The answer stays; it is said beside it.
  const std::vector<std::string> beside = help::passedOver(args, schema, known);
  json result = body(args);
  for (const std::string& note : beside) sayBeside(note);
  if (wantsShort) {
    saidShort = true;
    return help::brief(name, std::move(result));
  }
  return result;
}

// Lane mcpaudit2 (CommandHints.h): the names a misspelt command is compared with, and a refusal with what to do next.
std::vector<std::string> commandNames(const Context& c) {
  std::vector<std::string> names = {"batch", "describe", "edit_each", "find_commands", "preview"};
  for (const CommandDef& def : commands()) names.push_back(def.name);
  for (const CommandApi::Extension& e : c.extensions) names.push_back(e.name);
  return names;
}

std::string advisedRefusal(const Context& c, const std::string& name, const std::string& why, const json& request, const json& schema) {
  const doc::Document& document = c.modeler.document();
  const help::Model model{[&](const std::string& id) { return document.find(id) != nullptr; },
                          [&](const std::string& called) {
                            std::vector<std::string> ids;
                            for (const doc::Object& o : document.objects())
                              if (o.name == called || doc::shownNames(o.name) == called) ids.push_back(o.id);
                            return ids;
                          }};
  return help::refusal(name, help::advised(why, request.value("args", json::object()), schema, model), schema);
}

json run(const Context& c, const json& request, int depth) {
  json schema = json::object();  // of the command found, for a refusal to say what it takes
  std::string name;
  try {
    const RefModelerScope refScope(c.modeler);  // lane pointref
    if (!request.is_object()) throw ApiError("request must be an object");
    name = request.value("command", std::string());
    const json args = request.value("args", json::object());
    if (!args.is_object()) throw ApiError("'args' must be an object");
    if (name == "batch") {
      if (depth > 0) throw ApiError("batches cannot be nested");
      return json{{"ok", true}, {"result", runBatch(c, args, depth)}};
    }
    if (name == "describe") return json{{"ok", true}, {"result", json::parse(c.api.schemaJson())}};
    if (name == "find_commands") return json{{"ok", true}, {"result", help::findCommands(json::parse(c.api.schemaJson()), args)}};
    if (name == "edit_each") return json{{"ok", true}, {"result", runEditEach(c, args, depth)}};
    if (name == "preview") {
      if (depth > 0) throw ApiError("preview cannot be nested");
      return json{{"ok", true}, {"result", runPreview(c, args)}};
    }
    if (isFileCommand(name) && !c.options.allowFileCommands && !(name == "save_copy" && c.options.allowSaveCopy)) {
      throw ApiError("'" + name + "' is disabled here (the user opens and saves files)");
    }
    const auto known = [&](const std::string& id) { return c.modeler.document().find(id) != nullptr; };
    for (const CommandDef& def : commands()) {
      if (name != def.name) continue;
      schema = argumentsOf(def);
      return json{{"ok", true}, {"result", runKnown(name, def.description, schema, args, known, [&](const json& a) { return def.run(c.modeler, a); })}};
    }
    for (const CommandApi::Extension& e : c.extensions) {
      if (name != e.name) continue;
      schema = json::parse(e.inputSchema);
      return json{{"ok", true}, {"result", runKnown(name, e.description.c_str(), schema, args, known, [&](const json& a) { return json::parse(e.run(a.dump())); })}};
    }
    throw ApiError(help::unknownCommand(name, commandNames(c)));
  } catch (const ApiError& e) {
    return json{{"ok", false}, {"error", schema.empty() ? std::string(e.what()) : advisedRefusal(c, name, e.what(), request, schema)}};
  } catch (const json::exception& e) {
    const std::string why = help::plainJsonError(e.what());
    return json{{"ok", false}, {"error", schema.empty() ? why : advisedRefusal(c, name, why, request, schema)}};
  } catch (const std::exception& e) {
    return json{{"ok", false}, {"error", schema.empty() ? std::string(e.what()) : advisedRefusal(c, name, e.what(), request, schema)}};
  } catch (const Standard_Failure& e) {
    return json{{"ok", false}, {"error", std::string("geometry kernel error: ") + sbr::kernelMessage(e)}};
  } catch (...) {
    return json{{"ok", false}, {"error", "internal error"}};
  }
}

// Lane wording2 (U-06 の残り): the app's own English names of an older file (「Wall 27」) said in Japanese in every answer, as
// the screen and the sheets say them; the file keeps its names and the AI finds them by either (nameHas).
void sayOwnNames(json& j) {
  if (j.is_string()) {
    const std::string& s = j.get_ref<const std::string&>();
    if (s.find(' ') != std::string::npos) {
      std::string said = doc::shownNames(s);
      if (said != s) j = std::move(said);
    }
  } else if (j.is_array() || j.is_object()) {
    for (auto& v : j) sayOwnNames(v);
  }
}

// Lane robust1: a number no building has, as its key says it; none when all are usable. Such a number (1e300) is
// infinite once squared, and then neither the kernel nor the saved file can say it.
std::string numberOutOfRange(const json& v, const std::string& key) {
  if (v.is_number()) return std::abs(v.get<double>()) <= kMostArgument ? std::string() : key;
  if (v.is_structured())
    for (const auto& [k, one] : v.items())
      if (std::string found = numberOutOfRange(one, v.is_object() ? k : key); !found.empty()) return found;
  return {};
}

// ---- lane effects1 (docs/lanes/effects1.md): what an edit did to the checks ----
constexpr const char* kEffectsWords =
    "what the edit did to the checks, in the answer's 'effects': 'added' (problems more), 'gone' (problems less) and 'changed' (another "
    "state or other figures), each {id, title, stage, before, after, where, text (with how to put it right), was / is (the lines that differ), "
    "command, ids}, with counts and 'not_looked_at'. true: permit_checks' stages 1-9 (check_wall_quantity's rows are stage 7's) and what "
    "check_drawing_set finds of the model, a few seconds on a whole house; \"stages\": also what stages 7 and 10 draw; \"all\": also the "
    "drawing set made and looked over (a minute or so). Read once for a whole batch, wherever in it it is given. Left out: nothing is read and the "
    "edit takes as long as it did. The first call reads the model before the edit too; the next one has that already.";

// 'effects' of a request, taken out of its arguments (and out of a batch's steps: read once, for the whole). none: not asked.
std::optional<doc::EffectLevel> takeEffects(json& request, std::string& problem) {
  if (!request.is_object() || !request.contains("args") || !request["args"].is_object()) return std::nullopt;
  std::optional<doc::EffectLevel> level;
  const auto take = [&](json& args) {
    const auto it = args.find("effects");
    if (it == args.end()) return;
    const json v = *it;
    args.erase(it);
    std::optional<doc::EffectLevel> one;
    if (v == true || v == "quick") one = doc::EffectLevel::Quick;
    else if (v == "stages") one = doc::EffectLevel::Stages;
    else if (v == "all") one = doc::EffectLevel::All;
    else if (v != false && !v.is_null()) problem = "'effects' is true, \"stages\" or \"all\"";
    if (one && (!level || *one > *level)) level = one;
  };
  json& args = request["args"];
  take(args);
  const std::string name = request.contains("command") && request["command"].is_string() ? request["command"].get<std::string>() : std::string();
  if ((name == "batch" || name == "edit_each") && args.contains("commands") && args["commands"].is_array())
    for (json& step : args["commands"])
      if (step.is_object() && step.contains("args") && step["args"].is_object()) take(step["args"]);
  return level;
}

// The first `most` bytes, cut between characters.
std::string firstOf(const std::string& s, std::size_t most) {
  if (s.size() <= most) return s;
  std::size_t end = most;
  while (end > 0 && (static_cast<unsigned char>(s[end]) & 0xC0) == 0x80) --end;
  return s.substr(0, end) + "…";
}

json effectsJson(const doc::EditEffects& e, const char* level, double ms) {
  constexpr std::size_t kMost = 15;     // of each list
  constexpr std::size_t kText = 480, kLine = 240;
  const auto rowJson = [&](const doc::EffectRow& r, bool words) {
    json j = {{"id", r.id}, {"check", r.source}, {"title", r.title}, {"after", r.state}};
    if (r.stage > 0) {
      j["stage"] = r.stage;
      if (const std::string command = help::permitRowCommand(r.stage, r.title.substr(0, r.title.find("："))); !command.empty()) j["command"] = command;
    }
    if (!r.where.empty()) j["where"] = r.where;
    if (words) j["text"] = firstOf(r.text, kText);
    if (!r.ids.empty()) j["ids"] = std::vector<doc::ObjectId>(r.ids.begin(), r.ids.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(r.ids.size(), 5)));
    return j;
  };
  const auto changeJson = [&](const doc::EffectChange& c, bool words) {
    json j = rowJson(c.after, words);
    j["before"] = c.before.state;
    json was = json::array(), is = json::array();
    for (const auto& l : c.was) was.push_back(firstOf(l, kLine));
    for (const auto& l : c.is) is.push_back(firstOf(l, kLine));
    j["was"] = was, j["is"] = is;
    return j;
  };
  json added = json::array(), gone = json::array(), changed = json::array();
  for (const auto& c : e.worse) if (added.size() < kMost) added.push_back(changeJson(c, true));
  for (const auto& r : e.added)
    if (added.size() < kMost) added.push_back(rowJson(r, true)), added.back()["before"] = nullptr;
  for (const auto& r : e.gone)
    if (gone.size() < kMost) gone.push_back(rowJson(r, false)), gone.back()["before"] = r.state, gone.back()["after"] = nullptr;
  for (const auto& c : e.better) if (gone.size() < kMost) gone.push_back(changeJson(c, false));
  for (const auto& c : e.changed) if (changed.size() < kMost) changed.push_back(changeJson(c, false));
  return json{{"level", level}, {"counts", {{"added", e.more()}, {"gone", e.less()}, {"changed", e.changed.size()}}},
              {"added", added}, {"gone", gone}, {"changed", changed}, {"not_looked_at", e.notLooked}, {"read_ms", std::llround(ms)},
              {"note", "the checks' answers compared, before and after; not a judgement, and nothing is said of what is in not_looked_at"}};
}

// The answer as text: a broken byte in it (a path, another program's name) must not take the program down.
std::string answerText(const json& answer) { return answer.dump(-1, ' ', false, json::error_handler_t::replace); }

std::string commandName(const json& request) {
  if (!request.is_object() || !request.contains("command") || !request["command"].is_string()) return {};
  return request["command"].get<std::string>();
}

}  // namespace

std::string CommandApi::execute(const std::string& requestJson) {
  if (!jsonNestingWithin(requestJson, kMostCommandNesting)) return R"({"ok":false,"error":"invalid JSON: nested too deep"})";
  json request;
  try {
    request = json::parse(requestJson);
  } catch (const json::exception& e) {
    return json{{"ok", false}, {"error", std::string("invalid JSON: ") + e.what()}}.dump(-1, ' ', false, json::error_handler_t::replace);
  }
  if (request.is_object() && request.contains("args"))
    if (const std::string key = numberOutOfRange(request["args"], "args"); !key.empty())
      return answerText({{"ok", false}, {"error", "'" + key + "': a number out of range (at most 2147483647)"}});
  // Lane effects1: read before the edit (at once when the last answer read it), and again after it.
  std::string effectsProblem;
  const std::optional<doc::EffectLevel> wantsEffects = takeEffects(request, effectsProblem);
  if (!effectsProblem.empty()) return answerText({{"ok", false}, {"error", effectsProblem}});
  const bool edits = wantsEffects && effectOf(answerText(request)) == Effect::ModelWrite;
  std::shared_ptr<const doc::EffectReading> effectsBefore;
  std::string effectsUnread;
  const auto readForEffects = [&]() -> std::shared_ptr<const doc::EffectReading> {
    try {
      return doc::readEffects(modeler_.document(), *wantsEffects);
    } catch (const std::exception& e) {
      effectsUnread = e.what();
    } catch (const Standard_Failure& e) {
      effectsUnread = sbr::kernelMessage(e);
    }
    return nullptr;
  };
  const auto effectsFrom = std::chrono::steady_clock::now();
  if (edits) effectsBefore = readForEffects();
  double effectsMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - effectsFrom).count();
  const bool inGroup = modeler_.history().inGroup();
  saidShort = false;
  NotesScope beside;  // lane mcpwalk1
  const std::size_t editedWalls = modeler_.editedWallsSerial(), recutRoofs = modeler_.recutRoofsSerial();
  // Lane fuzz1: refused, everything is as it was, also when the command had recorded steps before it failed.
  const bool trial = !inGroup && !modeler_.history().inTrial();
  if (trial) modeler_.history().beginTrial();
  toldBeside().clear();
  json result = run(Context{modeler_, options_, extensions_, *this}, request, 0);
  if (result.value("ok", false))
    for (const std::string& note : toldBeside()) sayBeside(note);  // lane fuzz1
  // Lane modeler-c (C1-1): roofs cut by the upper storey, cut again because its walls changed in this edit.
  if (modeler_.recutRoofsSerial() != recutRoofs && result.value("ok", false) && result.contains("result") && result["result"].is_object())
    result["result"]["roofs_cut_again"] = modeler_.lastRecutRoofs();
  // docs/90 G-10 (lane modeler-c): an edit that left a wall as a shape that is a wall no longer says so, once.
  if (modeler_.editedWallsSerial() != editedWalls && result.value("ok", false) && result.contains("result") && result["result"].is_object())
    result["result"]["walls_edited_directly"] = {
        {"names", modeler_.lastEditedWalls()},
        {"note", "no longer the walls their tool made: length / thickness / height / wall type cannot be changed, and joins, rooms "
                 "and wall quantities do not read them. undo to keep them walls; a wall's end, side and top faces (push_pull) "
                 "and change_member change it as a wall."}};
  // A step group a failing command left open (an exception past its own
  // clean-up) is taken back whole: later edits must not pile into it.
  if (!inGroup && modeler_.history().inGroup()) {
    modeler_.history().abortTo(0);
    if (result.value("ok", false)) result = json{{"ok", false}, {"error", "internal error: an edit was left open (reverted)"}};
  }
  if (trial) modeler_.history().endTrial(result.value("ok", false));
  if (wantsEffects && result.value("ok", false)) {  // lane effects1
    json said;
    if (!edits) {
      said = {{"none", "nothing compared: this call only reads, or is of the view or of files"}};
    } else {
      const auto from = std::chrono::steady_clock::now();
      const auto after = effectsBefore ? readForEffects() : nullptr;
      effectsMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
      const char* level = *wantsEffects == doc::EffectLevel::Quick ? "quick" : *wantsEffects == doc::EffectLevel::Stages ? "stages" : "all";
      if (after) said = effectsJson(doc::compareEffects(*effectsBefore, *after), level, effectsMs);
      else said = {{"level", level}, {"not_looked_at", {"全部（読めませんでした：" + effectsUnread + "）"}}};
    }
    if (result.contains("result") && result["result"].is_object()) result["result"]["effects"] = std::move(said);
    else result["effects"] = std::move(said);
  }
  if (!result.value("ok", false) && result.contains("error") && result["error"].is_string())
    result["error"] = help::withoutInsideNames(result["error"].get<std::string>());  // lane fuzz1
  const std::string command = commandName(request);
  if (command == "describe" || command == "find_commands") return answerText(result);
  sayOwnNames(result);
  std::string text = answerText(result);
  // Lane mcpwalk1: beside the answer, not in it.
  constexpr std::size_t kLongAnswer = 24 * 1024;
  if (text.size() > kLongAnswer && !saidShort && (command == "batch" || help::hasBrief(command)) && !(request.contains("args") && request["args"].is_object() && request["args"].contains("brief")))
    beside.notes.push_back("this answer is " + std::to_string(text.size() / 1024) + " KB; 'brief': true answers short");
  if (beside.notes.empty()) return text;
  result["notes"] = beside.notes;
  return answerText(result);
}

const char* CommandApi::toString(Effect effect) {
  switch (effect) {
    case Effect::Read: return "read";
    case Effect::ViewWrite: return "view_write";
    case Effect::ModelWrite: return "model_write";
    case Effect::ExternalIo: return "external_io";
  }
  return "model_write";
}

CommandApi::Effect CommandApi::effectOf(const std::string& requestJson) const {
  if (!jsonNestingWithin(requestJson, kMostCommandNesting)) return Effect::ModelWrite;
  const json request = json::parse(requestJson, nullptr, false);
  if (!request.is_object() || !request.contains("command") || !request["command"].is_string()) {
    return Effect::ModelWrite;
  }
  const std::string name = request["command"].get<std::string>();
  if (name == "generate_frame" || name == "generate_foundation" || name == "set_frame_member_sections" ||
      name == "add_bearing_wall" || name == "remove_bearing_wall" || name == "fit_bearing_walls" || name == "add_frame_column" || name == "add_bearing_walls" || name == "layout_bearing_walls" || name == "fit_devices") {  // lane fix1, fix2  // lane bearingwall: a preview only reads
    const json a = request.value("args", json::object());
    return a.is_object() && (!a.contains("preview") || a["preview"] == true) ? Effect::Read
                                                                             : Effect::ModelWrite;
  }
  if (name == "set_foundation_piles" || name == "layout_storey" || name == "apply_structure_fixes" || name == "apply_site_fit_fix") {  // docs/lanes/pile1.md, lane layout1: a preview only reads
    const json a = request.value("args", json::object());
    return a.is_object() && a.contains("preview") && a["preview"] == true ? Effect::Read : Effect::ModelWrite;
  }
  if (name == "batch") {
    const json args = request.value("args", json::object());
    if (!args.is_object() || !args.contains("commands") || !args["commands"].is_array()) return Effect::ModelWrite;
    Effect most = Effect::Read;
    for (const json& step : args["commands"]) {
      if (step.is_object() && commandName(step) == "batch") return Effect::ModelWrite;
      most = std::max(most, effectOf(step.dump()));
    }
    return most;
  }
  for (const Extension& e : extensions_) {
    if (e.name == name) return e.effect;
  }
  for (const CommandDef& def : commands()) {
    if (name == def.name) return builtinEffect(name);
  }
  if (name == "describe" || name == "preview" || name == "find_commands") return Effect::Read;
  return Effect::ModelWrite;
}

std::string CommandApi::schemaJson() const {
  json list = json::array();
  for (const CommandDef& c : commands()) {
    if (isFileCommand(c.name) && !options_.allowFileCommands && !(c.name == "save_copy" && options_.allowSaveCopy)) continue;
    json entry = {{"name", c.name},
                  {"description", c.description},
                  {"input_schema", argumentsOf(c)},
                  {"effect", toString(builtinEffect(c.name))}};
    pointref::widenSchema(entry["input_schema"]);  // lane pointref: points / vectors also take references
    help::addUnits(c.name, entry["input_schema"]);  // lane mcpaudit2
    help::addBrief(entry);  // lane mcpwalk1
    if (const std::string back = readBackOf(c.name); !back.empty()) entry["read_back"] = back;  // docs/lanes/mcp-thick.md
    list.push_back(std::move(entry));
  }
  for (const Extension& e : extensions_) {
    json entry = {{"name", e.name},
                  {"description", e.description},
                  {"input_schema", json::parse(e.inputSchema)},
                  {"effect", toString(e.effect)}};
    help::addUnits(e.name, entry["input_schema"]);  // lane mcpaudit2
    help::addBrief(entry);  // lane mcpwalk1
    if (const std::string back = readBackOf(e.name); !back.empty()) entry["read_back"] = back;
    list.push_back(std::move(entry));
  }
  list.push_back({{"name", "find_commands"},
                  {"effect", "read"},
                  {"description",
                   "Find the command for a job (lane mcpwalk1): 'query' words, Japanese or English (e.g. \"壁量\", \"window sash\"): the best "
                   "matches with what each is for and the arguments it takes ('limit', default 10); or 'names': [...] the "
                   "whole description and schema of those. For the order a house is made in, from the site to the drawings: "
                   "get_construction_guide {system: timber, section: work_order}. Read only."},
                  {"input_schema",
                   {{"type", "object"},
                    {"properties", {{"query", {{"type", "string"}}},
                                    {"names", {{"type", "array"}, {"items", {{"type", "string"}}}}},
                                    {"limit", {{"type", "integer"}, {"minimum", 1}, {"maximum", 50}}}}}}}});
  list.push_back({{"name", "preview"},
                  {"effect", "read"},
                  {"description",
                   "Try 'commands' (as in batch) on a scratch copy and report what they would add, change "
                   "and remove, without touching the model. To apply, send the same commands to batch with "
                   "expected_revision = the returned revision (refused if the model changed meanwhile)."},
                  {"input_schema",
                   {{"type", "object"},
                    {"properties", {{"commands", {{"type", "array"}, {"items", {{"type", "object"}}}}}}},
                    {"required", {"commands"}}}}});
  list.push_back({{"name", "edit_each"},
                  {"effect", "model_write"},
                  {"description",
                   "Apply 'commands' to every object matching 'where' (the filters of query_objects; nested "
                   "matches are reached through their topmost matching group). In the commands \"$id\" is "
                   "the current target and \"$index\" its position (0, 1, ...). Give 'expect_count' (from a "
                   "query_objects total) so a wider or narrower match than intended is refused. One undo "
                   "step; any failure reverts everything. Works inside preview / propose."},
                  {"input_schema",
                   {{"type", "object"},
                    {"properties",
                     {{"where", {{"type", "object"}}},
                      {"commands", {{"type", "array"}, {"items", {{"type", "object"}}}}},
                      {"expect_count", {{"type", "integer"}}},
                      {"name", {{"type", "string"}}}}},
                    {"required", {"where", "commands"}}}}});
  list.push_back({{"name", "batch"},
                  {"effect", "model_write"},
                  {"description",
                   "Run several commands as ONE undo step. atomic (default true): if a step fails, every "
                   "step is reverted. A string \"$N.field\" in a later step is replaced by that field of "
                   "step N's result (1-based), e.g. \"$1.id\" or \"$2.ids.0\". A step here needs no preview call of its own and no "
                   "expected_revision (generate_frame, generate_foundation): a whole house can be one batch. 'brief': true answers short: "
                   "ids, numbers and every warning of each step, the long lists by their size ('left_out')."},
                  {"input_schema",
                   {{"type", "object"},
                    {"properties",
                     {{"commands", {{"type", "array"}, {"items", {{"type", "object"}}}}},
                      {"name", {{"type", "string"}}},
                      {"atomic", {{"type", "boolean"}}},
                      {"brief", {{"type", "boolean"}}},
                      {"expected_revision", {{"type", "integer"}}}}},
                    {"required", {"commands"}}}}});
  // docs/lanes/mcp-thick.md: what a batch / edit_each did reads back as the changes of the step (each step's own
  // command has its read_back).
  for (json& entry : list)
    if (entry["name"] == "batch" || entry["name"] == "edit_each") entry["read_back"] = "get_changes";
  // Lane effects1: every command that changes the model takes it; said in full where several edits are made at once.
  for (json& entry : list) {
    if (entry["effect"] != "model_write") continue;
    json& effects = entry["input_schema"]["properties"]["effects"];
    effects = {{"enum", {true, false, "stages", "all"}}};
    if (entry["name"] != "batch") continue;
    effects["description"] = kEffectsWords;
    entry["description"] = entry["description"].get<std::string>() + " 'effects': true (on every command that changes the model): what the edit did to the checks.";
  }
  return list.dump();
}

std::vector<CommandApi::Extension> CommandApi::appCommandSpecs() {
  return {
      {"get_selection",
       "What the user has selected in the app: object ids, picked faces/edges (index as in get_object) and "
       "the group being edited. Use it for requests like 'make this taller'.",
       R"({"type": "object", "properties": {}})", nullptr, Effect::Read},
      {"select", "Select objects in the app (shows the user what you mean).",
       R"({"type": "object", "properties": {"ids": {"type": "array", "items": {"type": "string"}}},
           "required": ["ids"]})",
       nullptr, Effect::ViewWrite},
      // Lane smalltools (docs/lanes/smalltools.md): the Edit menu's 選択 items.
      {"select_similar",
       "Select in the app the objects like 'ids' (default: what is selected now) by 'by': kind (wall, slab, column, ... "
       "else the shape's kind), type (the component, the floor / roof type, the wall type, a member's section), "
       "material (what it shows as a whole) or tag. 'scope': level (default: among the seeds' siblings, the level the "
       "app selects at) or model (every object, nested ones too). Hidden objects are left out. Returns ids, count, "
       "matched (the values), seeds_without (seeds with no such value).",
       R"({"type": "object", "properties": {"by": {"enum": ["kind", "type", "material", "tag"]},
           "ids": {"type": "array", "items": {"type": "string"}}, "scope": {"enum": ["level", "model"]}},
           "required": ["by"]})",
       nullptr, Effect::ViewWrite},
      {"invert_selection",
       "Select in the app the visible objects at the level being edited that are not selected now (and deselect "
       "these). Returns ids and count.",
       R"({"type": "object", "properties": {}})", nullptr, Effect::ViewWrite},
      {"select_saved",
       "Select in the app the selection kept under 'name' (saved_selections; objects since deleted are skipped). "
       "'add': true adds it to what is selected now. Returns ids, count, missing.",
       R"({"type": "object", "properties": {"name": {"type": "string"}, "add": {"type": "boolean"}},
           "required": ["name"]})",
       nullptr, Effect::ViewWrite},
      {"set_view", "Change the camera: 'view' iso, top, front, right, back, left, or fit (optionally to 'ids'); or a view of your "
                   "own: 'eye' and 'target' [x, y, z] mm (where it is seen from, what is looked at), 'up' (default [0, 0, 1]) and "
                   "'perspective' (as it is). Then go_to_scene {save: true, name} keeps it.",
       R"({"type": "object", "properties": {
           "view": {"enum": ["iso", "top", "front", "right", "back", "left", "fit"]},
           "ids": {"type": "array", "items": {"type": "string"}},
           "eye": {"type": "array", "items": {"type": "number"}}, "target": {"type": "array", "items": {"type": "number"}},
           "up": {"type": "array", "items": {"type": "number"}}, "perspective": {"type": "boolean"}}})",
       nullptr, Effect::ViewWrite},
      {"set_display",
       "The display (docs/81_realistic_display): 'realistic' (materials' metallic / roughness, the sun of "
       "get_sun / set_sun, shadows) or the CAD display; 'edges' (faces' outlines in the realistic display); "
       "'shadows_on_ground'. Omitted keys stay. Returns all three. Display only, not saved in the model.",
       R"({"type": "object", "properties": {"realistic": {"type": "boolean"}, "edges": {"type": "boolean"},
           "shadows_on_ground": {"type": "boolean"}}})",
       nullptr, Effect::ViewWrite},
      // Lane snaps (docs/lanes/snaps.md): which kinds of inference the app's drawing tools snap to (as AutoCAD's
      // object snaps), the same switches as the status bar's スナップ button; an app setting, kept on this PC.
      {"snap_settings",
       "The app's snapping (inference) switches: 'enabled' (all of it on / off) and 'kinds' {id: on} for endpoint, "
       "midpoint, center, intersection (also apparent ones), extension, perpendicular_foot, tangent, on_edge, on_face, "
       "axis (red / green / blue and from a point), parallel, perpendicular, guide, grid, origin; 'labels' {id: the "
       "screen's name}. Turned-off kinds are not snapped to when a person draws (and by ui_view_click).",
       R"({"type": "object", "properties": {}})", nullptr, Effect::Read},
      {"set_snap_settings",
       "Change the app's snapping switches (as snap_settings reads them): 'enabled' (all of it), 'kinds' {id: true / "
       "false} (the others stay), 'all': true / false (every kind on / off first). Kept as an app setting (next start "
       "too). Returns the switches as snap_settings. Unknown ids are refused (nothing changes).",
       R"({"type": "object", "properties": {"enabled": {"type": "boolean"}, "all": {"type": "boolean"},
           "kinds": {"type": "object", "additionalProperties": {"type": "boolean"}}}})",
       nullptr, Effect::ViewWrite},
      {"capture_view", "Capture the current 3D view as a PNG image so you can look at the model.",
       R"({"type": "object", "properties": {}})", nullptr, Effect::Read},
      {"render_drawing_set",
       "docs/241: the drawing set as the app's File menu writes it ('paper' A3 / A2 / auto, default the person's choice in 紙と縮尺; "
       "'project' the 工事名 of the title block, default the project outline's; 'used' tells both): one PDF and a PNG per sheet, in a folder of the "
       "app's own under the temporary folder (emptied each time). Returns the paths, each sheet's number, name, "
       "paper and notes (e.g. does not fit), and the set's notes. 'sheet' (a number such as A-15, the 1-based "
       "index, or the drawing's name such as 断熱範囲図（1FL）) also returns that sheet's picture; with 'texts': true, "
       "also every text on it (docs/246), to check what it says. 'scale' (default 100, docs/250): e.g. 20. With 'sheet', only that sheet is pictured and no PDF is written unless 'pdf': true. Lane perfdrawings2: asked for by its number or name (not its index), that sheet alone is made where its place in the set can be known without the rest (the drawings before it are made once, the ones after it are not): 'sheets' then lists it alone and 'partial' is true (call without 'sheet' for the list of all the sheets). 'tables_with_plan', 'combine_views' and 'purpose' (all / submit / keep / construction) as in export_drawing_set. With a vicinity "
       "map set, its tiles come from 国土地理院 (cache, else fetched), as the File menu does.",
       R"({"type": "object", "properties": {"sheet": {"type": ["string", "integer"]},
           "texts": {"type": "boolean"}, "tables_with_plan": {"type": "boolean"}, "combine_views": {"type": "boolean"},
           "purpose": {"enum": ["all", "submit", "keep", "construction"]},
           "scale": {"type": "number"}, "paper": {"enum": ["A3", "A2", "auto"]}, "project": {"type": "string"},
           "pdf": {"type": "boolean"}}})",
       nullptr, Effect::Read},
      {"capture_window",
       "docs/241: a picture of the app as the user sees it. 'window': main (default: the whole main window with "
       "its panels) or one of project_outline, spec_inputs, finish_materials, energy_route, vicinity_map, equipment, insulation (needs walls / "
       "floors / roofs / ceilings selected), schedules, rooms, levels, site_road, site_ground, site_drainage, site_fence, "
       "site_markers, site_passage, exterior_works, site_height_conditions, site_ordinance / district_plan ('part'), road_zones, "
       "shadow_conditions, seismic_load, plumbing, energy_documents, energy_web, energy_house, roof_parts / roof_members ('id' a roof), sash / "
       "opening_performance ('host' wall id, 'index' 1-based), porch / bay_window ('id' of one, or 'host' and 'index'; "
       "porch also 'type': canopy / ground). The window is opened, pictured and closed with Cancel: nothing "
       "changes. If it does not open (e.g. nothing selected), the error gives the status bar's message.",
       R"({"type": "object", "properties": {"window": {"type": "string"}, "host": {"type": "string"},
           "index": {"type": "integer"}, "id": {"type": "string"}, "part": {"type": "string"}, "type": {"type": "string"}}})",
       nullptr, Effect::Read},
      {"ui_windows",
       "docs/242, the AI on this PC only: the app's visible windows (title, object name, which is "
       "waiting for an answer) and the status bar's message. Use after ui_click / ui_trigger / ui_key.",
       R"({"type": "object", "properties": {}})", nullptr, Effect::Read},
      {"ui_list",
       "docs/242: a window's widgets as a person reads them (buttons, fields, check "
       "boxes, lists, tables with their cells, labels, panels), each with 'ref' (object name, else #n). 'window': "
       "top (default: the window waiting for an answer, else the main window), main, modal, or a window's title. "
       "'filter' keeps the widgets whose ref, kind or text holds it; 'menus': true adds the main window's menu "
       "items (path, object name, enabled, checked); 'limit' (300).",
       R"({"type": "object", "properties": {"window": {"type": "string"}, "filter": {"type": "string"},
           "menus": {"type": "boolean"}, "limit": {"type": "integer"}}})",
       nullptr, Effect::Read},
      {"ui_capture",
       "docs/242: a picture of a window as it is now (not closed). 'window' as in ui_list.",
       R"({"type": "object", "properties": {"window": {"type": "string"}}})", nullptr, Effect::Read},
      {"ui_set",
       "docs/242: set a widget as a person would: 'widget' (ref from ui_list), 'value' "
       "(text, number, true / false, a list's item text or data, a tab's name). A table cell: 'row' and 'column' "
       "(0-based) with the cell's text or the value of the list / number / check box in it. A list's row with a mark: 'row' "
       "and true / false. 'window' as in ui_list.",
       R"({"type": "object", "properties": {"window": {"type": "string"}, "widget": {"type": "string"},
           "value": {}, "row": {"type": "integer"}, "column": {"type": "integer"}}, "required": ["widget", "value"]})",
       nullptr, Effect::ViewWrite},
      {"ui_click",
       "docs/242: press a button ('widget': ref from ui_list or the button's text, e.g. OK, "
       "キャンセル). The press happens just after the answer; then ui_windows / ui_list show what it did.",
       R"({"type": "object", "properties": {"window": {"type": "string"}, "widget": {"type": "string"}},
           "required": ["widget"]})",
       nullptr, Effect::ViewWrite},
      {"ui_trigger",
       "docs/242: choose a menu item ('action': object name, its text, or its menus' path "
       "such as ファイル/図面一式...; ui_list with menus: true lists them). It runs just after the answer; "
       "a window it opens is then 'top' for the ui_* commands.",
       R"({"type": "object", "properties": {"action": {"type": "string"}}, "required": ["action"]})",
       nullptr, Effect::ViewWrite},
      {"ui_key",
       "docs/242: press a key ('key': Escape, Return, Delete, Ctrl+Z...) in a widget "
       "('widget', else the window's focus). 'window' as in ui_list.",
       R"({"type": "object", "properties": {"window": {"type": "string"}, "widget": {"type": "string"},
           "key": {"type": "string"}}, "required": ["key"]})",
       nullptr, Effect::ViewWrite},
      // docs/252: the ui_* commands are ViewWrite (though a press may change the model, as a person's does):
      // a ModelWrite runs the bridge's hooks, which cancel the drawing tool before and start it again
      // after the request, and that undid the clicks the request had just set going.
      {"ui_tool",
       "docs/252, the AI on this PC only: choose a drawing tool as a person would ('tool': select, line, rectangle, "
       "push_pull, move, rotate, offset, measure, circle, paint, eraser, arc, dimension, text, section, polygon, scale, "
       "wall, slab, opening, member, room, roof, stair, door_swing, site_north, fixture, fence, pile, edge_point, trim, mirror, array, stretch).",
       R"({"type": "object", "properties": {"tool": {"type": "string"}}, "required": ["tool"]})", nullptr, Effect::ViewWrite},
      {"ui_view_click",
       "docs/252, the AI on this PC only: click in the 3D view at model points as the view shows them now ('at' "
       "[x, y, z] mm, or 'points' for several clicks in turn; 'button' left / right / middle; 'modifiers' [ctrl, shift, "
       "alt]; 'double'). Set the view first (set_view top / fit) so the points are on the screen. The clicks are done "
       "before the answer; 'async': true sends them just after it instead (a click that opens a window waiting for an "
       "answer; then ui_windows / ui_list).",
       R"({"type": "object", "properties": {"at": {"type": "array"}, "points": {"type": "array"}, "button": {"type": "string"},
           "modifiers": {"type": "array", "items": {"type": "string"}}, "double": {"type": "boolean"}, "async": {"type": "boolean"}}})",
       nullptr, Effect::ViewWrite},
      {"ui_view_drag",
       "docs/252, the AI on this PC only: press at model point 'from', move to 'to' and let go, in the 3D view "
       "('button', 'modifiers', 'async' as ui_view_click).",
       R"({"type": "object", "properties": {"from": {"type": "array"}, "to": {"type": "array"}, "button": {"type": "string"},
           "modifiers": {"type": "array", "items": {"type": "string"}}, "async": {"type": "boolean"}}, "required": ["from", "to"]})",
       nullptr, Effect::ViewWrite},
      {"ui_view_hover",
       "docs/252, the AI on this PC only: move the mouse over model point 'at' in the 3D view (a tool's preview, snaps).",
       R"({"type": "object", "properties": {"at": {"type": "array"}}, "required": ["at"]})", nullptr, Effect::ViewWrite},
      {"ui_plan",
       "docs/262, the AI on this PC only: the plan mode of a level as the toolbar's 平面で描く menu shows it "
       "(seen from above, cut 1100 above the floor; openings can be grabbed at their symbols): 'level' (name or "
       "id from get_levels; omitted: the ground, Z=0), or 'off': true back to the 3D view.",
       R"({"type": "object", "properties": {"level": {"type": "string"}, "off": {"type": "boolean"}}})",
       nullptr, Effect::ViewWrite},
      {"ui_type",
       "docs/252, the AI on this PC only: type 'text' in the 3D view as a person types a length or a count while a tool "
       "is working (it goes to the measurement box), then Return unless 'enter' is false ('async' as ui_view_click). "
       "docs/262: 'keys' (sent to the view first, each pressed and let go): key names such as Ctrl (the move tool's "
       "copy), Shift, Alt, Up, Down, Left, Right, Delete, Escape, Return, Tab.",
       R"({"type": "object", "properties": {"text": {"type": "string"}, "enter": {"type": "boolean"}, "async": {"type": "boolean"},
           "keys": {"type": "array", "items": {"type": "string"}}}})",
       nullptr, Effect::ViewWrite},
      {"list_scenes", "List the saved views (scenes) of the model.", R"({"type": "object", "properties": {}})",
       nullptr, Effect::Read},
      // docs/lanes/energy4.md (A3-2 段3, docs/406 その 3 の 6): the app sends; only on a person's word.
      {"send_envelope_xml",
       "A3-2 段3: send the envelope's XML (energy_web_info's 'xml') to the national web program's API (住宅・住戸の外皮性能"
       "の計算プログラム Ver.3.11.0, 建築研究所) and keep its answer (UA / ηAC / ηAH, the time, the version) in the project "
       "outline and stage 9. Without 'confirm': true NOTHING is sent: the answer is what would go where (url, rows, "
       "values, the credit), to show the person first; send with 'confirm': true only after the person said yes. One at "
       "a time (refused while one is on its way and for a short while after: the API's terms forbid running it "
       "continuously); refused while inputs are missing (energy_web_info.missing). No network or an error: the answer "
       "says so in words and points to export_envelope_xml. Read back with energy_web_info (last_result).",
       R"({"type": "object", "properties": {"confirm": {"type": "boolean"}}})", nullptr, Effect::ModelWrite},
      // docs/lanes/energy5.md: the 一次エネ (住宅版) the same way.
      {"send_house_xml",
       "A3-2 段3: send the 一次エネ (住宅版) XML (energy_house_info's 'xml', wrapped in <request><model>) to the national "
       "web program's API (エネルギー消費性能計算プログラム（住宅版）Ver.3.11.0) and keep its answer (BEI, 達成 / 非達成, the "
       "design and standard energy by use, the version) in the project outline and stage 9. Without 'confirm': true "
       "NOTHING is sent (the answer is what would go where); send only after the person said yes. One at a time, never "
       "continuously; refused while inputs are missing (energy_house_info.missing). Errors come back in words with the "
       "way to export_house_xml. Read back with energy_house_info (last_result).",
       R"({"type": "object", "properties": {"confirm": {"type": "boolean"}}})", nullptr, Effect::ModelWrite},
      {"propose",
       "Show the user a proposal instead of changing the model: 'commands' (as in batch) are tried on a "
       "copy, the result is drawn as a ghost with Apply / Reject buttons, and nothing changes until the user "
       "applies it. Returns at once; poll proposal_status. 'description' is shown to the user.",
       R"({"type": "object", "properties": {"commands": {"type": "array", "items": {"type": "object"}},
           "description": {"type": "string"}}, "required": ["commands"]})",
       nullptr, Effect::ViewWrite},
      {"proposal_status", "State of the last proposal: pending, applied, rejected or failed (with error).",
       R"({"type": "object", "properties": {}})", nullptr, Effect::Read},
      {"go_to_scene", "Show a saved view by name or 0-based index; with 'save': true, save the current view "
                      "as a new scene named 'name' instead.",
       R"({"type": "object", "properties": {"name": {"type": "string"}, "index": {"type": "integer"},
           "save": {"type": "boolean"}}})",
       nullptr, Effect::ModelWrite},
      {"export_permit_form",  // lane mcpaudit1
       "確認申請のWord様式を書き出す (横浜市の様式, as the File menu's window): 'form': application (確認申請書), summary (建築計画概要書) "
       "or agreement (建築協定等手続状況届出書), filled from the project outline and the model, to 'path' (.docx, full path). "
       "'transfer_areas': true also fills the areas and the storeys' items (only for one new building without a mix of "
       "zones). summary only: 'site_plan' (default true: the 配置図 on the third face), 'vicinity_map' (default false; true "
       "reads 国土地理院's tiles). A file that is there is kept unless 'overwrite': true. Returns what was put in and, for "
       "agreement, 'unfilled'. What the application and the summary leave empty: permit_checks.",
       R"({"type": "object", "properties": {"path": {"type": "string"},
           "form": {"enum": ["application", "summary", "agreement"]}, "transfer_areas": {"type": "boolean"},
           "site_plan": {"type": "boolean"}, "vicinity_map": {"type": "boolean"}, "overwrite": {"type": "boolean"}},
           "required": ["path", "form"]})",
       nullptr, Effect::ExternalIo},
      {"preset_materials",  // lane mcpaudit2
       "定番の素材: the ready-made materials of the app's マテリアル panel (Japanese names): colour, the picture's tile size (mm), "
       "opacity, and 'material' its id when the model has it already. add_preset_material puts them in. Read only.",
       R"({"type": "object", "properties": {}})", nullptr, Effect::Read},
      {"add_preset_material",  // lane mcpaudit2
       "定番の素材を入れる: puts ready-made materials ('names', from preset_materials) in the model with their pictures, colours and "
       "gloss, as a click in the マテリアル panel; one that is there already is kept as it is. Or 'picture_for': a material's id or "
       "name takes the picture of the one name given. All or nothing, one undo step. Returns [{name, material, added}]; then "
       "assign_material / paint_faces.",
       R"({"type": "object", "properties": {"names": {"type": "array", "items": {"type": "string"}},
           "picture_for": {"type": "string"}}, "required": ["names"]})",
       nullptr, Effect::ModelWrite},
      {"change_scene",  // lane mcpaudit1
       "シーンを直す: change a saved view ('index' from 0, or its 'name'): 'new_name' renames it, 'update': true puts the "
       "current view in it, 'delete': true removes it. As the scene tab's menu; not an undo step.",
       R"({"type": "object", "properties": {"name": {"type": "string"}, "index": {"type": "integer"},
           "new_name": {"type": "string"}, "update": {"type": "boolean"}, "delete": {"type": "boolean"}}})",
       nullptr, Effect::ModelWrite},
  };
}

}  // namespace sbr::api
