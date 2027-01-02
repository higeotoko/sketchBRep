#include "DrawMemo.h"  // lane perfdrawings2
#include "DrawHiddenJobs.h"  // lane perf5: the workers
#include "DrawTogether.h"  // lane drawspeed1
#include "SideBySide.h"  // lane calcspeed1
#include <mutex>
#include <unordered_map>
#include "sbr/Counted.h"
#include "sbr/doc/Counted.h"  // lane lowerfix2
#include "sbr/doc/FoundationStepPassage.h"
#include "sbr/doc/FoundationDeep.h"  // lane refbuild6
#include "sbr/doc/FoundationDeepWork.h"  // docs/lanes/digdetail1.md
#include "sbr/doc/HouseWords.h"  // lane housefix2
#include "sbr/doc/PlanDetails.h"
#include "sbr/doc/CeilingHeight.h"
#include "KeptArguments.h"  // lane fuzz1
#include "sbr/doc/StairWork.h"  // lane detailrest2
#include "sbr/doc/Schedules.h"
#include "sbr/doc/OpenAir.h"  // lane drawreview7b
#include "sbr/doc/OpeningTop.h"  // docs/lanes/slopewin1.md
#include "sbr/doc/PermitApplication.h"  // lane forms1
#include "sbr/doc/OtherLaws.h"  // lane otherlaw1
#include "sbr/doc/PermitChanges.h"  // lane change1
#include "sbr/doc/DrawingSetCheck.h"  // lane drawcheck §12: siteOverhangs
#include "sbr/Units.h"  // lane persona1b (G-18): the north in degrees and minutes
#include "sbr/doc/DraftTables.h"  // lane draftfix2
#include "sbr/doc/SlopedCeiling.h"  // lane nobori4
#include "sbr/doc/PileSheets.h"  // docs/lanes/pile2.md
#include "ThicknessText.h"  // lane tablefix
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Switchboard.h"  // docs/lanes/light1.md
#include "sbr/doc/MemberCheck.h"  // lane houses6b
#include "sbr/doc/Mep.h"  // docs/lanes/mep1.md
#include <iterator>
#include <ctime>
#include <iterator>
#include <optional>
#include <functional>  // lane drawreview5
#include <regex>  // lane hlast
#include "sbr/doc/DrawingStyle.h"  // lane hlast: the areas' rounding
#include "sbr/doc/Zoning.h"  // lane sitedraw
#include "sbr/doc/EarthFloor.h"  // docs/lanes/doma.md
#include "sbr/doc/LoweredFloor.h"  // docs/lanes/refbuild3.md
#include "sbr/doc/DaylightGiven.h"
#include "sbr/doc/Fixtures.h"  // docs/lanes/fixtures.md
#include "sbr/doc/RoadZones.h"  // docs/lanes/height2.md
#include "sbr/doc/ShadowRegulation.h"  // docs/lanes/height2.md
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/AttachmentExemption.h"  // lane smallfix7
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/FoundationOutdoor.h"  // docs/lanes/porch2.md
#include "sbr/doc/Loads.h"  // docs/lanes/loads.md
#include "sbr/doc/BeamCheck.h"  // docs/lanes/beamcheck.md
#include "sbr/doc/JointDetails.h"
#include "sbr/doc/EnvelopeDetails.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/SepticTank.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/SiteFence.h"  // docs/lanes/fence.md
#include "sbr/doc/DistrictPlan.h"  // lane district
#include "sbr/doc/Porch.h"  // docs/lanes/porch.md
#include "sbr/doc/PlanPlaces.h"  // docs/lanes/houses5.md
#include "sbr/doc/BalconyArea.h"  // docs/lanes/smallfix6.md
#include "sbr/doc/BayWindow.h"  // docs/lanes/baywindow.md
#include <BRepClass3d_SolidClassifier.hxx>
#include "sbr/doc/VentOutlets.h"  // lane drawpolish1
#include "sbr/doc/VentilationBasis.h"
#include "sbr/doc/FireEnvelope.h"  // docs/lanes/fire.md
#include "sbr/doc/RegionalRules.h"  // docs/lanes/rules-fire.md
#include "sbr/doc/VentilationCalc.h"
#include "sbr/doc/FoundationInsulation.h"  // lane energyfix
#include "sbr/doc/SheetAgreement.h"  // lane energyfix
#include "sbr/doc/PipeSleeves.h"  // lane elevparts1
#include "sbr/doc/SiteFit.h"  // lane sitefix1
#include "sbr/doc/SitePassage.h"  // lane refcompare1
#include "sbr/doc/WorkHeights.h"  // lane detailrest1
#include "sbr/doc/WorkSetWords.h"  // lane sitefix3
#include "sbr/doc/SmokeWindowless.h"  // lane smoke2
#include "sbr/doc/EnvelopeInputs.h"  // docs/lanes/energy1.md
#include "sbr/doc/EnvelopePerformance.h"  // docs/lanes/energy2b.md
#include "sbr/doc/EnergyDocuments.h"  // docs/lanes/energy3.md
#include "sbr/doc/EnergyWeb.h"  // docs/lanes/energy4.md
#include "sbr/doc/EnergyHouse.h"  // docs/lanes/energy5.md
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/ArchitectCheck.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/FireCompartments.h"
#include "sbr/doc/RoofLayers.h"  // docs/lanes/rooflayers.md
#include "sbr/doc/SashCatalog.h"  // smallfix5: a door without glass gives no daylight
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/Roofing.h"     // docs/lanes/smallrules.md
#include "DrawingInternal.h"     // lane nobori3: roofFramingSheets
#include "PrecutTables.h"        // lane precut1
#include "sbr/doc/AtticStorage.h"  // lane ifix: 誤-1
#include "AreaEvidence.h"
#include "GroundWork.h"  // lane refcompare3
#include "sbr/WallTypes.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <limits>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <cctype>
#include <set>
#include <sstream>
#include <string_view>
#include <tuple>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <BRepAlgoAPI_Section.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <ShapeUpgrade_UnifySameDomain.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <Bnd_Box.hxx>
#include <gp.hxx>
#include <gp_Lin.hxx>
#include <gp_Ax3.hxx>
#include <gp_Pln.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <Poly_Triangulation.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_ListOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionFrame.h"  // lane frame5
#include "sbr/doc/RegionOrdinances.h"  // docs/lanes/region2.md
#include "sbr/ConstructionWall.h"
#include "sbr/LimitText.h"  // lane wallsafe1
#include "sbr/ConstructionQuantity.h"
#include "sbr/ConstructionRoofParts.h"  // lane roofux1fix
#include "sbr/ConstructionGuide.h"
#include "sbr/FittingExtras.h"  // lane fittings1
#include "sbr/OpeningSymbols.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/WallLevel.h"
#include "sbr/doc/RoofBoards.h"  // lane panelfix2
#include "sbr/doc/AtticStorage.h"     // docs/lanes/rebarloft.md
#include "sbr/doc/FoundationRebar.h"  // docs/lanes/rebarloft.md
#include "sbr/doc/RebarDetails.h"  // docs/lanes/rebarcorner1.md
#include "sbr/doc/SheetNotes.h"       // docs/lanes/sheetnotes.md
#include "sbr/doc/OtherColumns.h"  // lane housefix2
#include "sbr/doc/OpeningSwing.h"  // lane housefix2
#include "sbr/doc/AtticVent.h"  // lane housefix2
#include "sbr/doc/VentilationUnits.h"  // lane auditfix2
#include "sbr/doc/SheetScales.h"      // lane hfinish
#include "sbr/doc/LabelEdits.h"       // lane f6
#include <mutex>                      // lane f6 (DrawingSetCache)
#include "sbr/doc/SheetParts.h"       // lane hfinish
#include "sbr/doc/CeilingPlan.h"  // lane ceiling1
#include "sbr/doc/ExteriorDevices.h"  // lane exterior3
#include "sbr/doc/ExteriorWorks.h"  // lane exterior1
#include "sbr/doc/PartialDetails.h"  // lane exterior1
#include "sbr/doc/WoodJoints.h"
#include "sbr/doc/BeamHoles.h"
#include "sbr/doc/BuildUpPictures.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/FinishMaterials.h"
#include "sbr/doc/RoofPlan.h"
#include "sbr/doc/SpecSheet.h"
#include "sbr/doc/StandardSpecs.h"  // lane stdspec1
#include "sbr/doc/ConstructionSet.h"  // lane ceiling1
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/FurnishingSheets.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/InteriorDetailSheets.h"  // lane interior1
#include "sbr/doc/AirPlan.h"  // lane refcompare5
#include "sbr/doc/JoineryKeyPlan.h"  // lane workdraw1
#include "sbr/doc/SectionDetailSheets.h"  // lane workdraw1
#include "sbr/doc/StructuralReport.h"  // lane report1
#include "sbr/doc/PlainSet.h"  // lane plainset1
#include "TitleName.h"  // lane plainset1
#include "GroundLevelView.h"  // lane plainset1
#include "sbr/doc/SubmissionSet.h"    // lane submitset
#include <type_traits>                // lane submitset
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"
#include "sbr/geom/Stair.h"
#include "sbr/Probe.h"

namespace sbr::doc {
namespace {

std::string attribute(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

std::string levelName(const Document& document, const std::string& id) {
  for (const FloorLevel& l : document.settings().levels)
    if (l.id == id) return l.name;
  return {};
}

// The name people know a fitting by (OpeningSymbols.h), or its type when it is not on the list.
// `roomAtFace` (lane housefix2, OpeningSwing.h): 内開き・外開き seen from the room the door is for.
std::string fittingName(const nlohmann::json& fitting, bool roomAtFace) {
  // The choices read once (docs/118: read again for every opening, they were most of the time).
  static const std::vector<std::pair<nlohmann::json, std::string>> choices = [] {
    std::vector<std::pair<nlohmann::json, std::string>> out;
    for (const draw::FittingChoice& c : draw::fittingChoices()) {
      nlohmann::json choice = nlohmann::json::parse(c.fitting, nullptr, false);
      if (!choice.is_discarded()) out.emplace_back(std::move(choice), c.label);
    }
    return out;
  }();
  // Lane frameinputs (例題I 抜-5): a door with a 欄間 says so (欄間付き), as 建具表 name it.
  const std::string transom = std::string(fitting.value("transom", 0.0) > 0 ? "・欄間付き" : "") + draw::fittingExtraWords(fitting);  // lane fittings1
  if (fitting.contains("swing"))
    if (const std::string name = swingFittingName(fitting.dump(), roomAtFace); !name.empty()) return name + transom;
  for (const auto& [choice, label] : choices) {
    bool same = true;
    for (const auto& [key, value] : choice.items()) same &= fitting.contains(key) && fitting.at(key) == value;
    if (same) return label + transom;
  }
  return fitting.value("type", std::string()) + transom;
}

long tenths(double v) { return std::lround(v * 10.0); }

// Lane persona3a (K-08): a fitting's name without its hand (左 / 右 吊元, 左 / 右へ引く): doors and windows that differ only
// in hand are one line of the schedule (勝手違い), as 建具表 have them; the plans show each one's swing.
std::string handless(std::string name) {
  for (const char* hand : {"左吊元", "右吊元"}) {
    for (auto at = name.find(hand); at != std::string::npos; at = name.find(hand)) name.replace(at, std::string(hand).size(), "吊元");
  }
  for (const char* hand : {"左へ引く", "右へ引く"}) {
    for (auto at = name.find(hand); at != std::string::npos; at = name.find(hand)) name.replace(at, std::string(hand).size(), "引く");
  }
  return name;
}

std::string number(double v, int decimals) {
  char text[48];
  std::snprintf(text, sizeof text, "%.*f", decimals, v);
  return text;
}

std::string cell(const std::string& text) {
  if (text.find_first_of(",\"\r\n") == std::string::npos) return text;
  std::string quoted = "\"";
  for (char c : text) {
    if (c == '"') quoted += '"';
    quoted += c;
  }
  return quoted + "\"";
}

struct Csv {
  std::ostringstream out;
  Csv() { out << "\xef\xbb\xbf"; }
  void line(const std::vector<std::string>& cells) {
    for (std::size_t i = 0; i < cells.size(); ++i) out << (i ? "," : "") << cell(cells[i]);
    out << "\r\n";
  }
};

std::string kindName(const std::string& kind) { return kind == "window" ? "窓" : kind == "door" ? "扉" : "開口"; }
}  // namespace

static OpeningSchedule openingScheduleMade(const Document& document) {
  OpeningSchedule out;
  // docs/260 (owner 2026-11-22 "wd にして"): a wall without a build-up with a closed room on both
  // sides of an opening is an inner wall (WD / WW). The rooms read once, when such a wall is met.
  std::optional<std::vector<RoomInfo>> rooms;
  const OpeningSwing swing(document);  // lane housefix2
  OpenAir air(document);  // lane drawreview7b: a 光庭 in the middle of a room is not in it
  const auto inRoom = [&](const gp_Pnt& p) {
    if (!rooms) rooms = Modeler::roomsIn(document);
    for (const RoomInfo& r : *rooms) {
      if (!r.closed || r.centre.size() < 3) continue;
      if (r.at.Z() > p.Z() + 1.0 || p.Z() - r.at.Z() > 4000.0) continue;  // the storey the opening is in
      bool inside = false;
      for (std::size_t i = 0, j = r.centre.size() - 1; i < r.centre.size(); j = i++) {
        const gp_Pnt& a = r.centre[i];
        const gp_Pnt& b = r.centre[j];
        if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) inside = !inside;
      }
      if (inside && !air.apartFrom(r, p)) return true;
    }
    return false;
  };
  for (const Object& o : document.objects()) {
    if (attribute(o, "kind") != "wall" || o.shape.IsNull()) continue;
    const auto openings = Modeler::openingsIn(document, o.id);
    if (!openings) continue;
    nlohmann::json fittings = nlohmann::json::object();
    if (const std::string stored = attribute(o, "opening_fittings"); !stored.empty()) {
      const nlohmann::json parsed = nlohmann::json::parse(stored, nullptr, false);
      if (parsed.is_object()) fittings = parsed;
    }
    nlohmann::json own = nlohmann::json::object();
    if (const std::string stored = attribute(o, "opening_marks"); !stored.empty()) {
      const nlohmann::json parsed = nlohmann::json::parse(stored, nullptr, false);
      if (parsed.is_object()) own = parsed;
    }
    nlohmann::json performance = nlohmann::json::object();  // docs/210
    if (const std::string stored = attribute(o, "opening_performance"); !stored.empty()) {
      const nlohmann::json parsed = nlohmann::json::parse(stored, nullptr, false);
      if (parsed.is_object()) performance = parsed;
    }
    nlohmann::json fire = nlohmann::json::object();  // docs/335
    if (const std::string stored = attribute(o, "opening_fire"); !stored.empty()) {
      const nlohmann::json parsed = nlohmann::json::parse(stored, nullptr, false);
      if (parsed.is_object()) fire = parsed;
    }
    nlohmann::json daylight = nlohmann::json::object();  // docs/203
    if (const std::string stored = attribute(o, "opening_daylight"); !stored.empty()) {
      const nlohmann::json parsed = nlohmann::json::parse(stored, nullptr, false);
      if (parsed.is_object()) daylight = parsed;
    }
    // smallfix5: the products on its openings (a door without glass gives no daylight).
    nlohmann::json decidedBare = nlohmann::json::object();  // lane smallfix8: 建具なし（決めた）
    if (const std::string stored = attribute(o, "opening_no_fitting"); !stored.empty()) {
      const nlohmann::json parsed = nlohmann::json::parse(stored, nullptr, false);
      if (parsed.is_object()) decidedBare = parsed;
    }
    nlohmann::json joinery = nlohmann::json::object();  // lane refcompare5
    if (const std::string stored = attribute(o, "opening_joinery"); !stored.empty()) {
      const nlohmann::json parsed = nlohmann::json::parse(stored, nullptr, false);
      if (parsed.is_object()) joinery = parsed;
    }
    std::map<std::string, std::string> withoutGlass;
    std::map<std::string, std::array<double, 3>> frames;  // docs/lanes/codereview18.md: of openings as large as the frame
    std::map<std::string, std::string> sashWays;  // lane smoke2: the catalog's way of opening (FIX, 上げ下げ ...)
    if (!attribute(o, "opening_sash").empty())
      for (const OpeningSash& s : openingSashes(document, o.id)) {
        // Lane fuzz2: the product decides while the opening has its kind of fitting; given another one since, it does not.
        const SashProduct* chosen = sashProduct(s.choice.product);
        const nlohmann::json its = chosen ? nlohmann::json::parse(chosen->fitting, nullptr, false) : nlohmann::json();
        const auto now = fittings.find(s.openingId);
        if (its.is_object() && (now == fittings.end() || !now->is_object() || now->value("type", std::string()) != its.value("type", std::string()))) continue;
        if (!s.stale && s.noGlass) withoutGlass[s.openingId] = s.label;
        if (!s.stale && s.choice.size == "outer" && chosen && chosen->w > 0 && chosen->h > 0 && chosen->W >= chosen->w && chosen->H >= chosen->h) {
          const double high = chosen->H - chosen->h;
          frames[s.openingId] = {chosen->W - chosen->w, high, high - std::min(30.0, high)};
        }
        if (!s.stale)
          if (const SashProduct* p = sashProduct(s.choice.product); p && !p->openingWay.empty())
            sashWays[s.openingId] = p->openingWay + "（製品「" + s.label + "」）";
      }
    for (const Modeler::OpeningInfo& op : *openings) {
      if (std::abs(op.normal.Z()) > 1e-6 || op.depth < 1.0) continue;
      OpeningRow row;
      const auto fitting = fittings.find(op.id);
      const std::string type = fitting != fittings.end() && fitting->is_object() ? fitting->value("type", std::string()) : std::string();
      if (type.empty() || type == "none") {
        row.kind = "opening";
        row.noFitting = decidedBare.value(op.id, false);
      } else {
        row.kind = (type == "projected" ? op.sill < 1.0 : draw::doorFitting(type, op.sill)) ? "door" : "window";
        row.cover = fitting->value("cover", std::string());  // lane fittings1
        const bool swings = fitting->contains("swing"), atFace = swings && swing.roomAtFace(o, op);  // lane housefix2
        row.fitting = fittingName(*fitting, atFace);
        if (swings) row.swingToFace = fitting->value("swing", std::string("in")) == "out", row.roomAtFace = atFace;
        row.fittingType = type;  // lane smoke2
        row.edges = draw::fittingEdges(fitting->dump()).line(row.kind == "door");  // lane detailrest3
      }
      if (const auto given = own.find(op.id); given != own.end() && given->is_object()) {
        row.mark = given->value("mark", std::string());
        row.ownMark = !row.mark.empty();
        row.product = given->value("product", std::string());
        row.fixedMark = row.ownMark && given->value("fixed", false);  // lane persona3a (K-08)
      }
      if (const auto given = performance.find(op.id); given != performance.end() && given->is_object()) {
        row.uValue = given->value("u", -1.0);
        row.solarGain = given->value("eta", -1.0);  // docs/227
        row.glassSolarGain = given->value("glass_eta", -1.0);  // docs/396
        row.shading = given->value("shading", std::string());
        row.glass = given->value("glass", std::string());
        row.performanceSource = given->value("source", std::string());
        // Lane lawsafe1 E9: 0 is no value (an old file's). E8: given for another kind of fitting, or for another product.
        if (row.uValue <= 0) row.uValue = -1.0;
        if (row.solarGain <= 0) row.solarGain = -1.0;
        if (row.glassSolarGain <= 0) row.glassSolarGain = -1.0;
        const std::string typeThen = given->value("for_fitting", std::string()), productThen = given->value("for_product", std::string());
        row.performanceStale = row.uValue > 0 && ((!typeThen.empty() && typeThen != row.fittingType) || (!productThen.empty() && productThen != row.product));
      }
      if (const auto given = fire.find(op.id); given != fire.end() && given->is_object()) {  // docs/335
        row.fireSpec = given->value("spec", std::string());
        row.fireCertification = given->value("certification", std::string());
        row.fireSource = given->value("source", std::string());
      }
      if (const auto given = daylight.find(op.id); given != daylight.end() && given->is_object()) {
        row.daylightFactor = given->value("factor", -1.0);
        row.daylightBasis = given->value("basis", std::string());
        row.ventilationM2 = given->value("ventilation_m2", -1.0);
        row.veranda = given->value("veranda", false);
        row.glassM2 = given->value("glass_m2", -1.0);  // lane reviewfix1
        row.smokeRatio = given->value("smoke_ratio", -1.0);  // lane smoke2
        row.smokeBasis = given->value("smoke_basis", std::string());
      }
      if (const auto it = sashWays.find(op.id); it != sashWays.end()) row.sashWay = it->second;  // lane smoke2
      if (const auto it = joinery.find(op.id); it != joinery.end() && it->is_object()) {  // lane refcompare5
        row.material = it->value("material", std::string());
        row.finish = it->value("finish", std::string());
        row.hardware = it->value("hardware", std::string());
        row.screen = it->value("screen", std::string());
        row.joineryNote = it->value("note", std::string());
        row.handleHeight = it->value("handle_height", std::string());  // lane fitout1
        row.clearWidth = it->value("clear_width", std::string());
        row.lock = it->value("lock", std::string());
      }
      if (const auto it = withoutGlass.find(op.id); it != withoutGlass.end())
        row.noDaylight = "製品「" + it->second + "」はガラスの無い扉（採光なし）";
      else if ((type == "shutter" || type == "hatch") && row.glassM2 < 0.0)  // lane fittings1
        row.noDaylight = type == "shutter" ? "シャッター：光を通す部分の面積が未入力" : "点検口：光を通す部分の面積が未入力";
      row.width = op.width;
      row.height = op.height;
      if (const auto it = frames.find(op.id); it != frames.end()) row.frameWide = it->second[0], row.frameHigh = it->second[1], row.frameFoot = it->second[2];
      row.dropLeft = op.dropLeft, row.dropRight = op.dropRight;  // lane slopewin1
      row.sill = op.sill;
      // docs/176: inner walls (an inner build-up) give WD / WW; outer ones AD / AW; docs/260: a wall
      // without a build-up by the rooms on its two sides.
      row.inner = attribute(o, "wall_type").rfind("interior", 0) == 0;
      if (attribute(o, "wall_type").empty()) {
        const gp_Vec away = gp_Vec(op.normal) * (op.depth / 2 + 200.0);
        row.inner = inRoom(op.center.Translated(away)) && inRoom(op.center.Translated(-away));
      } else if (!row.inner) {
        // Lane persona3a (K-08): an outer wall with a room of its own storey on both sides of the opening (a 下屋 added
        // against it) is inside there: a door between rooms is WD, not AD (the rooms of the storey below kept out).
        const gp_Vec away = gp_Vec(op.normal) * (op.depth / 2 + 200.0);
        const auto sameStorey = [&](const gp_Pnt& p) {
          if (!rooms) rooms = Modeler::roomsIn(document);
          for (const RoomInfo& r : *rooms) {
            if (!r.closed || r.centre.size() < 3 || r.at.Z() > op.storeyZ() + 1.0 || op.bottom - r.at.Z() > 2500.0) continue;
            bool inside = false;
            for (std::size_t i = 0, j = r.centre.size() - 1; i < r.centre.size(); j = i++) {
              const gp_Pnt& a = r.centre[i];
              const gp_Pnt& b = r.centre[j];
              if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) inside = !inside;
            }
            if (inside && !air.apartFrom(r, p)) return true;
          }
          return false;
        };
        row.inner = sameStorey(op.center.Translated(away)) && sameStorey(op.center.Translated(-away));
      }
      row.host = o.id;
      row.hostName = o.name;
      row.openingId = op.id;
      row.index = op.index;
      row.level = levelName(document, wallLevel(document, o));
      row.center = op.center;
      row.bottom = op.bottom;
      row.normal = op.normal;
      row.depth = op.depth;
      if (row.kind == "opening" && row.inner && !row.ownMark && row.fireSpec.empty() &&
          openingOfStair(document, op.center, op.normal, op.depth, op.width, op.height, op.bottom, op.sill))
        row.forStair = row.noFitting = true;  // lane detailrest2: no mark, no line in the schedule
      out.rows.push_back(std::move(row));
    }
  }
  // Marks: one per kind and side, size and fitting; numbered in a fixed order so that the same
  // model always gives the same marks. The prefixes as drawings usually have them (docs/176):
  // AW / AD in outer walls, WW / WD in inner ones, O for a plain opening.
  using Key = std::tuple<int, long, long, std::string>;
  auto groupOf = [](const OpeningRow& r) {
    if (r.kind == "window") return r.inner ? 1 : 0;
    if (r.kind == "door") return r.inner ? 3 : 2;
    return 4;
  };
  // docs/336: a 防火設備 is another product: openings given one get a line (and mark) of their own.
  auto keyOf = [&](const OpeningRow& r) {
    std::string fitting = handless(r.fitting);  // lane persona3a (K-08): 勝手違い in one line
    if (r.shape().raked()) fitting += "|上の辺|" + r.shape().heightWords();  // lane slopewin1: another shape is another window
    return Key{groupOf(r), tenths(r.width), tenths(r.height),
               r.fireSpec.empty() ? fitting : fitting + "|防火設備|" + r.fireSpec + "|" + r.fireCertification};
  };
  auto sill = [](OpeningTypeRow& t, double value) {
    if (std::none_of(t.sills.begin(), t.sills.end(), [&](double s) { return tenths(s) == tenths(value); })) t.sills.push_back(value);
  };
  // Marks given by hand first: one line per mark, whatever the openings are.
  std::map<std::string, OpeningTypeRow> given;
  const auto otherHand = [](OpeningTypeRow& t, const std::string& fitting) {  // lane codereview4: as the worked-out lines below
    if (t.fitting != fitting && t.fitting.find("（勝手違いあり）") == std::string::npos) t.fitting = handless(t.fitting) + "（勝手違いあり）";
  };
  std::map<std::string, std::string> givenFitting;  // by mark, less the hand
  for (const OpeningRow& r : out.rows) {
    if (!r.ownMark) continue;
    const bool first = !given.count(r.mark);
    OpeningTypeRow& t = given[r.mark];
    if (first) {
      t.mark = r.mark;
      t.ownMark = true;
      t.kind = r.kind;
      t.inner = r.inner;
      t.fitting = r.fitting;
      givenFitting[r.mark] = handless(r.fitting);
      t.width = r.width;
      t.height = r.height;
      t.dropLeft = r.dropLeft, t.dropRight = r.dropRight;  // lane slopewin1
      t.product = r.product;
      t.fireSpec = r.fireSpec;
      t.fireCertification = r.fireCertification;
    } else if (t.kind != r.kind || t.inner != r.inner || givenFitting[r.mark] != handless(r.fitting) || tenths(t.width) != tenths(r.width) ||
               tenths(t.height) != tenths(r.height) || t.shape().heightWords() != r.shape().heightWords() || t.product != r.product || t.fireSpec != r.fireSpec ||
               t.fireCertification != r.fireCertification) {
      t.mixed = true;
    } else {
      otherHand(t, r.fitting);
    }
    ++t.count;
    sill(t, r.sill);
  }
  // Lane persona3a (K-08): marks fixed by Modeler::fixOpeningMarks: an opening added later that is the same as a fixed
  // mark's (kind, side, size, fitting, fire) takes that mark; other new ones are numbered after the fixed ones, so the
  // marks already on drawings do not move.
  std::map<Key, std::string> fixedMarks;
  int fixedUpTo[5] = {0, 0, 0, 0, 0};
  {
    static const char* const prefixes[5] = {"AW", "WW", "AD", "WD", "O"};
    for (const OpeningRow& r : out.rows) {
      if (!r.fixedMark || given.count(r.mark) == 0 || given.at(r.mark).mixed) continue;
      fixedMarks.emplace(keyOf(r), r.mark);
      for (int k = 0; k < 5; ++k) {
        const std::string p = prefixes[k];
        if (r.mark.size() > p.size() && r.mark.compare(0, p.size(), p) == 0 &&
            std::all_of(r.mark.begin() + static_cast<long>(p.size()), r.mark.end(), [](char c) { return c >= '0' && c <= '9'; }))
          fixedUpTo[k] = std::max(fixedUpTo[k], std::stoi(r.mark.substr(p.size())));
      }
    }
  }
  for (OpeningRow& r : out.rows) {
    if (r.ownMark || r.forStair) continue;
    const auto fixed = fixedMarks.find(keyOf(r));
    if (fixed == fixedMarks.end()) continue;
    r.mark = fixed->second;
    r.ownMark = r.fixedMark = true;  // in its fixed line from here on
    OpeningTypeRow& t = given[r.mark];
    ++t.count;
    sill(t, r.sill);
    if (t.product != r.product) t.mixed = true;
    otherHand(t, r.fitting);
  }
  // The others: worked out, skipping numbers taken by hand.
  std::map<Key, OpeningTypeRow> types;
  std::map<Key, std::map<std::string, int>> productsOf;  // lane persona3a (K-09)
  for (const OpeningRow& r : out.rows) {
    if (r.ownMark || r.forStair) continue;
    ++productsOf[keyOf(r)][r.product];
    const bool first = !types.count(keyOf(r));
    OpeningTypeRow& t = types[keyOf(r)];
    t.kind = r.kind;
    t.inner = r.inner;
    if (first) t.fitting = r.fitting;
    else if (t.fitting != r.fitting && t.fitting.find("（勝手違いあり）") == std::string::npos)
      t.fitting = handless(t.fitting) + "（勝手違いあり）";  // lane persona3a (K-08)
    t.width = r.width;
    t.height = r.height;
    t.dropLeft = r.dropLeft, t.dropRight = r.dropRight;  // lane slopewin1
    t.fireSpec = r.fireSpec;
    t.fireCertification = r.fireCertification;
    ++t.count;
    sill(t, r.sill);
  }
  int numbers[5] = {fixedUpTo[0], fixedUpTo[1], fixedUpTo[2], fixedUpTo[3], fixedUpTo[4]};
  static const char* const prefixes[5] = {"AW", "WW", "AD", "WD", "O"};
  std::map<Key, std::string> marks;
  std::vector<OpeningTypeRow> lines;
  for (auto& [key, t] : types) {
    const int k = std::get<0>(key);
    if (const auto& p = productsOf[key]; p.size() > 1)  // lane persona3a (K-09)
      for (const auto& [product, n] : p) t.products.push_back((product.empty() ? std::string("品番なし") : product) + "（" + std::to_string(n) + " か所）");
    do t.mark = std::string(prefixes[k]) + std::to_string(++numbers[k]);
    while (given.count(t.mark));
    marks[key] = t.mark;
    lines.push_back(t);
  }
  for (auto& [mark, t] : given) {
    t.fixedMark = std::any_of(out.rows.begin(), out.rows.end(), [&](const OpeningRow& r) { return r.fixedMark && r.mark == mark; });
    // Lane bugfix2 (コードレビュー 13): a mark fixed or given by hand that openings of different products have (one added
    // later to a fixed mark's line) says so too, as a worked-out mark does (K-09).
    std::map<std::string, int> products;
    for (const OpeningRow& r : out.rows)
      if (r.ownMark && r.mark == mark) ++products[r.product];
    if (products.size() > 1 && t.products.empty())
      for (const auto& [product, count] : products)
        t.products.push_back((product.empty() ? std::string("品番なし") : product) + "（" + std::to_string(count) + " か所）");
    lines.push_back(t);
  }
  auto order = [](const OpeningTypeRow& t) { return t.kind == "window" ? 0 : t.kind == "door" ? 1 : 2; };
  std::stable_sort(lines.begin(), lines.end(), [&](const OpeningTypeRow& a, const OpeningTypeRow& b) { return order(a) < order(b); });
  for (OpeningTypeRow& t : lines) {
    std::sort(t.sills.begin(), t.sills.end());
    out.types.push_back(std::move(t));
  }
  for (OpeningRow& r : out.rows)
    if (!r.ownMark && !r.forStair) r.mark = marks[keyOf(r)];  // (lane codereview14: a stair's took the mark of one as large)
  return out;
}

namespace {
RoomRow makeRoomRow(const Document& document, const RoomInfo& r) {
  RoomRow row;
  row.id = r.id;
  row.name = r.name;
  row.level = levelName(document, r.level);
  row.closed = r.closed;
  row.counted = r.closed && r.problem.empty();
  row.problem = r.problem;
  row.centreArea = r.centreArea;
  row.writtenAreaM2 = permitAreaValue(document, r.centreArea);  // lane tablefix 3
  row.innerKnown = r.innerKnown;
  row.innerArea = r.innerArea;
  row.innerPerimeter = r.innerPerimeter;
  row.at = r.at;
  if (const Object* marker = document.find(r.id)) {
    const RoomFinish finish = roomFinishOf(*marker);
    row.use = finish.use;
    row.floor = finish.floor;
    row.wall = finish.wall;
    row.ceiling = finish.ceiling;
    row.floorBase = finish.floorBase;  // lane sheetnotes
    row.wallBase = finish.wallBase;
    row.ceilingBase = finish.ceilingBase;
    row.skirting = finish.skirting;
    row.cornice = finish.cornice;
    row.fittings = finish.fittings;  // lane hlast
    row.ceilingHeight = finish.ceilingHeight;
    row.noCeiling = finish.noCeiling;  // docs/lanes/smallrules.md
    if (finish.slopedCeiling) {  // lane nobori4: the average under the ceiling as it follows the roofs
      if (const auto sloped = slopedCeiling(document, r, finish)) {
        row.ceilingSloped = true;
        row.ceilingHeight = std::round(sloped->average);
        row.ceilingAverage = sloped->average;  // lane lawsafe1: as compared with 2.1 m
        row.ceilingLowest = std::round(sloped->lowest);
        row.ceilingHighest = std::round(sloped->highest);
        row.ceilingVolume = sloped->volume;
      } else {  // lane lawsafe1: the height typed in is where it is cut off, not the average (令21条2項)
        row.ceilingHeight = 0.0;
        row.ceilingProblem = r.closed && r.innerKnown ? "勾配天井の上に屋根が無い" : "室の囲いが閉じていない";
      }
    }
    row.floorOffset = finish.floorOffset;
    row.useCode = finish.useCode;
    row.useName = finish.useName;
    row.ratioPart = finish.ratioPart;
    row.kindGiven = !finish.kind.empty();  // A3-5 (docs/lanes/energy2.md)
    row.kind = row.kindGiven ? finish.kind : guessRoomKind(r.name, finish.use);
    const nlohmann::json daylight = nlohmann::json::parse(attribute(*marker, "room_daylight"), nullptr, false);
    if (daylight.is_object()) {
      row.daylightKind = daylight.value("kind", std::string());
      row.daylightKindGiven = !row.daylightKind.empty();  // A3-5 (docs/lanes/intake.md)
      row.ventilation = daylight.value("ventilation", std::string());
      row.joinedWith = daylight.value("joined_with", std::string());
      row.fanM3h = daylight.value("fan_m3h", 0.0);
      row.fanUnit = daylight.value("fan_unit", std::string());
      row.ventMethod = daylight.value("vent_method", std::string());
      row.ventPressure = daylight.value("vent_pressure", std::string());
      row.ventCapacity = daylight.value("vent_capacity", std::string());
      row.ventCapacityBasis = daylight.value("vent_capacity_basis", std::string());
      row.hchoRoute = daylight.value("hcho_route", std::string());
      row.hchoShinkabe = daylight.value("hcho_shinkabe", std::string());
      row.fireRoom = daylight.value("fire_room", std::string());
      row.wholeHouse = daylight.value("whole_house", std::string());  // lane hdraw
      row.smokeExemption = daylight.value("smoke_exemption", std::string());  // lane smoke2
      row.smokeSource = daylight.value("smoke_source", std::string());
      if (daylight.contains("hcho_open_m2") && daylight.at("hcho_open_m2").is_number())
        row.hchoOpenM2 = daylight.at("hcho_open_m2").get<double>();
    }
    // A3-5 (docs/lanes/intake.md): not given: guessed from the room's kind and the main use.
    if (row.daylightKind.empty()) {
      const auto outline = projectOutline(document);
      const auto use = outline.find("main_use");
      row.daylightKind = guessDaylightKind(row.kind, use == outline.end() ? std::string() : use->second);
    }
  }
  return row;
}

bool facesRoomSegment(const RoomInfo& room, const OpeningRow& opening, double scale) {
  const double halfWidth = opening.width * scale / 2;
  // base499 (a wall moved 1 mm: 「室に入らない開口」 of windows nobody touched, in any house): the outline's corners join walls up to
  // 1 mm apart (RoomRegions), so a side may lean that much between its ends, and stand that much off the wall it is of.
  constexpr double kJoined = 1.0;
  const double maxOffset = opening.depth * scale + kJoined + tolerance::kLinear;
  const double nx = opening.normal.X(), ny = opening.normal.Y();
  for (std::size_t i = 0; i < room.centre.size(); ++i) {
    const auto& a = room.centre[i];
    const auto& b = room.centre[(i + 1) % room.centre.size()];
    const double dx = b.X() - a.X(), dy = b.Y() - a.Y();
    const double length = std::hypot(dx, dy);
    if (length <= tolerance::kLinear ||
        std::abs(dx * nx + dy * ny) > std::max(length * tolerance::kAngular, std::min(2 * kJoined, length * 0.01) + tolerance::kLinear)) continue;
    const double px = opening.center.X() - a.X(), py = opening.center.Y() - a.Y();
    const double along = (px * dx + py * dy) / length;
    const double offset = std::abs(px * dy - py * dx) / length;
    if (offset <= maxOffset && along - halfWidth >= -kJoined - tolerance::kLinear &&
        along + halfWidth <= length + kJoined + tolerance::kLinear) return true;
  }
  return false;
}
}  // namespace

bool namedAsVoid(const std::string& roomName) {
  // Lane bugfix3 (review 18): a 吹抜け written 「吹き抜け」「ふきぬけ」 is one too (only 「吹抜」 was read).
  for (const char* word : {"吹抜", "吹き抜", "吹きぬ", "ふきぬけ", "フキヌケ"}) {
    const auto at = roomName.find(word);
    if (at == std::string::npos) continue;
    // Lane codereview2: a room under one, or with one, has its floor: 「居間（上は吹抜け）」 (as the 矩計図 writes it), 「吹抜けのある居間」,
    // 「吹抜けリビング」. (「リビング吹抜け」 and 「玄関上吹抜け」 are the voids over them.)
    const std::string before = roomName.substr(0, at);
    for (const char* over : {"上は", "上が", "上部は", "上部が", "上：", "（上部", "(上部"})
      if (const std::string o = over; before.size() >= o.size() && before.compare(before.size() - o.size(), o.size(), o) == 0) return false;
    std::string after = roomName.substr(at + std::string(word).size());
    for (const char* tail : {"け", "ケ"})
      if (after.rfind(tail, 0) == 0) after.erase(0, std::string(tail).size());
    for (const char* room : {"の", "リビング", "ダイニング", "居間", "LD", "ＬＤ", "DK", "ＤＫ", "ホール", "玄関"})
      if (after.rfind(room, 0) == 0) return false;
    return true;
  }
  return false;
}

static RoomSchedule roomScheduleMade(const Document& document);
RoomSchedule roomSchedule(const Document& document) {  // lane perf7: worked out once while the model stays
  return document.keptButDevices<RoomSchedule>("room_schedule", [&] { return roomScheduleMade(document); });
}
static RoomSchedule roomScheduleMade(const Document& document) {
  RoomSchedule out;
  const std::vector<RoomInfo> rooms = Modeler::roomsIn(document);
  for (const RoomInfo& r : rooms) {
    RoomRow row = makeRoomRow(document, r);
    if (row.counted) {
      out.centreTotal += r.centreArea;
      if (r.innerKnown) out.innerTotal += r.innerArea;
      else ++out.innerMissing;
    } else {
      ++out.notCounted;
    }
    out.rows.push_back(std::move(row));
  }
  std::vector<RoomRow*> rows;  // lane housefix2: the 吹抜け over the rooms
  for (RoomRow& r : out.rows) rows.push_back(&r);
  addRoomVoids(rooms, rows);
  return out;
}

static RoomOpeningInputs roomOpeningsAloneMade(const Document& document) {
  const auto rooms = Modeler::roomsIn(document);
  RoomOpeningInputs out;
  out.openings = openingSchedule(document).rows;
  std::vector<bool> matched(out.openings.size(), false);
  std::map<ObjectId, std::vector<std::size_t>> byWall;
  for (std::size_t i = 0; i < out.openings.size(); ++i) byWall[out.openings[i].host].push_back(i);
  // Lane persona1b (F-17): the factors the model gives (docs/205), read only when an opening has none given.
  std::optional<std::map<std::string, double>> estimated;
  const auto estimateOf = [&](const OpeningRow& o) -> double {
    if (!estimated) {
      estimated.emplace();
      for (const DaylightFactorEstimate& e : daylightFactorEstimates(document))
        if (e.factor >= 0.0) (*estimated)[e.openingId] = e.factor;
    }
    const auto it = estimated->find(o.openingId);
    return it == estimated->end() ? -1.0 : it->second;
  };
  for (const auto& room : rooms) {
    RoomOpeningInput row{makeRoomRow(document, room), {}};
    if (row.room.counted) {
      const double floor = room.at.Z();
      const auto& levels = document.settings().levels;
      const auto next = std::upper_bound(levels.begin(), levels.end(), floor + tolerance::kLinear,
          [](double z, const FloorLevel& level) { return z < level.elevation; });
      double under = next != levels.end() ? next->elevation : 1e300;
      // Lane houses6a: under a 勾配天井 the room goes up to it: a 高窓 of the gable wall over the 桁 (over the next level) lights it.
      if (const Object* marker = document.find(room.id))
        if (const RoomFinish finish = roomFinishOf(*marker); finish.slopedCeiling)
          if (const auto sloped = slopedCeiling(document, room, finish)) under = std::max(under, sloped->floorZ + sloped->highest);
      for (const auto& wall : room.walls) {
        const auto openings = byWall.find(wall);
        if (openings == byWall.end()) continue;
        const auto* host = document.find(wall);
        const double scale = std::abs(document.worldTransform(*host).ScaleFactor());
        for (std::size_t i : openings->second) {
          const auto& opening = out.openings[i];
          if (opening.storeyZ() < floor - tolerance::kLinear ||
              opening.bottom + opening.height * scale > under + tolerance::kLinear ||
              !facesRoomSegment(room, opening, scale)) continue;
          // docs/lanes/permit-gaps.md: a door in an inner wall gives no daylight or air from outside (法 28 条).
          (opening.inner ? row.innerIndices : row.openingIndices).push_back(i);
          matched[i] = true;
        }
      }
      for (auto* list : {&row.openingIndices, &row.innerIndices}) {
        std::sort(list->begin(), list->end());
        list->erase(std::unique(list->begin(), list->end()), list->end());
      }
      for (std::size_t i : row.openingIndices) {
        const OpeningRow& o = out.openings[i];
        if (!o.noDaylight.empty()) row.noDaylightIndices.push_back(i);  // smallfix5: no daylight through it
        else if (o.daylightFactor >= 0.0) {
          row.daylightArea += o.daylightMm2() * o.daylightFactor;
          const double own = o.daylightFactor > 0.0 ? estimateOf(o) : -1.0;  // lane oneanswer1
          const bool over = own >= 0.0 && o.daylightFactor > own + 0.01;     // as inputDiffers
          row.modelDaylight += o.daylightMm2() * (over ? own : o.daylightFactor);
          row.factorsOverModel += over;
        }
        else ++row.factorsMissing;
        if (o.wholeDoorCounted() && o.daylightFactor > 0.0) {  // lane reviewfix1
          row.wholeDoorDaylight += o.daylightMm2() * o.daylightFactor;
          ++row.wholeDoors;
        }
        if (o.noDaylight.empty()) {  // lane persona1b (F-17)
          const double f = o.daylightFactor >= 0.0 ? o.daylightFactor : estimateOf(o);
          if (f >= 0.0) row.estimatedDaylight += o.daylightMm2() * std::min(f, 3.0);
          else ++row.estimatesMissing;
        }
        if (o.ventilationM2 >= 0.0) row.ventilationArea += o.ventilationM2 * 1e6;
        else ++row.ventilationMissing;
        // Lane persona1b (F-16): a 引違い (two sashes) opens one side: half its area, as a reference until one is given.
        if (o.ventilationM2 >= 0.0) row.estimatedVentilation += o.ventilationM2 * 1e6;
        else if (o.fitting.rfind("引違い", 0) == 0) row.estimatedVentilation += smallerHalfBetween(o.clearShape(), 0.0, o.height);  // lane slopewin1
        else ++row.ventilationEstimatesMissing;
      }
      // docs/lanes/roofparts1.md: the トップライト said to light this room, with the factor the person gave (令20条2項: 3.0 at
      // most). One without a factor is not counted (the table names it).
      if (const double sky = skylightDaylight(document, row.room.id, row.room.name); sky > 0.0) {
        row.daylightArea += sky;
        row.modelDaylight += sky;
        row.estimatedDaylight += sky;
      }
    }
    out.rooms.push_back(std::move(row));
  }
  {
    std::vector<RoomRow*> rows;  // lane housefix2: the 吹抜け over the rooms, as in roomSchedule
    for (RoomOpeningInput& r : out.rooms) rows.push_back(&r.room);
    addRoomVoids(rooms, rows);
  }
  for (std::size_t i = 0; i < matched.size(); ++i)
    if (!matched[i]) out.unmatched.push_back(i);
  // docs/211: rooms joined by fusuma / shoji and the like are one (法 28 条 4 項).
  for (RoomOpeningInput& a : out.rooms) {
    // Lane refbuild2: a room parted from others only by a line (no wall: nothing is shut off) is one room with them; so are
    // the rooms over a line from the one joined to it. A part with no marker: its floor is not known here: not evaluated.
    std::set<ObjectId> with;
    const auto spaceOf = [&](const ObjectId& id) {
      for (const RoomInfo& r : rooms) {
        if (r.id != id) continue;
        for (const auto& o : r.openTo) with.insert(o.id);
        if (r.openUnnamed) a.pairedCounted = false;
      }
    };
    spaceOf(a.room.id);
    const std::set<ObjectId> open = with;
    if (!a.room.joinedWith.empty())
      for (const RoomOpeningInput& b : out.rooms)
        if (b.room.id == a.room.joinedWith && b.room.joinedWith == a.room.id) {  // lane lawsafe1: 「二室」, each the other's
          with.insert(b.room.id);
          spaceOf(b.room.id);
        }
    with.erase(a.room.id);
    for (const RoomOpeningInput& b : out.rooms) {
      if (!with.count(b.room.id)) continue;
      a.pairedName += (a.pairedName.empty() ? "" : "・") + b.room.name;
      a.pairedFloor += b.room.centreArea;
      a.pairedCounted = a.pairedCounted && b.room.counted;
      a.pairedDaylight += b.daylightArea;
      a.pairedModelDaylight += b.modelDaylight;
      a.pairedFactorsOverModel += b.factorsOverModel;
      a.pairedWholeDoorDaylight += b.wholeDoorDaylight;
      a.pairedWholeDoors += b.wholeDoors;
      a.pairedVentilation += b.ventilationArea;
      a.pairedFactorsMissing += b.factorsMissing;
      a.pairedVentilationMissing += b.ventilationMissing;
      if (!open.count(b.room.id)) continue;
      a.openNames.push_back(b.room.name);
      a.openFloor += b.room.centreArea;
      a.openVentilation += b.ventilationArea;
      a.openVentilationMissing += b.ventilationMissing;
    }
  }
  return out;
}

static RoomOpeningInputs roomOpeningInputsMade(const Document& document) {
  RoomOpeningInputs out = roomOpeningsAlone(document);
  // docs/213: rooms served by one ventilation unit (令 20 条の 8 第 1 項第 1 号イ（2））; lane auditfix2: with the rooms on their
  // way to the exhaust, as every sheet and check counts them (VentilationUnits.h).
  const auto units = ventilationUnits(document);
  for (RoomOpeningInput& a : out.rooms) {
    if (!a.room.fanUnit.empty())
      for (const RoomOpeningInput& b : out.rooms)
        if (b.room.fanUnit == a.room.fanUnit && b.room.id != a.room.id) a.fanUnitOthers.push_back(b.room.name);
    const auto unit = std::find_if(units.begin(), units.end(), [&](const VentilationUnitNeed& u) {
      return std::find(u.rooms.begin(), u.rooms.end(), a.room.id) != u.rooms.end();
    });
    if (unit == units.end()) continue;
    a.fanUnitRequired = unit->required;
    a.fanUnitProblem = unit->problem;
    a.fanUnitAirflow = unit->airflow;
    a.fanUnitRoutes = unit->otherNames;
    a.fanUnitShared = unit->sharedNames;
    a.fanUnitSharedWith = unit->sharedWith;
    a.fanUnitGroupAirflow = unit->groupAirflow;
    a.fanUnitGroupRequired = unit->groupRequired;
    a.fanUnitCutOff = std::find(unit->cutOff.begin(), unit->cutOff.end(), a.room.id) != unit->cutOff.end();
  }
  return out;
}

std::string roomCeilingWords(const RoomRow& room) {
  if (room.noCeiling && room.ceilingHeight <= 0) return "天井なし";
  if (room.ceilingHeight <= 0) return "未入力";
  return (room.ceilingSloped ? "平均 " : "") + number(room.ceilingHeight, 0);
}

std::optional<double> requiredAirflow(const RoomRow& room) {
  if (room.daylightKind.empty() || room.daylightKind == "none" || !room.counted || room.ceilingHeight <= 0) return std::nullopt;
  // docs/lanes/vent2.md: 告示273号 第1・第2一 give their own n; 第2 二〜四 met: no mechanical ventilation needed.
  const HchoRouteResult route = hchoRouteResult(room);
  if (!route.mechanical) return std::nullopt;
  const double n = route.n ? *route.n : room.daylightKind == "dwelling" ? 0.5 : 0.3;
  if (!openVoidOf(room).empty()) return std::nullopt;  // lane housefix2
  return n * roomAirVolume(room);
}

std::string wholeDoorText(const RoomOpeningInput& input, const std::vector<OpeningRow>& openings) {
  std::string marks;
  for (const std::size_t i : input.openingIndices)
    if (i < openings.size() && openings[i].wholeDoorCounted() && openings[i].daylightFactor > 0.0)
      marks += (marks.empty() ? "" : "・") + (openings[i].mark.empty() ? openings[i].openingId : openings[i].mark);
  return marks.empty() ? marks : "扉 " + marks + " は戸の全面を採光に数えている（ガラスの部分の面積が未入力）";
}

std::string noDaylightText(const RoomOpeningInput& input, const std::vector<OpeningRow>& openings) {
  std::string out;
  for (const std::size_t i : input.noDaylightIndices) {
    if (i >= openings.size()) continue;
    const OpeningRow& o = openings[i];
    out += (out.empty() ? "" : "・") + (o.mark.empty() ? o.openingId : o.mark) + "（" + o.noDaylight + "）";
  }
  if (out.empty()) return out;
  // 法 28 条 1 項 (e-Gov API 2026-12-05): 「採光のための窓その他の開口部を設け、その採光に有効な部分の面積は…」; 令 20 条
  // 1 項: 「開口部ごとの面積に、それぞれ採光補正係数を乗じて得た面積を合計」. A door that lets no light through is read as
  // not such an opening.
  return "ガラスの無い扉 " + out + " は採光に数えない（法 28 条 1 項の「採光のための窓その他の開口部」に当たらないとして。換気には数える）";
}

RoomDaylightCheck roomDaylightCheck(const RoomOpeningInput& input) {
  RoomDaylightCheck out;
  const RoomRow& room = input.room;
  const auto m2 = [](double mm2) { return number(mm2 / 1e6, 2) + " m²"; };
  // docs/211: the mechanical ventilation (令 20 条の 8), whatever the windows give.
  const auto mechanical = [&] {
    if (room.daylightKind.empty()) {
      out.mechanicalState = "未入力";
      out.mechanicalText = "居室の区分を入れます。";
    } else if (room.daylightKind == "none") {
      out.mechanicalState = "対象外";
      out.mechanicalText = "居室でない室として入力されています。";
    } else if (!room.counted) {
      out.mechanicalState = "未評価";
      out.mechanicalText = "室の範囲（床面積）を読めません。";
    } else if (const HchoRouteResult route = hchoRouteResult(room); !route.mechanical) {
      // docs/lanes/vent2.md: 告示273号 第2 二〜四 (令第20条の8第2項): no mechanical ventilation needed when met.
      out.mechanicalState = route.state;
      out.mechanicalText = route.text;
    } else if (room.ceilingHeight <= 0) {
      // A route chosen that leaves the room needing mechanical ventilation: say why first.
      out.mechanicalState = route.state.empty() ? "未評価" : route.state;
      out.mechanicalText = (route.state.empty() ? std::string() : route.text) +
                           "天井高が無いので、必要有効換気量（床面積×天井高×回数）を出せません。室の天井高を入れます。";
    } else if (const std::string open = openVoidOf(room); !open.empty()) {  // lane housefix2
      out.mechanicalState = "未評価";
      out.mechanicalText = "この室の上の" + open + "の天井高が無いので、吹抜けを含めた気積と必要有効換気量を出せません。吹抜けの室の天井高を入れます。";
    } else {
      const double n = route.n ? *route.n : room.daylightKind == "dwelling" ? 0.5 : 0.3;
      const double required = n * roomAirVolume(room);  // lane housefix2: with the 吹抜け over it
      out.mechanicalRequiredM3h = required;
      const std::string voids = roomVoidWords(room);
      std::string need = "必要有効換気量 " + number(n, 1) + "×" + (voids.empty() ? "" : "（") + number(writtenRoomArea(room), 2) + "×" +
                         number(room.ceilingHeight / 1000, 2) + (voids.empty() ? "" : "＋" + voids + "）") + " = " + number(required, 1) + " m³/h（" +
                         (route.n ? route.text
                                  : std::string("令 20 条の 8 第 1 項第 1 号イ（1）、") +
                                        (room.daylightKind == "dwelling" ? "住宅等の居室 0.5" : "その他の居室 0.3")) +
                         "。床面積は壁芯）";
      if (!route.n && !route.state.empty()) need += "。" + route.text;  // a route chosen that does not hold
      if (!input.fanUnitOthers.empty() || !input.fanUnitRoutes.empty() || !input.fanUnitShared.empty() ||
          (!input.fanUnitProblem.empty() && room.fanM3h > 0)) {  // lane codereview3: a room on its way with no ceiling height is in none of them
        // docs/213: one unit for several rooms: its airflow against the sum of theirs (lane auditfix2: the rooms on the way
        // to the exhaust with them).
        std::string rooms = room.name;
        for (const auto& other : input.fanUnitOthers) rooms += "・" + other;
        for (const auto& other : input.fanUnitRoutes) rooms += "・" + other;
        const std::string unit = (room.fanUnit.empty() ? std::string("この室の換気設備") : "換気設備「" + room.fanUnit + "」") + "（" + rooms + "）";
        if (!input.fanUnitProblem.empty()) {
          out.mechanicalState = "未評価";
          out.mechanicalText = need + "。" + unit + "：" + input.fanUnitProblem + "。";
        } else if (input.fanUnitAirflow < 0) {
          out.mechanicalState = "要確認";
          out.mechanicalText = need + "。" + unit + "：室ごとに違う有効換気量が入っています。1台の量にそろえます。";
        } else if (input.fanUnitAirflow == 0) {
          out.mechanicalState = "未入力";
          out.mechanicalText = need + "。" + unit + "の必要有効換気量の合計 " + number(input.fanUnitRequired, 1) +
                               " m³/h。設備の有効換気量を入れます。";
        } else {
          const bool group = input.fanUnitGroupAirflow > 0;
          const bool together = !group || input.fanUnitGroupAirflow + 1e-9 >= input.fanUnitGroupRequired;
          const bool open = !input.fanUnitShared.empty() && !group;  // lane codereview2: rooms shared with a unit that has no airflow yet
          out.mechanicalState = input.fanUnitAirflow + 1e-9 < input.fanUnitRequired || !together ? "参考値を外れる" : open ? "未評価" : "参考値内";
          out.mechanicalText = "有効換気量 " + number(input.fanUnitAirflow, 1) + " m³/h／" + unit + "の必要有効換気量の合計 " +
                               number(input.fanUnitRequired, 1) + " m³/h（令 20 条の 8 第 1 項第 1 号イ（2）" +
                               (input.fanUnitRoutes.empty() && input.fanUnitShared.empty()
                                    ? std::string()
                                    : std::string("。経路の廊下などは令 20 条の 7 第 1 項第 1 号の括弧書きで居室に含む")) + "）。";
          if (group) {
            std::string shared, with;
            for (const auto& s : input.fanUnitShared) shared += (shared.empty() ? "" : "・") + s;
            for (const auto& w : input.fanUnitSharedWith) with += (with.empty() ? "" : "・") + w;
            out.mechanicalText += shared + " は " + with + " とも経路でつながるので、合わせた有効換気量 " + number(input.fanUnitGroupAirflow, 1) +
                                  " m³/h と必要量の合計 " + number(input.fanUnitGroupRequired, 1) + " m³/h でも比べます" + (together ? "。" : "：足りません。");
          }
          if (open) {
            std::string shared;
            for (const auto& s : input.fanUnitShared) shared += (shared.empty() ? "" : "・") + s;
            out.mechanicalText += shared + " を共に受け持つ設備の有効換気量か必要量が決まらないので、合わせて比べていません。";
          }
          out.mechanicalText += "この室の" + need;
        }
      } else if (room.fanM3h <= 0) {
        out.mechanicalState = "未入力";
        out.mechanicalText = need + "。換気設備の有効換気量を入れます（1台で複数の室をまかなう時は、室に同じ換気設備の名前を入れると合計と比べます）。";
      } else {
        out.mechanicalState = room.fanM3h + 1e-9 >= required ? "参考値内" : "参考値を外れる";
        out.mechanicalText = "有効換気量 " + number(room.fanM3h, 1) + " m³/h／" + need;
      }
      if (route.state == "要確認" && out.mechanicalState == "参考値内") out.mechanicalState = "要確認";
      if (input.fanUnitCutOff) {  // lane review10: enough air, but none of it from this room as drawn
        if (out.mechanicalState == "参考値内") out.mechanicalState = "要確認";
        out.mechanicalText += "。要確認：平面図では、この室から 24 時間換気の排気まで空気の通り道（アンダーカット等）が届いていません";
      }
    }
  };
  mechanical();
  if (!room.counted || !input.pairedCounted) {
    out.daylightState = out.ventilationState = "未評価";
    out.daylightText = out.ventilationText = room.counted && room.joinedWith.empty()
        ? "室を分ける線の向こうに、室の印が無い所か、範囲を読めない室があります（壁が無いので一つの室として照らします）。そこに室を置きます。"
        : "室の範囲（床面積）を読めません。";
    return out;
  }
  // 法 28 条 4 項: a room joined to another by fusuma / shoji is one with it; lane refbuild2: so is one with no wall between.
  const bool paired = !input.pairedName.empty();
  const double floor = room.centreArea + (paired ? input.pairedFloor : 0.0);
  const double daylight = input.daylightArea + (paired ? input.pairedDaylight : 0.0);
  const double ventilationArea = input.ventilationArea + (paired ? input.pairedVentilation : 0.0);
  const int factorsMissing = input.factorsMissing + (paired ? input.pairedFactorsMissing : 0);
  const int ventilationMissing = input.ventilationMissing + (paired ? input.pairedVentilationMissing : 0);
  std::string together = paired ? "（" + input.pairedName + " と一室として" + (room.joinedWith.empty() ? "" : "、法 28 条 4 項") + "）" : std::string();
  if (!input.openNames.empty()) {
    std::string names;
    for (const auto& n : input.openNames) names += (names.empty() ? "" : "・") + n;
    together += "（" + names + " とは線で分けただけで壁・建具が無いので、別の室としては照らさない）";
  }
  const std::string candidates = "開口候補 " + std::to_string(input.openingIndices.size()) + (paired ? "＋一続きの室の候補" : "") +
                                 (input.innerIndices.empty() ? std::string()
                                                             : "（外気に面しない室の中の戸など " + std::to_string(input.innerIndices.size()) +
                                                                   " は数えない）");
  // smallfix5: the doors without glass, named (the text has no openings list of its own).
  const std::string noDaylight = input.noDaylightIndices.empty()
                                     ? std::string()
                                     : "。ガラスの無い扉 " + std::to_string(input.noDaylightIndices.size()) +
                                           " は採光に数えない（法 28 条 1 項の「採光のための窓その他の開口部」に当たらないとして。換気には数える）";
  if (room.daylightKind.empty()) {
    out.daylightState = out.ventilationState = "未入力";
    out.daylightText = out.ventilationText = "居室の区分（住宅の居住のための居室／その他の居室／居室でない）を入れます。";
    return out;
  }
  if (room.daylightKind == "none") {
    out.daylightState = out.ventilationState = "対象外";
    out.daylightText = out.ventilationText = "居室でない室として入力されています（法 28 条の対象外として扱う）。";
    return out;
  }
  // Daylight.
  if (room.daylightKind == "other") {
    out.daylightState = "未評価";
    out.daylightText = "住宅の居住のための居室以外の居室は、令 19 条 3 項の表の種類で割合が違います（1/5〜1/10）。ここでは照らしていません。";
  } else if (factorsMissing > 0) {
    out.daylightState = "未評価";
    out.daylightText = candidates + " のうち、採光補正係数が無い開口 " + std::to_string(factorsMissing) +
                       "。開口ごとに、隣地境界線などまでの距離から求めた係数（令 20 条）と根拠を入れます" + noDaylight + "。";
    // Lane persona1b (F-17): what the factors the model gives come to (the same values the 避難施設 row uses): the
    // person sees where the room stands, and that one button puts them in (the stage's row 「採光補正係数（モデルから）」).
    if (!paired && input.estimatesMissing == 0) {
      const double required = floor / 7.0;
      out.daylightText += "参考：モデルから求めた係数（令 20 条、上限 3.0）で、採光に有効な面積 " + m2(input.estimatedDaylight) +
                          "／床面積 " + m2(floor) + " の 1/7 = " + m2(required) +
                          (input.estimatedDaylight + 1e-6 >= required ? "（足りる見込み）" : "（足りない見込み）") +
                          "。申請図の工程 4 の「採光補正係数（モデルから）」の行の「計算した係数を開口に入れる」で入り、確かめた係数で判定します。";
    }
  } else {
    const double required = floor / 7.0;
    out.daylightState = daylight + 1e-6 >= required ? "参考値内" : "参考値を外れる";
    // Lane reviewfix1 (review10 §2 の 2): enough only with a door's panels and frame counted as glass: to be looked at.
    const double whole = input.wholeDoorDaylight + (paired ? input.pairedWholeDoorDaylight : 0.0);
    const int doors = input.wholeDoors + (paired ? input.pairedWholeDoors : 0);
    const bool leans = whole > 0.0 && daylight + 1e-6 >= required && daylight - whole + 1e-6 < required;
    if (leans) out.daylightState = "要確認";
    // Lane oneanswer1: enough only by a factor given larger than the model's: to be confirmed, as the wall quantity's inputs.
    const int over = input.factorsOverModel + (paired ? input.pairedFactorsOverModel : 0);
    const double own = input.modelDaylight + (paired ? input.pairedModelDaylight : 0.0);
    const bool byModelShort = over > 0 && daylight + 1e-6 >= required && own + 1e-6 < required;
    if (byModelShort) out.daylightState = "要確認";
    out.daylightText = "採光に有効な面積 " + m2(daylight) + "／床面積 " + m2(floor) + " の 1/7 = " + m2(required) + together +
                       "（" + candidates + "、令 19 条 3 項 表（三）。大臣の定める措置による 1/10 までの緩和は見ていない" + noDaylight + "）";
    if (over > 0)
      out.daylightText += "。採光補正係数の入力がモデルの寸法から出した値より大きい開口 " + std::to_string(over) + " か所" +
                          (byModelShort ? "：モデルの値にすると " + m2(own) + " で足りない。係数を入れ直すか、測り方の根拠を確かめる"
                                        : "（モデルの値にしても" + std::string(daylight + 1e-6 >= required ? "足りる" : "足りない") + "）");
    if (doors > 0)
      out.daylightText += "。扉 " + std::to_string(doors) + " か所は戸の全面を数えている（ガラスの部分の面積が未入力）" +
                          (leans ? "。扉を除くと " + m2(daylight - whole) + " で足りない：ガラスの面積を入れて確かめる" : "。扉を除いても足りる・足りないは変わらない");
  }
  // Ventilation.
  if (room.ventilation == "equipment") {
    out.ventilationState = "換気設備";
    out.ventilationText = "換気設備を設ける室として入力されています（法 28 条 2 項ただし書き）。設備の技術的基準は未評価です。";
  } else if (ventilationMissing > 0 && !(floor > 0 && ventilationArea > 0 && ventilationArea + 1e-6 >= floor / 20.0)) {  // lane wallsfirst2: enough without the ones not given
    out.ventilationState = "未評価";
    out.ventilationText = candidates + " のうち、換気に有効な面積が無い開口 " + std::to_string(ventilationMissing) +
                          "。開けられる部分の面積（引違いなら片側分など）を入れます。";
    // Lane persona1b (F-16): with the 引違い windows counted as one side, where the room would stand.
    if (!paired && input.ventilationEstimatesMissing == 0) {
      const double required = floor / 20.0;
      out.ventilationText += "参考：引違いの窓を片側分（幅×高さ÷2）で数えると、換気に有効な面積 " + m2(input.estimatedVentilation) +
                             "／床面積 " + m2(floor) + " の 1/20 = " + m2(required) +
                             (input.estimatedVentilation + 1e-6 >= required ? "（足りる見込み）" : "（足りない見込み）") +
                             "。確かめた面積を開口の「換気」に入れると判定します。";
    }
  } else {
    const double required = floor / 20.0;
    out.ventilationState = ventilationArea + 1e-6 >= required ? "参考値内" : "参考値を外れる";
    out.ventilationText = "換気に有効な面積 " + m2(ventilationArea) + "／床面積 " + m2(floor) + " の 1/20 = " + m2(required) + together +
                          "（法 28 条 2 項）" + (ventilationMissing > 0 ? "。換気に有効な面積が無い開口 " + std::to_string(ventilationMissing) + " は 0 として数えていません" : "");
  }
  return out;
}

// --- docs/205: the daylight factor (採光補正係数) worked out from the model ---------------------
namespace {
// Where a horizontal ray from `from` along `dir` (plan) first meets the outline: its distance and
// the edge (index of its first point); none when it does not leave through an edge.
std::optional<std::pair<double, std::size_t>> rayToOutline(const gp_Pnt& from, const gp_Dir& dir,
                                                           const std::vector<gp_Pnt>& outline) {
  std::optional<std::pair<double, std::size_t>> best;
  const std::size_t n = outline.size();
  for (std::size_t i = 0; i < n; ++i) {
    const gp_Pnt& a = outline[i];
    const gp_Pnt& b = outline[(i + 1) % n];
    const double ex = b.X() - a.X(), ey = b.Y() - a.Y();
    const double den = dir.X() * ey - dir.Y() * ex;
    if (std::abs(den) < 1e-12) continue;
    const double wx = a.X() - from.X(), wy = a.Y() - from.Y();
    const double t = (wx * ey - wy * ex) / den;              // along the ray
    const double s = (wx * dir.Y() - wy * dir.X()) / den;    // along the edge
    if (t <= 1e-6 || s < -1e-9 || s > 1 + 1e-9) continue;
    if (!best || t < best->first) best = std::make_pair(t, i);
  }
  return best;
}

// The objects that make up the building (what can stand over an opening).
bool buildingPart(const Object& o) {
  const std::string k = attribute(o, "kind");
  return k == "wall" || k == "roof" || k == "slab" || k == "balcony" || k == "canopy" || k == "stair" ||
         k == "column" || k == "beam" || k == "ceiling";
}

struct PartShape {
  const Object* object = nullptr;
  TopoDS_Shape shape;
  Bnd_Box box;
  // Lane perf4: the shape read into OCCT's ray tool once, for all the rays asked of it (reading it in is the slow part).
  IntCurvesFace_ShapeIntersector& rays() const {
    if (!loaded) {
      loaded = std::make_shared<IntCurvesFace_ShapeIntersector>();
      loaded->Load(shape, 1e-4);
    }
    return *loaded;
  }
  mutable std::shared_ptr<IntCurvesFace_ShapeIntersector> loaded;
};

// The highest point of the building over plan point (x, y) above `zMin`, and what it is.
std::optional<std::pair<double, const Object*>> highestOver(const std::vector<PartShape>& parts, double x, double y,
                                                            double zMin) {
  std::optional<std::pair<double, const Object*>> top;
  for (const PartShape& p : parts) {
    double x0, y0, z0, x1, y1, z1;
    p.box.Get(x0, y0, z0, x1, y1, z1);
    if (x < x0 || x > x1 || y < y0 || y > y1 || z1 <= zMin) continue;
    if (top && z1 <= top->first) continue;
    IntCurvesFace_ShapeIntersector& cut = p.rays();
    cut.Perform(gp_Lin(gp_Pnt(x, y, zMin), gp::DZ()), 0.0, z1 - zMin + 1.0);
    if (!cut.IsDone()) continue;
    for (int i = 1; i <= cut.NbPnt(); ++i) {
      const double z = cut.Pnt(i).Z();
      if (z > zMin + 1e-6 && (!top || z > top->first)) top = std::make_pair(z, p.object);
    }
  }
  return top;
}

// Does a horizontal ray from `from` along `dir` meet any wall but `host` (within `reach`)?
bool meetsAnotherWall(const std::vector<PartShape>& parts, const ObjectId& host, const gp_Pnt& from, const gp_Dir& dir,
                      double reach) {
  for (const PartShape& p : parts) {
    if (p.object->id == host || attribute(*p.object, "kind") != "wall") continue;
    IntCurvesFace_ShapeIntersector& cut = p.rays();
    cut.Perform(gp_Lin(from, dir), 1.0, reach);
    if (cut.IsDone() && cut.NbPnt() > 0) return true;
  }
  return false;
}

// Lane handcheck1: which sides of a wall meet no other wall, at every height given (its middle or the opening's centre, its
// foot, its top). Walls met on both sides: an upper wall over a 下屋's gable (only the rays near its foot run into the
// gable) is an outer wall all the same. From the middle up, every 200 mm (past a window straight across), its outer side
// meets nothing; a partition meets the walls across on both sides there too.
std::pair<bool, bool> clearSides(const std::vector<PartShape>& parts, const ObjectId& host, const gp_Pnt& at, const gp_Dir& normal,
                                 const std::vector<double>& asked) {
  // Lane blankwalk5: a long wall raised to a 下屋's roof at one end has the upper storey's wall standing on it elsewhere: a height
  // that lies in that upper wall is not this wall's there (the line would start inside it, met on both sides).
  std::vector<double> heights = asked;
  if (const auto own = std::find_if(parts.begin(), parts.end(), [&](const PartShape& p) { return p.object->id == host; }); own != parts.end()) {
    const double foot = own->box.CornerMin().Z();
    heights.erase(std::remove_if(heights.begin(), heights.end(), [&](double z) {
      return std::any_of(parts.begin(), parts.end(), [&](const PartShape& p) {
        return p.object->id != host && attribute(*p.object, "kind") == "wall" && p.box.CornerMin().Z() > foot + 1000.0 && !p.box.IsOut(gp_Pnt(at.X(), at.Y(), z));
      });
    }), heights.end());
    if (heights.empty()) heights = asked;
  }
  const auto clear = [&](const gp_Dir& dir, const std::vector<double>& zs) {
    return std::none_of(zs.begin(), zs.end(), [&](double z) { return meetsAnotherWall(parts, host, gp_Pnt(at.X(), at.Y(), z), dir, 1e6); });
  };
  const std::pair<bool, bool> sides{clear(normal, heights), clear(normal.Reversed(), heights)};
  if (sides.first || sides.second || heights.size() < 3) return sides;
  std::vector<double> upper;
  for (double z = heights[0]; z < heights[2]; z += 200.0) upper.push_back(z);
  upper.push_back(heights[2]);
  const std::pair<bool, bool> over{clear(normal, upper), clear(normal.Reversed(), upper)};
  return over.first && over.second ? std::pair<bool, bool>{false, false} : over;  // open both ways over its foot: not told
}

// Lane codereview20: a wall with other walls on both sides that faces outside all the same: one of a コの字's or a 中庭's,
// with the other wing across. Lane drawreview7b: told by what is beside it (OpenAir): a partition beside a part of the house
// with no room made yet is none. `undecided`: no roof to tell by.
struct OuterSides {
  bool plus = false, minus = false, undecided = false;
};
OuterSides outerSides(const Document& document, OpenAir& air, const std::vector<PartShape>& parts, const ObjectId& host, const gp_Pnt& at,
                      const gp_Dir& normal, const std::vector<double>& heights) {
  const std::pair<bool, bool> sides = clearSides(parts, host, at, normal, heights);
  OuterSides out{sides.first, sides.second, false};
  const Object* wall = document.find(host);
  if (!wall) return out;
  if (sides.first && sides.second) {
    // Lane blankwalk5: no wall met on either side: the line runs out through a large opening across (an 掃き出し窓 from the floor
    // up). What is beside the wall tells it, as for a court's.
    const Bnd_Box own = document.worldBounds(*wall);
    if (own.IsVoid()) return out;
    const double foot = own.CornerMin().Z();
    const Beside plus = air.beside(at, normal, foot), minus = air.beside(at, normal.Reversed(), foot);
    if (plus == Beside::Inside && minus == Beside::Inside) out.plus = out.minus = false;  // a partition
    else if ((plus == Beside::Outside) != (minus == Beside::Outside)) out.plus = plus == Beside::Outside, out.minus = !out.plus;
    return out;
  }
  if (sides.first || sides.second) return out;
  const auto type = construction::wallType(attribute(*wall, "wall_type"));
  if (type && !type->exterior) return out;
  const Bnd_Box box = document.worldBounds(*wall);
  if (box.IsVoid()) return out;
  const double foot = box.CornerMin().Z();
  const auto outside = Modeler::exteriorWallNormal(document, *wall);
  if (outside && std::abs(outside->Dot(normal)) < 0.9) return out;
  const bool mayPlus = !outside || outside->Dot(normal) > 0, mayMinus = !outside || !mayPlus;
  const Beside plus = mayPlus ? air.beside(at, normal, foot) : Beside::Inside;
  const Beside minus = mayMinus ? air.beside(at, normal.Reversed(), foot) : Beside::Inside;
  if (plus == Beside::Undecided || minus == Beside::Undecided) out.undecided = plus != Beside::Outside && minus != Beside::Outside;
  else out.plus = plus == Beside::Outside && minus == Beside::Inside, out.minus = minus == Beside::Outside && plus == Beside::Inside;
  return out;
}

// How far the nearest wall across is from `from` along `dir`, at any of the heights; and which.
std::optional<std::pair<double, const Object*>> wallAcross(const std::vector<PartShape>& parts, const ObjectId& host, const gp_Pnt& from,
                                                           const gp_Dir& dir, double zMin, double zMax, double reach) {
  std::optional<std::pair<double, const Object*>> out;
  for (const PartShape& p : parts) {
    if (p.object->id == host || attribute(*p.object, "kind") != "wall") continue;
    IntCurvesFace_ShapeIntersector& cut = p.rays();
    for (double z = zMin; z < zMax; z += 200.0) {
      cut.Perform(gp_Lin(gp_Pnt(from.X(), from.Y(), z), dir), 1.0, reach);
      if (!cut.IsDone()) continue;
      for (int i = 1; i <= cut.NbPnt(); ++i)
        if (!out || cut.WParameter(i) < out->first) out = std::make_pair(cut.WParameter(i), p.object);
    }
  }
  return out;
}
}  // namespace

namespace {
std::optional<std::pair<double, const Object*>> lowestOver(const std::vector<PartShape>& parts, const ObjectId& host,
                                                           double x, double y, double zMin, double reach);
}  // namespace

static std::vector<DaylightFactorEstimate> daylightFactorEstimatesMade(const Document& document) {
  std::vector<DaylightFactorEstimate> out;
  // Lane ifix (例題I 誤-7): where the vertical distance is measured to (drawingChoices "daylight_height").
  const bool underside = drawingChoices(document).daylightHeight == "underside";
  const auto& site = document.settings().siteBoundary;
  std::string zone;
  if (site)
    if (const Object* outlineObject = document.find(site->outline)) zone = attribute(*outlineObject, "use_zone");
  const auto geometry = site ? document.siteBoundaryGeometry(site->outline) : Result<SiteBoundaryGeometry>::failure("");
  // docs/369: every road of the site (an opening of a corner site faces one or the other).
  std::vector<SiteRoadEdge> roads;
  if (geometry) roads = document.siteRoadEdges(*geometry);
  std::vector<PartShape> parts;
  for (const Object& o : document.objects()) {
    // Lane baywindow: a bay window (出窓) is a part of the building over its opening too (令20条2項1号: 開口部の直上に
    // ある建築物の各部分); it is no wall, so the opening behind it still faces outside.
    if (o.shape.IsNull() || !(buildingPart(o) || attribute(o, "kind") == "baywindow") || !document.isVisible(o.id)) continue;
    PartShape p{&o, document.worldShape(o), document.worldBounds(o)};
    if (!p.box.IsVoid()) parts.push_back(std::move(p));
  }
  OpenAir air(document);
  for (const OpeningRow& row : openingSchedule(document).rows) {
    DaylightFactorEstimate e;
    e.host = row.host;
    e.openingId = row.openingId;
    e.index = row.index;
    e.mark = row.mark;
    if (!site || !geometry) {
      e.problem = "敷地境界がありません（配置図の敷地境界を登録します）";
      out.push_back(e);
      continue;
    }
    if (zone.empty()) {
      e.problem = "用途地域の区分が未入力です（申請 › 敷地・配置図 › 用途地域の区分...。AI は set_site_zone）";
      out.push_back(e);
      continue;
    }
    // Lane smallfix9 (ifix §4 の 6): an opening of an inner wall (the opening schedule's WD / WW: an inner build-up, or
    // rooms on its two sides) faces no outside air, whatever the rays below meet. They read only walls, at three
    // heights: an inner door in line with the entrance door, its host wall fitted up to the roof (its top ray over the
    // outer wall's top), was read as facing the road beyond. The overhang check (overhangChecks) skips these too.
    if (row.inner) {
      e.problem = "内壁の開口です（建具表で内壁の建具：外気に面しません）";
      out.push_back(e);
      continue;
    }
    // Outwards: the side where a level ray from the opening's centre meets no other wall.
    gp_Pnt centre = row.center;
    // Lane slopewin1: 「開口部の中心」 of a shape that is no rectangle is not in the article: the height of the middle of its
    // area, never over the rectangle's round it (further down: the smaller factor); said on the estimate.
    if (row.shape().raked()) centre.SetZ(row.bottom + std::min(row.shape().centroid(), row.height / 2));
    const gp_Dir n = row.normal;
    // (At the centre's height, and near the host's foot and top: a ray through another opening
    // straight across would meet nothing at one height only.)
    const Object* hostObject = document.find(row.host);
    const Bnd_Box hostBox = hostObject ? document.worldBounds(*hostObject) : Bnd_Box();
    std::vector<double> heights{centre.Z()};
    if (!hostBox.IsVoid()) {
      heights.push_back(hostBox.CornerMin().Z() + 50.0);
      heights.push_back(hostBox.CornerMax().Z() - 50.0);
    }
    const auto [plus, minus, undecided] = outerSides(document, air, parts, row.host, centre, n, heights);
    if (plus == minus) {
      e.problem = undecided ? kUndecidedSide : plus ? "外側を決められません（両側にほかの壁がありません）" : "内壁の開口です（両側にほかの壁があります）";
      out.push_back(e);
      continue;
    }
    const gp_Dir outward = plus ? n : n.Reversed();
    // The outer face of the wall at the opening (the centre is on the face it was cut from).
    const gp_Pnt face = plus ? centre : centre.Translated(gp_Vec(outward) * row.depth);
    const auto hit = rayToOutline(gp_Pnt(face.X(), face.Y(), 0), gp_Dir(outward.X(), outward.Y(), 0), geometry->vertices);
    if (!hit) {
      e.problem = "開口から外へ伸ばした線が敷地境界に当たりません（建物が敷地の外にある、など）";
      out.push_back(e);
      continue;
    }
    double reach = hit->first;
    const auto roadOf = [&](std::size_t edge) {
      const SiteRoad* found = nullptr;
      const gp_Pnt& a = geometry->vertices[edge];
      const gp_Pnt& b = geometry->vertices[(edge + 1) % geometry->vertices.size()];
      const auto same = [](const gp_Pnt& p, const gp_Pnt& q) { return std::hypot(p.X() - q.X(), p.Y() - q.Y()) < 1.0; };
      for (const auto& r : roads)
        if ((same(a, r.edge[0]) && same(b, r.edge[1])) || (same(a, r.edge[1]) && same(b, r.edge[0]))) found = r.road;
      return found;
    };
    const SiteRoad* facing = roadOf(hit->second);
    e.facesRoad = facing != nullptr;
    if (e.facesRoad) {
      if (facing->widthMm <= 0) {
        e.problem = "道路に面しますが、道路の幅員が未入力です（反対側の境界線まで測れません）";
        out.push_back(e);
        continue;
      }
      reach += facing->widthMm;  // to the far side of the road (令 20 条 2 項 1 号)
    }
    // Lane codereview20: 「当該建築物の他の部分」の対向部まで (the same 号): the other wing across a court, nearer than the
    // boundary. Its eaves, where they come out towards the opening (the nearer: the smaller factor).
    const Object* across_ = nullptr;
    if (const double top = hostBox.IsVoid() ? centre.Z() + 1.0 : hostBox.CornerMax().Z() - 50.0; top > centre.Z())
      if (const auto wall = wallAcross(parts, row.host, face, outward, centre.Z(), top, hit->first)) {
        reach = wall->first, across_ = wall->second;
        bool open = false;
        for (double d = 1.0; d < wall->first; d += 10.0) {
          const gp_Pnt p = face.Translated(gp_Vec(outward) * d);
          const auto over = highestOver(parts, p.X(), p.Y(), centre.Z());
          if (!over) open = true;
          else if (open) {
            reach = std::max(1.0, d - 10.0), across_ = over->second;  // (never under the eaves themselves)
            break;
          }
        }
        e.facesRoad = false;
      }
    // 令 20 条 2 項 1-3 号.
    const double a = zone == "residential" ? 6.0 : zone == "industrial" ? 8.0 : 10.0;
    const double b = zone == "residential" ? 1.4 : 1.0;
    const double far = zone == "residential" ? 7000.0 : zone == "industrial" ? 5000.0 : 4000.0;
    // The factor of a ratio measured over `horizontal` (イ・ロ・ハ, the veranda and the cap, as written out below).
    const auto factorOf = [&](double ratio, double horizontal) {
      const double f = std::max(ratio * a - b, e.facesRoad || horizontal >= far ? 1.0 : 0.0);
      return std::min(3.0, row.veranda ? f * 0.7 : f);
    };
    // Over the opening's width (its ends and middle), every 100 from the face out: the part of the
    // building highest above the opening's centre, and the smallest horizontal / vertical.
    const gp_Vec along(gp_Vec(0, 0, 1).Crossed(gp_Vec(outward)));
    const double half = std::max(0.0, row.width / 2 - 1.0);
    struct Smallest {
      bool found = false;
      double s = 0.0, d = 0.0, horizontal = 0.0, vertical = 0.0, ratio = 0.0;
      const Object* part = nullptr;
      gp_Pnt top;
    };
    const auto at = [&](double s, double d) { return face.Translated(gp_Vec(outward) * d + along * s); };
    const auto look = [&](Smallest& best, double s, double d, double to) {
      const gp_Pnt p = at(s, d);
      // Lane ifix (誤-7): "underside" takes, at each point, the lowest face above the opening of the parts other than
      // its own wall (the roof's, the eaves' and canopies' undersides); by default the highest point (令20条2項1号:
      // each part's points, the smallest ratio).
      const auto top = underside ? lowestOver(parts, row.host, p.X(), p.Y(), centre.Z(), 20000.0)
                                 : highestOver(parts, p.X(), p.Y(), centre.Z());
      if (!top) return;
      const double horizontal = to - d, vertical = top->first - centre.Z();
      if (vertical <= 1.0) return;
      const double ratio = horizontal / vertical;
      if (!best.found || ratio < best.ratio)
        best = {true, s, d, horizontal, vertical, ratio, top->second, gp_Pnt(p.X(), p.Y(), top->first)};  // top: lane sitedraw
    };
    const auto plumb = [&](Smallest& best, const std::vector<double>& across, double to) {
      for (const double s : across)
        for (double d = -1.0; d < std::min(to, 6000.0); d += 100.0) look(best, s, d, to);  // -1: the host wall itself
      // The 100 mm steps stop up to 100 short of a part's edge (an eave's tip): the horizontal distance read long, the factor
      // on the light side (例題H A-04: 1,166 for 1,110). Found again round the best, to 0.1 mm.
      if (best.found && best.d > 0.0)
        for (const double step : {10.0, 1.0, 0.1}) {
          const double from = best.d, s = best.s;
          for (int k = -10; k <= 10; ++k)
            if (const double d = from + k * step; k != 0 && d >= -1.0 && d < to) look(best, s, d, to);
        }
    };
    // Lane lawsafe1: the parts set back from the plumb line over the opening too (令20条2項1号 「後退し」: an upper storey over a
    // 下屋). Taken only where the factor comes out smaller, and a ray is cast only where a part's box says it could: a house
    // with nothing set back is measured as it was.
    const auto smaller = [&](const Smallest& best, double horizontal, double vertical) {
      return vertical > 1.0 && horizontal / vertical < best.ratio &&
             factorOf(horizontal / vertical, horizontal) < factorOf(best.ratio, best.horizontal) - 1e-9;
    };
    const auto setBack = [&](Smallest& best, const std::vector<double>& across, double to) {
      if (!best.found) return;
      for (const double s : across) {
        const gp_Pnt from = at(s, 0.0);
        std::vector<const PartShape*> behind;
        std::set<double> depths;
        for (const PartShape& p : parts) {
          double x0, y0, z0, x1, y1, z1;
          p.box.Get(x0, y0, z0, x1, y1, z1);
          double nearest = 1e300, farthest = -1e300, left = 1e300, right = -1e300;
          for (const double x : {x0, x1})
            for (const double y : {y0, y1}) {
              const gp_Vec v(x - from.X(), y - from.Y(), 0);
              const double depth = -v.Dot(gp_Vec(outward)), side = v.Dot(along);
              nearest = std::min(nearest, depth), farthest = std::max(farthest, depth);
              left = std::min(left, side), right = std::max(right, side);
            }
          if (farthest <= 1.0 || left > 0.0 || right < 0.0) continue;
          // To the undersides: the wall's own roof is measured at its eaves (above), its ceilings are not over the opening.
          if (underside && nearest <= 1.0) continue;
          const double start = std::max(nearest, 1.0);
          if (!smaller(best, to + start, z1 - centre.Z())) continue;
          behind.push_back(&p);
          depths.insert(start + 0.5);
          for (double t = 1.0 + 100.0 * std::ceil((start - 1.0) / 100.0); t <= farthest && smaller(best, to + t, z1 - centre.Z()); t += 100.0)
            depths.insert(t);
        }
        const auto lookBack = [&](double t) {
          const gp_Pnt p = at(s, -t);
          double highest = -1e300;  // of the boxes there
          for (const PartShape* part : behind) {
            double x0, y0, z0, x1, y1, z1;
            part->box.Get(x0, y0, z0, x1, y1, z1);
            if (p.X() >= x0 && p.X() <= x1 && p.Y() >= y0 && p.Y() <= y1) highest = std::max(highest, z1);
          }
          if (!smaller(best, to + t, highest - centre.Z())) return;
          std::optional<std::pair<double, const Object*>> top;
          for (const PartShape* part : behind) {
            const std::vector<PartShape> one{(part->rays(), *part)};  // read in once: the copy shares it
            const auto z = underside && attribute(*part->object, "kind") != "wall"
                               ? lowestOver(one, row.host, p.X(), p.Y(), centre.Z(), 20000.0)
                               : highestOver(one, p.X(), p.Y(), centre.Z());
            if (z && (!top || z->first > top->first)) top = z;
          }
          if (!top || !smaller(best, to + t, top->first - centre.Z())) return;
          const double horizontal = to + t, vertical = top->first - centre.Z();
          best = {true, s, -t, horizontal, vertical, horizontal / vertical, top->second, gp_Pnt(p.X(), p.Y(), top->first)};
        };
        const double was = best.ratio;
        for (const double t : depths) lookBack(t);
        if (best.ratio < was)
          for (const double step : {10.0, 1.0, 0.1}) {
            const double middle = -best.d;
            for (int k = -10; k <= 10; ++k)
              if (const double t = middle + k * step; k != 0 && t >= 1.0) lookBack(t);
          }
      }
    };
    Smallest best;
    plumb(best, {-half, 0.0, half}, reach);
    setBack(best, {-half, 0.0, half}, reach);
    // Lane lawsafe1: a boundary not parallel to the wall is nearer at one end of the opening: that end by its own distance, where
    // the factor comes out smaller (the text of 令20条2項1号 does not say where along the opening it is measured: to be asked).
    double measuredTo = reach;
    bool slanted = false;
    if (best.found && !across_) {
      const double middle = factorOf(best.ratio, best.horizontal);
      for (const double s : {-half, half}) {
        const gp_Pnt from = at(s, 0.0);
        const auto own = rayToOutline(gp_Pnt(from.X(), from.Y(), 0), gp_Dir(outward.X(), outward.Y(), 0), geometry->vertices);
        if (!own) continue;
        const SiteRoad* road = roadOf(own->second);
        const double to = own->first + (road && road->widthMm > 0 ? road->widthMm : 0.0);
        if (to >= reach - 0.05) continue;
        Smallest end;
        plumb(end, {s}, to);
        setBack(end, {s}, to);
        if (!end.found || factorOf(end.ratio, end.horizontal) >= factorOf(best.ratio, best.horizontal) - 1e-9) continue;
        best = end;
        measuredTo = to;
      }
      slanted = middle - factorOf(best.ratio, best.horizontal) >= 0.005;
    }
    if (best.found) {
      e.ratio = best.ratio;
      e.horizontal = best.horizontal;
      e.vertical = best.vertical;
      e.over = best.part->name;
      e.top = best.top;  // lane sitedraw
    }
    // Lane sitedraw: where it was measured (the site plan's D, the elevations' H).
    e.centre = centre;
    e.outward = gp_Dir(outward.X(), outward.Y(), 0);
    // Lane sheeteyes2 (例題E・I・K): square across from the part measured, not from the opening's middle: where the window's end
    // counted, the ★D line was drawn askew and longer than its figure.
    const gp_Pnt across = at(best.s, measuredTo);
    e.boundaryPoint = gp_Pnt(across.X(), across.Y(), geometry->vertices.front().Z());
    if (!best.found) {
      e.problem = "開口の上に建物の部分が見つかりません（採光関係比率を出せません）";
      out.push_back(e);
      continue;
    }
    const std::string item = zone == "residential" ? "1 号" : zone == "industrial" ? "2 号" : "3 号";
    double f = e.ratio * a - b;
    std::string rule = "採光関係比率 " + number(e.horizontal, 0) + "÷" + number(e.vertical, 0) + "＝" + number(e.ratio, 3) +
                       "（" + e.over + (best.d < -1.5 ? "、開口部の面から " + number(-best.d, 0) + " mm 後退した部分" : "") + "）×" + number(a, 0) + "−" + number(b, 1) + "＝" + number(f, 3);
    if (e.facesRoad && f < 1.0) {
      f = 1.0;
      rule += "、道に面するので 1.0（イ）";
    } else if (!e.facesRoad && e.horizontal >= far && f < 1.0) {
      f = 1.0;
      rule += "、水平距離 " + number(far / 1000, 0) + " m 以上なので 1.0（ロ）";
    } else if (!e.facesRoad && e.horizontal < far && f < 0.0) {
      f = 0.0;
      rule += "、負なので 0（ハ）";
    }
    if (row.veranda) {  // docs/211: a veranda 90 cm wide or more outside it
      f *= 0.7;
      rule += "、縁側（幅 90 cm 以上）の外なので ×0.7＝" + number(f, 3);
    }
    if (f > 3.0) {
      f = 3.0;
      rule += "、上限 3.0";
    }
    e.factor = f;
    e.basis = std::string(row.shape().raked() ? "上の辺が傾いた開口：中心は図心の高さとした（要確認）。" : "") + "令 20 条 2 項 " + item + "：" + rule + (e.facesRoad ? "。道の反対側の境界線まで" : "") +
              (across_ ? "。水平距離は、向かい合うこの建物の部分（" + across_->name + "）まで（中庭などの外側）" : std::string()) +
              (underside ? "。垂直距離は直上の部分（屋根・軒・ひさし）の下端まで（図面の描き方で選んだ）" : "。垂直距離は直上の部分の上端まで") +
              (slanted ? "。境界線が斜めなので窓の近い端で測った（測り方は要確認）" : "") +
              "。天窓・公園や川に面する場合は見ていない";
    out.push_back(e);
  }
  return out;
}

// --- A3-3 (docs/lanes/energy2.md): ひさし、軒等 (告示第266号 1(3)ロ) worked out from the model ---------------------
namespace {
// The lowest point of the building but `host` over plan point (x, y), above zMin and within `reach` of it.
std::optional<std::pair<double, const Object*>> lowestOver(const std::vector<PartShape>& parts, const ObjectId& host,
                                                           double x, double y, double zMin, double reach) {
  std::optional<std::pair<double, const Object*>> low;
  for (const PartShape& p : parts) {
    if (p.object->id == host) continue;
    double x0, y0, z0, x1, y1, z1;
    p.box.Get(x0, y0, z0, x1, y1, z1);
    if (x < x0 || x > x1 || y < y0 || y > y1 || z1 <= zMin || z0 > zMin + reach) continue;
    if (low && z0 >= low->first) continue;
    IntCurvesFace_ShapeIntersector& cut = p.rays();
    cut.Perform(gp_Lin(gp_Pnt(x, y, zMin), gp::DZ()), 0.0, reach);
    if (!cut.IsDone()) continue;
    for (int i = 1; i <= cut.NbPnt(); ++i) {
      const double z = cut.Pnt(i).Z();
      if (z > zMin + 1e-6 && (!low || z < low->first)) low = std::make_pair(z, p.object);
    }
  }
  return low;
}
}  // namespace

std::vector<std::optional<gp_Dir>> outwardDirections(const Document& document, const std::vector<OutwardQuery>& queries, std::vector<bool>* undecided) {
  std::vector<PartShape> parts;
  for (const Object& o : document.objects()) {
    if (o.shape.IsNull() || !buildingPart(o) || !document.isVisible(o.id)) continue;
    PartShape p{&o, document.worldShape(o), document.worldBounds(o)};
    if (!p.box.IsVoid()) parts.push_back(std::move(p));
  }
  std::vector<std::optional<gp_Dir>> out;
  OpenAir air(document);
  if (undecided) undecided->clear();
  for (const OutwardQuery& q : queries) {
    const std::vector<double> heights = q.heights.empty() ? std::vector<double>{q.at.Z()} : q.heights;
    auto [plus, minus, notTold] = outerSides(document, air, parts, q.wall, q.at, q.normal, heights);
    if (undecided) undecided->push_back(notTold);
    // Lane houses2: open on both sides at the wall's middle: the line may run along an inner wall that meets it there
    // (end on, through the joint). Beside it, 200 mm along the wall either way, it meets the walls across.
    if (plus && minus) {
      const gp_Vec along(gp::DZ().Crossed(q.normal));
      for (const double step : {200.0, -200.0}) {
        const gp_Pnt beside = q.at.Translated(along * step);
        const auto [p, m] = clearSides(parts, q.wall, beside, q.normal, heights);
        if (p == m) continue;
        plus = p, minus = m;
        break;
      }
    }
    if (plus == minus) out.push_back(std::nullopt);
    else out.push_back(plus ? q.normal : q.normal.Reversed());
  }
  return out;
}

static std::vector<OverhangCheck> overhangChecksMade(const Document& document, bool slidingDoors) {
  std::vector<OverhangCheck> out;
  std::vector<PartShape> parts;
  for (const Object& o : document.objects()) {
    if (o.shape.IsNull() || !buildingPart(o) || !document.isVisible(o.id)) continue;
    PartShape p{&o, document.worldShape(o), document.worldBounds(o)};
    if (!p.box.IsVoid()) parts.push_back(std::move(p));
  }
  constexpr double kReach = 20000.0;  // how far above the opening's top a covering is looked for
  constexpr double kFar = 5000.0;     // how far out from the face
  OpenAir air(document);
  for (const OpeningRow& row : openingSchedule(document).rows) {
    if (row.inner || (row.kind == "door" && !(slidingDoors && row.fitting.find("開き") == std::string::npos)))
      continue;  // the solar shading is for openings of transparent material
    OverhangCheck c;
    c.host = row.host;
    c.openingId = row.openingId;
    c.index = row.index;
    c.mark = row.mark;
    // Outwards: as for the daylight factor (docs/205).
    const gp_Pnt centre = row.center;
    const gp_Dir n = row.normal;
    const Object* hostObject = document.find(row.host);
    const Bnd_Box hostBox = hostObject ? document.worldBounds(*hostObject) : Bnd_Box();
    std::vector<double> heights{centre.Z()};
    if (!hostBox.IsVoid()) {
      heights.push_back(hostBox.CornerMin().Z() + 50.0);
      heights.push_back(hostBox.CornerMax().Z() - 50.0);
    }
    const auto [plus, minus, undecided] = outerSides(document, air, parts, row.host, centre, n, heights);
    if (plus == minus) {
      c.verdict = "unknown";
      c.problem = undecided ? kUndecidedSide : plus ? "外側を決められない" : "内壁の開口";
      out.push_back(c);
      continue;
    }
    const gp_Dir outward = plus ? n : n.Reversed();
    const gp_Pnt face = plus ? centre : centre.Translated(gp_Vec(outward) * row.depth);
    const gp_Vec level(outward.X(), outward.Y(), 0.0);
    if (level.Magnitude() < 1e-9) {
      c.verdict = "unknown";
      c.problem = "壁が立っていない";
      out.push_back(c);
      continue;
    }
    const gp_Vec out1 = level.Normalized();
    const gp_Vec along = gp_Vec(0, 0, 1).Crossed(out1);
    const double top = row.bottom + row.height, half = std::max(0.0, row.width / 2 - 1.0);
    double worst = 0.0;
    bool any = false;
    for (const double s : {-half, -half / 2, 0.0, half / 2, half}) {
      ++c.points;
      const auto at = [&](double d) {
        const gp_Pnt p = face.Translated(out1 * d + along * s);
        // Lane slopewin1: over a top edge that is not level: from the edge there (the eaves may follow it).
        const double edge = row.shape().raked() ? row.bottom + row.shape().topAt(row.width / 2 + (plus ? s : -s)) : top;
        return lowestOver(parts, row.host, p.X(), p.Y(), edge, kReach);
      };
      auto last = at(1.0);
      if (!last) continue;
      ++c.covered;
      double in = 1.0, beyond = -1.0;
      for (double d = 50.0; d <= kFar; d += 50.0) {
        if (const auto h = at(d)) {
          in = d;
          last = h;
        } else {
          beyond = d;
          break;
        }
      }
      if (beyond > 0)
        for (int i = 0; i < 20; ++i) {  // to well within the 0.01 mm it is compared to
          const double mid = (in + beyond) / 2;
          if (const auto h = at(mid)) {
            in = mid;
            last = h;
          } else {
            beyond = mid;
          }
        }
      // Lane ruleedge1: compared as they are (rounded to 1 mm first, 599.6 met 0.3 × 2,000), written rounded.
      const double depth = in, height = last->first - row.bottom;
      const bool meets = depth + kLimitAgreementMm >= 0.3 * height;
      if (meets) ++c.meeting;
      const double score = height > 0 ? depth / (0.3 * height) : 1e9;
      if (!any || score < worst) {
        any = true;
        worst = score;
        c.depth = std::round(depth * 10) / 10;
        c.height = std::round(height * 10) / 10;
        c.over = last->second->name;
      }
    }
    c.verdict = c.covered == 0 ? "none" : c.meeting == c.points ? "meets" : c.meeting > 0 ? "partial" : "short";
    out.push_back(c);
  }
  return out;
}

// Lane perf4: asked by several tables of one set (Document::kept: the same document state, the same rows).
std::vector<OverhangCheck> overhangChecks(const Document& document, bool slidingDoors) {
  return document.keptButDevices<std::vector<OverhangCheck>>(slidingDoors ? "overhang_checks:sliding_doors" : "overhang_checks",
                                                   [&] { return overhangChecksMade(document, slidingDoors); });
}

std::string overhangText(const OverhangCheck& c) {
  int digits = 0;  // lane ruleedge1: short by less than a millimetre: not 「D600＜0.3×H2000」
  if (c.verdict == "short" && std::round(c.depth) >= 0.3 * std::round(c.height)) digits = 1;
  const std::string dh = "D" + number(c.depth, digits) + (c.verdict == "short" ? "＜" : "≧") + "0.3×H" + number(c.height, digits);
  if (c.verdict == "meets") return "ひさし・軒等で満たす（" + dh + "）";
  if (c.verdict == "partial") return "ひさし・軒等が窓の幅の一部だけ（要確認）";
  if (c.verdict == "short") return "ひさし・軒等 " + dh;
  if (c.verdict == "none") return "上にひさし・軒等なし";
  return "ひさし・軒等は図で確認";
}

std::vector<VentilationArea> ventilationAreasToGive(const Document& document) {
  std::vector<VentilationArea> out;
  for (const OpeningRow& o : openingSchedule(document).rows) {
    if (o.inner || o.ventilationM2 >= 0.0) continue;
    VentilationArea one{o.host, o.index, o.mark + "（" + (o.fitting.empty() ? "建具なし" : o.fitting) + "・" + o.hostName + "）", -1.0};
    const bool half = o.fitting.rfind("引違い", 0) == 0 || o.fitting.rfind("片引き", 0) == 0;
    const bool whole = o.fitting.rfind("片開き", 0) == 0 || o.fitting.rfind("両開き", 0) == 0;
    if (half || whole) {
      const double area = (half ? smallerHalfBetween(o.clearShape(), 0.0, o.height) : o.clearShape().area()) / 1e6;
      one.m2 = std::floor(area * 1000) / 1000;
    }
    out.push_back(std::move(one));
  }
  return out;
}

Result<int> applyVentilationAreas(Modeler& modeler) {
  const double keep = std::numeric_limits<double>::quiet_NaN();
  const int outer = modeler.history().groupDepth();
  modeler.history().beginGroup("換気に有効な面積");
  int given = 0;
  for (const VentilationArea& one : ventilationAreasToGive(modeler.document())) {
    if (one.m2 < 0.0) continue;
    if (const Status s = modeler.setOpeningDaylight(one.host, {one.index}, keep, "", one.m2, keep); !s) {
      modeler.history().abortTo(outer);
      return Result<int>::failure(s.message());
    }
    ++given;
  }
  modeler.history().endGroup();
  return given;
}

Result<int> applyDaylightFactors(Modeler& modeler, const std::vector<std::string>& openings) {
  const auto estimates = daylightFactorEstimates(modeler.document());
  int given = 0;
  modeler.history().beginGroup("Daylight Factors");
  for (const auto& e : estimates) {
    if (!openings.empty() && std::find(openings.begin(), openings.end(), e.openingId) == openings.end()) continue;
    if (e.factor < 0) continue;
    if (const Status s = modeler.setOpeningDaylight(e.host, {e.index}, e.factor, e.basis, std::nan("")); !s) {
      modeler.history().abortGroup();
      return Result<int>::failure(s.message());
    }
    ++given;
  }
  if (given == 0) modeler.history().abortGroup();
  else modeler.history().endGroup();
  return given;
}

// --- docs/194: permit workflow stages 2 and 3 ------------------------------------------------
namespace {
// "Wall 1、Wall 2、Wall 3 ほか 2" (the first few names of the objects a row is about).
std::string someNames(const Document& document, const std::vector<ObjectId>& ids) {
  std::string out;
  const std::size_t shown = std::min<std::size_t>(ids.size(), 5);
  for (std::size_t i = 0; i < shown; ++i) {
    const Object* o = document.find(ids[i]);
    if (!out.empty()) out += "、";
    out += o ? o->name : ids[i];
  }
  if (ids.size() > shown) out += " ほか " + std::to_string(ids.size() - shown);
  return out;
}

std::string m2(double mm2) { return number(mm2 / 1e6, 2) + " m²"; }
}  // namespace

std::vector<PermitCheck> permitGridChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto& levels = document.settings().levels;
  if (levels.empty()) {
    out.push_back({"階（レベル）", "未入力", "階の名前と床の高さ（GL 0、1FL 550、2FL 3450 など）を設定します。", {}, true});
  } else {
    // Lane persona1a (F-25): the levels are not the storeys. A level counts as a storey when its name ends in FL (isFloorLevelName,
    // as the area table and the storeys count them); the others (GL, 基礎天端, 軒高 ...) are heights. Two levels of one storey's
    // name (1FL and 「木造架構 1 1FL」) count the storey twice (F-10): told.
    // Lane wallrates3 (§11 1, 2026-12-20): a storey is the number + FL its name ends in (floorLevelStorey, as 令第43条 and
    // the frame window count them: not RFL), each once. Lane bugfix4: 「1F」「1階」 too, as the same storey as 「1FL」.
    std::string list;
    std::map<std::string, std::vector<const FloorLevel*>> byStorey;  // "1FL" -> the levels of that name
    for (const FloorLevel& l : levels) {
      list += (list.empty() ? "" : "　") + l.name + " " + number(l.elevation, 0);
      const int n = floorLevelStorey(l.name);
      if (n == 0) continue;
      byStorey[(n < 0 ? "B" : "") + std::to_string(std::abs(n)) + "FL"].push_back(&l);
    }
    const int storeys = static_cast<int>(byStorey.size());
    out.push_back({"階（レベル）", "入力済み",
                   "レベル " + std::to_string(levels.size()) + " つ（うち階として数える物 " + std::to_string(storeys) +
                       "：名前の最後が「数字＋FL」「数字＋F」「数字＋階」のレベル。同じ階の物は 1 つに数える）　" + list + "（mm）",
                   {}});
    for (const auto& [storey, same] : byStorey) {
      if (same.size() < 2) continue;
      std::string names;
      for (const FloorLevel* l : same) names += (names.empty() ? "" : "・") + l->name + " +" + number(l->elevation, 0);
      out.push_back({"同じ階のレベルが 2 つ以上", "要確認",
                     "階の名前「" + storey + "」のレベルが " + std::to_string(same.size()) + " つあります（" + names +
                         "）。どちらも階に数えられ、階数・延べ面積・平面図が重なります。レベル編集で 1 つにします（架構の 1FL なら、架構をモデルの 1FL に合わせて作り直します）。",
                     {}, true});
    }
  }

  std::vector<ObjectId> grids, walls, wallsOffLevel, wallsOffGrid, members, membersOffGrid;
  std::string gridDetails;
  for (const Object& o : document.objects()) {
    if (const auto* node = std::get_if<GroupNode>(&o.recipe.base); node && node->grid) {
      grids.push_back(o.id);
      if (!gridDetails.empty()) gridDetails += "\n";
      gridDetails += o.name + "　X 方向 " + std::to_string(node->grid->x.size()) + " 本・Y 方向 " +
                     std::to_string(node->grid->y.size()) + " 本";
      continue;
    }
    const std::string kind = attribute(o, "kind");
    if (kind == "wall") {
      walls.push_back(o.id);
      if (wallLevel(document, o).empty()) wallsOffLevel.push_back(o.id);  // lane wallsfirst3: by its foot too
      if (attribute(o, "wall_grid_pin").empty()) wallsOffGrid.push_back(o.id);
    } else if (kind == "column" || kind == "beam") {
      members.push_back(o.id);
      if (!o.gridPin) membersOffGrid.push_back(o.id);
    }
  }
  if (grids.empty())
    out.push_back({"通り芯", "未入力", "通り芯（X・Y の通りと間隔）を作ります。壁・柱・梁は後から通り芯に付けられます。", {}, true});
  else
    out.push_back({"通り芯", "入力済み", gridDetails, grids});

  if (walls.empty()) {
    out.push_back({"壁と階", "未入力", "壁がまだありません。", {}});
  } else if (levels.empty()) {
    out.push_back({"壁と階", "階待ち", "階を設定すると、壁がどの階に立つかを照合できます。", {}});
  } else if (!wallsOffLevel.empty()) {
    out.push_back({"壁と階", "要確認",
                   "どの階の高さにも立っていない壁 " + std::to_string(wallsOffLevel.size()) + " 枚（全 " +
                       std::to_string(walls.size()) + " 枚）：" + someNames(document, wallsOffLevel) +
                       "\n階の高さに置き直すか、階の高さを見直します。",
                   wallsOffLevel, true});
  } else {
    out.push_back({"壁と階", "入力済み", "壁 " + std::to_string(walls.size()) + " 枚がどれも階の上に立っています。", {}});
  }

  const auto pinRow = [&](const char* item, const char* what, const std::vector<ObjectId>& all,
                          const std::vector<ObjectId>& off, const char* unit) {
    if (all.empty()) return;
    if (grids.empty()) {
      out.push_back({item, "通り芯待ち", "通り芯を作ると、通り芯に付いているかを照合できます。", {}});
    } else if (!off.empty()) {
      out.push_back({item, "要確認",
                     std::string("通り芯に付いていない") + what + " " + std::to_string(off.size()) + " " + unit +
                         "（全 " + std::to_string(all.size()) + " " + unit + "）：" + someNames(document, off) +
                         "\n通り芯の上にある物は、階のボタン →「柱・梁・壁を通り芯に付ける」で付けられます。"
                         "通りから外れた物はそのままで構いません。",
                     off, true});
    } else {
      out.push_back({item, "入力済み", std::string(what) + " " + std::to_string(all.size()) + " " + unit +
                                          "がどれも通り芯に付いています。", {}});
    }
  };
  pinRow("壁と通り芯", "壁", walls, wallsOffGrid, "枚");
  pinRow("柱・梁と通り芯", "柱・梁", members, membersOffGrid, "本");
  return out;
}

// docs/342: the columns, studs and braces that run through a wall's opening (a door or window with a post in it): the frame
// made before the openings, or an opening moved after, leaves them there. A post whose section the opening's edge lies in
// (part of it outside the opening: the opening wider than the clear span between the posts beside it, or set off their
// middle) is a post beside the opening, as generate_frame takes it (docs/lanes/framegen.md G-6): `edge`.
OpeningMembers membersThroughOpenings(const Document& document) {
  return document.keptButDevices<OpeningMembers>("members_through_openings", [&] {
  OpeningMembers out;
  const auto openings = openingSchedule(document).rows;
  for (const Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    const bool brace = kind == "brace";
    if (kind != "column" && kind != "through_column" && kind != "stud" && !brace) continue;
    // Lane codereview2: a brace hidden (its tag off) is still counted by the 壁量, so it is looked at here too.
    if (o.shape.IsNull() || (!brace && !counted(document, o))) continue;
    ++out.looked;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    box.Get(x0, y0, z0, x1, y1, z1);
    // A brace by points along it (its box spans the bay); a post by its box.
    std::vector<gp_Pnt> samples;
    if (brace) {
      std::optional<gp_Pnt> low, high;
      for (TopExp_Explorer v(document.worldShape(o), TopAbs_VERTEX); v.More(); v.Next()) {
        const gp_Pnt p = BRep_Tool::Pnt(TopoDS::Vertex(v.Current()));
        if (!low || p.Z() < low->Z()) low = p;
        if (!high || p.Z() > high->Z()) high = p;
      }
      if (!low || !high) continue;
      for (int k = 1; k < 20; ++k) samples.push_back(low->Translated(gp_Vec(*low, *high) * (k / 20.0)));
    }
    for (const OpeningRow& r : openings) {
      if (std::abs(r.normal.Z()) > 1e-6 || r.width <= 0 || r.height <= 0) continue;
      const gp_Dir along = gp::DZ().Crossed(r.normal);
      const double top = r.bottom + r.height;
      // The opening's void: its width along the wall, through the wall (from its face, depth into it), its height.
      const auto alongOf = [&](const gp_Pnt& p) { return gp_Vec(r.center, gp_Pnt(p.X(), p.Y(), r.center.Z())).Dot(gp_Vec(along)); };
      const auto inVoid = [&](const gp_Pnt& p, double halfAlong) {
        const gp_Vec d(r.center, gp_Pnt(p.X(), p.Y(), r.center.Z()));
        const double s = d.Dot(gp_Vec(along)), t = d.Dot(gp_Vec(r.normal));
        return std::abs(s) < r.width / 2 + halfAlong - 2.0 && t > -r.depth - 50.0 && t < 50.0;
      };
      const auto topAt = [&](const gp_Pnt& p) {  // lane slopewin1: by its shape
        return r.shape().raked() ? r.bottom + r.shape().topAt(alongOf(p) + r.width / 2) : top;
      };
      bool hit = false, edge = false;
      if (brace) {
        for (const gp_Pnt& p : samples)
          if (p.Z() > r.bottom + 2.0 && p.Z() < topAt(p) - 2.0 && inVoid(p, 0.0)) hit = true;
      } else {
        const double halfAlong = (std::abs(along.X()) * (x1 - x0) + std::abs(along.Y()) * (y1 - y0)) / 2;
        const gp_Pnt mid((x0 + x1) / 2, (y0 + y1) / 2, 0);
        hit = std::min(z1, topAt(mid)) - std::max(z0, r.bottom) > 2.0 && inVoid(mid, halfAlong);
        edge = hit && std::abs(alongOf(mid)) + halfAlong > r.width / 2 + 2.0;  // the edge lies in its section (G-6)
      }
      if (!hit) continue;
      out.members.push_back({o.id, kind, o.name, r.hostName, r.mark.empty() ? "開口" + std::to_string(r.index) : r.mark, edge});
      break;
    }
  }
  return out;
  });
}


namespace {
// Lane comparefix1: 「横架材 113 本のうち 43 本が未評価：…19 本、…21 本」. The reasons without what they have in brackets, the ones to
// be given first; one that only follows from another beam (「…荷重が出せません」) last.
std::string beamSummary(const std::string& what, const std::string& unit, int total, int over, int unknown, const std::map<std::string, int>& reasons) {
  const std::string all = what + " " + std::to_string(total) + " " + unit;
  if (over == 0 && unknown == 0) return all + "とも参考値の内です。";
  std::string text = all + "のうち ";
  if (over > 0) text += std::to_string(over) + " " + unit + "が参考値を超え" + (unknown > 0 ? "、" : "ています");
  if (unknown > 0) text += std::to_string(unknown) + " " + unit + "が未評価";
  std::vector<std::pair<std::string, int>> list;
  const auto plain = [](const std::string& s) {
    std::string out;
    int depth = 0;
    for (std::size_t i = 0; i < s.size();) {
      if (s.compare(i, 3, "（") == 0) ++depth, i += 3;
      else if (depth > 0 && s.compare(i, 3, "）") == 0) --depth, i += 3;
      else {
        if (depth == 0) out += s[i];
        ++i;
      }
    }
    return out;
  };
  for (const auto& [why, n] : reasons)
    if (!why.empty()) list.emplace_back(plain(why), n);
  const auto follows = [](const std::string& s) { return s.find("荷重が出せません") != std::string::npos; };
  std::stable_sort(list.begin(), list.end(), [&](const auto& a, const auto& b) {
    return follows(a.first) != follows(b.first) ? !follows(a.first) : a.second > b.second;
  });
  for (std::size_t i = 0; i < list.size() && i < 3; ++i) text += (i == 0 ? "：" : "、") + list[i].first + " " + std::to_string(list[i].second) + " " + unit;
  if (list.size() > 3) text += "、ほかの訳 " + std::to_string(list.size() - 3) + " つ";
  return text + "。";
}
}  // namespace

std::vector<std::vector<gp_Pnt>> storeyFloorOutlines(const Document& document, double elevation) {
  const RoomSchedule rooms = roomSchedule(document);
  const auto inside = [](const std::vector<gp_Pnt>& poly, const gp_Pnt& p) {
    bool in = false;
    for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
      if ((poly[i].Y() > p.Y()) != (poly[j].Y() > p.Y()) &&
          p.X() < (poly[j].X() - poly[i].X()) * (p.Y() - poly[i].Y()) / (poly[j].Y() - poly[i].Y()) + poly[i].X())
        in = !in;
    return in;
  };
  TopoDS_Shape all;
  for (std::vector<gp_Pnt> outline : Modeler::enclosedOutlines(document, elevation)) {
    bool any = false, open = true;
    for (const RoomRow& r : rooms.rows)
      if (r.counted && std::abs(r.at.Z() - elevation) < 1000.0 && inside(outline, r.at)) any = true, open = open && isVoidRoom(r.name, r.use);
    if (any && open) continue;
    for (gp_Pnt& p : outline) p.SetZ(elevation);
    const auto face = geom::makePolygonFace(outline);
    if (!face) continue;
    if (all.IsNull()) {
      all = face.value();
      continue;
    }
    BRepAlgoAPI_Fuse fuse(all, face.value());
    if (!fuse.IsDone() || fuse.HasErrors()) return {};
    all = fuse.Shape();
  }
  std::vector<std::vector<gp_Pnt>> out;
  if (all.IsNull()) return out;
  ShapeUpgrade_UnifySameDomain unify(all, Standard_True, Standard_True, Standard_False);
  unify.Build();
  for (TopExp_Explorer f(unify.Shape(), TopAbs_FACE); f.More(); f.Next()) {
    const TopoDS_Face face = TopoDS::Face(f.Current());
    std::vector<gp_Pnt> outline;
    for (BRepTools_WireExplorer w(BRepTools::OuterWire(face), face); w.More(); w.Next()) {
      gp_Pnt p = BRep_Tool::Pnt(w.CurrentVertex());
      p.SetCoord(std::round(p.X() * 10.0) / 10.0, std::round(p.Y() * 10.0) / 10.0, elevation);
      outline.push_back(p);
    }
    double twice = 0;
    for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) twice += outline[j].X() * outline[i].Y() - outline[i].X() * outline[j].Y();
    if (twice < 0) std::reverse(outline.begin(), outline.end());
    if (outline.size() >= 3) out.push_back(std::move(outline));
  }
  return out;
}

std::vector<RooflessPart> rooflessParts(const Document& document) {
  constexpr double kStep = 150.0, kLeast = 1.0e6;  // less than 1 m2 is a wall's width along an edge, not a part left open
  const auto inside = [](const std::vector<gp_Pnt>& poly, double x, double y) {
    bool in = false;
    for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
      if ((poly[i].Y() > y) != (poly[j].Y() > y) &&
          x < (poly[j].X() - poly[i].X()) * (y - poly[i].Y()) / (poly[j].Y() - poly[i].Y()) + poly[i].X())
        in = !in;
    return in;
  };
  struct Cover {
    std::vector<gp_Pnt> outline;
    double z;
  };
  std::vector<Cover> covers;
  for (const Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if (kind != "roof" && kind != "slab" && kind != "balcony") continue;
    if (kind == "roof")
      if (const auto spec = Modeler::roofSpecIn(document, o.id); spec && spec->outline.size() >= 3) {
        covers.push_back({spec->outline, spec->height});
        continue;
      }
    // (a roof or floor shaped by hand: its extent, so nothing under it is called open)
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    const gp_Pnt a = box.CornerMin(), b = box.CornerMax();
    covers.push_back({{{a.X(), a.Y(), 0}, {b.X(), a.Y(), 0}, {b.X(), b.Y(), 0}, {a.X(), b.Y(), 0}}, b.Z()});
  }
  std::map<double, std::pair<std::string, std::vector<std::vector<gp_Pnt>>>> storeys;
  for (const FloorLevel& level : document.settings().levels)
    if (floorLevelStorey(level.name) > 0 && !storeys.count(level.elevation))
      storeys[level.elevation] = {level.name, Modeler::enclosedOutlines(document, level.elevation)};
  for (const auto& [z, storey] : storeys)
    for (const auto& outline : storey.second) covers.push_back({outline, z});
  std::vector<RooflessPart> out;
  const std::vector<RoomInfo> rooms = Modeler::roomsIn(document);
  for (const auto& [z, storey] : storeys) {
    const double elevation = z;
    const auto open = [&](double x, double y) {
      return std::none_of(covers.begin(), covers.end(), [&](const Cover& c) { return c.z > elevation + 1500.0 && inside(c.outline, x, y); });
    };
    RooflessPart part{storey.first, elevation, 0.0, {}};
    std::vector<double> bare(rooms.size(), 0.0);  // (by what lies over it, not by its name's place: one end of a long room too)
    for (const auto& outline : storey.second) {
      double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
      for (const gp_Pnt& p : outline) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
      for (double x = x0 + kStep / 2; x < x1; x += kStep)
        for (double y = y0 + kStep / 2; y < y1; y += kStep)
          if (inside(outline, x, y) && open(x, y)) {
            part.area += kStep * kStep;
            for (std::size_t i = 0; i < rooms.size(); ++i)
              if (rooms[i].closed && rooms[i].centre.size() >= 3 && std::abs(rooms[i].at.Z() - elevation) < 1000.0 && inside(rooms[i].centre, x, y))
                bare[i] += kStep * kStep;
          }
    }
    for (std::size_t i = 0; i < rooms.size(); ++i)
      if (bare[i] >= kLeast / 2) part.rooms.push_back(rooms[i].name);
    if (part.area >= kLeast) out.push_back(std::move(part));
  }
  return out;
}

std::vector<PermitCheck> permitPlanChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const AreaTable areas = areaTable(document);
  for (const AreaRow& row : areas.rows) {
    if (!row.enclosedKnown) continue;
    std::string details = "壁で閉じた範囲 " + std::to_string(row.regions) + "（壁芯 " + m2(row.enclosedArea) +
                          "）、室 " + std::to_string(row.rooms) + "（壁芯 " + m2(row.roomCentre) + "、内法 " +
                          m2(row.roomInner) + "）";
    bool attention = false;
    if (row.regionsWithoutRoom > 0) {
      details += "\n室を置いていない範囲 " + std::to_string(row.regionsWithoutRoom) + "。室ツールで中をクリックします。";
      attention = true;
    }
    if (row.innerMissing > 0)
      details += "\n内法面積を出せない室 " + std::to_string(row.innerMissing) + "（壁の面が単純な形でない）。";
    if (row.unreadableWalls > 0) {
      details += "\n形を直接変えた壁 " + std::to_string(row.unreadableWalls) + " 枚は壁として読んでいません。";
      attention = true;
    }
    if (row.wallsOpen) {
      details += "\n壁は立っているが閉じていないので、床面積は未評価。壁の端をつなぎます。";
      attention = true;
    }
    for (const std::string& why : row.unread) {  // lane lawsafe1
      details += "\n" + why;
      attention = true;
    }
    // Lane houses2: cut as those papers write it (例題K: 71.22 here, 71.21 on them).
    // Lane persona3a (K-02): the floor area the tables and the 求積図 write beside the wall lines' area, and why they differ.
    if (row.legalKnown) {
      details += "\n法の床面積 " + permitArea(document, row.legalFloor) + "（求積図・計画概要の値）";
      if (row.voidArea > 0.0) details += "、壁芯の範囲のうち床の無い所 " + m2(row.voidArea) + " は入れていない（吹抜けなど）";
      details += "。";
    }
    if (!row.roomsWithoutFloor.empty()) {
      std::string names;
      for (const auto& n : row.roomsWithoutFloor) names += (names.empty() ? "" : "・") + n;
      details += "\n床（スラブ）の無い室：" + names + "（" + m2(row.roomsWithoutFloorArea) +
                 "）。床面積には入れた。床ならスラブツールで床を描き、吹抜けなら室を外します。";
      attention = true;
    }
    out.push_back({row.level + " の平面", attention ? "要確認" : "入力済み", details, {}, attention});
    // Lane blankwalk4: no stage asked for a floor: the stair was drawn and said 「上に床がまだ無い」, and the list was done.
    // (a frame made from the walls brings the floor's boards: nothing to draw then)
    const bool boarded = row.slabs == 0 && std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& o) {
      return attribute(o, "kind") == "floor_sheathing" && std::abs(document.worldBounds(o).CornerMax().Z() - row.elevation) < 120.0;
    });
    if (row.slabs == 0 && !boarded && floorLevelStorey(row.level) > 0 && row.regions > 0 && !row.wallsOpen)
      out.push_back({row.level + " の床", "未入力",
                     "壁はありますが、床（スラブ）がまだありません。外壁の内側の形で 1 枚作れます（吹抜けと名付けた室は抜き、下の階段の上には開口をあけます）。"
                     "床面積は、床がある物として数えています。",
                     {}, true});
  }
  // Lane uxwalk1: the ground floor made, the stage went on to the smoke alarms with no word of the storey above (its level
  // stands since stage 2): each numbered storey (2FL, 3FL) with nothing closed on it yet is a row of its own.
  // Lane uxwalk2: by the storey's number, once each: 「木造架構 1 1FL」 beside a 「1FL」 with its rooms is not a storey to be made.
  if (!out.empty()) {
    std::set<int> told;
    for (const AreaRow& row : areas.rows)
      if (row.enclosedKnown || row.rooms > 0) told.insert(floorLevelStorey(row.level));
    for (const FloorLevel& level : document.settings().levels) {
      const int storey = floorLevelStorey(level.name);
      if (storey == 0 || !told.insert(storey).second) continue;
      out.push_back({level.name + " の平面", "未入力",
                     level.name + " の壁・室がまだありません。間取りの表で " + level.name +
                         " を選んで作ります。この階が無い家（平屋など）なら、工程 2 の「階（レベル）」で " + level.name + " の行を削除します。",
                     {}, true});
    }
  }
  if (out.empty())
    out.push_back({"平面", "未入力",
                   document.settings().levels.empty()
                       ? "階を設定し、壁で部屋を閉じてから室を置きます。"
                       : "間取りの表に室を 1 行ずつ書くと、1 階分の壁・窓・戸・室が一度にできます（階ごとに 1 回）。1 枚ずつ描く時は、壁で部屋を閉じてから室を置きます。",
                   {}, true});

  std::vector<ObjectId> open, sharing;
  for (const RoomRow& r : roomSchedule(document).rows) {
    if (!r.closed) open.push_back(r.id);
    else if (!r.counted) sharing.push_back(r.id);
  }
  if (!open.empty() || !sharing.empty()) {
    std::string details;
    if (!open.empty()) details += "輪郭が閉じていない室 " + std::to_string(open.size()) + "：" + someNames(document, open);
    if (!sharing.empty())
      details += std::string(details.empty() ? "" : "\n") + "ほかの室と同じ範囲にある室 " +
                 std::to_string(sharing.size()) + "：" + someNames(document, sharing);
    std::vector<ObjectId> targets = open;
    targets.insert(targets.end(), sharing.begin(), sharing.end());
    out.push_back({"室の閉じ方", "要修正", details + "\n壁の端をつなぐか、重なった室の札を消します。", targets, true});
  }

  const auto openings = openingSchedule(document).rows;
  std::vector<ObjectId> bareHosts;
  int bare = 0, decidedBare = 0;
  for (const OpeningRow& o : openings) {
    if (o.kind != "opening") continue;
    if (o.noFitting) {  // lane smallfix8: decided by a person (建具なし)
      ++decidedBare;
      continue;
    }
    ++bare;
    if (std::find(bareHosts.begin(), bareHosts.end(), o.host) == bareHosts.end()) bareHosts.push_back(o.host);
  }
  if (openings.empty()) {
    out.push_back({"開口", "未入力", "壁に窓・扉の開口がまだありません。", {}});
  } else if (bare > 0) {
    out.push_back({"開口", "要確認",
                   "開口 " + std::to_string(openings.size()) + " 件のうち、建具（窓・扉）を決めていない開口 " +
                       std::to_string(bare) + " 件（壁：" + someNames(document, bareHosts) +
                       "）。\n建具表と平面の記号に出ません。戸の無い通路など穴のままの物は、開口の欄の「建具なし」に印を付けると"
                       "この行から外れます（AI は set_opening_no_fitting）。",
                   bareHosts, true});
  } else {
    out.push_back({"開口", "入力済み",
                   "開口 " + std::to_string(openings.size()) + " 件。どれも建具が決まっています" +
                       (decidedBare > 0 ? "（うち建具なしと決めた開口 " + std::to_string(decidedBare) + " 件）" : std::string()) + "。",
                   {}});
  }
  // docs/342: columns, studs and braces that run through a wall's opening (membersThroughOpenings). A post whose section the
  // opening's edge lies in is listed on its own row, with what to change, not as one running through (G-6).
  {
    std::vector<ObjectId> through, edged;
    std::set<std::string> places, edgePlaces;
    int inPanel = 0;
    const OpeningMembers found = membersThroughOpenings(document);
    const int members = found.looked;
    for (const OpeningMember& m : found.members) {
      (m.edge ? edged : through).push_back(m.id);
      // Lane houses7 (F-3): a stud that holds a bearing wall's sheet ("stud/2/panel/bw17/field/0/0") comes back with the frame.
      if (const Object* member = document.find(m.id); !m.edge && member)
        if (const auto key = member->attributes.find("frame_key"); key != member->attributes.end() && key->second.rfind("stud/", 0) == 0 && key->second.find("/panel/") != std::string::npos) ++inPanel;
      (m.edge ? edgePlaces : places).insert(m.hostName + " の " + m.opening);
    }
    const auto listed = [](const std::set<std::string>& names) {
      std::string where;
      int n = 0;
      for (const std::string& p : names) {
        if (n++ == 4) {
          where += "　ほか";
          break;
        }
        where += (where.empty() ? "" : "、") + p;
      }
      return where;
    };
    if (members > 0) {
      if (through.empty()) {
        out.push_back({"開口を通る柱・間柱・筋かい", "入力済み", "壁の開口（窓・戸）の中を通る柱・間柱・筋かいはありません。", {}});
      } else {
        std::string where;
        int n = 0;
        for (const std::string& p : places) {
          if (n++ == 4) {
            where += "　ほか";
            break;
          }
          where += (where.empty() ? "" : "、") + p;
        }
        out.push_back({"開口を通る柱・間柱・筋かい", "要確認",
                       "壁の開口の中を通る柱・間柱・筋かい " + std::to_string(through.size()) + " 本（" + where +
                           "）。架構を開口より先に作った時や、開口を後から動かした時に残ります。\n"
                           "ツール › 木造 › 木造架構を作成・作り直し で架構を作り直すと、開口のある壁を全部見て組み直します（間柱は開口で切られ、まぐさ・窓台が入る。"
                           "AI は generate_frame の opening_hosts に開口のある壁）。または柱の位置を見直します。" +
                           (inPanel > 0 ? "\nうち " + std::to_string(inPanel) + " 本は耐力壁の面材を留める間柱です。作り直しても残ります。"
                                          "開口を動かすか、耐力壁を外して別の所に入れ直してから、架構を作り直します。" : std::string()),
                       through, true});
      }
    }
    if (!edged.empty())
      out.push_back({"開口の縁がかかる柱", "要確認",
                     "開口の縁が脇の柱・間柱の断面にかかります " + std::to_string(edged.size()) + " 本（" + listed(edgePlaces) +
                         "）。柱は開口の脇の柱で、開口の中を通る物ではありません（架構の作り直しでは直りません）。\n"
                         "開口の幅が脇の柱の内法より広いか、開口が柱の間の真ん中からずれています。建具の寸法と開口の位置を、"
                         "柱の内法に収まるように設計で確かめます。",
                     edged, true});
  }
  {  // Lane sitefix1: what does not fit when built as drawn (the 実施図's notes and check_drawing_set say the same).
    std::string words;
    std::vector<ObjectId> ids;
    std::vector<PermitCheck::Part> parts;
    const auto fits = siteFits(document);
    const auto keys = siteFitKeys(fits);
    for (std::size_t i = 0; i < fits.size(); ++i) {
      const SiteFit& f = fits[i];
      if (!siteFitListed(f)) continue;
      const std::string line = f.text + "。" + f.todo + "。";
      words += (words.empty() ? "" : "\n") + line;
      ids.insert(ids.end(), f.ids.begin(), f.ids.end());
      parts.push_back({keys[i], siteFitTitle(document, f), line, f.ids, siteFitFixable(f)});
    }
    if (!words.empty()) out.push_back({"納まらない所（基礎・床・玄関）", "要確認", words, ids, true, std::move(parts)});
  }
  addPlanPlaceChecks(document, out);  // lane houses5
  {  // Lane comparefix1: a fitting type, a size and a catalog product that do not say the same thing.
    const auto misfits = openingProductMisfits(document);
    std::string words;
    std::vector<ObjectId> walls;
    for (std::size_t i = 0; i < misfits.size(); ++i) {
      if (i < 12) words += misfits[i].text + "\n";
      if (std::find(walls.begin(), walls.end(), misfits[i].host) == walls.end()) walls.push_back(misfits[i].host);
    }
    if (misfits.size() > 12) words += "ほか " + std::to_string(misfits.size() - 12) + " か所\n";
    if (!misfits.empty())
      out.push_back({"建具の型・寸法と製品", "要確認",
                     words + "建具表と性能は製品の値で出るので、このままでは図の寸法と合いません。\nすること：開口の「型」か「サッシ...」で選び直すか、製品を外します"
                             "（AI は change_opening_type の type_name・set_opening_sash）。",
                     walls, true});
  }
  // docs/334: the devices the plan is to show where they are (規則第1条の3 表1 の平面図).
  {
    int smoke = 0, heat = 0, supply = 0, exhaust = 0, cooking = 0;
    std::vector<ObjectId> placed;
    for (const auto& d : Modeler::devicesIn(document)) {
      smoke += d.kind == "smoke_detector";
      heat += d.kind == "heat_detector";
      supply += d.kind == "supply_vent";
      exhaust += d.kind == "exhaust_fan" || d.kind == "range_hood";
      cooking += d.kind == "cooking_appliance";
      placed.push_back(d.id);
    }
    (void)smoke, (void)heat;
    out.push_back(homeFireAlarmCheck(document));  // docs/lanes/rules-fire.md (A2-4)
    if (supply + exhaust == 0)
      out.push_back({"給気口・排気機の位置", "未入力",
                     "給気口・換気扇の位置がありません（建築のツールバーの「機器」で平面に置きます。AI は place_device）。平面図に給気機又は給気口、排気機又は排気口の位置を書きます"
                     "（法第28条の2・令第20条の8、規則第1条の3 第1項 表二（十））。",
                     {}, true});
    else
      out.push_back({"給気口・排気機の位置", "入力済み",
                     "給気口 " + std::to_string(supply) + " か所、排気（換気扇・レンジフード）" + std::to_string(exhaust) +
                         " か所を平面図に描きます。換気の経路と有効換気量は換気の表で確かめます。",
                     {}});
    // docs/338: the air's way: a 居室 with no exhaust it reaches, or a kitchen without its exhaust.
    if (supply + exhaust > 0) {
      std::string names;
      int open = 0, habitable = 0;
      for (const VentilationPathRow& r : ventilationPaths(document))
        if (habitable += r.habitable; r.attention) {
          ++open;
          if (open <= 4) names += "\n・" + r.level + " " + r.name + "：" + r.note;
        }
      if (open > 4) names += "\n・ほか " + std::to_string(open - 4);
      if (open == 0 && habitable == 0)  // lane codereview3: no 居室 known: none was looked at
        out.push_back({"換気経路", "未評価", "居室と分かる室がありません。室を作り、室の「居室の区分」か計画概要の主要用途を入れると、排気までの経路を照らします。", {}, true});
      else
      out.push_back({"換気経路", open == 0 ? "入力済み" : "要確認",
                     open == 0 ? "どの居室からも、排気（換気扇・レンジフード）までアンダーカット等でつながっています（換気経路の表）。風量は別に確かめます。"
                               : "換気経路の表で確かめる室 " + std::to_string(open) + " 室：" + names,
                     {}, open > 0});
    }
    // A2-3 (VentilationBasis.h): the kind, 告示274号 第1 三 (air pressure) and 第1 一 (capacity) per 居室.
    for (PermitCheck& c : ventilationBasisChecks(document)) out.push_back(std::move(c));
    for (PermitCheck& c : mechanicalVentilationStructureChecks(document)) out.push_back(std::move(c));  // vent2
    for (PermitCheck& c : ventilationCapacityChecks(document)) out.push_back(std::move(c));  // A2-6 (docs/lanes/vent3.md)
    // docs/337: the cooking appliances (令第20条の3: 火を使用する室): their place, kind and heat output go on the plan.
    // docs/395 (A2-1): and each room's airflow against what it needs (昭和45年建設省告示第1826号 第三).
    if (cooking > 0) {
      const auto rows = fireRoomVentilation(document);
      bool attention = false, input = false;
      std::string details = "こんろ等 " + std::to_string(cooking) + " か所の位置・種別・発熱量を平面図に書きます。";
      std::vector<ObjectId> targets;
      for (const FireRoomRow& r : rows) {
        attention = attention || r.attention;
        input = input || r.state == "入力不足";
        details += "\n■ " + r.name + "：" + r.state + "\n" + r.details;
        if (r.attention) targets.insert(targets.end(), r.devices.begin(), r.devices.end());
      }
      details += "\n告示第1826号（平成12年告示第2465号までの改正を入れた国交省の全文と、令和5年国交省告示第207号（令和5年4月1日施行。"
                 "「必要有効換気量」などの字の改正で、式・係数は同じ）の新旧対照表で確認）。"
                 "令第20条の3 第1項第二号（延べ 100㎡以内の一戸建ての住宅の調理室で 12kW 以下・換気の面積が床面積の1/10かつ0.8㎡以上）・"
                 "第三号（調理室以外で 6kW 以下・換気上有効な開口）は、室の開口の「換気の面積」と計画概要の主要用途・延べ面積から"
                 "判定し、当たる室は対象外にしています（開口が換気上有効な位置かは図で確かめます）。"
                 "排気口（換気扇）の位置は天井から 80cm 以内か、給気口の高さは天井高と比べて、置いた機器の高さ（中心）から照らします。"
                 "煙突（告示 第三 三）と換気扇等の無い排気口・排気筒の有効断面積は入力が無く、計算していません。排気フードの不燃材料は図で確かめます。";
      out.push_back({"火を使用する設備器具", input ? "入力不足" : attention ? "要確認" : "入力済み", details, targets, attention});
    } else {
      // Lane codereview3: a kitchen with no appliance placed had no row at all.
      std::vector<ObjectId> kitchens;
      for (const RoomRow& r : roomSchedule(document).rows)
        if (isKitchenRoom(r)) kitchens.push_back(r.id);
      if (!kitchens.empty())
        out.push_back({"火を使用する設備器具", "未入力",
                       "台所（" + someNames(document, kitchens) + "）に、こんろ等が置かれていません。平面図に位置・種別・発熱量を書き、換気の量（令第20条の3）を照らします。"
                       "電気のこんろだけの時も、「電気」のこんろとして置きます。",
                       kitchens, true});
    }
  }
  addPermitBasementCheck(document, out);  // A4-4 (docs/lanes/basement.md)
  addBasementDwellingCheck(document, out);  // docs/lanes/region2.md (世田谷区 第9条)
  for (PermitCheck& c : fixturePlanChecks(document)) out.push_back(std::move(c));  // docs/lanes/fixtures.md
  for (PermitCheck& c : atticPlanChecks(document)) out.push_back(std::move(c));  // docs/lanes/rebarloft.md
  for (PermitCheck& c : porchFloorChecks(document)) out.push_back(std::move(c));  // docs/lanes/porch.md
  for (PermitCheck& c : bayWindowFloorChecks(document)) out.push_back(std::move(c));  // docs/lanes/baywindow.md
  return out;
}

std::vector<PermitCheck> permitRoofChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto mm = [](double v) { return number(v, 0) + " mm"; };
  // Walls standing up to each roof (fitted to it, docs/100).
  std::map<ObjectId, std::vector<ObjectId>> wallsUp;
  for (const Object& o : document.objects())
    if (attribute(o, "kind") == "wall" && !attribute(o, "top_roof").empty()) wallsUp[attribute(o, "top_roof")].push_back(o.id);
  int roofs = 0;
  for (const Object& o : document.objects()) {
    if (attribute(o, "kind") != "roof") continue;
    ++roofs;
    const nlohmann::json spec = nlohmann::json::parse(attribute(o, "roof_spec"), nullptr, false);
    if (!spec.is_object()) {
      out.push_back({o.name, "未評価", "屋根ツールの寸法を読めません（形を直接変えた屋根）。勾配・軒の出は図で確かめます。", {o.id}, true});
      continue;
    }
    const std::string kind = spec.value("kind", std::string("gable"));
    const std::string shape = kind == "gable" ? "切妻" : kind == "hip" ? "寄棟" : kind == "shed" ? "片流れ" : kind;
    const double eave = spec.value("eave", 600.0), verge = spec.value("gable_eave", 300.0);
    std::string details = shape + "　勾配 " + number(spec.value("pitch", 0.0), 1) + " 寸（" + number(spec.value("pitch", 0.0), 1) +
                          "/10）\n軒の出 " + mm(eave);
    if (kind != "hip") details += "　けらばの出 " + mm(verge);
    if (spec.contains("sides") && spec.at("sides").is_array() && !spec.at("sides").empty())
      details += "\n辺ごとの勾配・出あり " + std::to_string(spec.at("sides").size()) + " 辺";
    if (spec.contains("wall_sides") && spec.at("wall_sides").is_array() && !spec.at("wall_sides").empty())
      details += "\n壁に付く辺 " + std::to_string(spec.at("wall_sides").size()) + "（そこには軒が出ません）";
    if (const std::string type = attribute(o, "type_name"); !type.empty()) details += "\n種類 " + type;
    std::vector<ObjectId> targets{o.id};
    const auto up = wallsUp.find(o.id);
    if (up != wallsUp.end()) {
      details += "\n屋根まで立ち上げた壁 " + std::to_string(up->second.size()) + " 枚";
      targets.insert(targets.end(), up->second.begin(), up->second.end());
    } else {
      details += "\n屋根まで立ち上げた壁なし（妻壁が三角にならず、壁と屋根の間が空いて見えます。屋根のプロパティ「下の壁：合わせる」）";
    }
    double furthest = std::max(eave, kind == "hip" ? 0.0 : verge);
    if (spec.contains("sides") && spec.at("sides").is_array())
      for (const auto& one : spec.at("sides"))
        if (one.is_object()) furthest = std::max(furthest, one.value("eave", 0.0));
    if (furthest >= 1000.0) details += "\n出が 1 m 以上：先から 1 m を除いた部分が建築面積に入ります（令 2 条 1 項 2 号）";
    out.push_back({o.name, up != wallsUp.end() ? "入力済み" : "要確認", details, targets, up == wallsUp.end()});
    // Lane blankwalk5: a long outer wall with a lean-to over one end of it stays low there: a gap with no word of it anywhere.
    if (const auto gaps = Modeler::wallsWithGapUnderRoof(document, o.id); !gaps.empty()) {
      std::vector<ObjectId> ids{o.id};
      ids.insert(ids.end(), gaps.begin(), gaps.end());
      out.push_back({"壁と屋根のすき間（" + o.name + "）", "要確認",
                     "長い外壁 " + std::to_string(gaps.size()) + " 枚の、この屋根の下に入る所が屋根まで届いていません（三角のすき間が残ります）。"
                     "下のボタンで、その部分だけを屋根の下面まで伸ばせます。ほかの部分の高さは変わりません。",
                     ids, true});
    }
    // docs/lanes/smallrules.md (A8-6): a tile roof's 平部 against the region's V0 (告示109号 第1 第3号ニ).
    if (const TileFastening tiles = tileFastening(document, o); tiles.tile) {
      std::string more = tiles.text;
      if (const std::string shape = attribute(o, "tile_shape"); !shape.empty()) more += "\n瓦の形 " + tileShapeLabel(shape);
      if (const std::string nails = attribute(o, "tile_nails"); !nails.empty())
        more += "　平部のくぎ等 " + std::string(nails == "2" ? "2 本以上" : "1 本");
      more += "\n軒・けらばは 3 本以上のくぎ等、むねは芯材にねじ（同 第3号イ〜ハ。V0 によらない）。平成12年建設省告示第1458号の構造計算で"
              "確かめた時は、この限りでない。";
      out.push_back({o.name + " の瓦の留め付け（平部）", tiles.state, more, {o.id}, tiles.state != "参考値内"});
    }
  }
  if (roofs == 0) out.push_back({"屋根", "未入力", "屋根ツールで外周を描き、勾配と軒の出を入れます。", {}, true});
  // Lane blankwalk4: one roof drawn and the stage was done, with two rooms of the ground floor open to the sky.
  if (roofs > 0)
    for (const RooflessPart& part : rooflessParts(document)) {
      std::string names;
      for (const auto& n : part.rooms) names += (names.empty() ? "" : "・") + n;
      out.push_back({"屋根の無い所（" + part.level + "）", "未入力",
                     (names.empty() ? part.level : names) + " の上に、屋根も上の階もありません（約 " + number(part.area / 1e6, 1) +
                         " m²）。" + part.level + " の平面で、その上の外周をなぞると下屋ができます。上の階の壁に付く辺には、軒は出ません。",
                     {}, true});
    }
  // Lane blankwalk4: 「入力済み」 for a roof whose build-up only the wall quantity's window said was missing.
  std::vector<ObjectId> plain;
  for (const Object& o : document.objects())
    if (attribute(o, "kind") == "roof" && !roofTypeOf(o) && !Modeler::layerUsage(document, o) && attribute(o, "roof_spec").size() > 2) plain.push_back(o.id);
  if (!plain.empty())
    out.push_back({"屋根の構成", "未入力",
                   "屋根 " + std::to_string(plain.size()) + " 枚に、ふき材と下地の構成がありません（壁量の屋根の重さ・仕上表・矩計図に使います）。下のボタンで選ぶと、属性の「屋根の構成」でまとめて決められます。",
                   plain, true});
  // Lane drawcheck §12 (ペルソナ 2 G-02): a roof (its eaves), a canopy, a balcony past the site's boundary: 規定外 on a road's
  // side (法第44条第1項), 要確認 on a neighbour's.
  for (const SiteOverhang& o : siteOverhangs(document))
    out.push_back({"敷地境界を越える部分（" + o.name + "）", o.road ? "規定外" : "要確認", siteOverhangText(o), {o.part}, true});

  std::vector<ObjectId> canopies;
  std::string canopyDetails;
  int canopiesOut = 0;
  for (const Object& o : document.objects()) {
    if (attribute(o, "kind") != "canopy") continue;
    const nlohmann::json c = nlohmann::json::parse(attribute(o, "canopy"), nullptr, false);
    canopies.push_back(o.id);
    if (!c.is_object()) continue;
    const double depth = c.value("depth", 0.0);
    if (depth >= 1000.0) ++canopiesOut;
    if (canopies.size() <= 5) canopyDetails += "\n" + o.name + "　出 " + mm(depth) + "　幅 " + mm(c.value("width", 0.0));
  }
  if (!canopies.empty()) {
    std::string details = "庇 " + std::to_string(canopies.size()) + " 枚" + canopyDetails;
    if (canopies.size() > 5) details += "\nほか " + std::to_string(canopies.size() - 5) + " 枚";
    if (canopiesOut > 0)  // lane porch: from every end
      details += "\n出が 1 m 以上の庇 " + std::to_string(canopiesOut) + " 枚：端（先と両側）から 1 m 後退した線の内側が建築面積に入ります";
    out.push_back({"庇", "入力済み", details, canopies});
  }

  std::vector<ObjectId> balconies, balconiesOpen;
  std::string balconyDetails, balconyMissing;
  for (const Object& o : document.objects()) {
    if (attribute(o, "kind") != "balcony") continue;
    const nlohmann::json b = nlohmann::json::parse(attribute(o, "balcony"), nullptr, false);
    balconies.push_back(o.id);
    // Lane persona3a (K-11): its waterproofing and drainage, given or not (the plans say them; nothing is assumed).
    if (b.is_object()) {
      std::string lacking;
      if (balconyWaterproof(document, o).empty()) lacking += "防水";  // lane drawreview7: the 外部仕上げ's too
      if (b.value("drain", std::string()).empty()) lacking += std::string(lacking.empty() ? "" : "・") + "排水";
      if (!lacking.empty()) {
        balconiesOpen.push_back(o.id);
        balconyMissing += "\n" + o.name + "：" + lacking + "が未入力";
      }
    }
    if (!b.is_object() || balconies.size() > 5) continue;
    const std::string how = b.value("floor_area", std::string());
    const std::string floor = how == "count" ? "床面積に入れる（手で選択）" : how == "exclude" ? "床面積に入れない（手で選択）"
                                                                         : "床面積は通達どおり（自動）";
    balconyDetails += "\n" + o.name + "　出 " + mm(b.value("depth", 0.0)) + "　幅 " + mm(b.value("width", 0.0));
    if (b.value("posts", 0) > 0) balconyDetails += "　柱 " + std::to_string(b.value("posts", 0)) + " 本";
    balconyDetails += "　" + floor;
    if (const std::string w = balconyWaterproof(document, o); !w.empty()) balconyDetails += "　防水 " + w;
    if (!b.value("drain", std::string()).empty()) balconyDetails += "　排水 " + b.value("drain", std::string());
  }
  if (!balconies.empty()) {
    std::string details = "バルコニー " + std::to_string(balconies.size()) + " 個" + balconyDetails;
    if (balconies.size() > 5) details += "\nほか " + std::to_string(balconies.size() - 5) + " 個";
    details += "\n建築面積・床面積への入り方は面積の表の注にあります。";
    out.push_back({"バルコニー", "入力済み", details, balconies});
    // Lane persona3a (K-11): the balcony's waterproofing and drainage are on the plans and sections (the app does not
    // choose them): asked for until given.
    if (!balconiesOpen.empty())
      out.push_back({"バルコニーの防水・排水", "未入力",
                     "バルコニーの防水（例：FRP防水）と排水（例：ドレン・オーバーフロー管）を入れると、平面図の注に出ます："
                     "バルコニーを選んで属性の「防水」「排水」（AI は change_balcony の waterproof・drain）。" + balconyMissing,
                     balconiesOpen, true});
  }

  for (PermitCheck& c : porchRoofChecks(document)) out.push_back(std::move(c));  // docs/lanes/porch.md
  for (PermitCheck& c : bayWindowRoofChecks(document)) out.push_back(std::move(c));  // docs/lanes/baywindow.md
  if (const auto differs = roofBoardIssues(document); !differs.empty()) {  // lane panelfix2
    std::string text;
    std::vector<ObjectId> targets;
    for (const RoofBoardIssue& i : differs) text += (text.empty() ? "" : "\n") + i.text, targets.push_back(i.roof);
    out.push_back({kRoofBoardItem, "要確認", text, targets, true});
  }
  const AreaTable areas = areaTable(document);
  if (areas.buildingKnown) {
    std::string details = "建築面積 " + m2(areas.buildingArea) + "（壁芯の各階の平面と、1 m 以上出た軒・庇・バルコニーの端から 1 m を除いた部分を重ねた物）";
    for (std::size_t i = 0; i < std::min<std::size_t>(areas.legalNotes.size(), 4); ++i) details += "\n" + areas.legalNotes[i];
    out.push_back({"建築面積", "参考値", details, {}});
  } else {
    out.push_back({"建築面積", "未評価", "面積の表で建築面積を出せません。階と壁で閉じた平面を確かめます。", {}, true});
  }
  out.push_back({"まだ確かめていない事", "未評価",
                 "屋根の構造・材料（防火の区域による屋根の性能）、高さの制限（斜線など）、採光に効く軒・庇の出（第 4 工程の採光）、"
                 "屋根の排水。申請先と申請時点の法令で確かめます。",
                 {}});
  return out;
}

std::vector<PermitCheck> permitBraceChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto made = construction::checkWallQuantity(document);
  if (!made) {
    out.push_back({"壁量", "未評価", "壁量の比較を出せません：" + made.error(), {}, true});
    return out;
  }
  const nlohmann::json report = nlohmann::json::parse(*made, nullptr, false);
  if (!report.is_object()) {
    out.push_back({"壁量", "未評価", "壁量の比較を読めません。", {}, true});
    return out;
  }
  const auto stateOf = [](const nlohmann::json& row) { return construction::wallRowState(row, "参考値内", "要確認"); };  // lane wallpart1
  const auto metres = [](const nlohmann::json& v) { return v.is_number() ? number(v.get<double>(), 2) + " m" : std::string("—"); };
  const auto directionName = [](const std::string& d) { return d.empty() ? std::string() : d + " 方向"; };
  // The walls counted for a storey and direction (to select them).
  const auto wallsOf = [&](const std::string& floor, const std::string& direction) {
    std::vector<ObjectId> ids;
    for (const auto& w : report.value("walls", nlohmann::json::array()))
      if (w.value("floor", std::string()) == floor && w.value("direction", std::string()) == direction && w.contains("id") &&
          w.at("id").is_string() && document.find(w.at("id").get<std::string>()))  // walls of the model only
        ids.push_back(w.at("id").get<std::string>());
    return ids;
  };
  const auto reasons = [](const nlohmann::json& row) {
    std::string text;
    for (const auto& r : row.value("reasons", nlohmann::json::array()))
      if (r.is_string()) text += "\n" + r.get<std::string>();
    return text;
  };
  // Lane wallmove1: bearing walls the walls drawn no longer hold (moved, deleted, shorter, an opening put in): told first, though the
  // storey may be enough without them.
  if (const auto off = report.find("walls_off"); off != report.end() && !off->empty()) {
    std::string text;
    std::vector<ObjectId> braces;
    std::set<std::string> ids;
    for (const auto& w : *off) text += (text.empty() ? "" : "\n") + w.at("text").get<std::string>(), ids.insert(w.at("id").get<std::string>());
    for (const auto& o : document.objects())
      if (const auto of = o.attributes.find("bearing_wall"); of != o.attributes.end() && ids.count(of->second)) braces.push_back(o.id);
    out.push_back({"描いた壁と合わない耐力壁", "要確認",
                   text + "\n壁量・四分割には数えていません。すること：耐力壁を今の壁に合わせる（筋かい・面材・柱・壁量の計算を一度に直します）か、壁・開口を元の位置に戻します",
                   braces, true});
  }
  // Lane outerface1: 面材 that do not touch the timbers they are nailed to: for the designer to look at, however the storey comes out.
  for (const auto& notice : report.value("panel_contact_notices", nlohmann::json::array())) {
    const std::string floor = notice.value("floor", std::string()), direction = notice.value("direction", std::string());
    std::set<std::string> ids;
    for (const auto& id : notice.value("walls", nlohmann::json::array())) ids.insert(id.get<std::string>());
    std::vector<ObjectId> sheets;
    for (const auto& o : document.objects())
      if (const auto of = o.attributes.find("bearing_wall"); of != o.attributes.end() && ids.count(of->second))
        if (const auto kind = o.attributes.find("kind"); kind != o.attributes.end() && kind->second == "wall_panel") sheets.push_back(o.id);
    out.push_back({notice.value("name", floor) + " " + directionName(direction) + "の面材の取り付く面", "要確認",
                   notice.value("text", std::string()) + "\n根拠：" + notice.value("basis", std::string()), sheets, true});
  }
  for (const auto& row : report.value("rows", nlohmann::json::array())) {
    const std::string floor = row.value("floor", std::string()), direction = row.value("direction", std::string());
    const std::string status = row.value("status", std::string("not_evaluated"));
    if (floor.empty() && report.at("rows").size() > 1) {  // lane lawsafe1: a storey of the model the inputs do not have
      out.push_back({"壁量に入っていない階", "未評価",
                     "ツール › 木造 › 木造の壁量... の階の表に、この階を足します（AI は set_wall_calculation の floors）。" + reasons(row), {}, true});
      continue;
    }
    if (floor.empty()) {
      out.push_back({"壁量の入力", "未入力",
                     "壁量の計算に使う階・荷重・耐力壁の仕様がまだありません（ツール › 木造 › 木造の壁量... で入れます。AI は set_wall_calculation）。" + reasons(row),
                     {}, true});
      continue;
    }
    const nlohmann::json existing = row.value("existing_m", nlohmann::json()), required = row.value("required_m", nlohmann::json());
    // Lane wallsafe1: short by less than the digits written: the two numbers were the same beside 「要確認」.
    const bool shortWalls = existing.is_number() && required.is_number() && existing.get<double>() + 1e-10 < required.get<double>();
    const std::string details = "存在壁量 " + (shortWalls ? besideLimit(existing.get<double>(), required.get<double>(), 2, true) + " m" : metres(existing)) + "　必要壁量 " +
                                (shortWalls ? besideLimit(required.get<double>(), existing.get<double>(), 2, true) + " m" : metres(required)) + reasons(row) +
                                (row.contains("uncounted_walls") ? "\n" + row.at("uncounted_walls").at("text").get<std::string>() : std::string()) +
                                // lane gridframe: Lw given as it is (the person's value, its source)
                                (row.value("lw_given", false) ? "\n" + row.value("lw_basis", std::string()) : std::string()) +
                                // lane lw1: Lw from the formula (the model's Σwi or the person's): its lines
                                (row.value("lw_route", std::string()) == "model" || row.value("lw_route", std::string()) == "given_weight"
                                     ? "\n" + row.value("lw_basis", std::string())
                                     : std::string());
    const std::string name = row.value("name", floor);  // the storey's name for people (floor: its id)
    // Lane persona3a (K-04): the inputs differ from the model (the house changed after they were given): looked at.
    std::string stale;  // lane oneanswer1: enough with the model's values too, it is a note here (the inputs' own row below asks)
    for (const auto& d : row.value("input_differs", nlohmann::json::array())) stale += "\n" + d.get<std::string>();
    if (!stale.empty()) stale = (status == "pass" ? "\n参考：入力がモデルと違います（モデルの値にしても足りる）：" : "\n入力がモデルと違います（形を変えた後、入れ直していない？）：") + stale;
    std::string rough;  // the 見付面積 against the model's rough estimate: said, not judged
    for (const auto& d : row.value("input_notes", nlohmann::json::array()))
      rough += "\n参考：" + d.get<std::string>() + (status == "pass" ? "（差が大きい：入力を確かめる。モデルの値にしても足りる）" : "（差が大きい：入力を確かめる）");
    out.push_back({name + " " + directionName(direction) + "の壁量", stateOf(row), details + stale + rough, wallsOf(floor, direction),
                   status != "pass"});
  }
  for (const auto& row : report.value("quarter_balance", nlohmann::json::array())) {
    const std::string floor = row.value("floor", std::string()), direction = row.value("direction", std::string());
    const std::string status = row.value("status", std::string("not_evaluated"));
    std::string details;
    if (row.contains("wall_ratio") && row.at("wall_ratio").is_number())
      details = "壁率比 " + besideLimit(row.at("wall_ratio").get<double>(), 0.5, 2, row.at("wall_ratio").get<double>() < 0.5 - 1e-10);
    if (row.contains("basis") && row.at("basis").is_string()) details += (details.empty() ? "" : "　") + row.at("basis").get<std::string>();
    for (const auto& s : row.value("strips", nlohmann::json::array()))
      if (s.contains("ratio") && s.at("ratio").is_number())
        details += "\n側端部分　存在 " + metres(s.value("existing_m", nlohmann::json())) + "／必要 " +
                   metres(s.value("required_m", nlohmann::json())) + "　充足率 " + besideLimit(s.at("ratio").get<double>(), 1, 2, s.at("ratio").get<double>() < 1 - 1e-10) +
                   // docs/lanes/permit-gaps.md: how a 下屋's single-storey value was found.
                   (s.value("upper_floor", std::string()) == "none" && s.contains("lw_basis") ? "\n　" + s.value("lw_basis", std::string()) : "");
    details += reasons(row);
    if (row.contains("uncounted_walls")) details += "\n" + row.at("uncounted_walls").at("text").get<std::string>();  // lane houses6a
    const std::string name = row.value("name", floor);
    std::string stale;  // lane codereview3: as the 壁量 row
    for (const auto& d : row.value("input_differs", nlohmann::json::array())) stale += "\n" + d.get<std::string>();
    if (!stale.empty()) details += (status == "pass" ? "\n参考：入力がモデルと違います（モデルの値にしても満たす）：" : "\n入力がモデルと違います（形を変えた後、入れ直していない？）：") + stale;
    out.push_back({name + " " + directionName(direction) + "の四分割", stateOf(row), details.empty() ? "—" : details, wallsOf(floor, direction), status != "pass"});
  }
  // Lane oneanswer1: the inputs that are not the model's (persona3a K-04), one row of their own: the rows above are judged with both.
  if (const auto differs = report.value("model_differs", nlohmann::json::array()); !differs.empty()) {
    std::string text;
    for (const auto& d : differs) text += (text.empty() ? "" : "\n") + d.value("text", std::string());
    out.push_back({"壁量の計算の入力とモデル", "要確認",
                   "入力がモデルと違います（形を変えた後、入れ直していない？）：\n" + text +
                       "\n木造の壁量の窓で値を確かめて入れ直します（AI は structure_assist の suggested_wall_floors を見て set_wall_calculation）。",
                   {}, true});
  }
  // Lane loads: the lean-to's weight (下屋の重さ): the person's value and the sum from the model (令第84条), both shown;
  // when neither is there, what the sum is missing, and where to give it.
  for (const auto& row : report.value("quarter_balance", nlohmann::json::array())) {
    if (!row.contains("lean_to_load") || !row.at("lean_to_load").is_object()) continue;
    const nlohmann::json& load = row.at("lean_to_load");
    const std::string floor = row.value("floor", std::string());
    double given = 0, direct = 0;
    for (const auto& f : report.value("inputs", nlohmann::json::object()).value("floors", nlohmann::json::array())) {
      if (f.value("id", std::string()) != floor) continue;
      if (f.contains("lean_to_weight_kn") && f.at("lean_to_weight_kn").is_number()) given = f.at("lean_to_weight_kn").get<double>();
      if (f.contains("lean_to_cm_m2") && f.at("lean_to_cm_m2").is_number()) direct = f.at("lean_to_cm_m2").get<double>();
    }
    const bool modelled = load.value("status", std::string()) == "ok";
    std::string details;
    // docs/lanes/smallfix4.md (A1-9): which value the side part uses, said first: the single-storey value given by hand
    // (lean_to_cm_m2) before any weight; else the weight given; else the sum from the model.
    if (direct > 0)
      details = "平屋としての必要壁量 " + number(direct, 1) + " cm/m² が入っています（lean_to_cm_m2。これを一番先に使い、下屋の重さからの計算は使いません。"
                "重さから出すには、木造の壁量の階の表の「下屋の必要壁量 cm/m²」を空にします）\n";
    if (given > 0) details += "入力の値 " + number(given, 1) + " kN（" + std::string(direct > 0 ? "参考" : "人が入れた値を先に使います") + "）\n";
    if (modelled) {
      details += "モデルからの積み上げ " + number(load.at("weight_kn").get<double>(), 1) + " kN" + (given > 0 || direct > 0 ? "（参考）" : "（必要壁量に使います）");
      for (const auto& p : load.value("parts", nlohmann::json::array()))
        details += "\n　" + p.value("part", std::string()) + "　" + p.value("name", std::string()) + "：" + p.value("basis", std::string()) + " ＝ " +
                   number(p.value("kn", 0.0), 2) + " kN";
    } else {
      details += "モデルからの積み上げは未評価。足りない物：";
      for (const auto& m : load.value("missing", nlohmann::json::array())) details += "\n　・" + m.get<std::string>();
      details += "\nすること：" + load.value("how", std::string()) +
                 (given > 0 || direct > 0 ? "" : "。または、木造の壁量の階の表の「下屋の重さ kN」に値を入れます");
    }
    details += "\n" + load.value("not_included", std::string()) + "\n" + load.value("basis", std::string());
    out.push_back({row.value("name", floor) + " 下屋の重さ", given > 0 || direct > 0 || modelled ? "入力済み" : "未入力", details, {},
                   given <= 0 && direct <= 0 && !modelled});
    break;  // one lean-to (the same for both directions)
  }
  if (report.value("stale_table", false))
    out.push_back({"係数表", "要確認", "保存した係数表が、今の版と違います。表を確かめて入れ直します。", {}, true});
  out.push_back({"照らした値", "参考", report.value("notice", std::string()), {}});
  for (PermitCheck& c : atticWallChecks(document)) out.push_back(std::move(c));  // docs/lanes/rebarloft.md
  // docs/358: 柱頭・柱脚の接合方法 by the N value method, read with the walls above.
  if (const auto nv = construction::columnNValues(document)) {
    const nlohmann::json n = nlohmann::json::parse(*nv);
    const std::string status = n.value("status", std::string());
    std::string details;
    if (status == "not_evaluated" && n.value("columns", nlohmann::json::array()).empty()) {
      for (const auto& why : n.value("reasons", nlohmann::json::array())) details += (details.empty() ? "" : "\n") + why.get<std::string>();
    } else {
      details = "計算した柱 " + std::to_string(n.value("evaluated", 0)) + "、未評価の柱 " + std::to_string(n.value("not_evaluated", 0));
      std::string joints;
      const nlohmann::json jointCounts = n.value("joints", nlohmann::json::object());  // kept: items() refers to it
      for (const auto& [mark, count] : jointCounts.items())
        joints += (joints.empty() ? "" : "、") + mark + " " + std::to_string(count.get<int>()) + " 本";
      if (!joints.empty()) details += "\n告示1460号 表三の接合方法：" + joints;
      details += "\n" + construction::jointTableSummary(*nv);  // docs/lanes/struct2 (A1-3)
      int shown = 0;
      for (const auto& c : n.value("columns", nlohmann::json::array())) {
        if (c.value("status", std::string()) == "evaluated" || shown >= 5) continue;
        ++shown;
        std::string why;
        for (const auto& r : c.value("reasons", nlohmann::json::array())) why += (why.empty() ? "" : "／") + r.get<std::string>();
        details += "\n" + c.value("floor", std::string()) + " 柱 " +
                   (c.contains("number") ? std::to_string(c.at("number").get<int>()) : c.value("column", std::string())) + "：" + why;
      }
      for (const auto& why : n.value("reasons", nlohmann::json::array())) details += "\n" + why.get<std::string>();
      // Lane gridframe: first-storey columns under the middle of a second-storey braced bay (no column over them).
      int underBay = 0;
      std::string underNote;
      for (const auto& c : n.value("columns", nlohmann::json::array()))
        if (c.contains("upper_bay_note")) ++underBay, underNote = c.value("upper_bay_note", std::string());
      if (underBay > 0) details += "\n1階の柱 " + std::to_string(underBay) + " 本：" + underNote;
      int upperOnly = 0;  // lane structaudit1
      std::string upperNote;
      for (const auto& c : n.value("columns", nlohmann::json::array()))
        if (c.contains("upper_only_note")) ++upperOnly, upperNote = c.value("upper_only_note", std::string());
      if (upperOnly > 0) details += "\n2階の柱 " + std::to_string(upperOnly) + " 本：" + upperNote;
    }
    // Lane housefix2: the columns the calculation does not ask of are joined too (令第47条).
    const OtherColumnJoints others = otherColumnJoints(document);
    if (!others.columns.empty()) details += "\n" + otherColumnNote(document);
    const bool open = status != "evaluated" || (!others.columns.empty() && !others.known());
    details += "\n" + n.value("basis", std::string()) + "\n金物の製品は選んでいません。架構の金物の実物との照合は未評価。";
    out.push_back({"柱頭・柱脚の接合（N値計算）", open ? "要確認" : "参考", details, {}, open});
  }
  // Lane sectab (例題H の 2 回目の比べ E): the 柱の小径 (令第43条第1項) the paper writes 「未入力」 where a storey's Wd is not
  // known: said here too, with what to give.
  {
    const auto columns = columnRows(document);
    const ColumnSizeRoute route = columnSizeRouteOf(document);  // lane colsize
    const bool second = route.route == "actual_load";
    int unknown = 0, outside = 0;
    std::string thin;  // lane wallsfirst2: the rows under what is asked, with the figures and what to do
    double most = 0;
    std::map<int, std::string> unread;  // lane lawaudit3: a storey with its weight and no Wd (a room's use the table does not have)
    std::string slender;  // lane codereview3: 令第43条第6項, the same table's other column
    for (const ColumnRow& c : columns) {
      if (c.slenderness > 150.0 + 1e-9) slender += "\n" + c.role + "　有効細長比 " + number(c.slenderness, 1) + "（150 以下：令第43条第6項）";
      if (!c.requiredMm) {
        ++unknown;
        if (!c.wdNm2 && !c.wdMissing.empty()) unread[c.storey] = c.wdMissing;
      } else if (std::min(c.widthMm, c.depthMm) + 1e-9 < *c.requiredMm) {
        ++outside, most = std::max(most, *c.requiredMm);
        thin += "\n" + std::to_string(c.storey) + " 階の" + c.role + " " + number(c.widthMm, 0) + "×" + number(c.depthMm, 0) + "：必要な小径 " + number(*c.requiredMm, 1) + " mm に足りない";
      }
    }
    // Lane colsize: the way chosen, with Ae and Fc and where they are from.
    std::string way = "平成12年建設省告示第1349号 第一" + std::string(second ? "第2項（荷重の実況に応じた計算。国住指第147号の座屈の式）" : "");
    if (second) {
      char ae[48] = "未入力", fc[48] = "未入力";
      if (route.aeM2) std::snprintf(ae, sizeof ae, "%g m²", *route.aeM2);
      if (route.fcNmm2) std::snprintf(fc, sizeof fc, "%.1f N/mm²", *route.fcNmm2);
      way += "。Ae " + std::string(ae) + (route.aeM2 && !route.aeSource.empty() ? "（" + route.aeSource + "）" : std::string()) + "・Fc " + fc +
             (!route.fcNmm2 ? std::string() : route.aeM2 && route.fcSource == route.aeSource ? std::string("（出典は Ae と同じ）") : "（" + route.fcSource + "）") +
             "。荷重の実況に当たるかの判断は入力した人の物";
    }
    const bool missingInputs = second && (!route.aeM2 || !route.fcNmm2);
    std::string unreadWords;
    for (const auto& [storey, why] : unread) unreadWords += "\n" + std::to_string(storey) + "階：" + why;
    if (!columns.empty())
      out.push_back({"柱の小径（令第43条第1項）", !unread.empty() ? "未評価" : unknown > 0 ? "未入力" : outside > 0 || !slender.empty() ? "規定外" : "参考値内",
                     unknown > 0 ? (!unread.empty() ? (second ? way + "。\n" : std::string()) + "必要な小径を求めていない柱 " + std::to_string(unknown) + " 行。" + unreadWords
                                    : missingInputs ? way + "。\n必要な小径を求めていない柱 " + std::to_string(unknown) +
                                                        " 行。\nすること：壁量の計算の窓の「柱の小径」で、荷重負担面積 Ae と圧縮基準強度 Fc"
                                                        "（告示1452号の行か、値と出典）を入れます（AI は set_wall_calculation の column_size）。"
                                                  : (second ? way + "。\n" : std::string()) +
                                                        "Wd（その階が負担する固定荷重と積載荷重の和、N/m²）の無い階の柱 " + std::to_string(unknown) +
                                                        " 行は、必要な小径を求めていません。\nすること：壁量の計算の入力の階の「柱の小径の Wd」（出典つき）か、"
                                                        "重さと床面積を入れます（AI は set_wall_calculation の floors の wd_n_m2・wd_source）。")
                                 : "構造詳細図（柱の小径・有効細長比）の表のとおり（" + way + "）。" + thin +
                                       (thin.empty() ? std::string() : "\nすること：柱を " + number(std::ceil(most), 0) + " mm 以上の角にします（架構の部材の寸法。AI は generate_frame の inputs.sections の column に、list_sections の断面）。壁の厚さ・間柱も変わります。") + slender,
                     {}, unknown > 0 || outside > 0 || !slender.empty()});
  }
  addPermitColumnArticle43Checks(document, out);  // lane wallrates: 令第43条第2項・第4項
  std::string open;
  for (const auto& u : report.value("unassessed", nlohmann::json::array()))
    if (u.is_string()) open += (open.empty() ? "" : "、") + u.get<std::string>();
  out.push_back({"まだ確かめていない事", "未評価",
                 (open.empty() ? std::string() : open + "。") +
                     "耐力壁の配置図・壁量計算表・側端の図の書式は、申請先の様式で確かめます。",
                 {}});
  return out;
}

std::vector<PermitCheck> permitFoundationChecks(const Document& document) {
  std::vector<PermitCheck> out;
  // Lane frame5 (N1-01): the 基礎天端 under GL+300 (平成12年建設省告示第1347号 第一 第3項三号).
  {
    bool made = false;
    for (const Object& o : document.objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second.rfind("foundation_", 0) == 0) made = true;
    for (const auto& issue : construction::foundationRiseIssues(document))
      out.push_back({"基礎の立上りの地上部分の高さ（" + issue.frame + "）", made ? "規定外" : "要確認", construction::foundationRiseText(issue),
                     {issue.frameId}, true});
  }
  std::vector<std::string> open;
  const auto addOpen = [&](const nlohmann::json& list) {
    for (const auto& u : list)
      if (u.is_string() && std::find(open.begin(), open.end(), u.get<std::string>()) == open.end()) open.push_back(u.get<std::string>());
  };
  const auto made = construction::checkFoundation(document);
  const nlohmann::json plans = made ? nlohmann::json::parse(*made, nullptr, false).value("plans", nlohmann::json::array())
                                    : nlohmann::json::array();
  for (const auto& plan : plans) {
    const std::string status = plan.value("status", std::string());
    const std::string id = plan.value("foundation", std::string());
    std::string details = status == "current" ? "土台から作った基礎で、今の土台と合っています。"
                          : status == "modified" ? "基礎の形・配置が手で直されています。"
                          : status == "needs_regeneration" ? (plan.contains("added_sills") ? "土台が増えました。土台を足して基礎を作り直します。"  // lane sameid1
                                                                                          : "土台が変わりました。基礎を作り直します。")
                                                           : "基礎の元の土台を読めません。";
    for (const auto& r : plan.value("reasons", nlohmann::json::array()))
      if (r.is_string()) details += "\n" + r.get<std::string>();
    const nlohmann::json quantities = plan.value("quantities", nlohmann::json::object());
    for (const auto& [key, value] : quantities.items()) {
      const std::string part = key == "foundation_stem" ? "立上り" : key == "foundation_footing" ? "フーチング"
                               : key == "foundation_slab" ? "耐圧盤" : key == "foundation_pad" ? "束石"
                               : key == "foundation_damp_proof" ? "防湿コンクリート"
                               : key == kFoundationStep ? "基礎の段差（壁と斜めの打ち増し）"  // lane refbuild6
                               : key == "foundation_earth_floor" ? "土間コンクリート"  // docs/lanes/doma.md
                               : key == "foundation_earth_fill" ? "土間下の埋め戻し"
                               : key == "foundation_post_footing" ? "独立柱の基礎"  // lane porch2
                               : key == "foundation_terrace" ? "テラス基礎" : key;
      if (value.is_object() && value.contains("volume_m3") && value.at("volume_m3").is_number())
        details += "\n" + part + "　" + number(value.at("volume_m3").get<double>(), 3) + " m³";
    }
    // Lane refbuild6: what a place dug down takes more.
    for (const DeepFoundation& deep : deepFoundations(document))
      if (deep.plan == id) details += "\n掘り下げた所" + (deep.roomName.empty() ? std::string() : "（" + deep.roomName + "）") + "　" + deepQuantityWords(document, deep);
    // Lane pile1 (docs/lanes/pile1.md): the piles, counted apart from the concrete.
    if (const nlohmann::json piles = plan.value("piles", nlohmann::json()); piles.is_object()) {
      details += "\n杭　" +std::to_string(piles.value("count", 0)) + " 本";
      if (piles.value("length_unknown", 0) < piles.value("count", 0))
        details += "・長さの計 " + number(piles.value("total_length_mm", 0.0) / 1000.0, 2) + " m";
      if (piles.value("length_unknown", 0) > 0) details += "（長さ未入力 " + std::to_string(piles.value("length_unknown", 0)) + " 本）";
      details += "。照合の行は ツール › 基礎 › 杭（基礎ぐい）を置く・仕様... の表（AI は foundation_piles）";
    }
    addOpen(plan.value("unassessed", nlohmann::json::array()));
    std::vector<ObjectId> targets;
    if (!id.empty() && document.find(id)) targets.push_back(id);
    out.push_back({plan.value("name", std::string("基礎")), status == "current" ? "入力済み" : "要確認", details, targets,
                   status != "current"});
  }
  if (plans.empty())
    out.push_back({"基礎", "未入力", "土台を置いてから、基礎を作ります（布基礎・べた基礎）。外部の基礎詳細図を使う時は、その図番を図書に付けます。",
                   {}, true});

  const auto supports = construction::foundationSupports(document);
  const nlohmann::json report = supports ? nlohmann::json::parse(*supports, nullptr, false) : nlohmann::json();
  const nlohmann::json rows = report.is_object() ? report.value("rows", nlohmann::json::array()) : nlohmann::json::array();
  if (rows.empty()) {
    out.push_back({"土台・柱の支え", "未評価", "下の面を照らす土台・柱がありません。", {}});
  } else {
    std::map<std::string, int> counts;
    std::vector<ObjectId> looseIds;
    std::string loose, onBeam;
    std::vector<std::pair<std::string, int>> looseLines;
    for (const auto& row : rows) {
      const std::string status = row.value("status", std::string("not_evaluated"));
      ++counts[status];
      if (status == "detected") continue;
      // Lane supports2: an upper storey's column held by a beam between supports that reach the foundation: a way down
      // by the shapes (the beam's size is not looked at: said below).
      if (status == "on_beam") {
        std::string name = row.value("name", std::string());
        // Lane uxwalk1: a frame's own mark 「column/0/2/2」 is no name to find it by: where it stands.
        if (const Object* o = row.contains("id") && row.at("id").is_string() ? document.find(row.at("id").get<std::string>()) : nullptr;
            o && name.find("column") != std::string::npos) {
          const Bnd_Box box = document.worldBounds(*o);
          if (!box.IsVoid())
            name = "上の階の柱（" + number((box.CornerMin().X() + box.CornerMax().X()) / 2, 0) + ", " +
                   number((box.CornerMin().Y() + box.CornerMax().Y()) / 2, 0) + "）";
        }
        if (onBeam.size() < 400) onBeam += "\n　" + name + "：" + row.value("path", std::string());
        continue;
      }
      if (row.contains("id") && row.at("id").is_string() && document.find(row.at("id").get<std::string>()))
        looseIds.push_back(row.at("id").get<std::string>());
      {
        // docs/lanes/permit-gaps.md: a steel floor post given a product goes by it (its mark is named 「鋼製束・未選定」).
        std::string line = "\n" + (row.contains("product") ? "鋼製束（" + row.value("product", std::string()) + "）" : row.value("name", std::string())) + "　" +
                 (status == "missing" ? "支えが見つからない" : status == "partial" ? "一部だけ支えに乗る"
                  : status == "on_joint" ? "2本の土台の継ぎ目に乗る（継手の位置は仕様書で確かめる）"  // docs/348
                  : status == "out_of_range"  // docs/lanes/permit-gaps.md
                      ? std::string("製品の調整できる高さの外（コンクリートから大引まで ") +
                            (row.contains("post_height_mm") && row.at("post_height_mm").is_number()
                                 ? number(row.at("post_height_mm").get<double>(), 0) + " mm）"
                                 : std::string("—）"))
                  : status == "gap" ? "下の土台・基礎との間があいている（真下に土台が無いか、高さが合わない）"  // lane blankwalk6
                  : status == "not_evaluated" ? "未評価" : status);
        if (row.value("upper", false) && status == "missing") line += "（上の階の柱）";
        if (const std::string why = row.value("reason", std::string()); !why.empty()) line += "（" + why + "）";
        // Lane uxwalk1: twenty posts with one and the same line were five of them and 「ほか 16」: one line and how many.
        const auto same = std::find_if(looseLines.begin(), looseLines.end(), [&](const auto& l) { return l.first == line; });
        if (same == looseLines.end()) looseLines.emplace_back(line, 1);
        else ++same->second;
      }
    }
    const int held = counts["detected"] + counts["on_beam"];
    std::string details = "照らした土台・柱 " + std::to_string(rows.size()) + "：下の面が支えに乗る " +
                          std::to_string(counts["detected"]) +
                          (counts["on_beam"] > 0 ? "、梁で受ける（上の階の柱） " + std::to_string(counts["on_beam"]) : std::string()) +
                          "、それ以外 " + std::to_string(static_cast<int>(rows.size()) - held);
    int told = 0, untold = 0;
    for (const auto& [line, count] : looseLines) {
      if (++told > 5) untold += count;
      else loose += line + (count > 1 ? "　× " + std::to_string(count) : std::string());
    }
    details += loose;
    if (untold > 0) details += "\nほか " + std::to_string(untold);
    if (counts["on_beam"] > 0)
      details += "\n梁で受ける柱 " + std::to_string(counts["on_beam"]) +
                 " 本：柱の真下に柱が無く、梁が両側の支え（基礎まで届く柱・梁）の間で受けています。梁の大きさ（曲げ・せん断・たわみ）は、"
                 "下の行「上の階の柱を受ける梁（参考）」で参考に照らします（構造計算ではありません。梁の断面は構造の検討で確かめます）。" + onBeam;
    if (counts["on_beam"] > 0) open.push_back("上の階の柱を受ける梁の大きさ（参考の照合だけで、構造計算はしていません）");  // lanes supports2・beamcheck
    const bool all = held == static_cast<int>(rows.size());
    out.push_back({"土台・柱の支え", all ? "形の上で支えあり" : "要確認", details, looseIds, !all});
    // Lane beamcheck: the beams that carry those columns, as a reference (loads of 令第84条・第85条, 令第89条's long-term
    // allowable stresses from 告示第1452号, たわみ as 告示第1459号).
    if (counts["on_beam"] > 0) {
      const nlohmann::json beams = nlohmann::json::parse(upperColumnBeamChecks(document), nullptr, false);
      const nlohmann::json list = beams.is_object() ? beams.value("beams", nlohmann::json::array()) : nlohmann::json::array();
      if (!list.empty()) {
        const nlohmann::json tally = beams.value("counts", nlohmann::json::object());
        const int within = tally.value("within", 0), over = tally.value("over", 0), unknown = tally.value("not_evaluated", 0);
        std::vector<ObjectId> targets;
        std::map<std::string, int> reasons;
        std::string overText, withinText;
        double most = -1;
        std::string tightest;
        for (const auto& b : list) {
          const std::string status = b.value("status", std::string());
          if (status != "within")
            for (const auto& id : b.value("beams", nlohmann::json::array()))
              if (document.find(id.get<std::string>())) targets.push_back(id.get<std::string>());
          if (status == "not_evaluated") {
            const nlohmann::json missing = b.value("missing", nlohmann::json::array());
            if (missing.empty()) ++reasons[b.value("reason", std::string())];
            for (const auto& m : missing) ++reasons[m.get<std::string>()];
          }
          if (status == "over" && overText.size() < 900) overText += "\n超える梁：" + b.value("text", std::string());
          if (b.contains("bending") && b.at("bending").is_object()) {
            const double ratio = std::max(b.at("bending").value("ratio", 0.0), b.at("shear").value("ratio", 0.0));
            if (status != "over" && ratio > most) {
              most = ratio;
              tightest = b.value("text", std::string());
            }
          }
        }
        std::string words = "上の階の柱を受ける梁 " + std::to_string(list.size()) + " か所：参考値の内 " + std::to_string(within) + "、超える " +
                            std::to_string(over) + "、未評価 " + std::to_string(unknown);
        words += overText;
        if (!tightest.empty()) words += "\n超えない中で一番きつい梁：" + tightest;
        for (const auto& [why, n] : reasons) words += "\n未評価 " + std::to_string(n) + " か所：" + why;
        if (unknown > 0 || over > 0)
          words += "\nすること：梁の材（樹種・等級、たわみを見る時はヤング係数）は 構造・材料の入力 › 梁の材、屋根・天井・壁・床の荷重は 構造・材料の入力 › 荷重 で入れます"
                   "（AI では set_beam_timber・set_load_inputs・check_upper_column_beams）。超える時は、梁を大きくする・柱を足す（架構を作り直す）・材を変える、を構造の検討で決めます。";
        words += "\n" + beams.value("notice", std::string());
        for (const auto& a : beams.value("assumptions", nlohmann::json::array())) words += "\n・" + a.get<std::string>();
        words += "\n" + beams.value("basis", std::string());
        out.push_back({"上の階の柱を受ける梁（参考）", over > 0 ? "参考値を外れる" : unknown > 0 ? "未評価" : "参考値内", words, targets, over > 0 || unknown > 0});
        out.back().summary = beamSummary("上の階の柱を受ける梁", "か所", static_cast<int>(list.size()), over, unknown, reasons);
      }
    }
    // Lane beams2: every 横架材, as a reference (the same loads and strengths as the row above).
    {
      const nlohmann::json all = nlohmann::json::parse(allBeamChecks(document), nullptr, false);
      const nlohmann::json list = all.is_object() ? all.value("beams", nlohmann::json::array()) : nlohmann::json::array();
      if (!list.empty()) {
        const nlohmann::json tally = all.value("counts", nlohmann::json::object());
        const int within = tally.value("within", 0), over = tally.value("over", 0), unknown = tally.value("not_evaluated", 0);
        std::vector<ObjectId> targets;
        std::map<std::string, int> reasons;
        std::string overText;
        for (const auto& b : list) {
          const std::string status = b.value("status", std::string());
          if (status != "within")
            for (const auto& id : b.value("beams", nlohmann::json::array()))
              if (document.find(id.get<std::string>())) targets.push_back(id.get<std::string>());
          if (status == "over" && overText.size() < 1200) overText += "\n超える：" + b.value("text", std::string());
          if (status == "not_evaluated") {
            const nlohmann::json missing = b.value("missing", nlohmann::json::array());
            if (missing.empty()) ++reasons[b.value("reason", std::string())];
            for (const auto& m : missing) ++reasons[m.get<std::string>()];
          }
        }
        std::string words = "横架材 " + std::to_string(list.size()) + " 本：参考値の内 " + std::to_string(within) + "、超える " + std::to_string(over) + "、未評価 " + std::to_string(unknown);
        const nlohmann::json byStorey = all.value("by_storey", nlohmann::json::object());  // a named value: items() of a temporary dangles
        for (const auto& [storey, c] : byStorey.items())
          words += "\n・" + storey + "：内 " + std::to_string(c.value("within", 0)) + "・超える " + std::to_string(c.value("over", 0)) + "・未評価 " + std::to_string(c.value("not_evaluated", 0));
        words += overText;
        for (const auto& [why, n] : reasons) words += "\n未評価 " + std::to_string(n) + " 本：" + why;
        for (const auto& b : list)  // lane sheetfix1 (A-3): long, told by the length
          if (b.contains("long_span"))
            words += "\n長い：" + b.value("storey", std::string()) + " " + b.value("name", std::string()) + "（" + (b.value("axis", std::string()) == "x" ? "Y " : "X ") +
                     number(b.value("line_mm", 0.0), 0) + "）" + b.at("long_span").value("text", std::string());
        const nlohmann::json edges = all.value("unsupported_roof_edges", nlohmann::json::array());  // A-4
        for (const auto& e : edges) words += "\n" + e.value("text", std::string());
        if (unknown > 0 || over > 0)
          words += "\nすること：梁の材は 構造・材料の入力 › 梁の材、荷重は 同 › 荷重 で入れます（AI では set_beam_timber・set_load_inputs・check_beams）。超える時は、梁を大きくする・柱や束を足す・材を変える、を構造の検討で決めます。";
        const bool snowOut = !snowNotCounted(document).empty();  // lane houses6b (C-3): G + P only, in a 多雪区域
        words += "\n" + all.value("notice", std::string());
        for (const auto& a : all.value("assumptions", nlohmann::json::array())) words += "\n・" + a.get<std::string>();
        words += "\n" + all.value("basis", std::string());
        out.push_back({"横架材の検討（全部・参考）", over > 0 ? "参考値を外れる" : unknown > 0 ? "未評価" : snowOut ? "要確認" : "参考値内", words, targets, over > 0 || unknown > 0 || snowOut});
        out.back().summary = beamSummary("横架材", "本", static_cast<int>(list.size()), over, unknown, reasons) +
                             (snowOut ? "積雪は入れていません。" : "");
      }
    }
    // docs/lanes/permit-gaps.md: the 鋼製束: which product each takes, and what to do when none is chosen.
    {
      std::vector<ObjectId> unchosen;
      std::map<std::string, int> byProduct;
      for (const Object& o : document.objects()) {
        if (!Modeler::isSteelFloorPost(document, o)) continue;
        if (const auto product = Modeler::floorPostProductFor(document, o)) ++byProduct[product->name];
        else unchosen.push_back(o.id);
      }
      if (!unchosen.empty() || !byProduct.empty()) {
        std::string text;
        const auto products = Modeler::floorPostProductsOf(document).products;
        for (const auto& [name, n] : byProduct) {
          text += (text.empty() ? "" : "\n") + name + "　" + std::to_string(n) + " 本";
          for (const auto& p : products)
            if (p.name == name)
              text += "（調整 " + number(p.adjustMin, 0) + "〜" + number(p.adjustMax, 0) + " mm" +
                      (p.loadKn >= 0 ? "・耐力 " + number(p.loadKn, 1) + " kN" : std::string()) + "、資料：" + p.source + "）";
        }
        if (!unchosen.empty())
          text += (text.empty() ? "" : "\n") + std::string("製品を選んでいない鋼製束 ") + std::to_string(unchosen.size()) +
                  " 本。すること：申請 › 構造・材料の入力 › 鋼製束 で製品（調整できる高さと資料）を入れ、床束にまとめて使う製品を選びます。"
                  "1本ずつ違う時は、床束を選んでプロパティの「鋼製束の製品」で選びます（AI では set_floor_post_products・set_floor_post_product）。";
        text += "\n照らす事：コンクリートの上面から大引の下面までの高さが、製品の調整できる高さに入るか（耐力は下の行「鋼製束の耐力」）。";
        out.push_back({"鋼製束の製品", unchosen.empty() ? "入力済み" : "未入力", text, unchosen, !unchosen.empty()});
        // Lane loads: each steel post's load (the floor's loads of 令第84条・第85条 x the area it holds up) against its
        // product's long-term allowable load.
        const nlohmann::json loads = nlohmann::json::parse(floorPostLoads(document), nullptr, false);
        if (loads.is_object()) {
          const nlohmann::json counts = loads.value("counts", nlohmann::json::object());
          const int within = counts.value("within", 0), over = counts.value("over", 0), open = counts.value("not_evaluated", 0);
          std::vector<ObjectId> targets;
          std::map<std::string, int> reasons;
          std::string largest, exceeded;
          double most = -1;
          for (const auto& p : loads.value("posts", nlohmann::json::array())) {
            const std::string status = p.value("status", std::string());
            if (status != "within") targets.push_back(p.value("id", std::string()));
            if (status == "not_evaluated") ++reasons[p.value("reason", std::string())];
            if (status == "over" && exceeded.size() < 600) exceeded += "\n超える束：" + p.value("text", std::string());
            if (p.contains("load_kn") && p.at("load_kn").is_number() && p.at("load_kn").get<double>() > most && status != "not_evaluated") {
              most = p.at("load_kn").get<double>();
              largest = p.value("text", std::string());
            }
          }
          std::string words = "鋼製束 " + std::to_string(within + over + open) + " 本：製品の長期許容圧縮耐力の内 " + std::to_string(within) +
                              "、超える " + std::to_string(over) + "、未評価 " + std::to_string(open);
          if (!largest.empty()) words += "\n負担の一番大きい束：" + largest;
          words += exceeded;
          for (const auto& [why, n] : reasons) words += "\n未評価 " + std::to_string(n) + " 本：" + why;
          if (open > 0 || over > 0)
            words += "\nすること：製品の資料に長期許容圧縮耐力がある時は、構造・材料の入力 › 鋼製束 の「長期許容圧縮耐力 kN」に入れます。"
                     "超える時は束を足す（間隔を狭める）か製品を変えます。床の荷重は 構造・材料の入力 › 荷重（AI では set_floor_post_products・set_load_inputs・floor_post_loads）。";
          const nlohmann::json floor = loads.value("floor", nlohmann::json::object());
          words += "\n床の荷重：" + floor.value("dead_text", std::string()) + "、" + floor.value("live_text", std::string());
          for (const auto& a : loads.value("assumptions", nlohmann::json::array())) words += "\n・" + a.get<std::string>();
          words += "\n" + loads.value("basis", std::string());
          out.push_back({"鋼製束の耐力", over > 0 ? "参考値を外れる" : open > 0 ? "未評価" : "参考値内", words, targets, over > 0 || open > 0});
        }
      }
    }
    if (report.is_object()) {
      out.push_back({"照らした事", "参考", report.value("notice", std::string()), {}});
      addOpen(report.value("unassessed_supports", nlohmann::json::array()));
    }
  }
  out.push_back(permitFloorHeightCheck(document));  // docs/368
  for (PermitCheck& c : foundationRebarChecks(document)) out.push_back(std::move(c));  // docs/lanes/rebarloft.md
  std::string list;
  for (const auto& u : open) list += (list.empty() ? "" : "、") + u;
  out.push_back({"まだ確かめていない事", "未評価",
                 (list.empty() ? std::string("地盤・支持力、基礎の構造計算、配筋") : list) +
                     "。地盤の資料（地盤調査）と基礎伏図・配筋・人通口の記載、または外部の詳細図への参照を、申請先の様式で確かめます。",
                 {}});
  return out;
}

namespace {
// docs/210: the insulation given to a wall, slab or roof, read as people write it.
std::string insulationText(const Object& o) {
  const nlohmann::json j = nlohmann::json::parse(attribute(o, "insulation"), nullptr, false);
  if (!j.is_object()) return {};
  std::string text = j.value("material", std::string()) + " " + thicknessText(j.value("thickness_mm", 0.0)) + " mm";
  const std::string placement = j.value("placement", std::string());
  if (!placement.empty()) text += placement == "fill" ? "（充填）" : placement == "outside" ? "（外張り）" : "（内張り）";
  const auto figure = [&](const char* key) { return j.contains(key) && j.at(key).is_number(); };  // lane codereview3: a file's "2.2" threw
  if (figure("resistance")) text += "　R " + number(j.at("resistance").get<double>(), 2);
  else if (figure("conductivity") && j.at("conductivity").get<double>() > 0)
    text += "　λ " + number(j.at("conductivity").get<double>(), 3) + "（R " +
            number(j.value("thickness_mm", 0.0) / 1000 / j.at("conductivity").get<double>(), 2) + "）";
  return text;
}

// docs/225: the openings of the outer walls (外皮) as the examples' 仕様表 (外皮基準 開口部): 部位
// (窓 / ドア / 開口（建具なし）), 符号, 仕様 (fitting, product number, glass), 性能値 (heat transmittance U), 数, 資料.
// The region given for the energy documents (省エネ > 省エネの適用ルート・地域, docs/210); 0: none.
int energyRegionOf(const Document& document) {
  if (const auto& site = document.settings().siteBoundary)
    if (const Object* outline = document.find(site->outline)) {
      const int region = std::atoi(attribute(*outline, "energy_region").c_str());
      return region >= 1 && region <= 8 ? region : 0;  // lane codereview3: nothing else is a region (a damaged file's -1 read past a table)
    }
  return 0;
}

// docs/229, docs/230: the 仕様基準's values for openings, as 告示第266号 1(3) itself gives them (最終改正
// 令和6年告示第975号, read 2026-11-21): イ the heat transmittance of 開口部 (doors too) at most 2.3
// (regions 1-3), 3.5 (4), 4.7 (5-7), none (8); ロ for openings mostly of transparent material, in a
// detached house, in regions 5-7 an opening's solar gain at most 0.59 and in 8 at most 0.53 (or glass
// 0.73 / 0.66, fittings outside: docs/396; eaves: overhangChecks, docs/lanes/energy2.md).
double windowSpecU(int region) { return region <= 3 ? 2.3 : region == 4 ? 3.5 : region <= 7 ? 4.7 : -1; }
double windowSpecEta(int region) { return region >= 5 && region <= 7 ? 0.59 : region == 8 ? 0.53 : -1; }

}  // namespace
bool energyDoor(const OpeningRow& opening) {
  if (opening.fittingType == "shutter" || opening.fittingType == "hatch") return true;  // lane fittings1: not mostly of a transparent material
  return opening.kind == "door" && opening.fitting.find("開き") != std::string::npos;
}
namespace {

// Lane lawsafe1 E6: a wall the person gave as the envelope's (to a garage, 外気に通じる空間): its openings are too.
bool givenAsEnvelope(const Document& document, const ObjectId& wall) {
  const Object* o = document.find(wall);
  const nlohmann::json e = o ? nlohmann::json::parse(attribute(*o, "envelope"), nullptr, false) : nlohmann::json();
  const std::string a = e.is_object() && e.contains("adjacent") && e.at("adjacent").is_string() ? e.at("adjacent").get<std::string>() : std::string();
  return a == "outside" || a == "open" || a == "close";  // 住戸 (separator) is not: 告示第266号 1(1)ヘ
}

draw::Table openingSpecTable(const Document& document) {
  draw::Table t;
  t.title = "開口部仕様表";
  t.headers = {"部位", "符号", "仕様又は使用材料等", "性能値", "数", "資料", "基準値(参考)", "照合(参考)"};
  const int region = energyRegionOf(document);
  struct Row {
    std::vector<std::string> cells;
    int count = 0;
  };
  std::map<std::string, Row> rows;
  // A3-3 (docs/lanes/energy2.md): ひさし、軒等 from the model, for the regions with a solar shading rule.
  std::map<std::string, OverhangCheck> overhangs;
  if (windowSpecEta(region) > 0)
    for (OverhangCheck& c : overhangChecks(document, true)) overhangs[c.host + "#" + std::to_string(c.index)] = std::move(c);
  for (const OpeningRow& o : openingSchedule(document).rows) {
    if (o.inner && !givenAsEnvelope(document, o.host)) continue;  // the envelope only
    std::string spec = o.fitting;
    if (!o.product.empty()) spec += (spec.empty() ? "" : "　") + std::string("品番 ") + o.product;
    if (!o.glass.empty()) spec += (spec.empty() ? "" : "　") + o.glass;
    const std::string value = o.uValue < 0 ? "未入力"
                              : "U=" + number(o.uValue, 2) + (o.solarGain >= 0 ? "　η=" + number(o.solarGain, 2) : std::string());
    const bool door = energyDoor(o), window = !door && (o.kind == "window" || o.kind == "door");
    const std::string part = door ? "ドア" : window ? "窓" : "開口（建具なし）";
    // docs/229: the reference values and how they compare. docs/230: doors by their U only (the solar
    // gain is for openings mostly of transparent material).
    std::string need, verdict;
    if (region < 1 || region > 8) {
      need = "地域未入力";
      verdict = "未評価";
    } else {
      const double u = windowSpecU(region), eta = door ? -1.0 : windowSpecEta(region);
      std::vector<std::string> needs, verdicts;
      if (u > 0) {
        needs.push_back("U≦" + number(u, 1));
        verdicts.push_back(o.uValue < 0 ? "U 未評価" : o.uValue <= u + 1e-9 ? "U 満たす" : "U 不足");
      }
      if (eta > 0) {
        // docs/396 (A3-3): 告示第266号 1(3)ロ: イ the opening's η, ロ the glass's η (0.73 / 0.66), ハ 付属部材, ニ ひさし、軒等.
        const double glassEta = region == 8 ? 0.66 : 0.73;
        needs.push_back("η≦" + number(eta, 2) + "・ガラスη≦" + number(glassEta, 2) + "・付属部材・ひさし等のいずれか");
        if (o.solarGain >= 0 && o.solarGain <= eta + 1e-9) verdicts.push_back("η 満たす");
        else if (o.glassSolarGain >= 0 && o.glassSolarGain <= glassEta + 1e-9) verdicts.push_back("ガラスη 満たす");
        else if (!o.shading.empty()) verdicts.push_back("付属部材で満たす");
        else {
          // A3-3 (docs/lanes/energy2.md): ニ ひさし、軒等, from the model.
          const auto found = overhangs.find(o.host + "#" + std::to_string(o.index));
          const std::string eave = found == overhangs.end() ? std::string("ひさし・軒等は図で確認") : overhangText(found->second);
          const std::string way = found == overhangs.end() ? std::string() : found->second.verdict;
          if (way == "meets" || way == "partial") verdicts.push_back(eave);
          else verdicts.push_back((o.solarGain < 0 && o.glassSolarGain < 0 ? "η 未入力（" : "η 不足（") + eave + "）");
        }
      }
      if (needs.empty()) {
        need = "基準なし";
        verdict = "対象外";
      } else {
        for (std::size_t i = 0; i < needs.size(); ++i) {
          need += (i ? "　" : "") + needs[i];
          verdict += (i ? "・" : "") + verdicts[i];
        }
        if (o.performanceStale) verdict += "・要確認（性能を入れた後に建具が変わった）";  // lane lawsafe1 E8
      }
    }
    // Openings of one mark and spec in one row; split when their verdicts differ (one under the eaves, one not).
    Row& r = rows[(door ? "1" : window ? "0" : "2") + o.mark + "｜" + spec + "｜" + value + "｜" + verdict];
    if (r.count == 0) r.cells = {part, o.mark, spec, value, "", o.performanceSource, need, verdict};
    ++r.count;
  }
  double skylights = 0.0;  // lane lawsafe1 E3: 告示第266号 1(3)イ・ロ: a 天窓 is an opening too; its U is not an input yet
  for (const PlacedRoofPart& p : roofParts(document)) {
    if (p.spec.kind != "skylight" || !p.lost.empty()) continue;
    skylights += p.spec.width * p.spec.length;
    const bool known = region >= 1 && region <= 8;
    const double u = known ? windowSpecU(region) : -1, eta = known ? windowSpecEta(region) : -1;
    std::string need = known ? "" : "地域未入力", verdict = known ? "" : "未評価";
    if (u > 0) need = "U≦" + number(u, 1), verdict = "U 未評価";
    if (eta > 0) {
      need += (need.empty() ? "" : "　") + ("η≦" + number(eta, 2));
      verdict += (verdict.empty() ? "" : "・") + std::string("日射遮蔽 要確認");
    }
    if (need.empty()) need = "基準なし", verdict = "対象外";
    Row& r = rows["3" + p.id];
    r.cells = {"天窓", p.spec.mark, p.name + (p.spec.product.empty() ? "" : "　品番 " + p.spec.product), "未入力", "", "", need, verdict};
    r.count = 1;
  }
  if (rows.empty()) return t;
  // Lane codereview3: with no performance given too: the sheet is left out by its caller (openingRated), but the checklist read an
  // empty table as a house with no window (「該当部位なし」).
  for (auto& [key, r] : rows) {
    r.cells[4] = std::to_string(r.count);
    t.rows.push_back(r.cells);
  }
  t.notes = {"外壁の窓・ドア・開口です。性能値は入れた熱貫流率 U（W/(m2K)）と日射熱取得率 η（入れた物）。",
             "基準値(参考)：仕様基準（平成28年国土交通省告示第266号、最終改正 令和6年告示第975号）1(3) の開口部の熱貫流率と"
             "日射遮蔽（5〜8 地域）の値。告示の本文から取った（2026-11-21）。日射遮蔽は面積の大部分が透明な開口部が対象なので、引違いの掃き出し窓は符号が AD でも窓に数え、開き戸だけをドアとして熱貫流率だけを照らす。",
             "日射遮蔽（告示 1(3)ロ、本文で確認 2026-12-01）は、開口部の η、ガラスの η（5〜7 地域 0.73 以下・8 地域 0.66 以下、JIS R 3106）、"
             "付属部材（紙障子・外付けブラインド・同等以上で開口部に建築的に取り付ける物）、ひさし・軒等（オーバーハング型で、外壁からの出が"
             "その下端から開口部の下端までの高さの 0.3 倍以上）のいずれかで満たす。ひさし・軒等はモデルの形から照らす：窓の幅の"
             "両端・1/4・中央で、窓の上にある屋根の軒・庇・バルコニー等の外壁からの出 D と、その先の下端から窓の下端までの高さ H"
             "（D≧0.3H）。下端は日除けの先端で測る。窓の幅をどこまで覆えばよいか・下端を測る所は本文に無いので、"
             "一部だけ覆う時は要確認、測り方は審査機関に確かめる。"
             "「開口部比率」の区分は、今の告示第266号・第1106号の本文に無いので使いません。合否の判定ではありません。"};
  // docs/237: 告示 1(3)イ・ロ: windows whose total area is at most 2 % of the floor area may be left out
  // of the heat transmittance rule, and openings (not skylights) at most 4 % of the solar-gain rule.
  // Windows here: the outer walls' windows and plain openings, and the skylights (lane lawsafe1 E3).
  if (skylights > 0)
    t.notes.push_back("要確認：天窓の熱貫流率 U・日射熱取得率 η を入れる欄はまだ無い。カタログの値で基準値と照らし、図面に書き足す。");
  double windows = skylights;
  for (const OpeningRow& o : openingSchedule(document).rows)
    if ((!o.inner || givenAsEnvelope(document, o.host)) && !energyDoor(o)) windows += o.shape().area();
  const AreaTable areas = areaTable(document);
  const double floor = areas.legalTotal > 0.0 ? areas.legalTotal : areas.enclosedTotal;
  if (floor <= 0.0) {
    t.notes.push_back("小さい窓の除外（床面積の 2％・4％以下）：床面積が出ないので見ていません。");
  } else {
    const double share = windows / floor * 100.0;
    // Lane hlast (見12): the floor area as the outline writes it.
    const double written = areas.legalTotal > 0.0 ? permitTotalFloorArea(document, areas) : permitAreaValue(document, floor);
    t.notes.push_back("窓の面積の合計 " + number(windows / 1e6, 2) + " m2（床面積 " + number(written, 2) + " m2 の " +
                      number(share, 1) + "％）：" +
                      (share <= 2.0 ? "2％以下なので、熱貫流率の基準から除くことができます（告示 1(3)イ）。"
                                    : "2％を超えるので、熱貫流率の基準から除くことはできません。") +
                      (share <= 4.0 ? "4％以下なので、日射遮蔽の基準から除くことができます（同ロ、天窓を除く）。"
                                    : "4％を超えるので、日射遮蔽の基準から除くことはできません。"));
  }
  return t;
}

// Lane drawsmall3: the thickness in a board's name (「 t28」) is another than its member's (「850×12」).
bool namedThicknessDiffers(const std::string& section, const std::string& name) {
  const std::size_t by = section.rfind("×");
  if (by == std::string::npos) return false;
  const std::string named = " " + name;
  const double own = std::strtod(section.c_str() + by + std::string("×").size(), nullptr);
  for (std::size_t p = named.find(" t"); p != std::string::npos; p = named.find(" t", p + 1))
    if (const double v = std::strtod(named.c_str() + p + 2, nullptr); v > 0 && own > 0 && std::abs(v - own) > 0.6) return true;
  return false;
}

draw::Table materialTableOf(const Document& document) {
  draw::Table t;
  t.title = "使用構造材料一覧表";
  t.headers = {"部位", "断面 (mm)", "数", "材料（樹種等）", "等級・規格", "含水率", "防腐・防蟻", "資料"};
  const auto made = construction::takeOff(document);
  if (!made) return t;
  const auto report = nlohmann::json::parse(*made, nullptr, false);
  if (!report.is_object() || !report.contains("rows")) return t;
  const auto given = Modeler::structuralMaterialsOf(document);
  const auto lookup = [&](const std::string& role) -> const Modeler::StructuralMaterial* {
    for (const auto& m : given)
      if (m.role == role) return &m;
    // Lane houses2: 「それ以外」 is the timber's: a sheet (耐力壁の面材) read 「すぎ・無等級」 from it.
    if (role == "wall_panel" || role == "floor_sheathing") return nullptr;
    for (const auto& m : given)
      if (m.role == "default") return &m;
    return nullptr;
  };
  // Rows of the take-off grouped by role and section (the lengths are left to the take-off table).
  std::vector<std::pair<std::string, std::string>> order;
  int unclassified = 0;  // lane codereview3: said in the notes
  std::map<std::pair<std::string, std::string>, std::pair<std::string, int>> grouped;  // -> (role name, count)
  std::map<std::pair<std::string, double>, double> boardAreas;  // lane handcheck3: (board, thickness) -> m2
  std::map<std::pair<std::string, std::string>, std::string> ownMaterial;  // lane roofparts1: 野地板・鼻隠し, given with the part
  for (const auto& row : report.at("rows")) {
    const std::string role = row.value("role", std::string());
    if (role == "fascia") continue;  // lane roofux1fix: no structural timber (仕様表・特記仕様書 have it)
    if (role == "unclassified") {
      unclassified += row.value("count", 0);
      continue;
    }
    // Lane roofmat1: a 野地板 of another material (another roof's) is a row of its own ("\n": none in a section or a material).
    const std::string own = construction::materialWithPart(role) ? row.value("part_material", std::string()) : std::string();
    const std::string section = row.value("section", std::string()) + (own.empty() ? std::string() : "\n" + own);
    const auto key = std::make_pair(role, section);
    if (!own.empty()) ownMaterial[key] = own;  // lane roofparts1
    auto [it, fresh] = grouped.try_emplace(key, row.value("role_name", role), 0);
    if (fresh) order.push_back(key);
    it->second.second += row.value("count", 0);
    if (role == "floor_sheathing" || role == "roof_sheathing" || role == "wall_panel") {  // lane handcheck3: its area beside its number
      const auto figure = [&](const char* name) { return row.contains(name) && row.at(name).is_number() ? row.at(name).get<double>() : 0.0; };
      const double area = row.contains("area_m2") && row.at("area_m2").is_number() ? figure("area_m2") : figure("width_mm") * figure("total_length_mm") / 1e6;
      const std::string section = row.value("section", std::string()), thick = "厚";  // a 野地板's section is 「厚12」
      const double depth = figure("depth_mm") > 0 ? figure("depth_mm") : section.rfind(thick, 0) == 0 ? std::atof(section.c_str() + thick.size()) : 0.0;
      const std::pair<std::string, double> board{row.value("role_name", role), depth};
      if (area > 0 && depth > 0) boardAreas[board] += area;
    }
  }
  // In the order of the guide's roles (sill, floor girder ... rafter).
  // (as roles.json lists them; the parsed object would sort the keys)
  std::map<std::string, std::size_t> rank;
  for (const char* role : {"sill", "floor_girder", "floor_post", "joist", "floor_sheathing", "through_column", "column",
                           "stud", "rim_beam", "floor_beam", "eave_beam", "roof_beam", "sloped_beam", "eave_arm", "verge_arm", "blocking", "horizontal_brace", "brace",
                           "roof_post", "roof_nuki", "roof_sway_brace", "purlin", "ridge", "rafter", "hip_rafter", "valley_rafter", "rafter_hanger", "fascia", "roof_sheathing", "lintel", "window_sill"})
    rank.emplace(role, rank.size());
  std::stable_sort(order.begin(), order.end(), [&](const auto& a, const auto& b) {
    const auto ra = rank.count(a.first) ? rank.at(a.first) : rank.size();
    const auto rb = rank.count(b.first) ? rank.at(b.first) : rank.size();
    return ra < rb;
  });
  int missing = 0;
  bool noBoards = false;
  for (const auto& key : order) {
    const auto& [name, count] = grouped.at(key);
    if (construction::materialWithPart(key.first)) {  // lane roofparts1, roofux1fix: the 野地板, as given with it
      const auto own = ownMaterial.find(key);
      noBoards |= own == ownMaterial.end();
      t.rows.push_back({name, key.second.substr(0, key.second.find('\n')), std::to_string(count), own == ownMaterial.end() ? std::string("未入力") : own->second, "—", "", "", "架構の入力"});
      continue;
    }
    const auto* m = lookup(key.first);
    if (!m) ++missing;
    t.rows.push_back({name, key.second, std::to_string(count), m ? m->material : "未入力", m ? (m->grade.empty() ? "未入力" : m->grade) : "未入力",
                      m ? m->moisture : "", m ? m->treatment : "", m ? m->source : ""});
  }
  const StructuralSpecs specs = structuralSpecsOf(document);
  t.notes = {std::string("部位・断面・数は木造架構の部材（拾い出し）から。材料・等級・規格・含水率・防腐防蟻は入力した値で、品質の確認はしていません。") +
             // Lane permitread2 (例題K): the same measure read 未入力 here and 入力済み on the 構造詳細図（仕様）.
             (specs.decay.empty() ? std::string("含水率・防腐防蟻の空欄は未入力です（地面から 1 m 以内の防腐・防蟻の措置は、構造詳細図（仕様）にも書きます）。")
                                  : "含水率の空欄は未入力です。防腐・防蟻の空欄は部材ごとの入力が無い所で、地面から 1 m 以内の措置は構造詳細図（仕様）のとおり（" + specs.decay + "）。")};
  // Lane drawreview6 (例題G A-83: 「850×12」 of a 「t28」 board with nothing said): the thickness in the material's name and the member's.
  std::set<std::string> otherThickness;
  for (const auto& key : order) {
    const auto* m = key.first == "floor_sheathing" ? lookup(key.first) : nullptr;
    if (m && namedThicknessDiffers(key.second, m->material + " " + m->grade)) otherThickness.insert(key.second);
  }
  if (!otherThickness.empty()) {
    std::string sizes;
    for (const std::string& s : otherThickness) sizes += (sizes.empty() ? "" : "、") + s;
    t.notes.push_back("要確認：床下地合板の名前の厚さと、部材の厚さが違う物があります（" + sizes + "）。どちらの厚さにするか決めてください。");
  }
  // Lane handcheck3: a board is counted by the frame's pieces (a 野地板 by the roof's faces): the area tells how much there is of it.
  if (!boardAreas.empty()) {
    std::string areas;
    bool roofBoards = false;
    for (const auto& [board, area] : boardAreas) {
      areas += (areas.empty() ? "" : "、") + board.first + " 厚 " + number(board.second, board.second == std::floor(board.second) ? 0 : 1) + "：" + number(area, 2) + " ㎡";
      roofBoards |= board.first.find("野地板") != std::string::npos;
    }
    t.notes.push_back("板の面積（部材の寸法から。切り無駄・割増しは入っていない）：" + areas + "。" + (roofBoards ? "野地板の数は、屋根の面の数です（板の枚数ではない）。" : ""));
  }
  {  // Lane handcheck3: a storey's floor on 根太 whose boards the frame does not have (the second storey's) was missing here with no word.
    std::set<std::string> joists, boards;
    for (const Object& o : document.objects()) {
      const std::string key = attribute(o, "frame_key");
      if (key.rfind("floor/", 0) != 0 || key.size() < 8) continue;
      const std::size_t end = key.find('/', 6);
      if (end == std::string::npos) continue;
      const std::string storey = key.substr(6, end - 6);
      const auto under = [&](const char* part) { return key.compare(end + 1, std::string(part).size(), part) == 0; };
      if (under("joists/")) joists.insert(storey);
      if (under("cell/") && key.size() > 6 && key.compare(key.size() - 6, 6, "/board") == 0) boards.insert(storey);
    }
    for (const std::string& storey : joists)
      if (!boards.count(storey))
        t.notes.push_back("要確認：" + storey + " 階の根太の上の床下地の板は、架構に入っていません（この表・数量・図に無い）。板の種類・厚さを決めて、別に拾います。");
  }
  if (noBoards) t.notes.push_back("野地板の材料が未入力です（野地板か屋根を選び、属性の「屋根の部材」で入れます）。");
  for (const auto& off : construction::framesOffTheirRoofs(document)) t.notes.push_back("要確認：" + off.text);  // lane roofux1fix
  if (unclassified > 0) t.notes.push_back("要確認：部位（用途）の分からない木材 " + std::to_string(unclassified) + " 個は、この表に入っていません（部材の種類を入れます）。");
  if (missing > 0) t.notes.push_back("材料が未入力の部位が " + std::to_string(missing) + " 行あります（申請 › 構造・材料の入力... の「使用構造材料」で入れます）。");
  return t;
}

}  // namespace

// docs/224: the equipment table (機器表) as the examples of 省エネ drawings carry it: 部位 (kind),
// 仕様又は使用材料等 (name, model), 性能値, 数, 資料.
draw::Table equipmentTable(const Document& document) {
  draw::Table t;
  t.title = "機器表";
  t.headers = {"部位", "仕様又は使用材料等", "性能値", "数", "資料"};
  const auto& kinds = Modeler::equipmentKinds();
  const auto items = Modeler::equipmentOf(document);
  // docs/lanes/energy3.md: 規則第3条 表（は）の機器表は位置と制御方法も示す。
  // Lane energydoc: 建築基準法施行規則 第1条の3 表二（八十五の二）(the 仕様基準, no 適判; e-Gov 2026-12-17) asks the 機器表 for the
  // same 種別、位置、仕様、数及び制御方法: the columns are there whatever the route.
  const bool placed = true;
  if (placed) t.headers = {"部位", "仕様又は使用材料等", "性能値", "位置", "制御方法", "数", "資料"};
  // Lane housefix2: a range hood placed on the plans with no row of its own.
  const PlacedEquipment onPlans = placedEquipment(document);
  const bool hoodListed = std::any_of(items.begin(), items.end(), [](const Modeler::EquipmentItem& e) { return e.name.find("レンジフード") != std::string::npos; });
  for (const auto& [key, label] : kinds) {
    for (const auto& e : items)
      if (e.kind == key) {
        if (placed)
          t.rows.push_back({label, e.name + (e.model.empty() ? "" : "　型番：" + e.model), e.value.empty() ? "未入力" : e.value,
                            e.location.empty() ? equipmentLocationGuess(document, e.kind) : e.location,
                            e.control.empty() ? "未入力" : e.control, equipmentCountWords(document, e.kind, e.count), e.source});
        else
          t.rows.push_back({label, e.name + (e.model.empty() ? "" : "　型番：" + e.model), e.value.empty() ? "未入力" : e.value,
                            equipmentCountWords(document, e.kind, e.count), e.source});
      }
    if (key == "ventilation" && !items.empty() && onPlans.hoods > 0 && !hoodListed) {
      std::string flow;
      for (const double v : onPlans.hoodM3h) flow += (flow.empty() ? "" : "・") + number(v, 0) + " m³/h";
      t.rows.push_back({label, "レンジフード（平面図に置いた物。型番 未入力）", flow.empty() ? "未入力" : flow, onPlans.hoodPlaces.empty() ? "未入力" : onPlans.hoodPlaces,
                        "未入力", std::to_string(onPlans.hoods), "平面図の機器"});
    }
  }
  // Lane drawpolish1: what keeps rain, rats and insects out of the ventilation's openings to the outside (令129条の2の5).
  if (!t.rows.empty())
    for (auto& row : ventOutletRows(document)) t.rows.push_back(std::move(row));
  t.notes = {"入れた機器と資料の一覧です。基準値との照合・一次エネルギー消費量の計算はしていません。"};
  if (std::any_of(t.rows.begin(), t.rows.end(), [](const auto& r) { return r.size() > 1 && r[r.size() - 2].rfind("一式（", 0) == 0; }))
    t.notes.push_back("照明の「一式」の台数は、モデルに置いた照明の数です（照明の位置は各階平面図には描いていません。電灯・コンセント図を出す時は、その図に描きます）。");  // lane drawreview5
  for (const EquipmentMismatch& d : equipmentMismatches(document)) t.notes.push_back("要確認：" + d.text);  // lane energyfix
  // docs/238: what the 仕様基準 asks of each kind of equipment in the table, as 告示第266号 2 gives it
  // (最終改正 令和6年告示第975号, read 2026-11-21), for the site's region. Only for reference: the kind of
  // machine (room air conditioner, gas boiler...) is not known, so nothing is judged.
  const int region = energyRegionOf(document);
  const auto has = [&](const std::string& kind) {
    return std::any_of(items.begin(), items.end(), [&](const Modeler::EquipmentItem& e) { return e.kind == kind; });
  };
  std::vector<std::string> spec;
  if (has("heating_cooling")) {
    if (region == 0) {
      spec.push_back("暖房：地域の区分が未入力なので出していません。");
    } else if (region == 8) {
      spec.push_back("暖房：8 地域は基準がありません。");
    } else {
      spec.push_back("暖房（全体）：ダクト式セントラル空調機（ヒートポンプ熱源）");
      if (region <= 4) {
        spec.push_back("暖房（居室のみ）：温水パネルラジエーター（石油熱源機 熱効率 83.0％以上、");
        spec.push_back("　ガス熱源機 78.9％以上、電気ヒートポンプ熱源機。配管に断熱被覆）、");
        spec.push_back("　強制対流式の密閉式石油ストーブ（熱効率 86.0％以上）、又はルームエアコン");
      } else {
        spec.push_back("暖房（居室のみ）：温水パネルラジエーター（石油熱源機 熱効率 87.8％以上、");
        spec.push_back("　ガス熱源機 82.5％以上、電気ヒートポンプ熱源機。配管に断熱被覆）、又はルームエアコン");
      }
      spec.push_back("　（暖房能力÷消費電力 ≧ −0.321×暖房能力(kW)＋6.16）");
    }
    spec.push_back("冷房（全体）：ダクト式セントラル空調機（ヒートポンプ熱源）");
    spec.push_back("冷房（居室のみ）：ルームエアコン（冷房能力÷消費電力 ≧ −0.504×冷房能力(kW)＋5.88）");
  }
  if (has("ventilation")) {
    spec.push_back("換気：比消費電力 0.3 W/(m3/h) 以下（熱交換型は有効換気量率で除した値）、");
    spec.push_back("　内径 75 mm 以上のダクトと直流電動機のダクト式第一種（熱交換なし）、");
    spec.push_back("　内径 75 mm 以上のダクト式第二種・第三種、又は壁付式第二種・第三種");
  }
  if (has("lighting")) {
    spec.push_back("照明：非居室に白熱灯又はこれと同等以下の性能の照明を使わない");
    // A3-5 (docs/lanes/energy2.md): the rooms that are 非居室 by their kind (given, or guessed from the name).
    std::string others, unknownNames;
    int unknown = 0;
    const RoomSchedule all = roomSchedule(document);
    // Lane housefix2: two rooms of one name (each storey's トイレ) by their storeys, and the ones without a kind named.
    const auto nameOf = [&](const RoomRow& r) {
      const bool twice = std::count_if(all.rows.begin(), all.rows.end(), [&](const RoomRow& o) { return o.name == r.name; }) > 1;
      return (r.name.empty() ? std::string("（室名なし）") : r.name) + (twice && !r.level.empty() ? "（" + r.level + "）" : "");
    };
    for (const RoomRow& r : all.rows) {
      const RoomKind* k = findRoomKind(r.kind);
      if (!k && isVoidRoom(r.name, r.use)) continue;  // no floor of its own to light
      if (!k) ++unknown, unknownNames += (unknownNames.empty() ? "" : "・") + nameOf(r);
      else if (!k->habitable) others += (others.empty() ? "" : "・") + nameOf(r);
    }
    if (!others.empty()) spec.push_back("　非居室（室の種類から）：" + others);
    if (unknown > 0) spec.push_back("　室の種類が決まらない室 " + std::to_string(unknown) + "：" + unknownNames);
  }
  if (has("hot_water")) {
    if (region == 0) {
      spec.push_back("給湯：地域の区分が未入力なので出していません。");
    } else if (region <= 4) {
      static const char* kHeatPump[] = {"", "3.5", "3.2", "3.0", "2.9"};
      spec.push_back("給湯：石油給湯機 モード熱効率 81.3％以上、ガス給湯機 83.7％以上、");
      spec.push_back(std::string("　又は CO2 冷媒の電気ヒートポンプ給湯機（年間給湯保温効率又は年間給湯効率 ") + kHeatPump[region] +
                     " 以上）");
    } else {
      spec.push_back("給湯：石油給湯機 モード熱効率 77.8％以上、ガス給湯機 78.2％以上、");
      spec.push_back("　又は CO2 冷媒の電気ヒートポンプ給湯機");
    }
    // docs/239: 告示 2 ただし書き: with no 浴室等, 台所 and 洗面所, (5) does not apply. Only noted when
    // there are rooms and none of them is of these kinds; the designer decides.
    // A3-5 (docs/lanes/energy2.md): by the room's kind (given, or guessed from its name and use), no longer its name alone.
    const auto rooms = roomSchedule(document).rows;
    const bool wet = std::any_of(rooms.begin(), rooms.end(), [](const RoomRow& r) {
      const RoomKind* k = findRoomKind(r.kind);
      return k && k->wet;
    });
    if (!rooms.empty() && !wet) {
      spec.push_back("　室の種類に浴室・台所・洗面所がありません。どれも無い住戸には、");
      spec.push_back("　給湯の基準は適用しません（告示第266号 2 ただし書き）。");
    }
  }
  if (!spec.empty()) {
    t.notes.push_back(std::string("仕様基準（告示第266号 2") + (region ? "、" + std::to_string(region) + " 地域" : std::string()) +
                      "）の参考。どれかに当たるか、計算で同等以上：");
    t.notes.insert(t.notes.end(), spec.begin(), spec.end());
  }
  return t;
}

namespace {  // docs/lanes/energy3.md: equipmentTable above is seen by EnergyDocuments.h

// docs/223: the insulation specification table put beside the insulation drawings, as the examples
// of 省エネ drawings carry one on the same sheet (部位・仕様又は使用材料等・厚さ・性能値): one row per
// part and insulation, with how many walls / floors / roofs have it.
// docs/228: the thermal resistance the 仕様基準 asks of insulation in a timber house (木造軸組), by
// part, method and region: 告示第266号 1(2)ロ(イ)'s table for a detached house (最終改正 令和6年告示第
// 975号), checked against the notice's own text 2026-11-21 (docs/230; regions 4 and 5-7 have the same
// values for timber). Columns 1-2, 3, 4-7, 8; below 0: no value for that region. Floors: その他の部分
// (whether a floor faces outside air is not known).
struct SpecR {
  double fill[4], outside[4];
};
const SpecR kSpecRoof{{6.6, 4.6, 4.6, 0.96}, {5.7, 4.0, 4.0, 0.78}};
const SpecR kSpecCeiling{{5.7, 4.0, 4.0, 0.78}, {5.7, 4.0, 4.0, 0.78}};  // docs/236: 天井 (屋根又は天井 for 外張)
const SpecR kSpecWall{{3.3, 2.2, 2.2, -1}, {2.9, 1.7, 1.7, -1}};
const SpecR kSpecFloorOther{{3.3, 3.3, 2.2, -1}, {-1, -1, -1, -1}};
const SpecR kSpecFloorOutside{{5.2, 5.2, 3.3, -1}, {3.8, 3.8, 2.5, -1}};
int specColumn(int region) { return region <= 2 ? 0 : region == 3 ? 1 : region <= 7 ? 2 : 3; }

const char* const kNoInsulation = "（断熱材の入力なし）";  // lane codereview3
// Whether a sheet of them has something to show (the table is made either way: the checklist reads what is missing from it).
bool insulationGiven(const draw::Table& t) {
  return std::any_of(t.rows.begin(), t.rows.end(), [](const auto& r) { return r.size() > 1 && r[1] != kNoInsulation; });
}
bool openingRated(const draw::Table& t) {
  return std::any_of(t.rows.begin(), t.rows.end(), [](const auto& r) { return r.size() > 3 && r[3].rfind("U=", 0) == 0; });
}

draw::Table insulationSpecTable(const Document& document, std::vector<ObjectId>* fallShort = nullptr) {
  draw::Table t;
  t.title = "断熱仕様表";
  t.headers = {"部位", "仕様又は使用材料等", "厚さ(mm)", "性能値", "数", "基準値(参考)", "照合(参考)"};
  const int region = energyRegionOf(document);
  struct Row {
    std::string material, thickness, value, need, verdict;
    int count = 0;
    std::vector<ObjectId> ids;  // lane blankwalk1
    bool outsideAir = false;  // lane energyext: a floor given as 外気に接する部分
  };
  std::map<std::pair<int, std::string>, Row> rows;  // (part order, key) -> row
  bool beamTops = false, stems = false;
  // Lane review10: insulation thicker than the layer it goes in does not go in as given: its R is not yet the part's (the sheet
  // said 「満たす」, and the notes under it that it does not fit).
  std::set<ObjectId> tooThick;
  for (const InsulationDepthIssue& i : insulationDepthIssues(document))
    if (!i.layer.empty()) tooThick.insert(i.ids.begin(), i.ids.end());
  // Lane drawreview6 (例題E A-66: 「満たす」 of a floor the 1階床伏図 says it does not go in): the joists it is between, of the frame.
  std::vector<std::string> floorsTooThick;  // lane mockreview3: why, under the table (the row said it does not fit, the notes only the roof's)
  for (const SiteFit& f : siteFits(document))
    if (f.kind == "insulation_over_joist" && !f.ids.empty()) {
      tooThick.insert(f.ids.front());
      if (std::find(floorsTooThick.begin(), floorsTooThick.end(), f.text) == floorsTooThick.end()) floorsTooThick.push_back(f.text);
    }
  std::set<ObjectId> overAir;  // lane lawsafe1 E5: floors the shape has over the outside air, not told apart by the person
  for (const EnvelopePart& p : envelopeInputs(document).parts)
    if (p.part == "floor" && p.adjacent == "outside") overAir.insert(p.id);
  for (const Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    const int order = kind == "roof" ? 0 : kind == "ceiling" ? 1 : kind == "wall" ? 2 : kind == "slab" ? 3 : -1;  // docs/236
    if (order < 0) continue;
    const nlohmann::json j = nlohmann::json::parse(attribute(o, "insulation"), nullptr, false);
    if (!j.is_object() || j.value("material", std::string()).empty()) continue;
    // Lane codereview3: a partition's glass wool (for sound) is not the envelope's (docs/350), nor is a part said not to be of it.
    {
      const nlohmann::json given = nlohmann::json::parse(attribute(o, "envelope"), nullptr, false);
      const std::string adjacent = given.is_object() && given.contains("adjacent") && given.at("adjacent").is_string()
                                       ? given.at("adjacent").get<std::string>() : std::string();
      const auto preset = construction::wallType(attribute(o, "wall_type"));  // (a floor or a roof has none)
      if (adjacent == "none" || (adjacent.empty() && order == 2 && preset && !preset->exterior)) continue;
    }
    const std::string placement = j.value("placement", std::string());
    const bool beamTop = order == 1 && j.value("position", std::string()) == "beam_top";  // docs/lanes/rooflayers.md (A3-4)
    if (beamTop) beamTops = true;
    Row row;
    row.material = j.value("material", std::string()) +
                   (beamTop ? "（桁上断熱・外張り）"
                    : placement == "fill" ? "（充填）" : placement == "outside" ? "（外張り）" : placement == "inside" ? "（内張り）" : "");
    row.thickness = thicknessText(j.value("thickness_mm", 0.0));
    double r = -1;
    const auto figure = [&](const char* key) { return j.contains(key) && j.at(key).is_number() && j.at(key).get<double>() > 0; };
    if (figure("resistance")) r = j.at("resistance").get<double>();
    else if (figure("conductivity"))
      r = j.value("thickness_mm", 0.0) / 1000 / j.at("conductivity").get<double>();
    row.value = r > 0 ? "R=" + number(r, 2) : "未入力";
    // docs/228: the reference value and how it compares. Lane energyext: a floor given as 外気に接する部分 (its
    // insulation_exposure) by that row of the notice.
    row.outsideAir = order == 3 && attribute(o, "insulation_exposure") == "outside_air";
    const SpecR& spec = order == 0 ? kSpecRoof : order == 1 ? kSpecCeiling : order == 2 ? kSpecWall
                        : row.outsideAir ? kSpecFloorOutside : kSpecFloorOther;
    if (region < 1 || region > 8) {
      row.need = "地域未入力";
      row.verdict = "未評価";
    } else if (placement.empty()) {
      row.need = "工法未入力";
      row.verdict = "未評価";
    } else if (placement == "inside" && order != 2) {
      // Lane lawaudit1: 告示第266号 1(2)ロ(イ) 備考1: 「内張断熱」 is a wall's; the 屋根・天井・床 have no value for it (they were
      // compared with the lower 外張 one).
      row.need = "告示の表に無い（内張りは壁だけ）";
      row.verdict = "未評価";
    } else {
      const double need = (placement == "fill" ? spec.fill : spec.outside)[specColumn(region)];
      if (need < 0) {
        row.need = "基準なし";
        row.verdict = "対象外";
      } else {
        row.need = "R≧" + number(need, need < 1 ? 2 : 1);
        row.verdict = r <= 0 ? "未評価" : r + 1e-9 >= need ? "満たす" : "不足";
        if (order == 3 && attribute(o, "insulation_exposure").empty() && overAir.count(o.id) && row.verdict == "満たす") {
          const double air = (placement == "fill" ? kSpecFloorOutside.fill : kSpecFloorOutside.outside)[specColumn(region)];
          if (air > 0 && r + 1e-9 < air) {  // 備考6: up to 5 % of the floor area may be 「その他の部分」: the person's call
            row.need = "R≧" + number(air, 1) + "（下が外気。床面積の 5％以下なら R≧" + number(need, 1) + "）";
            row.verdict = "要確認";
          }
        }
        // Lane lawsafe1 E12: R and thickness ÷ λ disagree by over 5 % (a catalogue's rounding is less) and the smaller falls short.
        if (row.verdict == "満たす" && figure("resistance") && figure("conductivity")) {
          const double made = j.value("thickness_mm", 0.0) / 1000 / j.at("conductivity").get<double>();
          if (made > 0 && made < 0.95 * r && made + 1e-9 < need) row.verdict = "要確認（厚さ÷λ は R=" + number(made, 2) + "）";
        }
        if (tooThick.count(o.id) && (row.verdict == "満たす" || row.verdict == "要確認")) row.verdict = "要確認（層に納まらない）";
      }
    }
    Row& slot = rows[{order, std::string(row.outsideAir ? "外気｜" : "") + row.material + "｜" + row.thickness + "｜" + row.value +
                               "｜" + row.verdict}];  // lane lawsafe1 E14: R=2.20 written for one that meets and one that does not
    if (slot.count == 0) slot = row;
    ++slot.count;
    slot.ids.push_back(o.id);
  }
  if (fallShort)
    for (const auto& [key, r] : rows)
      if (r.verdict == "不足" && fallShort->empty()) *fallShort = r.ids;
  // Lane codereview3: the envelope's parts with no insulation given (as envelopeInputs finds them): they were nowhere on the sheet,
  // and the checklist read the rest as the whole (「適」, or 「該当部位なし」 with none given).
  std::map<std::string, int> bareParts;
  std::string bareOf;
  for (const EnvelopePart& p : envelopeInputs(document).parts) {
    if (!p.material.empty() || p.resistance > 0 || p.adjacent == "none" || p.overLeanTo) continue;  // (overLeanTo: its wall has a row)
    const char* part = p.part == "roof" ? "屋根" : p.part == "ceiling" ? "天井" : p.part == "wall" ? "壁" : p.part == "floor" ? "床" : nullptr;
    if (!part) continue;
    const Object* o = document.find(p.id);
    if (o && attribute(*o, "insulation_exposure") == "outside_air") continue;  // told apart by its own row (外気に接する部分)
    if (const std::string kind = o ? attribute(*o, "kind") : std::string();  // lane blankwalk1: with none short, the first part with none
        fallShort && (kind == "roof" || kind == "ceiling" || kind == "wall" || kind == "slab") && (fallShort->empty() || (bareOf == part && bareParts.count(part))))
      fallShort->push_back(p.id), bareOf = part;
    ++bareParts[part];
  }
  const char* parts[] = {"屋根", "天井", "壁", "床"};
  for (const auto& [key, r] : rows)
    t.rows.push_back({r.material.find("桁上断熱") != std::string::npos ? "天井（桁上）"
                      : r.outsideAir                                  ? "床（外気に接する部分）"  // lane energyext
                                                                      : parts[key.first],
                      r.material, r.thickness, r.value, std::to_string(r.count), r.need, r.verdict});
  for (const char* part : parts)
    if (const auto it = bareParts.find(part); it != bareParts.end())
      t.rows.push_back({part, kNoInsulation, "—", "未入力", std::to_string(it->second), "", "未入力"});
  for (auto& r : foundationInsulationRows(document)) {  // lane energyfix: 基礎断熱, as the other sheets read it
    stems = true;
    t.rows.push_back(std::move(r));
  }
  t.notes = {"性能値は、入れた熱抵抗 R、または厚さ÷熱伝導率（m2K/W）。",
             "基準値(参考)：仕様基準（平成28年国土交通省告示第266号、最終改正 令和6年告示第975号）1(2)ロ の断熱材の熱抵抗の"
             "基準値、一戸建て・木造軸組構法の値。告示の本文と照らした（2026-11-21）。",
             "床は「その他の部分」の値。断熱の入力で「外気に接する部分」とした床（跳ね出し・ピロティ上など）は、その行の値（充填 5.2・5.2・3.3、"
             "外張 3.8・3.8・2.5）。枠組壁工法・"
             "熱貫流率 U による確かめ方は見ていない。合否の判定ではありません。申請先と申請時点の告示で確かめます。"};
  if (stems)
    t.notes.push_back("基礎壁は、基礎の立上りに入れた断熱（基礎断熱）を、土間床等の外周部分の基礎壁の基準値と比べる。「外気に接する部分」か"
                      "「その他の部分」かが未入力の物は両方の値と比べ、高い方の値以上なら満たす、間なら要確認、低い方の値未満なら不足とする。");
  if (const std::string over = insulationDepthWarning(document); !over.empty())  // lane energyfix
    t.notes.push_back("要確認：" + over);
  for (const std::string& why : floorsTooThick) t.notes.push_back("要確認：" + why);
  if (!rows.empty())  // lane sheeteyes2
    if (std::string bays = bayWindowInsulationNote(document, std::nan(""), false); !bays.empty()) t.notes.push_back(std::move(bays));
  // docs/lanes/rooflayers.md (A3-4): 天井断熱 is 充填 (告示266号: 天井にあっては天井面); 桁上断熱 is 外張断熱 (同 備考1: 屋根
  // 及び天井にあっては屋根たる木、小屋梁及び軒桁の室外側), the row 屋根又は天井.
  if (beamTops)
    t.notes.push_back("桁上断熱は、告示266号 1(2)ロ(イ) 備考1 の外張断熱（屋根及び天井は屋根たる木・小屋梁・軒桁の室外側に断熱施工）"
                      "として「屋根又は天井」の外張断熱の値。国交省 住宅省エネルギー技術講習テキスト（設計・施工編、全国（4〜7地域）版）"
                      "p.030「桁上断熱…も、外張断熱工法の一つ」（2026-12-02 確認）。");
  return t;
}
}  // namespace

// Lane sheetnotes: the tables above, for the checklist (SheetNotes.cpp).
draw::Table insulationSpecificationTable(const Document& document) { return insulationSpecTable(document); }
std::vector<ObjectId> insulationShort(const Document& document) {
  std::vector<ObjectId> out;
  insulationSpecTable(document, &out);
  return out;
}
draw::Table openingSpecificationTable(const Document& document) { return openingSpecTable(document); }
double insulationNeeded(int region, const std::string& kind, const std::string& placement, bool outsideAir) {
  if (region < 1 || region > 8 || placement.empty() || (placement == "inside" && kind != "wall")) return -1;
  const SpecR* spec = kind == "roof" ? &kSpecRoof : kind == "ceiling" ? &kSpecCeiling : kind == "wall" ? &kSpecWall
                      : kind == "slab" ? (outsideAir ? &kSpecFloorOutside : &kSpecFloorOther) : nullptr;
  return spec ? (placement == "fill" ? spec->fill : spec->outside)[specColumn(region)] : -1;
}
int energyRegion(const Document& document) { return energyRegionOf(document); }

std::vector<PermitCheck> permitEnergyChecks(const Document& document) {
  std::vector<PermitCheck> out;
  std::string route, region, source;
  if (const auto& site = document.settings().siteBoundary)
    if (const Object* outline = document.find(site->outline)) {
      route = attribute(*outline, "energy_route");
      region = attribute(*outline, "energy_region");
      source = attribute(*outline, "energy_source");
    }
  if (route.empty() || region.empty()) {
    out.push_back({"適用ルート・地域", "未入力",
                   "どの基準・計算の方法で出すか（仕様基準・性能基準など）と、地域の区分（1〜8）を入れます（省エネ › 省エネの適用ルート・地域...。"
                   "AI は set_energy_route。敷地境界が要ります）。" +
                       (route.empty() ? std::string() : "\n適用ルート：入力済み") + (region.empty() ? std::string() : "\n地域：" + region + " 地域"),
                   {}, true});
  } else {
    out.push_back({"適用ルート・地域", "入力済み",
                   (route == "spec" ? std::string("仕様基準") : route == "performance" ? std::string("性能基準") : std::string("その他")) + "　" + region +
                       " 地域\n確認資料 " + source + "\n基準の値との比較はしていません。",
                   {}});
  }
  // Walls by build-up: the insulation given, or a layer named as insulation.
  struct BuildUp {
    std::string name, layers, insulation;
    int insulated = 0;
    std::vector<ObjectId> walls;
  };
  std::map<std::string, BuildUp> buildUps;
  std::vector<ObjectId> plain;
  for (const Object& o : document.objects()) {
    if (attribute(o, "kind") != "wall") continue;
    const std::string type = attribute(o, "wall_type");
    if (type.empty() && attribute(o, "insulation").empty()) {
      plain.push_back(o.id);
      continue;
    }
    BuildUp& b = buildUps[type.empty() ? "(厚さだけ)" : type];
    b.walls.push_back(o.id);
    const std::string given = insulationText(o);
    bool layered = false;
    if (b.name.empty()) {
      b.name = type.empty() ? "厚さだけの壁" : attribute(o, "wall_type_name");
      const nlohmann::json layers = nlohmann::json::parse(attribute(o, "wall_layers"), nullptr, false);
      for (const auto& l : layers.is_array() ? layers : nlohmann::json::array()) {
        const std::string n = l.value("name", std::string());
        b.layers += (b.layers.empty() ? "" : "／") + n + " " + number(l.value("thickness", 0.0), 1);
      }
    }
    layered = b.layers.find("断熱") != std::string::npos;
    if (!given.empty() || layered) ++b.insulated;
    if (!given.empty() && b.insulation.find(given) == std::string::npos) b.insulation += (b.insulation.empty() ? "" : "、") + given;
  }
  // docs/350: a build-up of an interior kind (its preset not exterior: 内壁 石膏ボード両面) is a partition between rooms,
  // not part of the envelope: its walls need no insulation for the energy documents. Said so, not asked for.
  const auto interiorKind = [](const std::string& type) {
    const auto preset = construction::wallType(type);
    return preset && !preset->exterior;
  };
  for (const auto& [type, b] : buildUps) {
    const bool all = b.insulated == static_cast<int>(b.walls.size());
    std::string details = std::to_string(b.walls.size()) + " 枚" + (b.layers.empty() ? std::string() : "　外→内：" + b.layers);
    if (!b.insulation.empty()) details += "\n断熱：" + b.insulation;
    if (interiorKind(type)) {
      details += "\n室内の間仕切りの壁（壁の種類が内壁）。外皮でないので、断熱の有無は数えません。"
                 "外気に通じる所（車庫・物置など）に面するときは、外壁の種類にします。";
      out.push_back({"壁の仕様：" + b.name, "対象外", details, b.walls, false});
      continue;
    }
    if (!all) details += "\n断熱の入っていない壁 " + std::to_string(b.walls.size() - b.insulated) + " 枚（壁を選んで ツール › 設定（壁・部材・床・開口） › 選んだ壁・床・屋根の断熱... で入れます。AI は set_insulation）";
    out.push_back({"壁の仕様：" + b.name, all ? "入力済み" : "未入力", details, b.walls, !all});
  }
  if (!plain.empty())
    out.push_back({"仕様の無い壁", "未入力", "厚さだけで断熱も無い壁 " + std::to_string(plain.size()) + " 枚。仕様（層）か断熱を入れます。", plain, true});
  std::vector<ObjectId> bare;
  int parts = 0, underCeiling = 0, innerFloors = 0, bareCeilings = 0;
  std::string bareCeilingNames;
  // Lane houses2: a floor within the envelope (an upper storey's, or one given as 外皮でない) wants none, as envelopeInputs reads it
  // (each storey's floor drawn, a two-storey house was told 「断熱 未入力」).
  std::optional<double> lowestWall;
  for (const Object& o : document.objects())
    if (attribute(o, "kind") == "wall" && !o.shape.IsNull())
      if (const Bnd_Box box = document.worldBounds(o); !box.IsVoid()) lowestWall = std::min(lowestWall.value_or(1e300), box.CornerMin().Z());
  for (const Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if (kind != "slab" && kind != "roof") continue;
    if (attribute(o, "insulation").empty()) {
      const nlohmann::json given = nlohmann::json::parse(attribute(o, "envelope"), nullptr, false);
      const std::string adjacent = given.is_object() ? given.value("adjacent", std::string()) : std::string();
      const Bnd_Box box = o.shape.IsNull() ? Bnd_Box() : document.worldBounds(o);
      const bool upper = kind == "slab" && adjacent.empty() && attribute(o, "insulation_exposure").empty() && lowestWall && !box.IsVoid() &&
                         box.CornerMax().Z() > *lowestWall + 600.0;
      if (adjacent == "none" || upper) {
        ++innerFloors;
        continue;
      }
    }
    ++parts;
    if (!attribute(o, "insulation").empty()) continue;
    // docs/lanes/rooflayers.md (A3-4): a roof over a ceiling with insulation (天井断熱・桁上断熱): the envelope is there.
    if (kind == "roof" && !insulatedCeilingsUnder(document, o).empty()) ++underCeiling;
    else bare.push_back(o.id);
  }
  for (const EnvelopePart& p : envelopeInputs(document).parts)  // lane lawsafe1 E1: a room with no insulation over it
    if (p.part == "ceiling" && p.material.empty() && p.adjacent != "none") ++parts, ++bareCeilings, bare.push_back(p.id), bareCeilingNames += (bareCeilingNames.empty() ? "" : "、") + p.name;
  if (parts > 0)
    out.push_back({"床・屋根の断熱", bare.empty() ? "入力済み" : "未入力",
                   "床・屋根 " + std::to_string(parts) + " のうち、断熱を入れた物 " +
                       std::to_string(parts - static_cast<int>(bare.size()) - underCeiling) + "。" +
                       (underCeiling > 0 ? "\n屋根 " + std::to_string(underCeiling) +
                                               " は、下の天井の断熱（天井断熱・桁上断熱）を外皮として数えました（屋根そのものには要りません）。"
                                         : std::string()) +
                       (bareCeilings > 0 ? "\n断熱の無い天井（天井の無い室を含む）" + std::to_string(bareCeilings) + "（" + bareCeilingNames + "）" +
                                               "：天井を作って断熱を入れるか、屋根に断熱を入れます。"
                                         : std::string()) +
                       (innerFloors > 0 ? "\n外皮でない床・屋根 " + std::to_string(innerFloors) +
                                              " は数えていません（上の階の床など。外気の上に出る床は、床を選んで断熱と「外気に接する部分」を入れます）。"
                                        : std::string()),
                   bare, !bare.empty()});
  // docs/350: the openings of the envelope only; the doors in partitions (walls of an interior kind) are left out.
  std::vector<OpeningRow> openings;
  int inner = 0;
  for (const OpeningRow& o : openingSchedule(document).rows) {
    const Object* host = document.find(o.host);
    if (!givenAsEnvelope(document, o.host) &&  // lane lawsafe1 E6
        (o.inner || (host && interiorKind(attribute(*host, "wall_type"))))) {  // o.inner (lane codereview3): as 開口部仕様表 leaves it out
      ++inner;
      continue;
    }
    openings.push_back(o);
  }
  int rated = 0;
  std::vector<ObjectId> hosts;
  for (const OpeningRow& o : openings) {
    if (o.uValue >= 0) ++rated;
    else if (std::find(hosts.begin(), hosts.end(), o.host) == hosts.end()) hosts.push_back(o.host);
  }
  if (!openings.empty())
    out.push_back({"建具の性能", rated == static_cast<int>(openings.size()) ? "入力済み" : "未入力",
                   "外皮の開口 " + std::to_string(openings.size()) + " 件のうち、熱貫流率を入れた物 " + std::to_string(rated) +
                       "（窓を選んで属性の開口の「性能...」で入れます。AI は set_opening_performance）。" +
                       (inner > 0 ? "間仕切り（内壁）の開口 " + std::to_string(inner) + " 件は外皮でないので数えません。"
                                  : std::string()),
                   hosts, rated != static_cast<int>(openings.size())});
  {
    // docs/232: whether the energy plan (建築物エネルギー消費性能確保計画) is submitted, as given in the
    // project outline (第二面 8); the person's call.
    const auto outline = projectOutline(document);
    const auto plan = outline.find("energy_plan");
    if (plan == outline.end())
      out.push_back({"省エネ適判（確保計画の提出）", "未入力",
                     "確認申請書 第二面 8 の「提出済・未提出・提出不要」を、計画概要の項目で選びます（判断は申請先の案内で）。", {}, true});
    else
      out.push_back({"省エネ適判（確保計画の提出）", "入力済み", projectOutlineText("energy_plan", plan->second) + "（計画概要の項目から）",
                     {}, plan->second == "not_yet"});
  }
  {
    // docs/224: the equipment given (set_equipment): the four kinds the energy documents ask for.
    const auto items = Modeler::equipmentOf(document);
    std::vector<std::string> missing;
    for (const char* kind : {"heating_cooling", "ventilation", "hot_water", "lighting"})
      if (std::none_of(items.begin(), items.end(), [&](const Modeler::EquipmentItem& e) { return e.kind == kind; }))
        for (const auto& [key, label] : Modeler::equipmentKinds())
          if (key == kind) missing.push_back(label);
    std::string listed;
    for (const auto& e : items) listed += (listed.empty() ? "" : "、") + e.name;
    if (items.empty())
      out.push_back({"設備", "未入力", "暖冷房・換気・給湯・照明の機器を入れます（省エネ › 設備の機器...。AI は set_equipment）。機器表になり、断熱範囲図の紙に載ります。", {}, true});
    else if (!missing.empty()) {
      std::string text = "入れた機器：" + listed + "\n入っていない種類：";
      for (std::size_t i = 0; i < missing.size(); ++i) text += (i ? "・" : "") + missing[i];
      out.push_back({"設備", "未入力", text, {}, true});
    } else {
      out.push_back({"設備", "入力済み", "入れた機器：" + listed + "\n性能値と基準値の照合・一次エネルギー消費量の計算はしていません。", {}, false});
    }
    // Lane sectab (例題H の 2 回目の比べ E): the ventilation's units the paper writes 「品番 未入力」 (必要換気量の計算): said here too.
    std::string unnamed;
    for (const auto& e : items)
      if (e.kind == "ventilation" && e.model.empty()) unnamed += (unnamed.empty() ? "" : "、") + e.name;
    if (!unnamed.empty())
      out.push_back({"換気設備の品番", "未入力",
                     "品番の無い換気の機器：" + unnamed + "\nすること：省エネ › 設備の機器... で機器の品番を入れます（AI は set_equipment の model）。"
                     "必要換気量の計算（全体）の表に「品番 未入力」と出ています。",
                     {}, true});
  }
  {
    // Lane hlast (例題H の 3 回目の比べ 申7): the paper's 使用建築材料表 says which rooms' fittings have no material (令第20条
    // の7 counts their inner side in the interior): said here too, with where to give it.
    std::string without;
    std::vector<ObjectId> targets;
    bool anyFinish = false;
    for (const RoomRow& r : roomSchedule(document).rows) {
      if (r.daylightKind == "none" || (r.floor.empty() && r.wall.empty() && r.ceiling.empty())) continue;
      anyFinish = true;
      if (!r.fittings.empty()) continue;
      without += (without.empty() ? "" : "、") + r.name;
      targets.push_back(r.id);
    }
    if (anyFinish && !without.empty())
      out.push_back({"建具の材料（令第20条の7）", "未入力",
                     "建具の室内側の材料が無い室：" + without + "\nすること：室のプロパティの「建具」に材料を入れ、その区分を 内装の材料 で入れます"
                     "（室を選んで属性の仕上げ、と 申請 › 構造・材料の入力... の「内装材の区分」。AI は set_room_finish の fittings と set_interior_materials）。使用建築材料表に「未入力」と出ています。",
                     targets, true});
  }
  {
    // Lane lawsafe1: what the two tables of 令第20条の7 find is said here too. Nothing to say, no row; a class not given is not
    // repeated (the table has it).
    const auto given = Modeler::interiorMaterialsOf(document);
    if (std::any_of(given.begin(), given.end(), [](const auto& g) { return g.cls == "first" || g.cls == "second" || g.cls == "third"; })) {
      std::string first, over, open;
      const auto add = [](std::string& list, const std::string& what) { list += (list.empty() ? "" : "、") + what; };
      for (const auto& r : interiorMaterialTable(document).rows)
        if (r[4] == "第一種") add(first, r[0] + "の" + r[2] + "（" + r[3] + "）");
      for (const auto& r : interiorAreaTable(document).rows) {
        const std::string& word = r.back();
        if (word == "規定外") add(over, r[0] + "（" + r[7] + " ＞ 床面積 " + r[3] + "）");
        else if (word.find("面積") != std::string::npos || word.find("受け持つ室") != std::string::npos) add(open, r[0] + "：" + word);
      }
      std::string text;
      if (!first.empty()) text += "第一種の材料は居室の内装に使えません：" + first;
      if (!over.empty()) text += (text.empty() ? "" : "\n") + ("第二種・第三種の使用面積が上限を超える室：" + over);
      if (!open.empty()) text += (text.empty() ? "" : "\n") + ("第二種・第三種の使用面積を照らせない室：" + open);
      if (!text.empty())
        out.push_back({"内装の材料（令第20条の7）", first.empty() && over.empty() ? "未評価" : "規定外",
                       text + "\nすること：F☆☆☆☆（規制対象外）の材料に替えるか、足りない入力を入れます。", {}, true});
    }
  }
  for (PermitCheck& c : envelopeInputChecks(document)) out.push_back(std::move(c));  // docs/lanes/energy1.md
  for (PermitCheck& c : envelopePerformanceChecks(document)) out.push_back(std::move(c));  // docs/lanes/energy2b.md
  for (PermitCheck& c : energyWebChecks(document)) out.push_back(std::move(c));  // docs/lanes/energy4.md
  for (PermitCheck& c : energyHouseChecks(document)) out.push_back(std::move(c));  // docs/lanes/energy5.md
  for (PermitCheck& c : energyDocumentChecks(document)) out.push_back(std::move(c));  // docs/lanes/energy3.md
  for (PermitCheck& c : bayWindowEnergyChecks(document)) out.push_back(std::move(c));  // docs/lanes/baywindow.md
  for (PermitCheck& c : energyChecklistStageRows(document)) out.push_back(std::move(c));  // docs/lanes/sheetnotes.md
  for (PermitCheck& c : sheetAgreementChecks(document)) out.push_back(std::move(c));  // docs/lanes/energyfix.md
  return out;
}

const std::vector<std::pair<std::string, std::string>>& heightZoneChoices() {
  static const std::vector<std::pair<std::string, std::string>> choices = {
      {"low_1", "第一種低層住居専用地域"}, {"low_2", "第二種低層住居専用地域"},
      {"mid_high_1", "第一種中高層住居専用地域"}, {"mid_high_2", "第二種中高層住居専用地域"},
      {"residential_1", "第一種住居地域"}, {"residential_2", "第二種住居地域"},
      {"quasi_residential", "準住居地域"}, {"rural_residential", "田園住居地域"},
      {"neighborhood_commercial", "近隣商業地域"}, {"commercial", "商業地域"},
      {"quasi_industrial", "準工業地域"}, {"industrial", "工業地域"},
      {"exclusive_industrial", "工業専用地域"}, {"none", "用途地域の指定なし"}};
  return choices;
}

// docs/389: the regions' height districts (region data), then 指定なし and その他.
const std::vector<std::pair<std::string, std::string>>& heightDistrictChoices() {
  static const std::vector<std::pair<std::string, std::string>> choices = [] {
    std::vector<std::pair<std::string, std::string>> out;
    for (const Region& r : regions())
      for (const RegionHeightDistrict& d : r.heightDistricts) out.emplace_back(d.code, r.name + " " + d.name);
    out.emplace_back("none", "高度地区の指定なし");
    out.emplace_back("other", "その他の高度地区");
    return out;
  }();
  return choices;
}

SiteHeightConditions siteHeightConditions(const Document& document) {
  const auto& site = document.settings().siteBoundary;
  const auto* outline = site ? document.find(site->outline) : nullptr;
  if (!outline) return {};
  const auto data = nlohmann::json::parse(attribute(*outline, "height_conditions"), nullptr, false);
  if (!data.is_object()) return {};
  const auto read = [&](const char* key) {
    const auto it = data.find(key);
    return it != data.end() && it->is_string() ? it->get<std::string>() : std::string();
  };
  return {read("zone"), read("district"), read("source")};
}

// docs/388・docs/lanes/region-layers.md: the height districts are the region data's (assets/regions).
std::optional<HeightDistrictRule> heightDistrictRule(const std::string& district) {
  const Region* r = nullptr;
  const RegionHeightDistrict* d = heightDistrictByCode(district, &r);
  if (!d) return std::nullopt;
  return HeightDistrictRule{d->heightCapMm, d->northRiseMm, d->slant, r->heightDistrictNorthRoad == "opposite_side",
                            d->name, r->name, r->heightDistrictLabel, r->heightDistrictSource};
}

namespace {
// docs/lanes/region-layers.md: a district with no absolute height is capped far above any slant (the slant controls).
double heightDistrictCapMm(const HeightDistrictRule& rule) { return rule.heightCapMm > 0 ? rule.heightCapMm : 1.0e9; }
// The road's width added to the distance north: the road's far side (世田谷区), or half of it on the person's word that
// it is a single parallel strip (横浜市); 0: not confirmed (the point says so).
double heightDistrictRoadWidth(const HeightDistrictRule& rule, double width, bool singleNorthRoadConfirmed) {
  return rule.roadOppositeSide ? width : singleNorthRoadConfirmed ? width / 2 : 0;
}
// Split a convex patch whose points carry the distance north as Z at the slant's breaks, then give each point the
// slant's height (ground + the piece's height there).
std::vector<std::vector<gp_Pnt>> slantPieces(const std::vector<gp_Pnt>& byDistance,
                                             const std::vector<RegionSlantSegment>& slant, double groundZ) {
  std::vector<std::vector<gp_Pnt>> pieces{byDistance};
  for (std::size_t k = 1; k < slant.size(); ++k) {
    const double b = slant[k].fromMm;
    std::vector<std::vector<gp_Pnt>> next;
    for (const auto& poly : pieces)
      for (const bool below : {true, false}) {
        std::vector<gp_Pnt> part;
        const auto in = [&](const gp_Pnt& p) { return below ? p.Z() <= b : p.Z() >= b; };
        const auto add = [&](const gp_Pnt& p) {
          if (part.empty() || p.Distance(part.back()) > tolerance::kLinear) part.push_back(p);
        };
        for (std::size_t i = 0; i < poly.size(); ++i) {
          const gp_Pnt& a = poly[i];
          const gp_Pnt& c = poly[(i + 1) % poly.size()];
          if (in(a)) add(a);
          if (in(a) != in(c)) {
            auto x = a.Translated(gp_Vec(a, c) * ((b - a.Z()) / (c.Z() - a.Z())));
            x.SetZ(b);
            add(x);
          }
        }
        if (part.size() > 1 && part.front().Distance(part.back()) <= tolerance::kLinear) part.pop_back();
        if (part.size() >= 3) next.push_back(std::move(part));
      }
    pieces = std::move(next);
  }
  for (auto& poly : pieces)
    for (auto& p : poly) p.SetZ(groundZ + slantHeightAt(slant, p.Z()));
  return pieces;
}
}  // namespace

namespace {
nlohmann::json heightStudySite(const Document& document) {
  nlohmann::json site = nlohmann::json::object();
  const auto& boundary = document.settings().siteBoundary;
  if (!boundary) return site;
  const auto geometry = document.siteBoundaryGeometry(boundary->outline);
  if (!geometry) return site;
  nlohmann::json points = nlohmann::json::array();
  for (const gp_Pnt& p : geometry->vertices) points.push_back({std::round(p.X()), std::round(p.Y()), std::round(p.Z())});
  const auto conditions = siteHeightConditions(document);
  site["points"] = points;
  site["zone"] = conditions.zone;
  site["district"] = conditions.district;
  return site;
}

// docs/lanes/heightstale.md: the site's roads as the study takes them (first, then the others): edge, width, kind.
nlohmann::json heightStudyRoadRecord(const Document& document) {
  nlohmann::json roads = nlohmann::json::array();
  const auto& boundary = document.settings().siteBoundary;
  if (!boundary) return roads;
  const auto add = [&](const SiteRoad& r) {
    nlohmann::json edge = nlohmann::json::array();
    for (const auto& p : r.localEdge) edge.push_back({std::round(p[0]), std::round(p[1]), std::round(p[2])});
    roads.push_back({{"edge", edge}, {"width", std::round(r.widthMm)}, {"kind", r.kind}});
  };
  if (boundary->road) add(*boundary->road);
  for (const auto& r : boundary->otherRoads) add(r);
  return roads;
}

std::string roadWidthText(double mm) { return mm > 0 ? number(mm / 1000.0, 2) + " m" : std::string("未入力"); }

HeightLimitStudy parseHeightStudy(const nlohmann::json& j);
}  // namespace

std::string heightStudyText(const Document& document, const HeightLimitStudy& study) {
  nlohmann::json j = nlohmann::json::object();
  j["site"] = heightStudySite(document);
  j["site_roads"] = heightStudyRoadRecord(document);  // docs/lanes/heightstale.md
  j["ground_z"] = study.groundZMm;
  if (study.road)
    j["road"] = {{"edge_z", study.road->edgeHeightMm}, {"slope", study.road->slope},
                 {"width", study.road->range.roadWidthMm}, {"distance", study.road->range.applicationDistanceMm},
                 {"setback", study.road->range.buildingSetbackMm}};
  if (study.neighbor) j["neighbor"] = {{"rise", study.neighbor->riseMm}, {"slope", study.neighbor->slope}};
  if (study.northRiseMm) j["north_rise"] = *study.northRiseMm;
  j["district"] = study.district;
  j["single_north_road"] = study.singleNorthRoadConfirmed;
  if (!study.roads.empty() || study.park134) {  // docs/lanes/height2.md (令132条・令134条)
    nlohmann::json roads = nlohmann::json::array();
    for (const auto& r : study.roads) {
      nlohmann::json one{{"road", r.road}, {"setback", r.setbackMm}, {"park", r.parkMm}};
      if (r.roadZMm) one["road_z"] = *r.roadZMm;
      roads.push_back(std::move(one));
    }
    j["roads"] = roads;
    j["park_134"] = study.park134;
  }
  nlohmann::json edges = nlohmann::json::array();
  for (const auto& e : study.boundaries)
    edges.push_back({{e[0].X(), e[0].Y(), e[0].Z()}, {e[1].X(), e[1].Y(), e[1].Z()}});
  j["boundaries"] = edges;
  return j.dump();
}

std::optional<HeightLimitStudy> savedHeightStudy(const Document& document) {
  if (heightStudyStatus(document).state != HeightStudyState::Current) return std::nullopt;
  return parseHeightStudy(nlohmann::json::parse(document.settings().heightStudy, nullptr, false));
}

const char* heightStudyStateName(HeightStudyState state) {
  switch (state) {
    case HeightStudyState::Current: return "current";
    case HeightStudyState::SiteChanged: return "site_changed";
    case HeightStudyState::RoadChanged: return "road_changed";
    default: return "none";
  }
}

HeightStudyStatus heightStudyStatus(const Document& document) {
  HeightStudyStatus out;
  const auto j = nlohmann::json::parse(document.settings().heightStudy, nullptr, false);
  if (!j.is_object() || !j.contains("site")) return out;  // none stored ("{}")
  const std::string entry =
      "「申請 > 申請図の工程」の工程 10「高さ制限の合成」の「合成する条件を選ぶ」で、道路斜線の値（幅員・後退距離など）を今の条件に合わせて"
      "開き直し、「合成面を3Dで見る」で保存し直します（AI は set_height_study）。それまで道路斜線・高さ制限の照合は古い値では照らしません。";
  if (j.at("site") != heightStudySite(document)) {
    out.state = HeightStudyState::SiteChanged;
    out.changes.push_back("敷地境界の点・用途地域・高度地区のどれか");
    out.issue = "敷地の条件（敷地境界・用途地域・高度地区）が変わりました。保存した高さの検討は前の敷地の物です。" + entry;
    return out;
  }
  const auto now = heightStudyRoadRecord(document);
  if (j.contains("site_roads") && j.at("site_roads").is_array()) {
    // Saved since this lane: every road's edge, width and kind as they were.
    const auto& was = j.at("site_roads");
    if (was.size() != now.size())
      out.changes.push_back("道路の数 " + std::to_string(was.size()) + " 本 → " + std::to_string(now.size()) + " 本");
    for (std::size_t i = 0; i < std::min(was.size(), now.size()); ++i) {
      const std::string name = "道路" + std::to_string(i + 1);
      const double a = was[i].value("width", 0.0), b = now[i].value("width", 0.0);
      if (std::abs(a - b) > 0.5) out.changes.push_back(name + " の幅員 " + roadWidthText(a) + " → " + roadWidthText(b));
      if (was[i].value("kind", std::string()) != now[i].value("kind", std::string()))
        out.changes.push_back(name + " の種別");
      if (was[i].value("edge", nlohmann::json()) != now[i].value("edge", nlohmann::json()))
        out.changes.push_back(name + " の接する辺");
    }
  } else if (j.contains("road") && j.at("road").is_object()) {
    // Saved before this lane (no record of the roads): its road slant's width was the first road's; the other
    // roads' widths are read from the roads as they are now (令132条), so only the first one can be out of date.
    const auto& site = document.settings().siteBoundary;
    const double a = j.at("road").value("width", 0.0);
    const double b = site && site->road ? site->road->widthMm : 0.0;
    if (a > 0 && b > 0 && std::abs(a - b) > 0.5)
      out.changes.push_back("道路1 の幅員 " + roadWidthText(a) + "（高さの検討）→ " + roadWidthText(b) + "（道路・接道情報）");
  }
  if (out.changes.empty()) {
    out.state = HeightStudyState::Current;
    return out;
  }
  out.state = HeightStudyState::RoadChanged;
  std::string list;
  for (const auto& c : out.changes) list += (list.empty() ? "" : "、") + c;
  out.issue = "道路の条件が変わりました（" + list + "）。保存した高さの検討は前の道路の物です。" + entry;
  return out;
}

std::optional<HeightLimitStudy> heightStudyToReopen(const Document& document) {
  const auto status = heightStudyStatus(document);
  if (status.state == HeightStudyState::Current) return savedHeightStudy(document);
  if (status.state != HeightStudyState::RoadChanged) return std::nullopt;
  auto s = parseHeightStudy(nlohmann::json::parse(document.settings().heightStudy, nullptr, false));
  const auto& site = document.settings().siteBoundary;
  if (s.road && site && site->road && site->road->widthMm > 0) s.road->range.roadWidthMm = site->road->widthMm;
  // A road taken away: its figures go with it.
  const std::size_t count = site ? (site->road ? 1u : 0u) + site->otherRoads.size() : 0u;
  s.roads.erase(std::remove_if(s.roads.begin(), s.roads.end(), [&](const HeightStudyRoad& r) { return r.road >= count; }),
                s.roads.end());
  return s;
}

namespace {
HeightLimitStudy parseHeightStudy(const nlohmann::json& j) {
  HeightLimitStudy s;
  s.groundZMm = j.value("ground_z", 0.0);
  if (j.contains("road") && j.at("road").is_object()) {
    const auto& r = j.at("road");
    s.road = HeightLimitStudy::Road{r.value("edge_z", 0.0), r.value("slope", 0.0),
                                    RoadHeightPlaneRange{r.value("width", 0.0), r.value("distance", 0.0), r.value("setback", 0.0)}};
  }
  if (j.contains("neighbor") && j.at("neighbor").is_object())
    s.neighbor = HeightLimitStudy::Neighbor{j.at("neighbor").value("rise", 0.0), j.at("neighbor").value("slope", 0.0)};
  if (j.contains("north_rise") && j.at("north_rise").is_number()) s.northRiseMm = j.at("north_rise").get<double>();
  s.district = j.value("district", false);
  s.singleNorthRoadConfirmed = j.value("single_north_road", false);
  if (j.contains("roads") && j.at("roads").is_array())  // docs/lanes/height2.md
    for (const auto& r : j.at("roads")) {
      if (!r.is_object()) continue;
      HeightStudyRoad road;
      road.road = r.value("road", std::size_t{0});
      if (r.contains("road_z") && r.at("road_z").is_number()) road.roadZMm = r.at("road_z").get<double>();
      road.setbackMm = r.value("setback", 0.0);
      road.parkMm = r.value("park", 0.0);
      s.roads.push_back(road);
    }
  s.park134 = j.value("park_134", false);
  if (j.contains("boundaries") && j.at("boundaries").is_array())
    for (const auto& e : j.at("boundaries"))
      if (e.is_array() && e.size() == 2 && std::all_of(e.begin(), e.end(), [](const nlohmann::json& p) {  // lane codereview3: a damaged file's short point
            return p.is_array() && p.size() >= 3 && p[0].is_number() && p[1].is_number() && p[2].is_number();
          }))
        s.boundaries.push_back({gp_Pnt(e[0][0].get<double>(), e[0][1].get<double>(), e[0][2].get<double>()),
                                gp_Pnt(e[1][0].get<double>(), e[1][1].get<double>(), e[1][2].get<double>())});
  return s;
}
}  // namespace

std::optional<draw::ViewSpec::RoadSlant> roadSlantOf(const HeightLimitStudy& study) {
  if (!study.road || !(study.road->slope > 0) || !(study.road->range.roadWidthMm > 0)) return std::nullopt;
  const auto& r = *study.road;
  draw::ViewSpec::RoadSlant s;
  s.slope = r.slope;
  s.roadWidthMm = r.range.roadWidthMm;
  s.setbackMm = r.range.buildingSetbackMm;
  s.applicationMm = r.range.applicationDistanceMm;
  // edgeHeightMm is the slant at the site-side boundary before setback: adopted datum + width × slope.
  s.datumZ = r.edgeHeightMm - r.range.roadWidthMm * r.slope;
  return s;
}

Result<RoadHeightDatum> roadHeightDatum(double roadCenterZMm, double siteGroundZMm, double roadWidthMm, double slope) {
  using R = Result<RoadHeightDatum>;
  if (!std::isfinite(roadCenterZMm) || !std::isfinite(siteGroundZMm))
    return R::failure("路面中心と敷地地盤面の高さを、同じモデルZの基準で入力します");
  if (!std::isfinite(roadWidthMm) || roadWidthMm <= 0 || !std::isfinite(slope) || slope <= 0 || slope > 1000)
    return R::failure("正の道路幅員と、0より大きく1000以下の勾配を入力します");

  // Order Art. 2(1)(vi)(a) and Art. 135-2(1): only a higher site can raise the road datum.
  const double difference = siteGroundZMm - roadCenterZMm;
  const double rise = std::max(0.0, (difference - 1000) / 2);
  const double adopted = roadCenterZMm + rise;
  const double edgeHeight = adopted + roadWidthMm * slope;
  if (!std::isfinite(difference) || !std::isfinite(edgeHeight))
    return R::failure("高さの差または斜線の高さを測れる範囲を超えています");
  return RoadHeightDatum{difference, rise, adopted, edgeHeight};
}

Result<RoadHeightTableValues> roadHeightTableValues(const std::string& zone, double floorAreaLimitPercent) {
  using R = Result<RoadHeightTableValues>;
  if (zone.empty()) return R::failure("先に敷地の「高さ制限の条件」で用途地域を登録します");
  if (!std::isfinite(floorAreaLimitPercent) || floorAreaLimitPercent <= 0)
    return R::failure("法第52条による容積率の限度を0より大きい数値で入力します");

  // Building Standards Act, Appendix 3 (items 1 through 3). The upper bounds are inclusive.
  if (zone == "neighborhood_commercial" || zone == "commercial") {
    constexpr double upperBounds[] = {400, 600, 800, 1000, 1100, 1200};
    const auto* band = std::lower_bound(std::begin(upperBounds), std::end(upperBounds), floorAreaLimitPercent);
    return RoadHeightTableValues{2, 1.5, 20000.0 + 5000.0 * (band - std::begin(upperBounds)), false};
  }

  constexpr double upperBounds[] = {200, 300, 400};
  const auto* band = std::lower_bound(std::begin(upperBounds), std::end(upperBounds), floorAreaLimitPercent);
  const double distance = 20000.0 + 5000.0 * (band - std::begin(upperBounds));
  if (zone == "quasi_industrial" || zone == "industrial" || zone == "exclusive_industrial")
    return RoadHeightTableValues{3, 1.5, distance, false};
  if (zone == "low_1" || zone == "low_2" || zone == "rural_residential")
    return RoadHeightTableValues{1, 1.25, distance, false};
  if (zone == "mid_high_1" || zone == "mid_high_2" || zone == "residential_1" || zone == "residential_2" ||
      zone == "quasi_residential")
    return RoadHeightTableValues{1, 1.25, distance, true};

  return R::failure("この用途地域には別表第三の一〜三の標準値を当てはめられません");
}

namespace {

struct RoadHeightReference {
  ObjectId outline;
  std::vector<gp_Pnt> vertices;
  gp_Pnt origin;
  gp_Dir inward;
  gp_Trsf frame;
};
Result<RoadHeightReference> roadHeightReference(const Document& document) {
  using R = Result<RoadHeightReference>;
  const auto& site = document.settings().siteBoundary;
  if (!site || !site->road) return R::failure("敷地境界と前面道路を登録します");
  auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry) return R::failure(geometry.error());
  const auto road = document.siteRoadEdge(*geometry);
  if (!road) return R::failure("道路が接する敷地辺を登録し直します");
  const gp_Pnt& from = (*road)[0];
  const gp_Pnt& to = (*road)[1];
  const gp_Dir along(to.X() - from.X(), to.Y() - from.Y(), 0);
  gp_Dir inward(-along.Y(), along.X(), 0);
  double low = 0, high = 0;
  for (const gp_Pnt& point : geometry->vertices) {
    const double d = gp_Vec(from, point).Dot(gp_Vec(inward));
    low = std::min(low, d);
    high = std::max(high, d);
  }
  constexpr double sideTolerance = 0.01;  // mm
  if (low < -sideTolerance && high > sideTolerance)
    return R::failure("敷地が道路境界線の両側にあるため、この斜線では試算できません");
  const bool flip = low < -sideTolerance;
  const double depth = flip ? -low : high;
  if (depth <= sideTolerance) return R::failure("敷地の奥行きを測れません");
  if (flip) inward.Reverse();
  gp_Trsf roadFrame;
  roadFrame.SetTransformation(gp_Ax3(from, gp::DZ(), inward));
  return RoadHeightReference{site->outline, std::move(geometry->vertices), from, inward, roadFrame};
}

// In this frame X is distance inward from the site-side road edge.
Result<TopoDS_Shape> clipRoadHeightRange(const TopoDS_Shape& world, const gp_Trsf& roadFrame,
                                       double lowerX, double upperX, bool includeBoundaryContacts = true) {
  using R = Result<TopoDS_Shape>;
  const TopoDS_Shape local = world.Moved(TopLoc_Location(roadFrame));
  const Bnd_Box box = geom::exactBounds(local);
  if (box.IsVoid() || box.IsOpen()) return R::failure("形状の範囲を測れません");
  const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
  // Leave near-tangencies to OCCT's intersection tolerance.
  constexpr double toleranceMm = 1e-6;
  if (hi.X() < lowerX - toleranceMm || lo.X() > upperX + toleranceMm) return TopoDS_Shape();
  if (lo.X() >= lowerX && hi.X() <= upperX) return world;
  const TopoDS_Shape band = BRepPrimAPI_MakeBox(
      gp_Pnt(lowerX, lo.Y() - 1, lo.Z() - 1), gp_Pnt(upperX, hi.Y() + 1, hi.Z() + 1)).Shape();
  BRepAlgoAPI_Common common;
  TopTools_ListOfShape arguments, tools;
  arguments.Append(local);
  tools.Append(band);
  common.SetArguments(arguments);
  common.SetTools(tools);
  common.SetNonDestructive(true);
  common.Build();
  if (!common.IsDone() || common.HasErrors()) return R::failure("適用範囲で形状を切れません");
  const auto backToWorld = TopLoc_Location(roadFrame.Inverted());
  const bool hasCommon = !geom::exactBounds(common.Shape()).IsVoid();
  if (!includeBoundaryContacts) return hasCommon ? common.Shape().Moved(backToWorld) : TopoDS_Shape();

  // An exact point, edge or face contact at the inclusive distance boundary
  // may be absent from the volume common. Check both delimiting planes.
  BRep_Builder builder;
  TopoDS_Compound clipped;
  builder.MakeCompound(clipped);
  if (hasCommon) builder.Add(clipped, common.Shape());
  for (const double x : {lowerX, upperX}) {
    if (x < lo.X() - toleranceMm || x > hi.X() + toleranceMm) continue;
    BRepAlgoAPI_Section section(local, gp_Pln(gp_Pnt(x, 0, 0), gp::DX()), false);
    section.SetNonDestructive(true);
    section.Build();
    if (!section.IsDone() || section.HasErrors()) return R::failure("適用距離の境界で交わりを測れません");
    if (!geom::exactBounds(section.Shape()).IsVoid()) builder.Add(clipped, section.Shape());
  }
  if (geom::exactBounds(clipped).IsVoid()) return TopoDS_Shape();
  return clipped.Moved(backToWorld);
}

}  // namespace

Result<RoadBuildingSetback> measureRoadBuildingSetback(
    const Document& document, const std::vector<ObjectId>& ids) {
  using R = Result<RoadBuildingSetback>;
  if (ids.empty()) return R::failure("後退距離の算定に含める部材を選択します");
  const auto road = roadHeightReference(document);
  if (!road) return R::failure(road.error());
  const TopLoc_Location toRoad(road->frame);
  std::optional<RoadBuildingSetback> nearest;
  for (const auto& id : std::set<ObjectId>(ids.begin(), ids.end())) {
    const auto* object = document.find(id);
    if (!object || id == road->outline) return R::failure("敷地境界以外の部材を選択します");
    const TopoDS_Shape shape = document.worldShape(*object);
    if (shape.IsNull() || !TopExp_Explorer(shape, TopAbs_FACE).More())
      return R::failure("面を持つ部材を選択します（" + object->name + "）");
    const Bnd_Box bounds = geom::exactBounds(shape.Moved(toRoad));
    if (bounds.IsVoid() || bounds.IsOpenXmin())
      return R::failure("道路までの距離を測れません（" + object->name + "）");
    const double distance = std::max(0.0, bounds.CornerMin().X());
    if (!nearest || distance < nearest->distanceMm) nearest = RoadBuildingSetback{id, object->name, distance};
  }
  return *nearest;
}

namespace {

struct RoadHeightParameters {
  double adjustedHeight, lowerX, upperX, rise;
};

Result<RoadHeightParameters> roadHeightParameters(double edgeHeightMm, double slope,
                                                   std::optional<RoadHeightPlaneRange> range) {
  using R = Result<RoadHeightParameters>;
  if (!std::isfinite(edgeHeightMm) || !std::isfinite(slope) || slope <= 0 || slope > 1000)
    return R::failure("有効な基準高さと、0より大きく1000以下の勾配を入力します");
  if (range && (!std::isfinite(range->roadWidthMm) || !std::isfinite(range->applicationDistanceMm) ||
                range->roadWidthMm <= 0 || range->applicationDistanceMm <= range->roadWidthMm))
    return R::failure("道路幅員は正の値、適用距離は道路幅員より大きい値を入力します");
  const double setback = range ? range->buildingSetbackMm : 0;
  const double rise = slope * setback;
  const double adjustedHeight = edgeHeightMm + rise;
  const double lowerX = range ? -(range->roadWidthMm + setback) : 0;
  const double upperX = range ? range->applicationDistanceMm + lowerX : 0;
  if (setback < 0 || !std::isfinite(adjustedHeight) || !std::isfinite(lowerX) ||
      (range && upperX <= lowerX))
    return R::failure("建物の後退距離は0以上の有効な値を入力します");
  return RoadHeightParameters{adjustedHeight, lowerX, upperX, rise};
}

}  // namespace

Result<RoadHeightPlaneComparison> compareRoadHeightPlane(
    const Document& document, const std::vector<ObjectId>& ids, double edgeHeightMm, double slope,
    std::optional<RoadHeightPlaneRange> range) {
  using R = Result<RoadHeightPlaneComparison>;
  if (ids.empty()) return R::failure("照合する部材を選択します");
  const auto parameters = roadHeightParameters(edgeHeightMm, slope, range);
  if (!parameters) return R::failure(parameters.error());
  const auto [adjustedHeight, lowerX, upperX, rise] = *parameters;
  const auto road = roadHeightReference(document);
  if (!road) return R::failure(road.error());
  const auto& from = road->origin;
  const auto& inward = road->inward;
  const auto& roadFrame = road->frame;

  gp_Trsf local;
  // In this frame +Z is normal to the plane. Convert the maximum normal distance
  // back to the vertical excess z - adjustedHeight - slope * inwardDistance.
  local.SetTransformation(gp_Ax3(gp_Pnt(from.X(), from.Y(), adjustedHeight),
                                gp_Dir(-slope * inward.X(), -slope * inward.Y(), 1)));
  const double verticalScale = std::hypot(1.0, slope);
  std::vector<RoadHeightPlaneRow> rows;
  for (const ObjectId& id : std::set<ObjectId>(ids.begin(), ids.end())) {
    const Object* object = document.find(id);
    if (!object || id == road->outline) return R::failure("敷地境界以外の部材を選択します");
    const TopoDS_Shape shape = document.worldShape(*object);
    if (shape.IsNull() || !TopExp_Explorer(shape, TopAbs_FACE).More())
      return R::failure("面を持つ部材を選択します（" + object->name + "）");
    TopoDS_Shape compared = shape;
    if (range) {
      const auto clipped = clipRoadHeightRange(shape, roadFrame, lowerX, upperX);
      if (!clipped) return R::failure(clipped.error() + "（" + object->name + "）");
      compared = *clipped;
      if (compared.IsNull()) {
        rows.push_back({id, object->name, std::nullopt});
        continue;
      }
    }
    const Bnd_Box bounds = geom::exactBounds(compared.Moved(TopLoc_Location(local)));
    if (bounds.IsVoid() || bounds.IsOpenZmax()) return R::failure("形状の高さを測れません（" + object->name + "）");
    rows.push_back({id, object->name, bounds.CornerMax().Z() * verticalScale});
  }
  std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.excessMm > b.excessMm; });
  const auto applicationEnd = range ? std::optional<double>(upperX) : std::nullopt;
  if (range && upperX <= 0) return RoadHeightPlaneComparison{std::move(rows), {}, applicationEnd, rise};
  BRepBuilderAPI_MakePolygon outline;
  for (const gp_Pnt& point : road->vertices) {
    const double distance = gp_Vec(from, point).Dot(gp_Vec(inward));
    outline.Add(gp_Pnt(point.X(), point.Y(), adjustedHeight + slope * distance));
  }
  outline.Close();
  if (!outline.IsDone()) return R::failure("斜線の表示範囲を作れません");
  BRepBuilderAPI_MakeFace face(outline.Wire(), Standard_True);
  if (!face.IsDone()) return R::failure("斜線の表示面を作れません");
  TopoDS_Shape preview = face.Face();
  if (range) {
    const auto clipped = clipRoadHeightRange(preview, roadFrame, lowerX, upperX, false);
    if (!clipped) return R::failure(clipped.error());
    preview = *clipped;
  }
  return RoadHeightPlaneComparison{std::move(rows), preview, applicationEnd, rise};
}

namespace {

Result<TopoDS_Face> heightSiteFootprint(const SiteBoundaryGeometry& geometry) {
  using R = Result<TopoDS_Face>;
  const double z = geometry.vertices.front().Z();
  BRepBuilderAPI_MakePolygon outline;
  for (const auto& p : geometry.vertices) outline.Add(gp_Pnt(p.X(), p.Y(), z));
  outline.Close();
  if (!outline.IsDone()) return R::failure("敷地輪郭から照合範囲を作れません");
  BRepBuilderAPI_MakeFace face(outline.Wire(), true);
  if (!face.IsDone()) return R::failure("敷地輪郭から照合範囲を作れません");
  return face.Face();
}

struct NeighborHeightField {
  TopoDS_Face footprint;
  std::vector<gp_Pnt> outline;
  double outlineZ;
  std::vector<std::array<gp_Pnt, 2>> boundaries;
  double baseZ;
  double slope;

  NeighborHeightSample sample(const gp_Pnt& xy) const {
    std::optional<NeighborHeightSample> nearest;
    for (const auto& boundary : boundaries) {
      const auto& from = boundary[0];
      const gp_Vec along(boundary[1].X() - from.X(), boundary[1].Y() - from.Y(), 0);
      const double length = along.Magnitude();
      // A registered nondegenerate straight edge has a positive horizontal length.
      const gp_Vec axis = along / length;
      const gp_Vec offset(xy.X() - from.X(), xy.Y() - from.Y(), 0);
      const double station = std::clamp(offset.Dot(axis), 0.0, length);
      const gp_Pnt closest(from.X() + station * axis.X(), from.Y() + station * axis.Y(), outlineZ);
      const double distance = xy.Distance(closest);
      if (!nearest || distance < nearest->distanceMm)
        nearest = NeighborHeightSample{boundary, closest, distance, baseZ + slope * distance};
    }
    return *nearest;
  }
};

Result<NeighborHeightField> neighborHeightField(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedEdges,
    double groundZMm, double baseHeightMm, double slope) {
  using R = Result<NeighborHeightField>;
  const double baseZ = groundZMm + baseHeightMm;
  if (!std::isfinite(baseZ) || baseHeightMm < 0 || !std::isfinite(slope) || slope <= 0 || slope > 1000)
    return R::failure("地盤面と立上りの高さ、および0より大きく1000以下の勾配を入力します");
  if (confirmedEdges.empty()) return R::failure("確認した隣地の境界辺を指定します");
  const auto& site = document.settings().siteBoundary;
  if (!site) return R::failure("先に敷地境界を登録します");
  auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry) return R::failure(geometry.error());
  const auto road = document.siteRoadEdge(*geometry);
  if (site->road && !road) return R::failure("道路が接する敷地辺を登録し直します");

  std::vector<std::array<gp_Pnt, 2>> boundaries;
  boundaries.reserve(confirmedEdges.size());
  for (const auto& edge : confirmedEdges) {
    const auto matched = geometry->matchEdge(edge[0], edge[1]);
    if (!matched) return R::failure("採用する隣地境界は、登録した敷地輪郭の辺を指定します");
    // matchEdge returns both matches in the outline's order.
    // docs/369: every road of the site (a corner site's other roads too).
    for (const auto& r : document.siteRoadEdges(*geometry))
      if ((*matched)[0].Distance(r.edge[0]) <= tolerance::kLinear && (*matched)[1].Distance(r.edge[1]) <= tolerance::kLinear)
        return R::failure("前面道路として登録した辺は隣地境界に指定できません");
    boundaries.push_back(*matched);
  }

  const auto face = heightSiteFootprint(*geometry);
  if (!face) return R::failure(face.error());
  const double outlineZ = geometry->vertices.front().Z();
  return NeighborHeightField{*face, std::move(geometry->vertices), outlineZ, std::move(boundaries), baseZ, slope};
}

}  // namespace

Result<std::vector<std::optional<NeighborHeightSample>>> neighborHeightAt(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedEdges,
    const std::vector<gp_Pnt>& points, double groundZMm, double baseHeightMm, double slope) {
  using R = Result<std::vector<std::optional<NeighborHeightSample>>>;
  if (points.empty()) return R::failure("照合する点を指定します");
  const auto field = neighborHeightField(document, confirmedEdges, groundZMm, baseHeightMm, slope);
  if (!field) return R::failure(field.error());
  std::vector<std::optional<NeighborHeightSample>> samples;
  samples.reserve(points.size());
  for (const auto& point : points) {
    if (!std::isfinite(point.X()) || !std::isfinite(point.Y())) return R::failure("点のXY座標を確認します");
    const gp_Pnt xy(point.X(), point.Y(), field->outlineZ);
    const auto inside = BRepClass_FaceClassifier(field->footprint, xy, tolerance::kLinear).State();
    if (inside != TopAbs_IN && inside != TopAbs_ON) {
      samples.emplace_back();
      continue;
    }
    const auto nearest = field->sample(xy);
    if (!std::isfinite(nearest.limitZMm)) return R::failure("この座標では隣地斜線の高さを測れません");
    samples.push_back(nearest);
  }
  return samples;
}

namespace {

bool planBoundsInsideSite(const NeighborHeightField& field, const std::array<gp_Pnt, 4>& corners) {
  for (const auto& p : corners)
    if (BRepClass_FaceClassifier(field.footprint, p, tolerance::kLinear).State() != TopAbs_IN) return false;
  // A re-entrant boundary may cross between the corners. Require the whole box to miss every edge.
  for (std::size_t i = 0; i < field.outline.size(); ++i) {
    const auto& a = field.outline[i];
    const auto& b = field.outline[(i + 1) % field.outline.size()];
    double first = 0, last = 1;
    const auto overlaps = [&](double origin, double delta, double low, double high) {
      if (delta == 0) return origin >= low && origin <= high;
      const double p = (low - origin) / delta, q = (high - origin) / delta;
      first = std::max(first, std::min(p, q));
      last = std::min(last, std::max(p, q));
      return first <= last;
    };
    if (overlaps(a.X(), b.X() - a.X(), corners[0].X(), corners[2].X()) &&
        overlaps(a.Y(), b.Y() - a.Y(), corners[0].Y(), corners[2].Y())) return false;
  }
  return true;
}

}  // namespace

Result<std::vector<NeighborHeightPartRow>> compareNeighborHeight(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedEdges,
    const std::vector<ObjectId>& ids, double groundZMm, double baseHeightMm, double slope) {
  using R = Result<std::vector<NeighborHeightPartRow>>;
  if (ids.empty()) return R::failure("モデルで照合する部材を選択します");
  const auto field = neighborHeightField(document, confirmedEdges, groundZMm, baseHeightMm, slope);
  if (!field) return R::failure(field.error());
  const auto& site = document.settings().siteBoundary;
  std::vector<NeighborHeightPartRow> rows;
  constexpr double agreementMm = 0.01;
  for (const auto& id : std::set<ObjectId>(ids.begin(), ids.end())) {
    const auto* object = document.find(id);
    if (!object || id == site->outline) return R::failure("敷地境界以外の部材を選択します");
    const auto shape = document.worldShape(*object);
    if (shape.IsNull() || !TopExp_Explorer(shape, TopAbs_FACE).More())
      return R::failure("面を持つ部材を選択します（" + object->name + "）");
    const Bnd_Box bounds = geom::exactBounds(shape);
    if (bounds.IsVoid() || bounds.IsOpen())
      return R::failure("部材の範囲を測れません（" + object->name + "）");
    const auto lo = bounds.CornerMin(), hi = bounds.CornerMax();
    const auto z = field->outlineZ;
    const std::array<gp_Pnt, 4> corners{gp_Pnt(lo.X(), lo.Y(), z), gp_Pnt(hi.X(), lo.Y(), z),
                                        gp_Pnt(hi.X(), hi.Y(), z), gp_Pnt(lo.X(), hi.Y(), z)};
    const bool whollyInSite = planBoundsInsideSite(*field, corners);
    std::optional<double> lower;
    const auto addLower = [&](double v) { if (!lower || v > *lower) lower = v; };
    // A real B-rep vertex provides a lower bound, never a claim about intervening faces.
    for (TopExp_Explorer vertex(shape, TopAbs_VERTEX); vertex.More(); vertex.Next()) {
      const auto p = BRep_Tool::Pnt(TopoDS::Vertex(vertex.Current()));
      const gp_Pnt xy(p.X(), p.Y(), z);
      const auto state = BRepClass_FaceClassifier(field->footprint, xy, tolerance::kLinear).State();
      if (state == TopAbs_ON || state == TopAbs_IN) addLower(p.Z() - field->sample(xy).limitZMm);
    }

    double upper = -std::numeric_limits<double>::infinity();
    for (const auto& edge : field->boundaries) {
      const auto& a = edge[0];
      const gp_Vec along(edge[1].X() - a.X(), edge[1].Y() - a.Y(), 0);
      const double length = along.Magnitude();
      const gp_Vec axis = along / length;
      const gp_Pnt centre((lo.X() + hi.X()) / 2, (lo.Y() + hi.Y()) / 2, z);
      const gp_Pnt origin(a.X(), a.Y(), z);
      const gp_Vec offset(origin, centre);
      const double station = std::clamp(offset.Dot(axis), 0.0, length);
      const gp_Vec away = offset - axis * station;
      const gp_Dir direction(away.Magnitude() > tolerance::kLinear ? away : gp_Vec(-axis.Y(), axis.X(), 0));
      const gp_Pnt anchor = direction.Dot(gp_Dir(axis)) > 0 ? origin.Translated(along) : origin;
      // A supporting line gives a lower bound on distance to the finite segment.
      // Hence the true signed excess is at most the excess above that affine slope.
      gp_Trsf local;
      local.SetTransformation(gp_Ax3(gp_Pnt(anchor.X(), anchor.Y(), field->baseZ),
                                    gp_Dir(-slope * direction.X(), -slope * direction.Y(), 1)));
      const auto localBounds = geom::exactBounds(shape.Moved(TopLoc_Location(local)));
      if (localBounds.IsVoid() || localBounds.IsOpenZmax())
        return R::failure("部材の高さを測れません（" + object->name + "）");
      const double cap = localBounds.CornerMax().Z() * std::hypot(1.0, slope);
      upper = std::max(upper, cap);
      const bool perpendicular = std::abs(direction.X() * axis.X() + direction.Y() * axis.Y()) <= 1e-12;
      if (whollyInSite && perpendicular && std::all_of(corners.begin(), corners.end(), [&](const gp_Pnt& p) {
            const gp_Vec v(origin, p);
            const double t = v.Dot(axis);
            return t >= 0 && t <= length && v.Dot(gp_Vec(direction)) >= 0;
          })) addLower(cap);
    }
    if (!std::isfinite(upper) || (lower && !std::isfinite(*lower)))
      return R::failure("部材と斜線の差を測れません（" + object->name + "）");
    if (lower) upper = std::max(upper, *lower);
    const bool exact = lower && upper - *lower <= agreementMm;
    std::string state = "要確認";
    if (lower && *lower > agreementMm) state = "超過";
    else if (lower && upper < -agreementMm) state = "余裕";
    else if (exact && upper <= agreementMm && *lower >= -agreementMm) state = "接触相当";
    rows.push_back({id, object->name, std::move(state), lower, upper, exact});
  }
  return rows;
}

namespace {

using HeightTriangle = std::array<gp_Pnt, 3>;

Result<std::vector<HeightTriangle>> heightStudyTriangles(const TopoDS_Face& footprint, bool refine) {
  using R = Result<std::vector<HeightTriangle>>;
  BRepMesh_IncrementalMesh mesh(footprint, 1.0);
  TopLoc_Location location;
  const auto triangulation = BRep_Tool::Triangulation(footprint, location);
  if (!mesh.IsDone() || triangulation.IsNull() || triangulation->NbTriangles() == 0)
    return R::failure("敷地輪郭を表示用の面に分けられません");

  std::vector<HeightTriangle> triangles;
  double maxSide = 0;
  constexpr std::size_t maxTriangles = 4096;
  if (static_cast<std::size_t>(triangulation->NbTriangles()) > maxTriangles)
    return R::failure("敷地輪郭の辺が多く、表示用の面を作れません");
  for (int t = 1; t <= triangulation->NbTriangles(); ++t) {
    int a, b, c;
    triangulation->Triangle(t).Get(a, b, c);
    const auto node = [&](int i) { return triangulation->Node(i).Transformed(location.Transformation()); };
    const HeightTriangle triangle{node(a), node(b), node(c)};
    maxSide = std::max({maxSide, triangle[0].Distance(triangle[1]), triangle[1].Distance(triangle[2]),
                        triangle[2].Distance(triangle[0])});
    triangles.push_back(triangle);
  }
  // Subdivide all triangles by the same number of levels, so shared edges have identical samples.
  const auto midpoint = [](const gp_Pnt& a, const gp_Pnt& b) {
    return gp_Pnt((a.X() + b.X()) / 2, (a.Y() + b.Y()) / 2, a.Z());
  };
  while (refine && maxSide > 1000 && triangles.size() <= maxTriangles / 4) {
    std::vector<HeightTriangle> refined;
    refined.reserve(triangles.size() * 4);
    for (const auto& t : triangles) {
      const auto ab = midpoint(t[0], t[1]), bc = midpoint(t[1], t[2]), ca = midpoint(t[2], t[0]);
      refined.insert(refined.end(), {{t[0], ab, ca}, {ab, t[1], bc}, {ca, bc, t[2]}, {ab, bc, ca}});
    }
    triangles = std::move(refined);
    maxSide /= 2;
  }

  return triangles;
}

}  // namespace

Result<NeighborHeightPreview> neighborHeightPreview(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedEdges,
    double groundZMm, double baseHeightMm, double slope) {
  using R = Result<NeighborHeightPreview>;
  const auto field = neighborHeightField(document, confirmedEdges, groundZMm, baseHeightMm, slope);
  if (!field) return R::failure(field.error());
  try {
    const auto plan = heightStudyTriangles(field->footprint, true);
    if (!plan) return R::failure(plan.error());
    auto triangles = *plan;

    BRep_Builder builder;
    TopoDS_Compound surface, boundaries;
    builder.MakeCompound(surface);
    builder.MakeCompound(boundaries);
    for (auto& triangle : triangles) {
      BRepBuilderAPI_MakePolygon wire;
      for (auto& p : triangle) {
        const double z = field->sample(p).limitZMm;
        if (!std::isfinite(z)) return R::failure("制限面の高さを測れません");
        p.SetZ(z);
        wire.Add(p);
      }
      wire.Close();
      if (!wire.IsDone()) return R::failure("隣地斜線の表示面を作れません");
      BRepBuilderAPI_MakeFace face(wire.Wire(), true);
      if (!face.IsDone()) return R::failure("隣地斜線の表示面を作れません");
      builder.Add(surface, face.Face());
    }
    for (const auto& edge : field->boundaries) {
      const gp_Vec lift(0, 0, 1);
      BRepBuilderAPI_MakeEdge line(edge[0].Translated(lift), edge[1].Translated(lift));
      if (!line.IsDone()) return R::failure("隣地境界を表示できません");
      builder.Add(boundaries, line.Edge());
    }
    return NeighborHeightPreview{surface, boundaries};
  } catch (const Standard_Failure&) {
    return R::failure("隣地斜線の表示面を作れません");
  }
}

namespace {

enum class NorthBoundaryKind { Unconfirmed, Neighbor, Road };

struct NorthRayHit {
  double station;
  std::size_t edge;
};

NorthHeightSample northHeightSample(const SiteBoundaryGeometry& geometry, const TopoDS_Face& footprint,
                                   const std::vector<NorthBoundaryKind>& kinds, const gp_Pnt& start,
                                   const gp_Vec& north, double width, double baseZ, double slope = 1.25) {
  const auto startState = BRepClass_FaceClassifier(footprint, start, tolerance::kLinear).State();
  if (startState == TopAbs_OUT) return NorthHeightSample{"outside_site"};
  if (startState != TopAbs_IN && startState != TopAbs_ON) return NorthHeightSample{"calculation_review"};

  std::vector<NorthRayHit> hits;
  const auto& vertices = geometry.vertices;
  const auto cross = [&](const gp_Vec& v) { return north.X() * v.Y() - north.Y() * v.X(); };
  const auto addHit = [&](double t, std::size_t edge) {
    if (t >= -tolerance::kLinear) hits.push_back({std::max(t, 0.0), edge});
  };
  for (std::size_t i = 0; i < vertices.size(); ++i) {
    const gp_Vec a(start, vertices[i]), b(start, vertices[(i + 1) % vertices.size()]);
    const double sideA = cross(a), sideB = cross(b);
    const bool onA = std::abs(sideA) <= tolerance::kLinear;
    const bool onB = std::abs(sideB) <= tolerance::kLinear;
    if (onA) addHit(a.Dot(north), i);
    if (onB) addHit(b.Dot(north), i);
    if (!onA && !onB && (sideA > 0) != (sideB > 0)) {
      const double fraction = sideA / (sideA - sideB);
      addHit((a + (b - a) * fraction).Dot(north), i);
    }
    // Starting on a collinear edge also creates an event at the start of the ray.
    if (onA && onB && (a.Dot(north) < 0) != (b.Dot(north) < 0)) addHit(0, i);
  }
  std::sort(hits.begin(), hits.end(), [](const auto& a, const auto& b) { return a.station < b.station; });

  for (std::size_t begin = 0; begin < hits.size();) {
    std::size_t end = begin + 1;
    while (end < hits.size() && hits[end].station - hits[begin].station <= tolerance::kLinear) ++end;
    const double exitDistance = hits[begin].station;
    const auto exit = start.Translated(north * exitDistance);
    const auto after = end == hits.size() ? TopAbs_OUT :
        BRepClass_FaceClassifier(footprint, start.Translated(north * ((hits[end - 1].station + hits[end].station) / 2)),
                                 tolerance::kLinear).State();
    if (after == TopAbs_IN) {
      begin = end;  // A tangency does not leave the site.
      continue;
    }
    NorthHeightSample sample;
    sample.exitPoint = exit;
    if (after != TopAbs_OUT) {
      sample.status = "parallel_review";
      return sample;
    }
    auto distance = std::numeric_limits<double>::infinity();
    bool hasRoad = false, hasNeighbor = false;
    for (std::size_t j = begin; j < end; ++j) {
      const auto i = hits[j].edge;
      const std::array<gp_Pnt, 2> edge{vertices[i], vertices[(i + 1) % vertices.size()]};
      const auto kind = kinds[i];
      if (kind == NorthBoundaryKind::Unconfirmed) {
        sample.status = "boundary_unconfirmed";
        sample.exitBoundary = edge;
        return sample;
      }
      double candidate = exitDistance;
      if (kind == NorthBoundaryKind::Road) {
        hasRoad = true;
        const gp_Vec tangent(edge[0], edge[1]);
        const double cosine = std::abs(cross(tangent)) / std::hypot(tangent.X(), tangent.Y());
        if (cosine <= 1e-8) {
          sample.status = "parallel_review";
          sample.exitBoundary = edge;
          sample.road = true;
          return sample;
        }
        if (!(width > 0) || !std::isfinite(width)) {
          sample.status = "road_width_missing";
          sample.exitBoundary = edge;
          sample.road = true;
          return sample;
        }
        candidate += width / cosine;
      } else {
        hasNeighbor = true;
      }
      if (candidate < distance) {
        distance = candidate;
        sample.exitBoundary = edge;
        sample.road = kind == NorthBoundaryKind::Road;
      }
    }
    const double limit = baseZ + slope * distance;
    if (!std::isfinite(limit)) return NorthHeightSample{"calculation_review"};
    sample.status = hasRoad && hasNeighbor ? "vertex_review" : "calculated";
    sample.distanceMm = distance;
    sample.referencePoint = start.Translated(north * distance);
    sample.limitZMm = limit;
    return sample;
  }
  return NorthHeightSample{"calculation_review"};
}

struct NorthHeightField {
  SiteBoundaryGeometry geometry;
  TopoDS_Face footprint;
  std::vector<NorthBoundaryKind> kinds;
  gp_Vec north;
  double width;
  double baseZ;
};

Result<NorthHeightField> northHeightField(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    double baseZ) {
  using R = Result<NorthHeightField>;
  const auto& settings = document.settings();
  if (!settings.siteNorth) return R::failure("先に敷地の真北を登録します");
  if (!settings.siteBoundary) return R::failure("先に敷地境界を登録します");
  auto geometry = document.siteBoundaryGeometry(settings.siteBoundary->outline);
  if (!geometry) return R::failure(geometry.error());
  const auto road = document.siteRoadEdge(*geometry);
  if (settings.siteBoundary->road && !road) return R::failure("道路が接する敷地辺を登録し直します");
  const auto footprint = heightSiteFootprint(*geometry);
  if (!footprint) return R::failure(footprint.error());

  const auto& vertices = geometry->vertices;
  const auto setKind = [&](const std::array<gp_Pnt, 2>& edge, auto& kinds, NorthBoundaryKind value) {
    for (std::size_t i = 0; i < vertices.size(); ++i) {
      if (edge[0].Distance(vertices[i]) <= tolerance::kLinear &&
          edge[1].Distance(vertices[(i + 1) % vertices.size()]) <= tolerance::kLinear) {
        if (kinds[i] == NorthBoundaryKind::Road && value == NorthBoundaryKind::Neighbor) return false;
        kinds[i] = value;
        return true;
      }
    }
    return false;
  };
  std::vector<NorthBoundaryKind> kinds(vertices.size(), NorthBoundaryKind::Unconfirmed);
  if (road) setKind(*road, kinds, NorthBoundaryKind::Road);
  for (const auto& edge : confirmedNeighbors) {
    const auto matched = geometry->matchEdge(edge[0], edge[1]);
    // docs/369: a corner site's other road is not a neighbour boundary; left unconfirmed, a point whose line north
    // leaves over it is not worked out (the width there is that road's, not the first road's).
    for (const auto& r : document.siteRoadEdges(*geometry))
      if (!r.first && matched && (*matched)[0].Distance(r.edge[0]) <= tolerance::kLinear &&
          (*matched)[1].Distance(r.edge[1]) <= tolerance::kLinear)
        return R::failure("確認した隣地境界には、道路以外の敷地輪郭の辺を指定します");
    if (!matched || !setKind(*matched, kinds, NorthBoundaryKind::Neighbor))
      return R::failure("確認した隣地境界には、前面道路以外の敷地輪郭の辺を指定します");
  }
  const double angle = std::remainder(settings.siteNorth->angle, 360.0) * std::acos(-1.0) / 180.0;
  const gp_Vec north(std::sin(angle), std::cos(angle), 0);
  const double width = road ? settings.siteBoundary->road->widthMm : 0;
  return NorthHeightField{std::move(*geometry), *footprint, std::move(kinds), north, width, baseZ};
}

}  // namespace

Result<std::vector<NorthHeightSample>> northHeightAt(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    const std::vector<gp_Pnt>& points, double groundZMm, double baseHeightMm) {
  using R = Result<std::vector<NorthHeightSample>>;
  if (points.empty()) return R::failure("照合する点を指定します");
  const double baseZ = groundZMm + baseHeightMm;
  if (!std::isfinite(baseZ) || (baseHeightMm != 5000 && baseHeightMm != 10000))
    return R::failure("地盤面と、法第56条で確認した立上り5 mまたは10 mを入力します");
  const auto field = northHeightField(document, confirmedNeighbors, baseZ);
  if (!field) return R::failure(field.error());
  const double outlineZ = field->geometry.vertices.front().Z();
  std::vector<NorthHeightSample> rows;
  rows.reserve(points.size());
  for (const auto& point : points) {
    if (!std::isfinite(point.X()) || !std::isfinite(point.Y())) return R::failure("点のXY座標を確認します");
    rows.push_back(northHeightSample(field->geometry, field->footprint, field->kinds,
                                    gp_Pnt(point.X(), point.Y(), outlineZ), field->north, field->width, field->baseZ));
  }
  return rows;
}

Result<std::vector<HeightDistrictSample>> heightDistrictAt(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    const std::vector<gp_Pnt>& points, double groundZMm, bool singleNorthRoadConfirmed) {
  using R = Result<std::vector<HeightDistrictSample>>;
  const auto rule = siteHeightDistrictRule(document);  // docs/lanes/region2.md: with the relief
  if (!rule) return R::failure(heightDistrictsKnown() + "のいずれかを登録します");
  return heightDistrictRuleAt(document, *rule, confirmedNeighbors, points, groundZMm, singleNorthRoadConfirmed);
}

Result<std::vector<HeightDistrictSample>> heightDistrictRuleAt(  // lane district2: a rule the caller gives
    const Document& document, const HeightDistrictRule& given, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    const std::vector<gp_Pnt>& points, double groundZMm, bool singleNorthRoadConfirmed) {
  using R = Result<std::vector<HeightDistrictSample>>;
  const HeightDistrictRule* rule = &given;
  if (points.empty()) return R::failure("照合する点を指定します");
  const double capZ = groundZMm + heightDistrictCapMm(*rule);
  if (!std::isfinite(capZ)) return R::failure("地盤面の高さを確認します");

  TopoDS_Face footprint;
  double outlineZ = 0;
  std::optional<NorthHeightField> field;
  if (rule->northRiseMm) {
    auto north = northHeightField(document, confirmedNeighbors, groundZMm);
    if (!north) return R::failure(north.error());
    field.emplace(std::move(*north));
    footprint = field->footprint;
    outlineZ = field->geometry.vertices.front().Z();
  } else {
    const auto& site = document.settings().siteBoundary;
    if (!site) return R::failure("先に敷地境界を登録します");
    const auto geometry = document.siteBoundaryGeometry(site->outline);
    if (!geometry) return R::failure(geometry.error());
    const auto face = heightSiteFootprint(*geometry);
    if (!face) return R::failure(face.error());
    footprint = *face;
    outlineZ = geometry->vertices.front().Z();
  }

  std::vector<HeightDistrictSample> rows;
  rows.reserve(points.size());
  for (const auto& point : points) {
    if (!std::isfinite(point.X()) || !std::isfinite(point.Y())) return R::failure("点のXY座標を確認します");
    const gp_Pnt position(point.X(), point.Y(), outlineZ);
    if (!field) {
      const auto state = BRepClass_FaceClassifier(footprint, position, tolerance::kLinear).State();
      if (state == TopAbs_IN || state == TopAbs_ON) rows.push_back({"height_cap", std::nullopt, capZ});
      else rows.push_back({state == TopAbs_OUT ? "outside_site" : "calculation_review"});
      continue;
    }
    const auto sample = northHeightSample(field->geometry, footprint, field->kinds, position, field->north,
                                          heightDistrictRoadWidth(*rule, field->width, singleNorthRoadConfirmed),
                                          field->baseZ, 0);
    if (sample.status != "calculated") {
      rows.push_back({sample.status == "road_width_missing" && !rule->roadOppositeSide && !singleNorthRoadConfirmed
                          ? "north_road_unconfirmed" : sample.status});
      continue;
    }
    const double slantZ = groundZMm + slantHeightAt(rule->slant, *sample.distanceMm);
    rows.push_back({capZ <= slantZ ? "height_cap" : "north_slant", slantZ, std::min(capZ, slantZ)});
  }
  return rows;
}

namespace {

struct HeightPatch {
  TopoDS_Face footprint;
  TopoDS_Face surface;  // Null for an unconfirmed region.
  TopoDS_Shape reference;
  double areaMm2;
  bool heightCap = false;
  bool convexFootprint = true;
  std::optional<HeightLimitSource> source = std::nullopt;
};

using HeightPatches = Result<std::vector<HeightPatch>>;

TopoDS_Face planarHeightFace(const std::vector<gp_Pnt>& points) {
  BRepBuilderAPI_MakePolygon wire;
  for (const auto& point : points) wire.Add(point);
  wire.Close();
  if (!wire.IsDone()) return {};
  BRepBuilderAPI_MakeFace face(wire.Wire(), true);
  return face.IsDone() ? face.Face() : TopoDS_Face();
}

// Cut a convex patch on the line where the slant reaches the horizontal cap.
bool appendCappedHeightPatches(const std::vector<gp_Pnt>& slant, double capZ, double outlineZ,
                               std::vector<HeightPatch>& patches) {
  for (const bool cap : {false, true}) {
    std::vector<gp_Pnt> surface;
    const auto append = [&](gp_Pnt p) {
      if (cap) p.SetZ(capZ);
      if (surface.empty() || p.Distance(surface.back()) > tolerance::kLinear) surface.push_back(p);
    };
    const auto inside = [&](const gp_Pnt& p) { return cap ? p.Z() >= capZ : p.Z() <= capZ; };
    for (std::size_t i = 0; i < slant.size(); ++i) {
      const auto& a = slant[i];
      const auto& b = slant[(i + 1) % slant.size()];
      if (inside(a)) append(a);
      if (inside(a) != inside(b)) {
        const double t = (capZ - a.Z()) / (b.Z() - a.Z());
        auto crossing = a.Translated(gp_Vec(a, b) * t);
        crossing.SetZ(capZ);
        append(crossing);
      }
    }
    if (surface.size() > 1 && surface.front().Distance(surface.back()) <= tolerance::kLinear) surface.pop_back();
    if (surface.size() < 3) continue;
    auto plan = surface;
    for (auto& p : plan) p.SetZ(outlineZ);
    const auto footprint = planarHeightFace(plan);
    const auto face = planarHeightFace(surface);
    if (footprint.IsNull() || face.IsNull()) return false;
    patches.push_back({footprint, face, {}, 0, cap});
  }
  return true;
}

HeightPatches northHeightPatches(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    double baseZ, double slope, double roadFraction, std::optional<double> capZ = std::nullopt,
    const std::vector<RegionSlantSegment>* profile = nullptr) {  // docs/lanes/region-layers.md: baseZ is the ground
  using R = HeightPatches;
  const auto field = northHeightField(document, confirmedNeighbors, baseZ);
  if (!field) return R::failure(field.error());
  const auto& vertices = field->geometry.vertices;
  const gp_Pnt origin = vertices.front();
  const gp_Vec east(field->north.Y(), -field->north.X(), 0);
  std::vector<gp_Pnt2d> plan;
  std::vector<double> cuts;
  for (const auto& vertex : vertices) {
    const gp_Vec offset(origin, vertex);
    plan.emplace_back(offset.Dot(east), offset.Dot(field->north));
    cuts.push_back(plan.back().X());
  }
  std::sort(cuts.begin(), cuts.end());
  const auto world = [&](double u, double v, double z) {
    const auto p = origin.Translated(east * u + field->north * v);
    return gp_Pnt(p.X(), p.Y(), z);
  };
  const auto northAt = [&](std::size_t i, double u) {
    const auto& a = plan[i];
    const auto& b = plan[(i + 1) % plan.size()];
    return a.Y() + (b.Y() - a.Y()) * ((u - a.X()) / (b.X() - a.X()));
  };

  try {
    std::vector<HeightPatch> patches;
    for (std::size_t column = 1; column < cuts.size(); ++column) {
      const double left = cuts[column - 1], right = cuts[column];
      if (right - left <= tolerance::kLinear) continue;
      const double mid = (left + right) / 2;
      std::vector<NorthRayHit> crossings;
      for (std::size_t i = 0; i < plan.size(); ++i) {
        const double a = plan[i].X(), b = plan[(i + 1) % plan.size()].X();
        if (mid > std::min(a, b) && mid < std::max(a, b)) crossings.push_back({northAt(i, mid), i});
      }
      std::sort(crossings.begin(), crossings.end(), [](const auto& a, const auto& b) { return a.station < b.station; });
      if (crossings.size() % 2 != 0) return R::failure("真北方向で敷地の表示範囲を分けられません");
      for (std::size_t i = 1; i < crossings.size(); i += 2) {
        if (patches.size() >= 4096) return R::failure("敷地の分割が多く、北側斜線を表示できません");
        const auto& south = crossings[i - 1];
        const auto& exit = crossings[i];
        const double v = (south.station + exit.station) / 2;
        const double sl = northAt(south.edge, left), sr = northAt(south.edge, right);
        const double nl = northAt(exit.edge, left), nr = northAt(exit.edge, right);
        const auto corners = [&](double southLeftZ, double southRightZ, double exitZ) {
          std::vector<gp_Pnt> points{world(left, sl, southLeftZ), world(right, sr, southRightZ)};
          if (nr - sr > tolerance::kLinear) points.push_back(world(right, nr, exitZ));
          if (nl - sl > tolerance::kLinear) points.push_back(world(left, nl, exitZ));
          return points;
        };
        HeightPatch patch{planarHeightFace(corners(origin.Z(), origin.Z(), origin.Z())), {}, {},
                               (right - left) * (exit.station - south.station)};
        if (patch.footprint.IsNull()) return R::failure("北側斜線の範囲を作れません");
        const auto sample = northHeightSample(field->geometry, field->footprint, field->kinds,
                                              world(mid, v, origin.Z()), field->north, field->width * roadFraction,
                                              field->baseZ, slope);
        if (sample.distanceMm && (!capZ || sample.status == "calculated")) {
          const double advance = *sample.distanceMm - (exit.station - v);
          const double zNearExit = field->baseZ + slope * advance;
          // Keep the two sides of a change in exit as separate faces.
          const auto slant = corners(zNearExit + slope * (nl - sl), zNearExit + slope * (nr - sr), zNearExit);
          if (capZ) {
            // docs/lanes/region-layers.md: a slant in pieces (世田谷区の第2・3種) is cut where it bends.
            const auto pieces = profile ? slantPieces(corners(advance + (nl - sl), advance + (nr - sr), advance), *profile, field->baseZ)
                                        : std::vector<std::vector<gp_Pnt>>{slant};
            for (const auto& piece : pieces)
              if (!appendCappedHeightPatches(piece, *capZ, origin.Z(), patches))
                return R::failure("高度地区の水平面と斜線を分けられません");
            continue;
          }
          patch.surface = planarHeightFace(slant);
          if (patch.surface.IsNull()) return R::failure("北側斜線の表示面を作れません");
          BRepBuilderAPI_MakeEdge line(world(left, nl + advance, origin.Z() + 1),
                                       world(right, nr + advance, origin.Z() + 1));
          if (line.IsDone()) patch.reference = line.Edge();
        }
        patches.push_back(std::move(patch));
      }
    }
    return patches;
  } catch (const Standard_Failure&) {
    return R::failure("北側斜線の表示面を作れません");
  }
}

HeightPatches statutoryHeightPatches(const Document& document,
                                            const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
                                            double groundZMm, double baseHeightMm) {
  const double baseZ = groundZMm + baseHeightMm;
  if (!std::isfinite(baseZ) || (baseHeightMm != 5000 && baseHeightMm != 10000))
    return HeightPatches::failure("地盤面と、法第56条で確認した立上り5 mまたは10 mを入力します");
  return northHeightPatches(document, confirmedNeighbors, baseZ, 1.25, 1);
}

HeightPatches heightDistrictPatches(const Document& document,
                                   const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
                                   double groundZMm, bool singleNorthRoadConfirmed,
                                   const HeightDistrictRule* given = nullptr) {
  // Lane district: a rule given by the caller (地区計画の高さの最高限度), else the site's height district.
  const auto rule = given ? std::optional<HeightDistrictRule>(*given) : siteHeightDistrictRule(document);  // docs/lanes/region2.md: with the relief
  if (!rule) return HeightPatches::failure(heightDistrictsKnown() + "のいずれかを登録します");
  const double capZ = groundZMm + heightDistrictCapMm(*rule);
  if (!std::isfinite(capZ)) return HeightPatches::failure("地盤面の高さを確認します");
  if (rule->northRiseMm)
    return northHeightPatches(document, confirmedNeighbors, groundZMm, 0,
                              heightDistrictRoadWidth(*rule, 1, singleNorthRoadConfirmed), capZ, &rule->slant);

  const auto& site = document.settings().siteBoundary;
  if (!site) return HeightPatches::failure("先に敷地境界を登録します");
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry) return HeightPatches::failure(geometry.error());
  const auto footprint = heightSiteFootprint(*geometry);
  if (!footprint) return HeightPatches::failure(footprint.error());
  gp_Trsf translation;
  translation.SetTranslation(gp_Vec(0, 0, capZ - geometry->vertices.front().Z()));
  return std::vector<HeightPatch>{{*footprint, TopoDS::Face(footprint->Moved(TopLoc_Location(translation))),
                                       {}, 0, true, false}};
}

Result<TopoDS_Shape> clipPartToHeightPatch(const TopoDS_Shape& part, const Bnd_Box& bounds,
                                             const TopoDS_Face& footprint, double footprintZ) {
  using R = Result<TopoDS_Shape>;
  const auto lo = bounds.CornerMin(), hi = bounds.CornerMax();
  gp_Trsf down;
  down.SetTranslation(gp_Vec(0, 0, lo.Z() - 1 - footprintZ));
  BRepPrimAPI_MakePrism prism(footprint.Moved(TopLoc_Location(down)), gp_Vec(0, 0, hi.Z() - lo.Z() + 2), Standard_True);
  const auto solid = prism.Shape();
  if (!prism.IsDone() || solid.IsNull()) return R::failure("敷地内の照合範囲を作れません");

  TopTools_ListOfShape parts, tools;
  parts.Append(part);
  tools.Append(solid);
  BRepAlgoAPI_Common common;
  common.SetArguments(parts);
  common.SetTools(tools);
  common.SetNonDestructive(true);
  common.Build();
  if (!common.IsDone() || common.HasErrors()) return R::failure("斜線の範囲で部材を切れません");
  BRepAlgoAPI_Section contacts(part, solid, false);
  contacts.SetNonDestructive(true);
  contacts.Build();
  if (!contacts.IsDone() || contacts.HasErrors()) return R::failure("斜線の範囲端で部材を測れません");
  BRep_Builder builder;
  TopoDS_Compound clipped;
  builder.MakeCompound(clipped);
  if (!common.Shape().IsNull()) builder.Add(clipped, common.Shape());
  if (!contacts.Shape().IsNull()) builder.Add(clipped, contacts.Shape());
  return clipped;
}

}  // namespace

Result<NorthHeightPreview> northHeightPreview(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    double groundZMm, double baseHeightMm) {
  using R = Result<NorthHeightPreview>;
  const auto patches = statutoryHeightPatches(document, confirmedNeighbors, groundZMm, baseHeightMm);
  if (!patches) return R::failure(patches.error());
  BRep_Builder builder;
  TopoDS_Compound surface, references;
  builder.MakeCompound(surface);
  builder.MakeCompound(references);
  double omitted = 0;
  bool visible = false;
  for (const auto& patch : *patches) {
    if (patch.surface.IsNull()) {
      omitted += patch.areaMm2;
      continue;
    }
    visible = true;
    builder.Add(surface, patch.surface);
    if (!patch.reference.IsNull()) builder.Add(references, patch.reference);
  }
  if (!visible) return R::failure("表示できる範囲がありません。出口の隣地辺または道路幅員を確認します");
  return NorthHeightPreview{surface, references, omitted};
}

Result<HeightDistrictPreview> heightDistrictPreview(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    double groundZMm, bool singleNorthRoadConfirmed) {
  using R = Result<HeightDistrictPreview>;
  const auto patches = heightDistrictPatches(document, confirmedNeighbors, groundZMm, singleNorthRoadConfirmed);
  if (!patches) return R::failure(patches.error());
  BRep_Builder builder;
  TopoDS_Compound cap, slant, outline;
  builder.MakeCompound(cap);
  builder.MakeCompound(slant);
  builder.MakeCompound(outline);
  gp_Trsf outlineOffset;
  outlineOffset.SetTranslation(gp_Vec(0, 0, 2));
  double unconfirmed = 0;
  for (const auto& patch : *patches) {
    if (patch.surface.IsNull()) {
      unconfirmed += patch.areaMm2;
      for (TopExp_Explorer edges(patch.footprint, TopAbs_EDGE); edges.More(); edges.Next())
        builder.Add(outline, edges.Current().Moved(TopLoc_Location(outlineOffset)));
    } else {
      builder.Add(patch.heightCap ? cap : slant, patch.surface);
    }
  }
  return HeightDistrictPreview{cap.NbChildren() ? cap : TopoDS_Compound(),
                                       slant.NbChildren() ? slant : TopoDS_Compound(),
                                       outline.NbChildren() ? outline : TopoDS_Compound(), unconfirmed};
}

namespace {

struct HeightMeasurement {
  ObjectId id;
  std::string name;
  std::optional<double> excess;
  std::optional<std::size_t> patch;
  bool unknown;
  bool inSiteWithoutLimit;
};

// Lane perf5 (docs/lanes/perf5.md): one part against the patches as a job of its own (DrawHiddenJobs.h), so that the parts
// are measured by the drawing set's workers and this thread together. One way for all: whichever process works it out, and
// with no workers too, the job is the same bytes and so is what comes out.
struct HeightRegion {
  gp_Pnt lo, hi;
  std::optional<gp_Pln> plane;
  std::string footprint;  // its bytes
};
// A patch the part may be under or over: `upper` no less than the part's greatest excess over it.
struct HeightCandidate {
  std::size_t patch;
  double upper;
};
constexpr std::uint32_t kHeightAnswer = 0x41544748;  // "HGTA"

// The patches the part may go over the most first: the rest, which cannot reach the greatest excess found, are not cut.
// What comes out is what every order gives: the greatest excess, and the first patch (in the patches' order) that has it.
std::vector<HeightCandidate> heightCandidates(const gp_Pnt& lo, const gp_Pnt& hi, const std::vector<HeightRegion>& regions) {
  std::vector<HeightCandidate> candidates;
  for (std::size_t i = 0; i < regions.size(); ++i) {
    const auto& region = regions[i];
    if (hi.X() < region.lo.X() - tolerance::kLinear || lo.X() > region.hi.X() + tolerance::kLinear ||
        hi.Y() < region.lo.Y() - tolerance::kLinear || lo.Y() > region.hi.Y() + tolerance::kLinear) continue;
    double upper = std::numeric_limits<double>::infinity();
    if (region.plane) {
      // The highest point of the part over this XY box is a conservative upper bound.
      const auto normal = region.plane->Axis().Direction();
      const auto& origin = region.plane->Location();
      const double dx = normal.X() / normal.Z(), dy = normal.Y() / normal.Z();
      const double x = dx >= 0 ? std::min(hi.X(), region.hi.X()) : std::max(lo.X(), region.lo.X());
      const double y = dy >= 0 ? std::min(hi.Y(), region.hi.Y()) : std::max(lo.Y(), region.lo.Y());
      upper = hi.Z() - origin.Z() + dx * (x - origin.X()) + dy * (y - origin.Y());
      if (!std::isfinite(upper)) upper = std::numeric_limits<double>::infinity();  // no bound: measured
    }
    candidates.push_back({i, upper});
  }
  std::stable_sort(candidates.begin(), candidates.end(),
                   [](const HeightCandidate& a, const HeightCandidate& b) { return a.upper > b.upper; });
  return candidates;
}

std::string heightJob(const std::string& part, const std::vector<HeightCandidate>& candidates,
                      const std::vector<HeightPatch>& patches, const std::vector<HeightRegion>& regions,
                      const std::string& siteFootprint) {
  draw::detail::Packer o;
  o.raw(draw::detail::kHeightJob);
  o.text(part);
  o.text(siteFootprint);
  o.raw(static_cast<std::uint64_t>(candidates.size()));
  for (const auto& c : candidates) {
    const auto& region = regions[c.patch];
    o.raw(static_cast<std::uint64_t>(c.patch)), o.raw(c.upper), o.raw(region.lo.Z());
    o.raw(static_cast<std::uint8_t>(patches[c.patch].convexFootprint));
    o.raw(static_cast<std::uint8_t>(region.plane.has_value()));
    o.raw(region.plane.value_or(gp_Pln()));
    o.text(region.footprint);
  }
  return o.take();
}

// The answer's fields into the row; the failure's words when the part could not be measured (without the part's name);
// none: the kernel failed.
std::optional<std::string> heightAnswerIn(const std::string& answer, HeightMeasurement& row) {
  draw::detail::Unpacker i(answer);
  std::uint32_t magic = 0;
  std::string failure;
  std::uint8_t has = 0, unknown = 0, inSite = 0;
  double excess = 0;
  std::uint64_t patch = 0;
  if (!i.raw(magic) || magic != kHeightAnswer || !i.text(failure) || !i.raw(has) || !i.raw(excess) || !i.raw(patch) ||
      !i.raw(unknown) || !i.raw(inSite))
    return std::nullopt;
  if (has) row.excess = excess, row.patch = static_cast<std::size_t>(patch);
  row.unknown = unknown != 0;
  row.inSiteWithoutLimit = inSite != 0;
  return failure;
}

// Lane calcspeed1 (docs/lanes/calcspeed1.md): a job holds all its answer is worked out of (the part's, the limits' and the site's bytes),
// so the answer is kept by the job itself: after an edit only the parts that changed are cut again. Without workers a few at a time.
std::vector<std::string> heightAnswers(draw::detail::WorkerPool* workers, std::vector<std::string> jobs) {
  static std::mutex lock;
  static std::unordered_map<std::string, std::string> kept;
  static std::size_t held = 0;
  constexpr std::size_t kMaxBytes = 64u << 20;  // past them forgotten and filled again
  std::vector<std::string> answers(jobs.size()), left;
  std::vector<std::size_t> places;
  {
    const std::lock_guard<std::mutex> guard(lock);
    for (std::size_t k = 0; k < jobs.size(); ++k) {
      if (const auto it = kept.find(jobs[k]); it != kept.end())
        answers[k] = it->second;
      else
        places.push_back(k), left.push_back(jobs[k]);
    }
  }
  std::vector<std::string> made;
  if (workers) {
    made = draw::detail::workedOutAll(workers, std::move(left));
  } else {
    made.resize(left.size());
    construction::sideBySide(left.size(), [&](std::size_t n) { made[n] = draw::detail::workedOut(left[n]); });
  }
  const std::lock_guard<std::mutex> guard(lock);
  for (std::size_t n = 0; n < places.size(); ++n) {
    answers[places[n]] = made[n];
    if (made[n].empty()) continue;  // not worked out: asked again the next time
    if (held > kMaxBytes) kept.clear(), held = 0;
    held += jobs[places[n]].size() + made[n].size();
    kept.emplace(std::move(jobs[places[n]]), std::move(made[n]));
  }
  return answers;
}

Result<std::vector<HeightMeasurement>> measureHeightParts(
    const Document& document, const std::vector<ObjectId>& ids, const std::vector<HeightPatch>& patches,
    const TopoDS_Face& siteFootprint = {}) {
  using R = Result<std::vector<HeightMeasurement>>;
  if (ids.empty()) return R::failure("モデルで照合する部材を選択します");

  std::vector<HeightRegion> regions;
  for (const auto& patch : patches) {
    const auto box = geom::exactBounds(patch.footprint);
    std::optional<gp_Pln> plane;
    if (!patch.surface.IsNull()) plane = BRepAdaptor_Surface(patch.surface).Plane();
    regions.push_back({box.CornerMin(), box.CornerMax(), plane, draw::detail::shapeBytes(patch.footprint)});
  }
  std::vector<HeightMeasurement> rows;
  try {
    const std::string site = siteFootprint.IsNull() ? std::string() : draw::detail::shapeBytes(siteFootprint);
    std::vector<std::string> jobs;
    std::string failure;  // the first part's that cannot be asked about: told after those before it are measured
    for (const auto& id : std::set<ObjectId>(ids.begin(), ids.end())) {
      const auto* object = document.find(id);
      if (!object || id == document.settings().siteBoundary->outline) {
        failure = "敷地境界以外の部材を選択します";
        break;
      }
      const auto part = document.worldShape(*object);
      if (part.IsNull() || !TopExp_Explorer(part, TopAbs_FACE).More()) {
        failure = "面を持つ部材を選択します（" + object->name + "）";
        break;
      }
      const auto bounds = geom::exactBounds(part);
      if (bounds.IsVoid() || bounds.IsOpen()) {
        failure = "部材の範囲を測れません（" + object->name + "）";
        break;
      }
      jobs.push_back(heightJob(draw::detail::shapeBytes(part), heightCandidates(bounds.CornerMin(), bounds.CornerMax(), regions),
                               patches, regions, site));
      rows.push_back({id, object->name, std::nullopt, std::nullopt, false, false});
    }
    draw::memo::Store* const store = draw::memo::current();
    const auto answers = heightAnswers(store ? draw::detail::workersOf(*store) : nullptr, std::move(jobs));
    for (std::size_t k = 0; k < rows.size(); ++k) {
      const auto failed = heightAnswerIn(answers[k], rows[k]);
      if (!failed) return R::failure("高さの制限面と部材を照合できません");
      if (!failed->empty()) return R::failure(*failed + "（" + rows[k].name + "）");
    }
    if (!failure.empty()) return R::failure(failure);
  } catch (const Standard_Failure&) {
    return R::failure("高さの制限面と部材を照合できません");
  }
  return rows;
}

// Lane twozones1: the excess of the parts over z = 0 in the half-plane of a zone is their highest point there.
Result<std::optional<double>> highestOfParts(const Document& document, const std::vector<ObjectId>& ids, const ZoneBorder& border, int part) {
  using R = Result<std::optional<double>>;
  if (ids.empty()) return std::optional<double>();
  const double way = part == 1 ? 1.0 : -1.0, far = 1.0e6;
  const gp_Pnt at(border.at[0], border.at[1], 0);
  const gp_Vec over(way * border.toward[0], way * border.toward[1], 0), along(-over.Y(), over.X(), 0);
  const TopoDS_Face side = planarHeightFace({at.Translated(along * -far), at.Translated(along * -far + over * far).Translated(gp_Vec(0, 0, 0)),
                                             at.Translated(along * far + over * far), at.Translated(along * far)});
  if (side.IsNull()) return R::failure("用途地域の部分の範囲を作れません");
  const auto rows = measureHeightParts(document, ids, {{side, side, {}, 0}});
  if (!rows) return R::failure(rows.error());
  std::optional<double> top;
  for (const auto& r : *rows)
    if (r.excess && (!top || *r.excess > *top)) top = r.excess;
  return top;
}

std::string heightMeasurementState(const HeightMeasurement& row) {
  constexpr double agreementMm = 0.01;
  if (row.excess && *row.excess > agreementMm) return row.unknown ? "超過・要確認" : "超過";
  if (row.unknown) return "要確認";
  if (row.excess) return *row.excess < -agreementMm ? "余裕" : "接触相当";
  return row.inSiteWithoutLimit ? "適用面なし" : "敷地外";
}

Result<std::vector<NorthHeightPartRow>> compareHeightPatches(
    const Document& document, const std::vector<ObjectId>& ids, const HeightPatches& patches) {
  using R = Result<std::vector<NorthHeightPartRow>>;
  if (!patches) return R::failure(patches.error());
  const auto measurements = measureHeightParts(document, ids, *patches);
  if (!measurements) return R::failure(measurements.error());
  std::vector<NorthHeightPartRow> rows;
  for (const auto& row : *measurements)
    rows.push_back({row.id, row.name, heightMeasurementState(row), row.excess, row.unknown,
                    row.patch && (*patches)[*row.patch].heightCap});
  return rows;
}

}  // namespace

Result<std::vector<NorthHeightPartRow>> compareNorthHeight(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    const std::vector<ObjectId>& ids, double groundZMm, double baseHeightMm) {
  return compareHeightPatches(document, ids, statutoryHeightPatches(document, confirmedNeighbors, groundZMm, baseHeightMm));
}

Result<std::vector<NorthHeightPartRow>> compareHeightDistrict(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    const std::vector<ObjectId>& ids, double groundZMm, bool singleNorthRoadConfirmed) {
  return compareHeightPatches(document, ids,
      heightDistrictPatches(document, confirmedNeighbors, groundZMm, singleNorthRoadConfirmed));
}

Result<std::optional<double>> highestInZone(const Document& document, const ZoneBorder& border, int part, bool hidden) {
  using R = Result<std::optional<double>>;
  if (!border.two || !border.open.empty() || !document.settings().siteBoundary) return R::failure("用途地域の境の線が決まりません");
  std::vector<ObjectId> ids;
  for (const Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if ((kind == "wall" || kind == "roof" || kind == "balcony" || kind == "canopy" || kind == "baywindow") && !o.shape.IsNull() && document.isVisible(o.id) != hidden)
      ids.push_back(o.id);
  }
  return highestOfParts(document, ids, border, part);
}

Result<std::vector<NorthHeightPartRow>> compareHeightDistrictRule(
    const Document& document, const HeightDistrictRule& rule, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    const std::vector<ObjectId>& ids, double groundZMm, bool singleNorthRoadConfirmed) {  // lane district
  return compareHeightPatches(document, ids,
      heightDistrictPatches(document, confirmedNeighbors, groundZMm, singleNorthRoadConfirmed, &rule));
}

namespace {

using HeightPolygon = std::vector<gp_Pnt>;

struct HeightConstraint {
  HeightLimitSource source;
  gp_Pln plane;

  double at(const gp_Pnt& point) const {
    const auto normal = plane.Axis().Direction();
    const auto& origin = plane.Location();
    return origin.Z() - (normal.X() * (point.X() - origin.X()) +
                         normal.Y() * (point.Y() - origin.Y())) / normal.Z();
  }
};

struct HeightCell {
  HeightPolygon plan;
  std::optional<HeightConstraint> limit;
  bool unconfirmed = false;
};

double heightPlanArea(const HeightPolygon& polygon) {
  double twice = 0;
  for (std::size_t i = 2; i < polygon.size(); ++i) {
    const gp_Vec a(polygon.front(), polygon[i - 1]), b(polygon.front(), polygon[i]);
    twice += a.X() * b.Y() - a.Y() * b.X();
  }
  return twice / 2;
}

template <typename Side>
HeightPolygon clipHeightPolygon(const HeightPolygon& plan, Side side) {
  HeightPolygon result;
  const auto append = [&](const gp_Pnt& point) {
    if (result.empty() || result.back().Distance(point) > tolerance::kLinear) result.push_back(point);
  };
  for (std::size_t i = 0; i < plan.size(); ++i) {
    const auto& a = plan[i];
    const auto& b = plan[(i + 1) % plan.size()];
    const double fa = side(a), fb = side(b);
    if (fa >= 0) append(a);
    if ((fa < 0) != (fb < 0)) append(a.Translated(gp_Vec(a, b) * (fa / (fa - fb))));
  }
  if (result.size() > 1 && result.front().Distance(result.back()) <= tolerance::kLinear) result.pop_back();
  if (std::abs(heightPlanArea(result)) <= tolerance::kLinear * tolerance::kLinear) result.clear();
  return result;
}

void applyHeightConstraint(HeightCell cell, const HeightConstraint& constraint, std::vector<HeightCell>& cells) {
  if (cell.plan.empty()) return;
  if (!cell.limit) {
    cell.limit = constraint;
    cells.push_back(std::move(cell));
    return;
  }
  const auto difference = [&](const gp_Pnt& p) { return cell.limit->at(p) - constraint.at(p); };
  const bool lowers = std::any_of(cell.plan.begin(), cell.plan.end(),
                                  [&](const auto& p) { return difference(p) > tolerance::kLinear; });
  if (!lowers) {
    cells.push_back(std::move(cell));
    return;
  }
  auto lower = clipHeightPolygon(cell.plan, difference);
  auto unchanged = clipHeightPolygon(cell.plan, [&](const auto& p) { return -difference(p); });
  if (!lower.empty()) cells.push_back({std::move(lower), constraint});
  if (!unchanged.empty()) cells.push_back({std::move(unchanged), cell.limit});
}

std::array<double, 4> heightPlanBounds(const HeightPolygon& plan) {
  std::array<double, 4> box{plan.front().X(), plan.front().Y(), plan.front().X(), plan.front().Y()};
  for (const auto& p : plan) {
    box[0] = std::min(box[0], p.X());
    box[1] = std::min(box[1], p.Y());
    box[2] = std::max(box[2], p.X());
    box[3] = std::max(box[3], p.Y());
  }
  return box;
}

constexpr std::size_t kHeightCellBudget = 32768;

bool overlayHeightPartition(std::vector<HeightCell>& cells, const std::vector<HeightPatch>& patches,
                            HeightLimitSource source) {
  if (patches.size() == 1 && !patches.front().convexFootprint) {
    std::vector<HeightCell> result;
    const HeightConstraint constraint{source, BRepAdaptor_Surface(patches.front().surface).Plane()};
    for (auto& cell : cells) {
      if (cell.unconfirmed) result.push_back(std::move(cell));
      else applyHeightConstraint(std::move(cell), constraint, result);
    }
    cells = std::move(result);
    return cells.size() <= kHeightCellBudget;
  }

  struct Region {
    HeightPolygon outline;
    std::array<double, 4> bounds;
    std::optional<HeightConstraint> constraint;
  };
  std::vector<Region> regions;
  for (const auto& patch : patches) {
    HeightPolygon outline;
    const auto wire = BRepTools::OuterWire(patch.footprint);
    for (BRepTools_WireExplorer edge(wire, patch.footprint); edge.More(); edge.Next())
      outline.push_back(BRep_Tool::Pnt(edge.CurrentVertex()));
    if (outline.size() < 3) return false;
    if (heightPlanArea(outline) < 0) std::reverse(outline.begin(), outline.end());
    const auto bounds = heightPlanBounds(outline);
    std::optional<HeightConstraint> constraint;
    if (!patch.surface.IsNull()) constraint = HeightConstraint{source, BRepAdaptor_Surface(patch.surface).Plane()};
    regions.push_back({std::move(outline), bounds, constraint});
  }

  std::vector<HeightCell> result;
  for (auto& cell : cells) {
    if (cell.unconfirmed) {
      result.push_back(std::move(cell));
      continue;
    }
    const auto bounds = heightPlanBounds(cell.plan);
    for (const auto& region : regions) {
      if (bounds[2] <= region.bounds[0] || bounds[0] >= region.bounds[2] ||
          bounds[3] <= region.bounds[1] || bounds[1] >= region.bounds[3]) continue;
      auto intersection = cell.plan;
      for (std::size_t i = 0; i < region.outline.size() && !intersection.empty(); ++i) {
        const auto& a = region.outline[i];
        const gp_Vec edge(a, region.outline[(i + 1) % region.outline.size()]);
        intersection = clipHeightPolygon(intersection, [&](const auto& p) {
          return edge.X() * (p.Y() - a.Y()) - edge.Y() * (p.X() - a.X());
        });
      }
      if (intersection.empty()) continue;
      if (region.constraint)
        applyHeightConstraint({std::move(intersection), cell.limit}, *region.constraint, result);
      else
        result.push_back({std::move(intersection), std::nullopt, true});
      if (result.size() > kHeightCellBudget) return false;
    }
  }
  cells = std::move(result);
  return true;
}

}  // namespace

namespace {
// Lane twozones1: the other 用途地域's limits, worked out from the law's tables and what the study gives of the site (its ground, its
// boundaries, its road): 法第56条第5項 (隣地・北側 by the part's zone), 別表第三 備考一 (the slope by the part's zone) and 令第130条の11 (the
// distance by the zone of the site's part that touches the road, before that part of the building), 法第58条 (its own 高度地区).
struct OtherZoneStudy {
  ZoneBorder border;
  std::string open;  // what is not given: the two are not put together then
  HeightLimitStudy study;
  std::optional<HeightDistrictRule> rule;
  std::array<std::string, 2> zone, distanceZone;
  std::string text;
  std::vector<std::string> doubts;
};
double heightFarPercent(const Document& document) {  // (別表第三 備考: with 第52条第7項's)
  double percent = 200;  // not known: the table's shortest distance
  if (const double designated = designatedFarPercent(document); designated > 0) percent = designated;
  if (const RoadFloorAreaRatio far = roadFloorAreaRatio(document); far.applies) percent = std::min(percent, far.percent);
  return percent;
}
std::optional<OtherZoneStudy> otherZoneStudy(const Document& document, const HeightLimitStudy& given) {
  const StraddledZones zones = straddledZones(document);
  if (!zones.two) return std::nullopt;
  OtherZoneStudy out;
  out.zone = out.distanceZone = zones.zone;
  out.open = heightZonesOpen(document);
  out.border = zoneBorder(document);
  out.study = given;
  if (!out.open.empty()) return out;
  const std::string& z = zones.zone[1];
  const bool low = lowRiseResidentialZone(z), mid = z == "mid_high_1" || z == "mid_high_2";
  const bool residential = mid || z == "residential_1" || z == "residential_2" || z == "quasi_residential" || z == "none";
  out.text = "用途地域の境：" + out.border.text + "。" + useZoneName(z) + "の部分は、その地域の限度で見ました（法第56条第5項・別表第三 備考一・法第58条）：";
  if (!out.border.doubt.empty()) out.doubts.push_back(out.border.doubt);
  const auto metre = [](double mm) { return number(mm / 1000, 0) + " m"; };
  if (given.road) {
    const double percent = heightFarPercent(document);
    const auto& site = document.settings().siteBoundary;
    const auto geometry = document.siteBoundaryGeometry(site->outline);
    const auto edge = geometry ? document.siteRoadEdge(*geometry) : std::nullopt;
    if (edge) {
      const double s0 = out.border.side((*edge)[0]), s1 = out.border.side((*edge)[1]);
      const double length = std::max(1e-9, std::hypot((*edge)[1].X() - (*edge)[0].X(), (*edge)[1].Y() - (*edge)[0].Y()));
      if (std::max(s0, s1) <= 1.0) out.distanceZone = {zones.zone[0], zones.zone[0]};
      else if (std::min(s0, s1) >= -1.0) out.distanceZone = {z, z};
      else if (std::abs(s1 - s0) < 0.996 * length) {  // the line crosses the road's side at a slant: a part may face either zone
        const auto a = roadHeightTableValues(zones.zone[0], percent), b = roadHeightTableValues(z, percent);
        if (a && b) {
          const std::string& longer = a->applicationDistanceMm >= b->applicationDistanceMm ? zones.zone[0] : z;
          out.distanceZone = {longer, longer};
          if (std::abs(a->applicationDistanceMm - b->applicationDistanceMm) > 1.0)
            out.doubts.push_back("用途地域の境が道路に斜めに当たるので、道路斜線の適用距離は長い方で見ました（令第130条の11：その部分の前の、道路に接する敷地の地域による）");
        }
      }
    }
    const auto own = roadHeightTableValues(z, percent), distance = roadHeightTableValues(out.distanceZone[1], percent);
    if (own && distance) {
      out.study.road->edgeHeightMm += given.road->range.roadWidthMm * (own->slope - given.road->slope);  // the datum stays the road's
      out.study.road->slope = own->slope;
      out.study.road->range.applicationDistanceMm = distance->applicationDistanceMm;
      out.text += "道路斜線 勾配 " + number(own->slope, 2) + "・適用距離 " + metre(distance->applicationDistanceMm);
      if (siteHasTwoRoads(document)) {
        const auto first = roadHeightTableValues(zones.zone[0], percent);
        if (!first || std::abs(first->applicationDistanceMm - own->applicationDistanceMm) > 1.0)
          out.doubts.push_back("道路が 2 つ以上あり、用途地域ごとの適用距離が違います。1 本目の道路の側の地域で見ました（令第130条の11）");
      }
    } else {
      out.study.road.reset();
      out.doubts.push_back(useZoneName(z) + "の道路斜線の勾配・適用距離を別表第三から出せません");
    }
  }
  if (low) out.study.neighbor.reset();  // 法第56条第1項第2号 does not name the low-rise zones
  else if (given.neighbor) {
    out.study.neighbor = HeightLimitStudy::Neighbor{residential ? 20000.0 : 31000.0, residential ? 1.25 : 2.5};
    out.text += "、隣地斜線 立上り " + metre(out.study.neighbor->riseMm) + "・勾配 " + number(out.study.neighbor->slope, 2);
  }
  out.study.northRiseMm.reset();
  if (low || mid) {
    // 中高層 where the 日影 ordinance names a 号: not under 第1項第3号.
    const ShadowRegulationResult shadow = mid ? shadowRegulationCheckIn(document, 1) : ShadowRegulationResult{};
    if (!(mid && shadow.inAreaKnown && shadow.inArea)) {
      out.study.northRiseMm = low ? 5000.0 : 10000.0;
      out.text += "、北側斜線 立上り " + metre(*out.study.northRiseMm);
      if (mid && !shadow.inAreaKnown)
        out.doubts.push_back(useZoneName(z) + "の部分が日影規制の対象区域か決まらないので、北側斜線が掛かる物として見ました（対象区域なら掛かりません：法第56条第1項第3号）");
    }
  }
  const std::string district = otherHeightDistrict(document);
  out.study.district = false;
  if (district != "none") {
    out.rule = relievedHeightDistrictRule(document, district);
    out.study.district = out.rule.has_value();
    if (out.rule) out.text += "、高度地区 " + out.rule->name;
    else out.doubts.push_back(useZoneName(z) + "の部分の高度地区の限度の式が地域のデータに無いので、比べていません");
  }
  if (out.text.size() > 6 && out.text.find("：、") != std::string::npos) out.text.replace(out.text.find("：、"), std::string("：、").size(), "：");
  out.text += "。";
  return out;
}
}  // namespace

Result<ProposedHeightStudy> proposedHeightStudy(const Document& document, double groundZ) {
  using R = Result<ProposedHeightStudy>;
  const SiteHeightConditions conditions = siteHeightConditions(document);
  const std::string& z = conditions.zone;
  if (z.empty()) return R::failure("先に敷地の「高さ制限の条件」で用途地域を入れます");
  const auto& site = document.settings().siteBoundary;
  const auto geometry = site ? document.siteBoundaryGeometry(site->outline) : Result<SiteBoundaryGeometry>::failure("先に敷地境界を登録します");
  if (!geometry) return R::failure(geometry.error());
  const auto metre = [](double mm) { return number(mm / 1000, std::abs(mm / 1000 - std::round(mm / 1000)) < 1e-6 ? 0 : 3) + " m"; };
  ProposedHeightStudy out;
  out.study.groundZMm = groundZ;
  const auto edge = document.siteRoadEdge(*geometry);
  if (edge && site->road && site->road->widthMm > 0) {
    const double percent = heightFarPercent(document), width = site->road->widthMm;
    if (const auto values = roadHeightTableValues(z, percent)) {
      const double centre = ((*edge)[0].Z() + (*edge)[1].Z()) / 2;
      const auto datum = roadHeightDatum(centre, groundZ, width, values->slope);
      std::vector<ObjectId> parts;
      for (const Object& o : document.objects())
        if (const std::string kind = attribute(o, "kind"); kind == "wall" || kind == "roof" || kind == "canopy" || kind == "slab" || kind == "balcony" || kind == "baywindow")
          parts.push_back(o.id);  // (as roadSetbackOver, which the check holds it against)
      double back = 0;
      std::string nearest;
      if (!parts.empty())
        if (const auto measured = measureRoadBuildingSetback(document, parts)) back = std::max(0.0, std::floor(measured->distanceMm)), nearest = measured->name;
      if (datum) {
        out.study.road = HeightLimitStudy::Road{datum->edgeHeightMm, values->slope, {width, values->applicationDistanceMm, back}};
        out.text.push_back("道路斜線：勾配 " + number(values->slope, 2) + "・適用距離 " + metre(values->applicationDistanceMm) + "（法第56条第1項第1号・別表第三、" +
                           useZoneName(z) + "、容積率の限度 " + number(percent, 0) + "％）。道路の境界での高さ Z=" + number(datum->edgeHeightMm, 0) +
                           " は、道路の中心の高さ Z=" + number(datum->adoptedRoadZMm, 0) + " に 幅員 " + metre(width) + "×勾配 を足した値。後退 " + metre(back) +
                           " は、モデルの建物で道路に一番近い所" + (nearest.empty() ? "。" : "（" + nearest + "）。"));
        out.doubts.push_back("道路の中心の高さは、道路の辺の高さ（Z=" + number(centre, 0) + "）と同じとみなしました。違う時は直します");
        if (values->hasWideRoadRule && width >= 12000) out.doubts.push_back("幅員 12 m 以上の道路の緩和（法第56条第3項）は見ていません");
        if (designatedFarPercent(document) <= 0) out.doubts.push_back("指定容積率が未入力なので、適用距離は 200％ の行の値です");
      }
    } else {
      out.doubts.push_back("道路斜線：" + values.error());
    }
  } else {
    out.doubts.push_back("道路斜線：道路の辺と幅員が未登録です（工程 1 で入れます）");
  }
  const bool low = lowRiseResidentialZone(z), mid = z == "mid_high_1" || z == "mid_high_2";
  const bool residential = mid || z == "residential_1" || z == "residential_2" || z == "quasi_residential";
  if (low) {
    out.text.push_back("隣地斜線：" + useZoneName(z) + "には掛かりません（法第56条第1項第2号）。");
  } else if (z == "none") {
    out.doubts.push_back("隣地斜線・道路斜線：用途地域の指定の無い区域の勾配・立上りは特定行政庁が定めるので、入れていません");
  } else {
    out.study.neighbor = HeightLimitStudy::Neighbor{residential ? 20000.0 : 31000.0, residential ? 1.25 : 2.5};
    out.text.push_back("隣地斜線：立上り " + metre(out.study.neighbor->riseMm) + "・勾配 " + number(out.study.neighbor->slope, 2) + "（法第56条第1項第2号）。");
  }
  if (low || mid) {
    const ShadowRegulationResult shadow = mid ? shadowRegulationCheckIn(document, 0) : ShadowRegulationResult{};
    if (mid && shadow.inAreaKnown && shadow.inArea) {
      out.text.push_back("北側斜線：日影規制の対象区域なので掛かりません（法第56条第1項第3号）。");
    } else {
      out.study.northRiseMm = low ? 5000.0 : 10000.0;
      out.text.push_back("北側斜線：立上り " + metre(*out.study.northRiseMm) + "・勾配 1.25（法第56条第1項第3号）。");
      if (mid && !shadow.inAreaKnown) out.doubts.push_back("日影規制の対象区域か決まらないので、北側斜線が掛かる物として入れました（対象区域なら掛かりません）");
    }
  } else {
    out.text.push_back("北側斜線：" + useZoneName(z) + "には掛かりません（法第56条第1項第3号）。");
  }
  out.study.district = conditions.district != "none" && heightDistrictRule(conditions.district).has_value();
  if (out.study.district) out.text.push_back("高度地区：地域のデータの限度（下の枠のとおり）。");
  else if (conditions.district.empty()) out.doubts.push_back("高度地区が未入力なので、高度地区の限度は入れていません。敷地の「高さ制限の条件」で、高度地区か「指定なし」を選びます");  // lane codereview21
  if (straddledZones(document).two) out.doubts.push_back("2 つの用途地域にまたがる敷地です。ここに入れたのは「用途地域」の側の値で、もう一つの側は照合の時に別に見ます");
  return out;
}

Result<HeightLimitPreview> heightLimitPreview(const Document& document, const HeightLimitStudy& study) {
  using R = Result<HeightLimitPreview>;
  const auto& site = document.settings().siteBoundary;
  if (!site) return R::failure("先に敷地境界を登録します");
  if (!study.road && !study.neighbor && !study.northRiseMm && !study.district)
    return R::failure("合成する制限を選びます");
  if (!std::isfinite(study.groundZMm)) return R::failure("地盤面の高さを確認します");
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry) return R::failure(geometry.error());
  const auto footprint = heightSiteFootprint(*geometry);
  if (!footprint) return R::failure(footprint.error());

  try {
    // Lane twozones1: the cells of one zone's limits over the whole site (`study`), to be cut by the line between two 用途地域.
    using Cells = Result<std::vector<HeightCell>>;
    const auto cellsOf = [&](const HeightLimitStudy& study, const HeightDistrictRule* districtRule, std::optional<RoadZoning>& zoning) -> Cells {
      using R = Cells;
      std::optional<NeighborHeightField> neighbor;
      if (study.neighbor) {
        const auto field = neighborHeightField(document, study.boundaries, study.groundZMm,
                                              study.neighbor->riseMm, study.neighbor->slope);
        if (!field) return R::failure(field.error());
        neighbor = *field;
      }
      const auto triangles = heightStudyTriangles(*footprint, neighbor.has_value());
      if (!triangles) return R::failure(triangles.error());
      std::vector<HeightCell> cells;
      for (const auto& triangle : *triangles) {
        HeightCell cell{{triangle.begin(), triangle.end()}, std::nullopt};
        if (neighbor) {
          auto lifted = triangle;
          for (auto& p : lifted) p.SetZ(neighbor->sample(p).limitZMm);
          cell.limit = HeightConstraint{HeightLimitSource::Neighbor,
              gp_Pln(lifted[0], gp_Dir(gp_Vec(lifted[0], lifted[1]).Crossed(gp_Vec(lifted[0], lifted[2]))))};
        }
        cells.push_back(std::move(cell));
      }

      // docs/lanes/height2.md (令132条): on two or more roads, each zone runs the slant of each of its roads, at the
      // width the zone gives it; the lowest wins. Not zoned (a width missing ...): the first road alone, as before (the
      // stage 10 row says why).
      if (study.road && siteHasTwoRoads(document))
        if (auto made = roadZoning(document, study)) zoning = std::move(made.value());
      if (zoning) {
        std::vector<HeightCell> result;
        for (const auto& cell : cells)
          for (const auto& piece : zoning->pieces) {
            HeightPolygon plan = cell.plan;
            for (const auto& h : piece.halves) {
              const RoadZoneRoad& road = zoning->roads[h.road];
              plan = clipHeightPolygon(plan, [&](const gp_Pnt& p) { return h.within ? h.atMm - road.station(p) : road.station(p) - h.atMm; });
              if (plan.empty()) break;
            }
            if (plan.empty()) continue;
            std::vector<HeightCell> parts{{std::move(plan), cell.limit}};
            for (const auto& use : piece.uses) {
              const RoadZoneRoad& road = zoning->roads[use.road];
              const auto band = roadZoneBand(*zoning, use);
              const gp_Pnt at(road.origin.X(), road.origin.Y(), roadZoneLimitZ(*zoning, use, road.origin));
              const HeightConstraint constraint{HeightLimitSource::Road,
                  gp_Pln(at, gp_Dir(-zoning->slope * road.inward.X(), -zoning->slope * road.inward.Y(), 1))};
              std::vector<HeightCell> next;
              for (auto& part : parts) {
                const auto station = [&](const gp_Pnt& p) { return road.station(p); };
                const auto before = clipHeightPolygon(part.plan, [&](const auto& p) { return band[0] - station(p); });
                const auto after = clipHeightPolygon(part.plan, [&](const auto& p) { return station(p) - band[1]; });
                if (!before.empty()) next.push_back({before, part.limit});
                if (!after.empty()) next.push_back({after, part.limit});
                auto inBand = clipHeightPolygon(part.plan, [&](const auto& p) { return station(p) - band[0]; });
                inBand = clipHeightPolygon(inBand, [&](const auto& p) { return band[1] - station(p); });
                applyHeightConstraint({std::move(inBand), part.limit}, constraint, next);
              }
              parts = std::move(next);
            }
            for (auto& part : parts) result.push_back(std::move(part));
          }
        cells = std::move(result);
      } else if (study.road) {
        const auto& rule = *study.road;
        const auto parameters = roadHeightParameters(rule.edgeHeightMm, rule.slope, rule.range);
        if (!parameters) return R::failure(parameters.error());
        const auto road = roadHeightReference(document);
        if (!road) return R::failure(road.error());
        const auto& [height, start, end, rise] = *parameters;
        const auto station = [&](const gp_Pnt& point) { return gp_Vec(road->origin, point).Dot(gp_Vec(road->inward)); };
        const HeightConstraint constraint{HeightLimitSource::Road,
            gp_Pln(gp_Pnt(road->origin.X(), road->origin.Y(), height),
                   gp_Dir(-rule.slope * road->inward.X(), -rule.slope * road->inward.Y(), 1))};
        std::vector<HeightCell> result;
        for (const auto& cell : cells) {
          const auto before = clipHeightPolygon(cell.plan, [&](const auto& p) { return start - station(p); });
          const auto after = clipHeightPolygon(cell.plan, [&](const auto& p) { return station(p) - end; });
          if (!before.empty()) result.push_back({before, cell.limit});
          if (!after.empty()) result.push_back({after, cell.limit});
          auto band = clipHeightPolygon(cell.plan, [&](const auto& p) { return station(p) - start; });
          band = clipHeightPolygon(band, [&](const auto& p) { return end - station(p); });
          applyHeightConstraint({std::move(band), cell.limit}, constraint, result);
        }
        cells = std::move(result);
      }

      const auto addPartition = [&](const HeightPatches& patches, HeightLimitSource source) -> Status {
        if (!patches) return Status::failure(patches.error());
        if (!overlayHeightPartition(cells, *patches, source))
          return Status::failure("制限面の分割が複雑で、合成面を作れません");
        return Status::success();
      };
      if (study.northRiseMm) {
        const auto added = addPartition(statutoryHeightPatches(document, study.boundaries, study.groundZMm,
                                                                    *study.northRiseMm), HeightLimitSource::North);
        if (!added) return R::failure(added.message());
      }
      if (study.district) {
        const auto added = addPartition(heightDistrictPatches(document, study.boundaries, study.groundZMm,
                                                                      study.singleNorthRoadConfirmed, districtRule), HeightLimitSource::District);
        if (!added) return R::failure(added.message());
      }
      return cells;
    };
    std::optional<RoadZoning> zoning;
    auto made = cellsOf(study, nullptr, zoning);
    if (!made) return R::failure(made.error());
    std::vector<HeightCell> cells = std::move(made.value());
    if (const auto other = otherZoneStudy(document, study); other && other->open.empty()) {
      std::optional<RoadZoning> second;
      auto there = cellsOf(other->study, other->rule ? &*other->rule : nullptr, second);
      if (!there) return R::failure(there.error());
      std::vector<HeightCell> both;
      for (const auto& [from, way] : {std::pair<const std::vector<HeightCell>*, double>{&cells, -1.0}, {&there.value(), 1.0}})
        for (const HeightCell& cell : *from) {
          HeightCell part = cell;
          part.plan = clipHeightPolygon(cell.plan, [&](const gp_Pnt& p) { return way * other->border.side(p); });
          if (!part.plan.empty()) both.push_back(std::move(part));
        }
      cells = std::move(both);
    }

    HeightLimitPreview preview;
    BRep_Builder builder;
    std::array<TopoDS_Compound, static_cast<std::size_t>(HeightLimitSource::Count)> surfaces;
    for (auto& surface : surfaces) builder.MakeCompound(surface);
    TopoDS_Compound unconfirmed;
    builder.MakeCompound(unconfirmed);
    for (auto& cell : cells) {
      const double area = std::abs(heightPlanArea(cell.plan));
      if (cell.unconfirmed) {
        preview.unconfirmedAreaMm2 += area;
        // Lift the fill above the site face to avoid coincident depth samples.
        for (auto& p : cell.plan) p.SetZ(p.Z() + 2);
      } else if (cell.limit) {
        for (auto& p : cell.plan) p.SetZ(cell.limit->at(p));
      } else {
        preview.noLimitAreaMm2 += area;
        continue;
      }
      const auto face = planarHeightFace(cell.plan);
      if (face.IsNull()) return R::failure("合成した制限面を作れません");
      if (cell.unconfirmed) builder.Add(unconfirmed, face);
      else builder.Add(surfaces[static_cast<std::size_t>(cell.limit->source)], face);
    }
    for (std::size_t i = 0; i < surfaces.size(); ++i)
      if (surfaces[i].NbChildren()) preview.surfaces[i] = surfaces[i];
    if (unconfirmed.NbChildren()) preview.unconfirmed = unconfirmed;
    if (zoning)  // docs/lanes/height2.md: the zones, a little over the site
      for (const auto& area : zoning->areas) {
        TopoDS_Compound faces;
        builder.MakeCompound(faces);
        for (auto plan : area.plans) {
          for (auto& p : plan) p.SetZ(p.Z() + 5);
          const auto face = planarHeightFace(plan);
          if (!face.IsNull()) builder.Add(faces, face);
        }
        if (faces.NbChildren()) {
          preview.roadZones.push_back(faces);
          preview.roadZoneNames.push_back(area.name + "　" + area.uses);
        }
      }
    return preview;
  } catch (const Standard_Failure&) {
    return R::failure("斜線と高度地区の合成面を作れません");
  }
}

Result<CombinedHeightComparison> compareCombinedHeight(
    const Document& document, const HeightLimitStudy& study, const std::vector<ObjectId>& ids) {
  using R = Result<CombinedHeightComparison>;
  if (ids.empty()) return R::failure("モデルで照合する部材を選択します");
  auto preview = heightLimitPreview(document, study);
  if (!preview) return R::failure(preview.error());
  const auto& site = *document.settings().siteBoundary;
  const auto geometry = document.siteBoundaryGeometry(site.outline);
  if (!geometry) return R::failure(geometry.error());
  const auto footprint = heightSiteFootprint(*geometry);
  if (!footprint) return R::failure(footprint.error());
  try {
    std::vector<HeightPatch> patches;
    const double planZ = geometry->vertices.front().Z();
    const auto collect = [&](const TopoDS_Shape& shape, std::optional<HeightLimitSource> source) {
      for (TopExp_Explorer entry(shape, TopAbs_FACE); entry.More(); entry.Next()) {
        const auto face = TopoDS::Face(entry.Current());
        HeightPolygon plan;
        for (BRepTools_WireExplorer edge(BRepTools::OuterWire(face), face); edge.More(); edge.Next()) {
          auto point = BRep_Tool::Pnt(edge.CurrentVertex());
          point.SetZ(planZ);
          plan.push_back(point);
        }
        const auto area = planarHeightFace(plan);
        if (area.IsNull()) return false;
        patches.push_back({area, source ? face : TopoDS_Face(), {}, 0, false, true, source});
      }
      return true;
    };
    for (std::size_t i = 0; i < preview->surfaces.size(); ++i)
      if (!collect(preview->surfaces[i], static_cast<HeightLimitSource>(i)))
        return R::failure("合成面の照合範囲を作れません");
    if (!collect(preview->unconfirmed, std::nullopt)) return R::failure("未確認の範囲を作れません");

    const auto measurements = measureHeightParts(document, ids, patches, *footprint);
    if (!measurements) return R::failure(measurements.error());
    CombinedHeightComparison result{*preview, {}, study.neighbor.has_value()};
    if (const auto other = otherZoneStudy(document, study)) {  // lane twozones1
      result.zones = other->open.empty() ? other->text : "要確認：敷地が 2 つの用途地域にまたがり、建物の部分ごとに限度が変わります（法第56条第5項）。全部を「用途地域」の限度で比べました。" + other->open;
      for (const auto& d : other->doubts) result.zones += "\n要確認：" + d;
    }
    for (const auto& row : *measurements)
      result.rows.push_back({row.id, row.name, heightMeasurementState(row), row.excess,
                             row.patch ? patches[*row.patch].source : std::nullopt, row.unknown});
    return result;
  } catch (const Standard_Failure&) {
    return R::failure("合成面と部材を照合できません");
  }
}

namespace {

const char* heightLimitSourceName(HeightLimitSource source) {
  static const std::array<const char*, 4> names{"道路斜線", "隣地斜線", "北側斜線", "高度地区"};
  return names[static_cast<std::size_t>(source)];
}

std::vector<std::string> combinedHeightBasis(const Document& document, const HeightLimitStudy& study, bool compact = false) {
  const auto value = [compact](double n) {
    auto text = number(n, 6);
    if (compact && text.find('.') != std::string::npos) {
      text.erase(text.find_last_not_of('0') + 1);
      if (text.back() == '.') text.pop_back();
    }
    return text;
  };
  std::vector<std::string> basis;
  if (study.neighbor || study.northRiseMm || study.district) basis.push_back("地盤Z " + value(study.groundZMm) + " mm");
  const auto append = [&](std::string entry) { basis.push_back(std::move(entry)); };
  if (study.road) {
    const auto& road = *study.road;
    append("道路斜線　境界Z " + value(road.edgeHeightMm) + " mm、勾配 " + value(road.slope) +
           "、幅員 " + value(road.range.roadWidthMm) + " mm、適用距離 " + value(road.range.applicationDistanceMm) +
           " mm、後退 " + value(road.range.buildingSetbackMm) + " mm");
  }
  if (study.neighbor)
    append("隣地斜線　立上り " + value(study.neighbor->riseMm) + " mm、勾配 " + value(study.neighbor->slope));
  if (study.northRiseMm) append("北側斜線　立上り " + value(*study.northRiseMm) + " mm");
  if (study.district) {
    const auto districtCode = siteHeightConditions(document).district;
    const auto& districts = heightDistrictChoices();
    const auto label = std::find_if(districts.begin(), districts.end(),
                                  [&](const auto& entry) { return entry.first == districtCode; });
    append("高度地区　" + (compact && label != districts.end() ? label->second : districtCode));
  }
  const auto& settings = document.settings();
  const auto district = study.district ? siteHeightDistrictRule(document) : std::nullopt;
  if (study.northRiseMm || (district && district->northRiseMm)) {
    if (settings.siteNorth) append("真北 +Y 時計回り " + value(settings.siteNorth->angle) + " 度");
    if (settings.siteBoundary && settings.siteBoundary->road)
      append("北側の算定に用いる登録幅員 " + value(settings.siteBoundary->road->widthMm) + " mm");
  }
  if (district && district->northRiseMm && !district->roadOppositeSide)
    append(study.singleNorthRoadConfirmed ? "高度地区　北側の単独平行道路を確認済み" : "高度地区　北側の単独平行道路の確認なし");
  if (const auto other = otherZoneStudy(document, study))  // lane twozones1
    append(other->open.empty() ? other->text : "要確認：2 つの用途地域にまたがる（" + other->open + "）");
  for (const auto& edge : study.boundaries) {
    const auto xy = [&](const auto& p) { return "(" + value(p.X()) + " " + value(p.Y()) + ")"; };
    append("確認済みの隣地辺 XY " + xy(edge[0]) + "–" + xy(edge[1]) + " mm");
  }

  return basis;
}

}  // namespace

std::string combinedHeightCsv(const Document& document, const HeightLimitStudy& study,
                              const CombinedHeightComparison& comparison) {
  std::string basis;
  for (const auto& entry : combinedHeightBasis(document, study))
    basis += (basis.empty() ? "" : " ／ ") + entry;
  Csv csv;
  csv.line({"部材", "部材ID", "照合結果", "最大鉛直差（mm）", "差を決めた制限", "確認範囲",
            "照合面", "法規適合", "採用条件"});
  for (const auto& row : comparison.rows) {
    auto name = row.name;
    // Spreadsheet applications may evaluate a text field beginning with a formula prefix.
    const auto first = name.find_first_not_of(" \t\r\n");
    if (first != std::string::npos && std::string_view("=+-@").find(name[first]) != std::string_view::npos)
      name.insert(0, "'");
    csv.line({name, row.id, row.state, row.excessMm ? number(*row.excessMm, 6) : "",
              row.controllingSource ? heightLimitSourceName(*row.controllingSource) : "",
              row.needsReview ? "未確認の範囲あり" : "選んだ条件",
              comparison.approximate ? "隣地斜線を含む近似面" : "合成面", "未評価", basis});
  }
  return csv.out.str();
}

namespace {

// Intersect a polygon boundary with the vertical section plane and project into section U, Z.
std::vector<gp_Pnt2d> heightCutPoints(const std::vector<gp_Pnt>& ring, const gp_Trsf& toSection) {
  std::vector<gp_Pnt2d> points;
  const auto add = [&](const gp_Pnt& p) {
    const gp_Pnt2d point(p.X(), p.Y());
    if (std::none_of(points.begin(), points.end(), [&](const auto& other) {
          return other.Distance(point) <= tolerance::kLinear;
        })) points.push_back(point);
  };
  for (std::size_t i = 0; i < ring.size(); ++i) {
    const gp_Pnt a = ring[i].Transformed(toSection);
    const gp_Pnt b = ring[(i + 1) % ring.size()].Transformed(toSection);
    if (std::abs(a.Z()) <= tolerance::kLinear) add(a);
    if ((a.Z() < -tolerance::kLinear && b.Z() > tolerance::kLinear) ||
        (b.Z() < -tolerance::kLinear && a.Z() > tolerance::kLinear))
      add(a.Translated(gp_Vec(a, b) * (a.Z() / (a.Z() - b.Z()))));
  }
  std::sort(points.begin(), points.end(), [](const auto& a, const auto& b) { return a.X() < b.X(); });
  return points;
}

struct HeightCutSpan {
  gp_Pnt2d a, b;
  std::optional<HeightLimitSource> source;
  double at(double u) const { return a.Y() + (b.Y() - a.Y()) * (u - a.X()) / (b.X() - a.X()); }
};

// docs/319: the lowest of a height study's surfaces along a vertical section (section U, Z), span by span
// (from the H-H evidence section, shared with the drawing set's sections). Unconfirmed parts at datum - 900.
std::vector<HeightCutSpan> heightEnvelope(const HeightLimitPreview& preview, const gp_Trsf& toSection, double datum) {
  std::vector<HeightCutSpan> spans;
  const auto intersect = [&](const TopoDS_Shape& shape, std::optional<HeightLimitSource> source) {
    for (TopExp_Explorer faces(shape, TopAbs_FACE); faces.More(); faces.Next()) {
      const auto face = TopoDS::Face(faces.Current());
      std::vector<gp_Pnt> ring;
      for (BRepTools_WireExplorer edge(BRepTools::OuterWire(face), face); edge.More(); edge.Next())
        ring.push_back(BRep_Tool::Pnt(edge.CurrentVertex()));
      const auto cut = heightCutPoints(ring, toSection);
      if (cut.size() > 1 && cut.back().X() - cut.front().X() > tolerance::kLinear)
        spans.push_back({cut.front(), cut.back(), source});
    }
  };
  for (std::size_t i = 0; i < preview.surfaces.size(); ++i)
    intersect(preview.surfaces[i], static_cast<HeightLimitSource>(i));
  intersect(preview.unconfirmed, std::nullopt);

  std::vector<double> breaks;
  for (const auto& span : spans) {
    breaks.push_back(span.a.X());
    breaks.push_back(span.b.X());
  }
  for (std::size_t i = 0; i < spans.size(); ++i) {
    const auto& a = spans[i];
    if (!a.source) continue;
    for (std::size_t j = i + 1; j < spans.size(); ++j) {
      const auto& b = spans[j];
      if (!b.source) continue;
      const double left = std::max(a.a.X(), b.a.X()), right = std::min(a.b.X(), b.b.X());
      if (right - left <= tolerance::kLinear) continue;
      const double d0 = a.at(left) - b.at(left), d1 = a.at(right) - b.at(right);
      if ((d0 < -tolerance::kLinear && d1 > tolerance::kLinear) ||
          (d1 < -tolerance::kLinear && d0 > tolerance::kLinear))
        breaks.push_back(left + (right - left) * d0 / (d0 - d1));
    }
  }
  std::sort(breaks.begin(), breaks.end());
  std::vector<HeightCutSpan> outline;
  for (std::size_t i = 1; i < breaks.size(); ++i) {
    const double left = breaks[i - 1], right = breaks[i];
    if (right - left <= tolerance::kLinear) continue;
    const double mid = (left + right) / 2;
    const HeightCutSpan* lowest = nullptr;
    for (const auto& span : spans) {
      if (mid < span.a.X() || mid > span.b.X()) continue;
      if (!span.source) { lowest = &span; break; }
      if (!lowest || span.at(mid) < lowest->at(mid)) lowest = &span;
    }
    if (!lowest) continue;
    const auto z = [&](double u) { return lowest->source ? lowest->at(u) : datum - 900; };
    outline.push_back({gp_Pnt2d(left, z(left)), gp_Pnt2d(right, z(right)), lowest->source});
  }
  return outline;
}

}  // namespace

Result<HeightLimitEvidence> heightLimitEvidence(
    const Document& document, const HeightLimitStudy& study, const CombinedHeightComparison& comparison,
    const ObjectId& selected, bool useActiveSection, std::optional<double> roadSurfaceZ) {
  using R = Result<HeightLimitEvidence>;
  const auto& site = document.settings().siteBoundary;
  const auto* target = document.find(selected);
  if (!site || !target) return R::failure("敷地と断面を通す部材を指定します");
  if (roadSurfaceZ && !std::isfinite(*roadSurfaceZ)) return R::failure("路面高さを確認します");
  const auto info = document.siteBoundaryGeometry(site->outline);
  if (!info) return R::failure(info.error());
  const auto footprint = heightSiteFootprint(*info);
  if (!footprint) return R::failure(footprint.error());
  const auto bounds = document.worldBounds(*target);
  if (bounds.IsVoid() || bounds.IsOpen()) return R::failure("断面を通す部材の位置を測れません");
  const auto centre = bounds.CornerMin().XYZ().Added(bounds.CornerMax().XYZ()).Divided(2);
  gp_Pnt origin(centre.X(), centre.Y(), 0);
  const auto road = roadHeightReference(document);
  gp_Dir toward(1, 0, 0);
  if (road) toward = road->inward.Crossed(gp::DZ());
  if (useActiveSection) {
    const auto& sections = document.settings().sections;
    const auto active = std::find_if(sections.rbegin(), sections.rend(), [](const auto& section) {
      return section.active && std::hypot(section.normal[0], section.normal[1]) > 1e-8 &&
             std::abs(section.normal[2]) <= 1e-8;
    });
    if (active == sections.rend()) return R::failure("有効な鉛直断面がありません");
    origin = gp_Pnt(active->origin[0], active->origin[1], 0);
    toward = gp_Dir(active->normal[0], active->normal[1], 0);
  }
  auto spec = draw::sectionView(origin, toward);
  spec.grid = false;
  spec.title = "H-H 高さ制限断面図";
  gp_Trsf toSection;
  toSection.SetTransformation(spec.frame);
  const auto fromSection = toSection.Inverted();
  const auto world = [&](double u, double z) { return gp_Pnt(u, z, 0).Transformed(fromSection); };
  const auto siteCuts = heightCutPoints(info->vertices, toSection);
  std::vector<std::pair<double, double>> siteSpans;
  for (std::size_t i = 1; i < siteCuts.size(); ++i) {
    const double a = siteCuts[i - 1].X(), b = siteCuts[i].X();
    if (b - a <= tolerance::kLinear) continue;
    auto point = world((a + b) / 2, 0);
    point.SetZ(info->vertices.front().Z());
    const auto state = BRepClass_FaceClassifier(*footprint, point, tolerance::kLinear).State();
    if (state == TopAbs_IN || state == TopAbs_ON) siteSpans.emplace_back(a, b);
  }
  if (siteSpans.empty()) return R::failure("敷地を横切る断面を選びます");

  try {
    auto made = draw::makeView(document, spec);
    if (!made) return R::failure(made.error());
    HeightLimitEvidence evidence{std::move(made.value()), {}};
    auto& section = evidence.section;
    const auto line = [&](draw::Pen pen, double u0, double z0, double u1, double z1) {
      draw::Item item;
      item.pen = pen;
      item.points = {gp_Pnt2d(u0, z0), gp_Pnt2d(u1, z1)};
      section.items.push_back(std::move(item));
      section.minU = std::min({section.minU, u0, u1});
      section.maxU = std::max({section.maxU, u0, u1});
      section.minV = std::min({section.minV, z0, z1});
      section.maxV = std::max({section.maxV, z0, z1});
    };
    const auto label = [&](double u, double z, std::string text, int align = 1) {
      draw::Item item;
      item.kind = draw::Item::Kind::Text;
      item.pen = draw::Pen::Text;
      item.points = {gp_Pnt2d(u, z)};
      item.text = std::move(text);
      item.height = 2.6;
      item.hAlign = align;
      section.items.push_back(std::move(item));
      section.minV = std::min(section.minV, z);
      section.maxV = std::max(section.maxV, z);
    };

    std::optional<double> ground;
    if (study.neighbor || study.northRiseMm || study.district) ground = study.groundZMm;
    else for (const auto& level : document.settings().levels)
      if (isGroundLevelName(level.name) && level.name.find("平均") == std::string::npos) ground = level.elevation;  // docs/369
    const double datum = ground.value_or(info->vertices.front().Z());
    section.levels.erase(std::remove_if(section.levels.begin(), section.levels.end(),
        [&](const auto& mark) { return isGroundLevelName(mark.name) || std::abs(mark.elevation - datum) < 20; }), section.levels.end());
    const auto zText = [](double z) { return number(z / 1000, 3); };
    std::optional<double> roadU, roadFar;
    double roadWidth = 0;
    if (road) {
      const auto edge = document.siteRoadEdge(*info);
      const auto crossing = heightCutPoints({(*edge)[0], (*edge)[1]}, toSection);
      const double across = gp_Vec(road->inward).Dot(gp_Vec(spec.frame.XDirection()));
      if (crossing.size() == 1 && std::abs(across) >= 0.01) {
        roadU = crossing.front().X();
        roadWidth = study.road ? study.road->range.roadWidthMm : site->road->widthMm;
        if (roadWidth > 0) roadFar = *roadU - roadWidth / across;
      }
    }
    const std::size_t buildingItems = section.items.size();
    for (const auto& [a, b] : siteSpans) {
      line(ground ? draw::Pen::Visible : draw::Pen::Level, a, datum, b, datum);
      if (ground) {
        const double spacing = std::max(480.0, (b - a) / 85);
        for (double u = a; u + 250 <= b; u += spacing)
          line(draw::Pen::Visible, u, datum, u + 250, datum - 250);
      }
      for (const double u : {a, b}) {
        if (roadU && std::abs(u - *roadU) <= tolerance::kLinear) continue;
        line(draw::Pen::Hidden, u, datum - 450, u, datum + 1800);
        label(u, datum + 1950, "敷地境界線");
      }
    }
    // The ground symbol belongs underneath the building cut.
    std::rotate(section.items.begin(), section.items.begin() + buildingItems, section.items.end());
    label(siteSpans.back().second - 300, datum - 1000,
          (ground ? "算定用地盤面 Z " : "敷地輪郭 Z ") + zText(datum) + " m", 2);

    if (roadU) {
      const double roadZ = roadSurfaceZ.value_or(datum);
      const double dimensionZ = std::min(roadZ, datum) - 1650;
      const double boundaryLabelZ = std::max(roadZ, datum) + 2000;
      line(draw::Pen::Hidden, *roadU, dimensionZ, *roadU, boundaryLabelZ - 150);
      label(*roadU, boundaryLabelZ, "道路境界線");
      if (roadFar) {
        line(draw::Pen::Hidden, *roadFar, dimensionZ, *roadFar, boundaryLabelZ - 150);
        label(*roadFar, boundaryLabelZ, "道路境界線");
        if (roadSurfaceZ) line(draw::Pen::Visible, *roadFar, roadZ, *roadU, roadZ);
        const double middle = (*roadFar + *roadU) / 2;
        label(middle, roadZ + 470, roadSurfaceZ ? "前面道路" : "前面道路（路面高未入力）");
        const double dimension = std::abs(*roadFar - *roadU);
        const auto text = std::abs(dimension - roadWidth) <= 0.5 ? "幅員 " + zText(roadWidth) + " m" :
            "断面 " + zText(dimension) + " m（幅員 " + zText(roadWidth) + " m）";
        const gp_Pnt2d left(std::min(*roadU, *roadFar), roadZ), right(std::max(*roadU, *roadFar), roadZ);
        section.dimensions.push_back({left, right, gp_Vec2d(0, dimensionZ - roadZ), text});
        section.minV = std::min(section.minV, dimensionZ);
        if (roadSurfaceZ) label(middle, roadZ - 770, "路面 Z " + zText(roadZ) + " m");
      } else {
        label(*roadU, dimensionZ, "前面道路（幅員未入力）");
      }
    }

    const auto outline = heightEnvelope(comparison.preview, toSection, datum);
    for (const auto& span : outline)
      line(span.source ? draw::Pen::HeightLimit : draw::Pen::HeightReview,
           span.a.X(), span.a.Y(), span.b.X(), span.b.Y());

    std::vector<PartShape> parts;
    for (const auto& row : comparison.rows)
      if (const auto* object = document.find(row.id)) {
        const auto shape = document.worldShape(*object);
        const auto box = geom::exactBounds(shape);
        if (!shape.IsNull() && !box.IsVoid() && !box.IsOpen()) parts.push_back({object, shape, box});
      }
    double rayLow = datum - 1;
    for (const auto& part : parts) rayLow = std::min(rayLow, part.box.CornerMin().Z() - 1);
    draw::Table stations;
    stations.title = "H-H 高さ制限計算表";
    stations.headers = {"断面距離 (m)", "制限・状態", "制限Z (m)", "部材Z (m)", "鉛直差 (mm)"};
    const double distanceOrigin = roadU.value_or(siteSpans.front().first);
    const double anchorU = gp_Pnt(centre).Transformed(toSection).X();
    const double spacing = std::max(600.0, (section.maxU - section.minU) / 30);
    const auto topAt = [&](double u) {
      const auto point = world(u, 0);
      return highestOver(parts, point.X(), point.Y(), rayLow);
    };
    double previous = -std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < outline.size() && stations.rows.size() < 16;) {
      std::size_t end = i + 1;
      while (end < outline.size() && outline[end].source == outline[i].source &&
             outline[end - 1].b.Distance(outline[end].a) <= tolerance::kLinear) ++end;
      const double l = outline[i].a.X(), r = outline[end - 1].b.X();
      double u = l < anchorU && anchorU < r ? anchorU : (l + r) / 2;
      auto top = topAt(u);
      if (!top) {
        for (const auto& part : parts) {
          const auto mid = part.box.CornerMin().XYZ().Added(part.box.CornerMax().XYZ()).Divided(2);
          const double candidate = gp_Pnt(mid).Transformed(toSection).X();
          if (candidate <= l || candidate >= r || candidate - previous < spacing) continue;
          const auto hit = topAt(candidate);
          if (!hit) continue;
          u = candidate;
          top = hit;
          break;
        }
      }
      const auto sample = std::find_if(outline.begin() + i, outline.begin() + end,
                                       [&](const auto& run) { return u >= run.a.X() && u <= run.b.X(); });
      i = end;
      if (sample == outline.end() || u - previous < spacing) continue;
      previous = u;
      const double limitZ = sample->at(u);
      stations.rows.push_back({zText(u - distanceOrigin),
          sample->source ? heightLimitSourceName(*sample->source) : "要確認",
          sample->source ? zText(limitZ) : "—", top ? zText(top->first) : "—",
          sample->source && top ? number(top->first - limitZ, 1) : "—"});
    }
    if (stations.rows.empty()) stations.rows.push_back({"—", "断面内に試算面なし", "—", "—", "—"});
    stations.notes = {roadU ? "断面距離の原点は道路側の敷地境界。右向きを正とする。"
                            : "断面距離の原点は左側の敷地境界。右向きを正とする。",
                      "部材Zは測点直上で照合対象部材の形状に当たる最高点。正の差は超過。法規適合は未評価。"};
    if (comparison.approximate) stations.notes.push_back("隣地斜線を含む近似面で算定。");
    section.calculationNotes = {"青実線：合成制限線　橙破線：未確認範囲。高さと差はH-H 高さ制限計算表。",
                                "地盤は算定に採用した高さ。法規適合は未評価。"};
    evidence.tables.push_back(std::move(stations));

    constexpr std::size_t rowsPerSheet = 22;
    std::vector<ObjectId> comparedIds;
    for (const auto& row : comparison.rows) comparedIds.push_back(row.id);
    const std::string hidden = hiddenHeightNote(document, comparedIds);  // docs/lanes/codereview18.md
    for (std::size_t start = 0; start < comparison.rows.size(); start += rowsPerSheet) {
      draw::Table partsTable;
      partsTable.title = "高さ制限 部材照合表";
      if (comparison.rows.size() > rowsPerSheet) partsTable.title += " " + std::to_string(1 + start / rowsPerSheet);
      partsTable.headers = {"部材", "結果", "最大鉛直差 (mm)", "差を決めた制限", "確認範囲"};
      for (std::size_t i = start; i < std::min(start + rowsPerSheet, comparison.rows.size()); ++i) {
        const auto& row = comparison.rows[i];
        partsTable.rows.push_back({row.name, row.state, row.excessMm ? number(*row.excessMm, 2) : "—",
            row.controllingSource ? heightLimitSourceName(*row.controllingSource) : "—",
            row.needsReview ? "確認済み範囲の値" : "選択した条件"});
      }
      partsTable.notes = {"部材表の値は部材全体の照合。H-H断面の測点の差は高さ制限計算表。法規適合は未評価。"};
      if (comparison.approximate) partsTable.notes.push_back("隣地斜線を含む近似面で算定。");
      if (!hidden.empty()) partsTable.notes.push_back(hidden);
      evidence.tables.push_back(std::move(partsTable));
    }
    auto basis = combinedHeightBasis(document, study, true);
    if (roadU)
      basis.push_back(roadSurfaceZ && roadFar ? "断面の路面Z　" + zText(*roadSurfaceZ) + " m（図示用）" :
                                              "断面の路面Z　未入力");
    for (std::size_t start = 0; start < basis.size(); start += rowsPerSheet) {
      draw::Table conditionTable;
      conditionTable.title = "高さ制限 採用条件";
      if (basis.size() > rowsPerSheet) conditionTable.title += " " + std::to_string(1 + start / rowsPerSheet);
      conditionTable.headers = {"項目", "採用値"};
      for (std::size_t i = start; i < std::min(start + rowsPerSheet, basis.size()); ++i) {
        const auto split = basis[i].find("　");
        const auto space = basis[i].find(' ');
        const auto cut = std::min(split, space);
        conditionTable.rows.push_back({basis[i].substr(0, cut),
            cut == std::string::npos ? "—" : basis[i].substr(cut + (cut == split ? 3 : 1))});
      }
      conditionTable.notes = {"入力条件に基づく試算。法規適合は未評価。"};
      evidence.tables.push_back(std::move(conditionTable));
    }
    const double requiredScale = std::max((section.maxU - section.minU) / 360, (section.maxV - section.minV) / 185);
    for (const double scale : {100.0, 200.0, 300.0, 500.0, 1000.0}) {
      evidence.scale = scale;
      if (scale >= requiredScale) break;
    }
    return evidence;
  } catch (const Standard_Failure&) {
    return R::failure("高さ制限の根拠図を作れません");
  }
}

std::vector<PermitCheck> permitElevationChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto& settings = document.settings();
  if (!settings.siteBoundary) {
    out.push_back({"高さ制限の条件", "敷地境界待ち", "敷地境界を登録すると、用途地域と高度地区を入力できます。", {}, true});
  } else {
    const auto conditions = siteHeightConditions(document);
    const auto label = [](const auto& choices, const std::string& code) {
      const auto it = std::find_if(choices.begin(), choices.end(), [&](const auto& choice) { return choice.first == code; });
      return it == choices.end() ? std::string("未入力") : it->second;
    };
    const std::string zone = label(heightZoneChoices(), conditions.zone);
    const std::string district = label(heightDistrictChoices(), conditions.district);
    const bool missing = zone == "未入力" || district == "未入力" || conditions.source.empty();
    out.push_back({"高さ制限の条件", missing ? "入力不足" : "入力済み",
                   "用途地域　" + zone + "\n高度地区　" + district + "\n確認資料　" +
                       (conditions.source.empty() ? "未入力" : conditions.source) + "\n高さの照合　下の「高さ制限との照合」", {}, missing});
    const Region* districtRegion = nullptr;
    if (const RegionHeightDistrict* rule = heightDistrictByCode(conditions.district, &districtRegion)) {
      // docs/389・docs/lanes/region-layers.md: the values, the slant and the source from the region data.
      std::string details = district + "\n最高高さ　" + (rule->heightCapMm > 0 ? number(rule->heightCapMm / 1000, 0) + " m" : "なし（斜線だけ）");
      if (!rule->slant.empty()) details += "\n北側斜線　" + slantText(rule->slant);
      const RegionSource& source = districtRegion->heightDistrictSource;
      details += "\n出典　" + (source.citation.empty() ? source.title : source.citation);
      if (districtRegion->heightDistrictNorthRoad == "opposite_side") details += "\n北側が道路の時は、道路の反対側の境界線から測ります";
      if (!districtRegion->heightDistrictNote.empty()) details += "\n" + districtRegion->heightDistrictNote;
      if (const std::string relief = heightDistrictReliefText(document); !relief.empty()) details += "\n" + relief;  // docs/lanes/region2.md
      out.push_back({districtRegion->name + "の" + districtRegion->heightDistrictLabel, "基準値", std::move(details), {}});
    }
    addMinimumHeightCheck(document, out);  // docs/lanes/region2.md
    // Lane houses3 (家 C-4): the 建蔽率 over its limit (a row only then).
    if (const std::string over = coverageExceeded(document); !over.empty()) out.push_back({"建蔽率（法第53条）", "限度を超える", over, {}, true});
    else if (auto open = coverageOpen(document)) out.push_back(std::move(*open));
    if (auto low = lowRiseHeightCheck(document)) out.push_back(std::move(*low));  // lane ruleedge1: 法55条, a row only when over or open
    // Lane persona4 (ペルソナ再点検 G-08 の残り): 法第52条第2項, the 容積率 by the 前面道路's width, against the plan's.
    {
      const std::string item = "容積率（前面道路の幅員：法第52条第2項）";
      const RoadFloorAreaRatio road = roadFloorAreaRatio(document);
      if (!road.known) {
        out.push_back({item, road.straddleOpen ? "要確認" : "未入力",
                       road.note + (road.straddleOpen ? "。入れるまで、範囲内とも超えるとも言いません。" : "。前面道路の幅員と用途地域から、容積率の限度を出します。"), {}, true});
      } else if (!road.applies) {
        out.push_back({item, road.lengthOpen ? "要確認" : "対象外", road.note, {}, road.lengthOpen});  // lane lawsafe1: the length not given
        // Lane codereview4: 法第52条第1項 (the city plan's) is asked for whatever the road's width: no row compared it.
        const double designated = designatedFarPercent(document);  // lane wronganswer1: of two zones by their areas
        const char* const named = "容積率（指定容積率：法第52条第1項）";
        const AreaTable areas = areaTable(document);
        const auto geometry = document.siteBoundaryGeometry(settings.siteBoundary->outline);
        const OtherSiteBuildings others = otherSiteBuildings(document);
        if (!(designated > 0)) {
          out.push_back({named, "未入力", "都市計画で定めた容積率（指定容積率）を計画概要に入れると、計画の容積率と比べます。", {}, true});
        } else if (!areas.ratioKnown || !others.known || !geometry || !(geometry->areaMm2 > 0)) {
          out.push_back({named, "要確認", "指定容積率 " + ratioLimitText(designated) + " %。計画の容積率は出せません（敷地の境界・面積の表・同一敷地の他の建築物）。", {}, true});
        } else {
          const double plan = permitRatioPercent(document, permitRatioFloorArea(document, areas) * 1e6 + others.floorMm2, geometry->areaMm2);
          const bool within = plan <= designated + 1e-9;
          // Lane lawsafe1: not 参考値内 while the narrower road's length, or a 2項道路's width (the site's area), is not given.
          const bool open = road.lengthOpen || setbackNotTaken(*settings.siteBoundary);
          out.push_back({named, !within ? "規定外" : open ? "要確認" : "参考値内",
                         "計画の容積率 " + permitRatioText(plan) + "（容積率の算定の延べ面積 ÷ 敷地面積。緩和は見ていない）" + (within ? " ≦ " : " ＞ ") + ratioLimitText(designated) + " %" +
                             (within && open ? "\n前面道路の接道長か、2項道路の幅員が未入力なので、範囲内とは言えません。" : "") + (within ? oneZoneWords(document) : std::string()), {}, !within || open});
        }
      } else {
        const double designated = designatedFarPercent(document);  // as the outline reads it (Zoning.cpp)
        const StraddledZones zones = straddledZones(document);     // lane wronganswer1
        const double limit = designated > 0 ? std::min(designated, road.percent) : road.percent;
        const std::string limitText = ratioLimitText(limit);  // lane lawaudit1: not rounded to a whole %
        const AreaTable areas = areaTable(document);
        const auto geometry = document.siteBoundaryGeometry(settings.siteBoundary->outline);
        std::string details = road.note;
        details += zones.two ? std::string()
                   : designated > 0 ? "\n指定容積率 " + number(designated, 0) + " %。小さい方の " + limitText + " % と比べます。"
                                  : "\n指定容積率は未入力（計画概要）：前面道路の幅員による " + limitText + " % と比べます。";
        std::string state = "要確認";
        const OtherSiteBuildings others = otherSiteBuildings(document);  // lane formcheck1
        if (areas.ratioKnown && others.known && geometry && geometry->areaMm2 > 0) {
          const double plan = permitRatioPercent(document, permitRatioFloorArea(document, areas) * 1e6 + others.floorMm2, geometry->areaMm2);  // lane persona5
          state = plan <= limit + 1e-9 ? "参考値内" : "規定外";
          // Lane codereview3: over the smaller limit only, and another reading of the 前面道路 gives a larger one: not decided here.
          const double other = std::min(designated > 0 ? designated : 1e300, road.otherPercent.value_or(1e300));
          if (state == "規定外" && !road.otherReading.empty() && plan <= other + 1e-9) state = "要確認";
          // Lane codereview3: within the road's limit alone, the city plan's one not given (法第52条第1項: the smaller of the two).
          const bool within = state == "参考値内";
          if (within && !(designated > 0)) state = "未入力";
          details += "\n計画の容積率 " + permitRatioText(plan) + "（容積率の算定の延べ面積 ÷ 敷地面積。緩和は見ていない）" +
                     (within ? " ≦ " : " ＞ ") + limitText + " %" +
                     (within && !(designated > 0) ? "\n都市計画で定めた容積率（指定容積率）が未入力なので、範囲内とは言えません。計画概要に入れます。" : "") +
                     (within ? oneZoneWords(document) : std::string());
        } else {
          details += others.known ? "\n計画の容積率は出せません（敷地の境界・面積の表）。"
                                  : "\n計画の容積率は出せません（同一敷地の他の建築物の面積が未入力：計画概要の項目の「建築物」）。";
        }
        if (state == "参考値内" && road.lengthOpen) state = "要確認";  // lane lawsafe1: a narrower road may be the one
        out.push_back({item, state, details, {}, state != "参考値内"});
      }
    }
  }
  // docs/369: a frame's own ground level too ("木造架構 1 GL"), as everywhere else (isGroundLevelName).
  const FloorLevel* gl = nullptr;
  for (const FloorLevel& l : settings.levels)
    if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) gl = &l;
  if (gl)
    out.push_back({"地盤（GL）", "入力済み", "レベル GL　" + number(gl->elevation, 0) + " mm（立面・断面の地盤の線と、高さの基準）", {}});
  else
    out.push_back({"地盤（GL）", "未入力", "レベルに「GL」がありません。立面・断面に地盤の線を出し、高さを測る基準にするため、GL を足します。", {}, true});
  // A4-1: the ground level per part (令 2 条 2 項). Heights by 令 2 条 1 項 6・7 号 from each part's level are not
  // measured: how they are to be used is not settled here, so 未評価 (no value guessed).
  if (const GroundLevelStudy ground = groundLevelStudy(document); ground.zoned()) {
    std::string details;
    for (const auto& z : ground.zones)
      details += "区分 " + z.name + "　" +
                 (z.state == "算出" ? "地盤面 " + std::string(z.levelMm() >= 0 ? "+" : "") + number(z.levelMm() / 1000, 3) + " m" : z.state) + "\n";
    details += "建築物の高さ・軒の高さ（令 2 条 1 項 6 号・7 号）を区分ごとの地盤面から測る照合はしていません（使い方が未定）。"
               "このあとの高さの値と高さ制限の照合は、GL と高さの検討に入れた地盤の高さのままです。";
    out.push_back({"区分ごとの地盤面", "未評価", std::move(details), {}, true});
  }
  // The highest point of the building (walls, roofs, floors and what stands on them).
  double top = -1e300;
  ObjectId highest;
  for (const Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if (kind != "wall" && kind != "roof" && kind != "slab" && kind != "balcony" && kind != "canopy" && kind != "stair" &&
        kind != "column" && kind != "beam")
      continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid()) continue;
    if (box.CornerMax().Z() > top) {
      top = box.CornerMax().Z();
      highest = o.id;
    }
  }
  if (!highest.empty()) {
    const double base = gl ? gl->elevation : 0.0;
    out.push_back({"いちばん高い所（参考）", "参考",
                   std::string(gl ? "GL" : "z = 0 ") + "から " + number(top - base, 0) + " mm（" + document.find(highest)->name +
                       "）。法の建築物の高さ・軒の高さの測り方（令 2 条 1 項 6・7 号）による値ではありません。",
                   {highest}});
  }
  // Lane houses3 (家 A-10): the ones the set draws (planned below: the planes marked for the drawings, else the active ones).
  const auto upright = [](const SectionPlane& s) {
    const double flat = std::hypot(s.normal[0], s.normal[1]);
    return flat >= 0.5 * std::hypot(flat, s.normal[2]);
  };
  const bool markedSections = std::any_of(settings.sections.begin(), settings.sections.end(),
                                          [&](const SectionPlane& s) { return s.drawing && upright(s); });
  const int sections = static_cast<int>(std::count_if(settings.sections.begin(), settings.sections.end(), [&](const SectionPlane& s) {
    return (markedSections ? s.drawing : s.active) && upright(s);
  }));
  out.push_back({"断面の切る位置", "入力済み",
                 sections > 0 ? "断面ツールで決めた縦の断面 " + std::to_string(sections) + " か所。図面一式で断面図になり、平面図に切る位置の線が出ます。"
                              : std::string("断面ツールで決めた所はありません。図面一式では建物の真ん中を通る 2 つの断面（A-A 東西・B-B 南北）を出します。必要な位置は断面ツールで決めます。"),
                 {}});
  if (settings.siteNorth)
    out.push_back({"立面の向き", "入力済み", "真北は図面の上から " + units::formatBearing(settings.siteNorth->angle) +
                                               "。立面図の名前（南・東・北・西）はモデルの軸に沿った向きです。真北に対して斜めの面の呼び方は確かめます。",
                   {}});
  else
    out.push_back({"立面の向き", "要確認", "真北が未入力です。立面図の名前（南・東・北・西）はモデルの軸に沿った向きで出ます。", {}, true});
  const auto compartments = fireCompartmentReview(document);
  if (!compartments.empty()) {
    std::string details;
    std::vector<ObjectId> targets;
    for (const auto& row : compartments) {
      if (!details.empty()) details += "\n";
      details += row.boundary.mark + "　" + row.hostName + "　" + row.openingMark + "　" + row.status + "　";
      details += fireCompartmentRequirementName(row.boundary.requirement) + "　" + row.boundary.source + "　" + row.equipment.reference;
      targets.push_back(row.host);
    }
    out.push_back({"防火区画・開口部", "照合資料あり", std::move(details), std::move(targets), true});
  }
  const auto fire = fireSpreadStudy(document, false);
  if (fire.configured) {
    std::string details = fire.changed ? fire.issue : "基準線 " + std::to_string(fire.bases.size()) + " 本　" + fire.conditions.source;
    std::vector<ObjectId> targets;
    for (const auto& opening : fire.openings) {
      details += "\n" + opening.row.mark + "　" + opening.row.level + "　" + fireSpreadStatus(opening.status);
      if (opening.distance) details += "　" + number(*opening.distance / 1000, 3) + " m";
      targets.push_back(opening.row.host);
    }
    // docs/lanes/smallfix4.md (A8-7): where the walls, eaves and openings are read together.
    const std::string sheet = fireSpreadSheetTable(document, fire).title;
    details += "\n図面一式の表「" + sheet + "」" +
               (sheet == "外壁開口部の延焼確認" ? "に開口部を並べます。" : "に、延焼のおそれのある部分の外壁・軒裏の仕様と開口部を一つに並べます。");
    out.push_back({"延焼ライン・外壁開口部", fire.changed ? "条件変更" : "照合資料あり", std::move(details), std::move(targets), true});
  }
  for (auto& c : fireEnvelopeChecks(document)) out.push_back(std::move(c));  // docs/lanes/fire.md (A8-7)
  // docs/347: the building's parts against the height study the person gave (set_height_study): which part goes
  // over which limit and by how much, read with the drawings' sections.
  const auto study = settings.siteBoundary ? savedHeightStudy(document) : std::nullopt;
  // docs/355: the road slant's edge_z is the slant's height at the site-side road boundary (the road's datum plus
  // width x slope), not the road's own level. At or under the site's ground it is very likely the road's level given
  // instead (the example set 0 for a level 6 m road: the slant then started 7.5 m too low, under the ground).
  if (study && study->road && study->road->range.roadWidthMm > 0 &&
      study->road->edgeHeightMm <= study->groundZMm + 1e-6) {
    const auto& r = *study->road;
    out.push_back({"道路斜線の高さの入力", "要確認",
                   "道路斜線の敷地側の道路境界での高さ（edge_z）が " + number(r.edgeHeightMm, 0) + " mm で、敷地の地盤（" +
                       number(study->groundZMm, 0) + " mm）以下です。edge_z は路面の高さではなく、道路斜線の高さ（路面の基準の高さ＋幅員 " +
                       number(r.range.roadWidthMm / 1000, 1) + " m × 勾配 " + number(r.slope, 2) + "）です。"
                       "道路が敷地よりそれだけ低いのでなければ、値を確かめます。",
                   {}, true});
  }
  std::optional<CombinedHeightComparison> studyComparison;
  if (const auto status = settings.siteBoundary ? heightStudyStatus(document) : HeightStudyStatus{}; !study && status.stale()) {
    // docs/lanes/heightstale.md: a study kept for other roads or another site is not used with its old figures.
    out.push_back({"高さ制限との照合", "条件変更", status.issue, {}, true});
  } else if (!study) {
    out.push_back({"高さ制限との照合", "未入力",
                   "高さの検討（道路斜線・隣地斜線・北側斜線・高度地区の値。申請 › 申請図の工程 の工程 10「高さ制限の合成」で保存）を入れると、建物の部分ごとに制限と比べます。", {}, true});
  } else {
    std::vector<ObjectId> parts, hidden;  // hidden (lane codereview3): not compared, so said, and not 参考値内
    for (const Object& o : document.objects()) {
      const std::string kind = attribute(o, "kind");
      if ((kind == "wall" || kind == "roof" || kind == "balcony" || kind == "canopy" || kind == "baywindow") &&  // lane baywindow
          !o.shape.IsNull())
        (document.isVisible(o.id) ? parts : hidden).push_back(o.id);
    }
    const auto compared = parts.empty() ? Result<CombinedHeightComparison>::failure("壁・屋根がありません")
                                        : document.keptButDevices<Result<CombinedHeightComparison>>(  // lane blankwalk2: 1.4 s on 例題H
                                              "permit_combined_height", [&] { return compareCombinedHeight(document, *study, parts); });
    if (compared) studyComparison = compared.value();  // docs/lanes/height2.md
    if (!compared) {
      out.push_back({"高さ制限との照合", "未評価", "建物と高さ制限を比べられません：" + compared.error(), {}, true});
    } else {
      int over = 0, review = 0, clear = 0, none = 0, outside = 0;
      std::string lines;
      std::vector<ObjectId> targets;
      double worst = -1e300;
      std::string worstText;
      for (const auto& r : compared->rows) {
        const std::string source = r.controllingSource ? heightLimitSourceName(*r.controllingSource) : "";
        if (r.state.rfind("超過", 0) == 0) {
          ++over;
          targets.push_back(r.id);
          lines += "\n・" + r.name + "　" + source + "を " + (r.excessMm ? number(*r.excessMm, 0) : std::string("?")) + " mm 超える";
        } else if (r.state == "要確認") {
          ++review;
          targets.push_back(r.id);
          lines += "\n・" + r.name + "　要確認（未確認の範囲にかかる）";
        } else if (r.state == "余裕" || r.state == "接触相当") {
          ++clear;
          if (r.excessMm && *r.excessMm > worst) {
            worst = *r.excessMm;
            worstText = r.name + "（" + source + "まで " + number(-*r.excessMm, 0) + " mm）";
          }
        } else {
          ++none;
          if (r.state == "敷地外") ++outside, targets.push_back(r.id);  // lane lawsafe1
        }
      }
      std::string details = "照らした部分 " + std::to_string(compared->rows.size()) + "：制限内 " + std::to_string(clear) + "、超過 " +
                             std::to_string(over) + "、要確認 " + std::to_string(review) + "、制限の面なし・敷地外 " + std::to_string(none) + "。";
      if (!worstText.empty()) details += "\nいちばん近い所：" + worstText;
      details += lines;
      std::vector<std::string> doubts;  // lane lawsafe1: what the study itself leaves open; not 参考値内 then
      if (outside > 0) doubts.push_back("敷地の外にある部分 " + std::to_string(outside) + "：制限と比べていません。位置を確かめます");
      const auto other = otherZoneStudy(document, *study);  // lane twozones1
      if (other) {
        if (!other->open.empty())
          doubts.push_back("敷地が 2 つの用途地域にまたがるので、建物の部分ごとにその地域の限度で見ます（法第56条第5項・別表第三 備考一・法第58条）。まだ部分ごとに見ていません。" + other->open);
        else
          details += "\n" + other->text;
        doubts.insert(doubts.end(), other->doubts.begin(), other->doubts.end());
      }
      {
        const SiteHeightConditions given = siteHeightConditions(document);
        const std::string& z = given.zone;
        const bool low = lowRiseResidentialZone(z), mid = z == "mid_high_1" || z == "mid_high_2";
        const ShadowMeasure legal = shadowMeasure(document);
        if (!z.empty() && settings.siteBoundary->road && !study->road)
          doubts.push_back("道路斜線（法56条1項1号）が高さの検討に入っていません");
        const bool otherNeighbor = other && !other->zone[1].empty() && !lowRiseResidentialZone(other->zone[1]);
        if (!z.empty() && (!low || otherNeighbor) && !study->neighbor && legal.heightMm && *legal.heightMm > 20000.0)
          doubts.push_back("隣地斜線（法56条1項2号）が高さの検討に入っていません（高さ 20 m 超）");
        if (low || mid) {
          const double rise = low ? 5000.0 : 10000.0;
          // The district's slant, when nowhere over the law's one, stands for it.
          const RegionHeightDistrict* rule = study->district ? heightDistrictByCode(given.district) : nullptr;
          const bool covered = rule && !rule->slant.empty() &&
                               std::all_of(rule->slant.begin(), rule->slant.end(), [&](const RegionSlantSegment& s) {
                                 return s.slope <= 1.25 + 1e-9 && s.baseMm <= rise + 1.25 * s.fromMm + 1e-6;
                               });
          bool exempt = false;  // 法56条1項3号: 中高層 where the 日影 ordinance names a 号
          if (mid) {
            const ShadowRegulationResult shadow = shadowRegulationCheckIn(document, 0);
            exempt = shadow.inAreaKnown && shadow.inArea;
          }
          if (!study->northRiseMm && !covered && !exempt)
            doubts.push_back("北側斜線（法56条1項3号）が高さの検討に入っていません" +
                             std::string(mid ? "（日影規制の対象区域なら掛かりません。日影規制の条件で確かめます）" : ""));
          if (study->northRiseMm && *study->northRiseMm > rise + 1e-6 && !covered)
            doubts.push_back("北側斜線の立上り " + number(*study->northRiseMm / 1000, 0) + " m は、この用途地域の " + number(rise / 1000, 0) +
                             " m（法56条1項3号）より高い");
        }
        if (!given.district.empty() && given.district != "none" && !study->district)
          doubts.push_back("高度地区（法58条）が高さの検討に入っていません");
        // Lane ruleedge1: the slant rises with the width and the setback given: one larger than the site's own is not 参考値内.
        if (study->road && settings.siteBoundary->road) {
          double widest = 0;  // 令132条: a narrower road may be taken as the widest one
          const auto add = [&](const SiteRoad& r) {
            widest = std::max(widest, r.widthMm > 0 && r.widthMm < 4000.0 && secondParagraphRoad(r.kind) ? 4000.0 : r.widthMm);
          };
          add(*settings.siteBoundary->road);
          for (const SiteRoad& r : settings.siteBoundary->otherRoads) add(r);
          if (widest > 0 && study->road->range.roadWidthMm > widest + 0.5)
            doubts.push_back("道路斜線の幅員 " + number(study->road->range.roadWidthMm / 1000, 3) + " m（高さの検討）は、敷地の道路・接道情報の幅員 " +
                             number(widest / 1000, 3) + " m より大きい。どちらかを直します");
          if (std::string over = roadSetbackOver(document, *study); !over.empty()) doubts.push_back(std::move(over));
        }
        if (study->road) {
          // The 容積率's limit decides the distance; not known: the table's shortest.
          const double percent = heightFarPercent(document);
          if (percent > 0)
            if (auto table = roadHeightTableValues(z, percent)) {
              if (other && other->distanceZone[0] != z)  // 令第130条の11: the distance by the zone on the road's side
                if (const auto there = roadHeightTableValues(other->distanceZone[0], percent)) table.value().applicationDistanceMm = there->applicationDistanceMm;
              if (study->road->slope > table->slope + 1e-9)
                doubts.push_back("道路斜線の勾配 " + number(study->road->slope, 2) + " は別表第三の " + number(table->slope, 2) + " より大きい" +
                                 (table->hasWideRoadRule ? "（法56条3項・別表第三 備考三の区域なら使えます）" : ""));
              if (study->road->range.applicationDistanceMm < table->applicationDistanceMm - 1e-6)
                doubts.push_back("道路斜線の適用距離 " + number(study->road->range.applicationDistanceMm / 1000, 0) + " m は別表第三の " +
                                 number(table->applicationDistanceMm / 1000, 0) + " m より短い");
            }
        }
        // 令2条1項6号・2項: a lower ground lowers these limits by the difference and no more: said when the margin is smaller.
        const double groundZ = legal.groundLowZ.value_or(legal.groundZ);
        if ((study->neighbor || study->northRiseMm || study->district) && !legal.groundUnknown && study->groundZMm > groundZ + 1.0 &&
            clear > 0 && worst + (study->groundZMm - groundZ) > 0.01)
          doubts.push_back("高さの検討の地盤 Z " + number(study->groundZMm, 0) + " mm が" + (legal.groundLowZ ? std::string("いちばん低い地面・GL") : legal.groundName) +
                           " Z " + number(groundZ, 0) + " mm より高く、余裕がその差より小さい。高さの検討の地盤を直します");
        if (study->neighbor)
          if (const auto geometry = document.siteBoundaryGeometry(settings.siteBoundary->outline)) {
            const auto same = [](const std::array<gp_Pnt, 2>& a, const std::array<gp_Pnt, 2>& b) {
              return a[0].Distance(b[0]) <= tolerance::kLinear && a[1].Distance(b[1]) <= tolerance::kLinear;
            };
            const auto roads = document.siteRoadEdges(*geometry);
            int left = 0;
            for (std::size_t i = 0; i < geometry->vertices.size(); ++i) {
              const std::array<gp_Pnt, 2> edge{geometry->vertices[i], geometry->vertices[(i + 1) % geometry->vertices.size()]};
              const bool road = std::any_of(roads.begin(), roads.end(), [&](const SiteRoadEdge& r) { return same(r.edge, edge); });
              const bool confirmed = std::any_of(study->boundaries.begin(), study->boundaries.end(), [&](const auto& b) {
                const auto matched = geometry->matchEdge(b[0], b[1]);
                return matched && same(*matched, edge);
              });
              if (!road && !confirmed) ++left;
            }
            if (left > 0) doubts.push_back("隣地境界に指定していない辺 " + std::to_string(left) + "：隣地斜線はその辺からの距離を見ていません");
          }
      }
      for (const auto& d : doubts) details += "\n要確認：" + d + "。";
      if (!hidden.empty())
        details += "\n隠している部分 " + std::to_string(hidden.size()) + "（" + someNames(document, hidden) + "）は比べていません。表示して確かめます。";
      details += "\n入力した値による合成" + std::string(compared->approximate ? "（隣地斜線は近似）" : "") +
                 "。天空率・緩和などは見ていません（2 以上の道路は令132条の区域で見ています）。断面図の高さ制限の線と合わせて確かめます。";
      if (over == 0 && !hidden.empty()) targets.insert(targets.end(), hidden.begin(), hidden.end());
      const bool open = review > 0 || !hidden.empty() || !doubts.empty();
      out.push_back({"高さ制限との照合", over > 0 ? "超過" : open ? "要確認" : "参考値内", details, targets, over > 0 || open});
    }
  }
  // docs/369, docs/lanes/height2.md: a site on two or more roads (角地): the zones of 令132条 and their road slants.
  if (siteHasTwoRoads(document))
    out.push_back(roadZonesPermitCheck(document, study, studyComparison ? &*studyComparison : nullptr));
  out.push_back(shadowRegulationPermitCheck(document));  // docs/lanes/height2.md (法56条の2)
  out.push_back(wallSetbackPermitCheck(document));  // lane sitedraw (法54条)
  for (PermitCheck& c : districtElevationChecks(document)) out.push_back(std::move(c));  // lane district
  for (PermitCheck& c : porchElevationChecks(document)) out.push_back(std::move(c));  // docs/lanes/porch.md
  for (PermitCheck& c : bayWindowElevationChecks(document)) out.push_back(std::move(c));  // docs/lanes/baywindow.md
  out.push_back({"まだ確かめていない事", "未評価",
                 study ? "高さの検討の外の条件（天空率、緩和、道路の高低差）、法の高さ・軒の高さの測り方、平面・立面・断面の寸法の突合せ。申請先と申請時点の法令で確かめます。"
                       : "道路斜線・隣地斜線・北側斜線と高度地区の制限、法の高さ・軒の高さ、平面・立面・断面の寸法の突合せ。申請先と申請時点の法令で確かめます。",
                 {}});
  return out;
}

namespace {
// The stages read from the model alone. Lane permitspeed: the
// rows kept with the document (permitStageRows): stages 11 and 12 and the marks ask for every stage.
std::vector<std::pair<std::string, std::vector<PermitCheck>>> modelStages(const Document& document) {
  // Lane houses5: 1 and 4 too: a 付近見取図 未入力 in stage 1 was not among 「残りのある工程」 of stages 11 and 12.
  return {{"1 敷地", permitStageRows(document, 1)},     {"2 通り芯", permitStageRows(document, 2)},   {"3 平面", permitStageRows(document, 3)},
          {"4 居室・採光・換気", permitStageRows(document, 4)}, {"5 階段", permitStageRows(document, 5)},     {"6 屋根・庇・バルコニー", permitStageRows(document, 6)},
          {"7 耐力壁", permitStageRows(document, 7)},    {"8 基礎", permitStageRows(document, 8)},
          {"9 省エネ・設備", permitStageRows(document, 9)}, {"10 立面・断面", permitStageRows(document, 10)}};
}
}  // namespace

std::vector<PermitCheck> permitSetChecks(const Document& document) {
  std::vector<PermitCheck> out;
  for (const auto& [stage, rows] : modelStages(document)) {
    std::map<std::string, int> counts;
    std::string items;
    int open = 0;
    for (const PermitCheck& c : rows) {
      if (!c.attention) continue;
      ++open;
      ++counts[c.state];
      if (open <= 4) items += "\n・" + c.item + "（" + c.state + "）";
    }
    std::string summary;
    for (const auto& [state, n] : counts) summary += (summary.empty() ? "" : "、") + state + " " + std::to_string(n);
    if (open > 4) items += "\n・ほか " + std::to_string(open - 4);
    out.push_back({stage, open == 0 ? "残りなし" : "残り " + std::to_string(open),
                   open == 0 ? "その工程で見る事は、どれも入力済み・参考値です（未評価の行は残ります）。" : summary + items, {}, open > 0});
  }
  // Marks given by hand to openings that are not alike (docs/109): one mark, different openings.
  std::vector<std::string> mixed;
  for (const OpeningTypeRow& t : openingSchedule(document).types)
    if (t.mixed) mixed.push_back(t.mark);
  // Lane persona3a (K-09): a worked-out mark over openings of different product numbers (or some without one).
  std::string products;
  for (const OpeningTypeRow& t : openingSchedule(document).types) {
    if (t.products.empty()) continue;
    std::string list;
    for (const auto& p : t.products) list += (list.empty() ? "" : "・") + p;
    products += "\n" + t.mark + "：" + list;
  }
  if (!products.empty())
    out.push_back({"建具の品番", "要確認",
                   "同じ符号にまとめた開口で、品番が違う（または無い）物があります：" + products +
                       "\n品番は建具表に 1 つしか出ません。壁のプロパティの「開口」で品番をそろえるか、違う物なら符号を分けて付けます。",
                   {}, true});
  if (!mixed.empty()) {
    std::string marks;
    for (const auto& m : mixed) marks += (marks.empty() ? "" : "、") + m;
    out.push_back({"建具の符号", "要確認", "手で付けた同じ符号なのに、種類・建具・大きさ・品番が違う開口があります：" + marks +
                                              "。建具表では最初の物の値が出ます。",
                   {}, true});
  } else {
    out.push_back({"建具の符号", "入力済み", "同じ符号の開口は、どれも同じ種類・大きさです。", {}});
  }
  // Rooms of one storey with the same name: the tables and the plans cannot be told apart.
  std::map<std::pair<std::string, std::string>, std::vector<ObjectId>> names;
  for (const RoomRow& r : roomSchedule(document).rows) names[{r.level, r.name}].push_back(r.id);
  std::vector<ObjectId> twins;
  std::string twinNames;
  for (const auto& [key, ids] : names)
    if (ids.size() > 1) {
      twins.insert(twins.end(), ids.begin(), ids.end());
      twinNames += (twinNames.empty() ? "" : "、") + (key.first.empty() ? std::string() : key.first + " ") + key.second;
    }
  if (!twins.empty())
    out.push_back({"室名", "要確認", "同じ階に同じ名前の室があります：" + twinNames + "。表と図で見分けられるよう、名前を変えます。", twins, true});
  out.push_back(siteFenceSetCheck(document));  // docs/lanes/fence.md
  out.push_back({"まだ確かめていない事", "未評価",
                 "図面と表と外部の添付資料の版、図番と図面リストの突合せ、法令の根拠と確認日、担当者の確認。"
                 "図面一式（ファイル › 図面一式...）で同じモデルから図と表をそろえて出し、申請先の図書一覧と照らします。",
                 {}});
  return out;
}

std::vector<PermitCheck> permitOutputChecks(const Document& document) {
  std::vector<PermitCheck> out;
  std::string left;
  int stages = 0;
  for (const auto& [stage, rows] : modelStages(document)) {
    const auto open = std::count_if(rows.begin(), rows.end(), [](const PermitCheck& c) { return c.attention; });
    if (open == 0) continue;
    ++stages;
    left += "\n・" + stage + "：残り " + std::to_string(open);
  }
  out.push_back({"申請用出力", "保留",
                 "申請先・適用法令・必要図書を確かめるまで、申請用の出力はしません。" +
                     (stages == 0 ? std::string("\nモデルから見る工程の残りはありません（各工程の未評価の行は残ります）。")
                                  : "\n残りのある工程：" + left),
                 {}, true});
  out.push_back({"検討用の出力", "出せます",
                 "図面一式（ファイル › 図面一式...）、配置図のプレビュー、各図面の書き出しは、検討用としていつでも出せます。"
                 "出力に未評価・要再照合の注が付く所があります。",
                 {}});
  out.push_back({"申請先で確かめる事", "未評価", "申請先（確認検査機関・特定行政庁）、申請の区分と適用法令、必要な図書と様式、提出の方法。", {}});
  // docs/406 4A (A8-8): the site plan's title and why; the rows that keep it a study are looked at in stages 1 and 10.
  if (document.settings().siteBoundary) {
    const SitePlanTitle t = sitePlanTitle(document);
    out.push_back({"配置図の題名", t.title, t.reason, {}, false});
  }
  // docs/312: which 建築士 may design and supervise it, against the grades given in the outline.
  {
    const ArchitectCheck a = architectCheck(document);
    const auto outline = projectOutline(document);
    std::string details = a.basis;
    std::string state;
    bool attention = false;
    if (a.required == "unknown") {
      state = "未評価";
      attention = true;
      details += "\n" + a.problem;
    } else {
      details += "\n必要な資格：" + std::string(requiredLabel(a.required)) + "（" + a.article + "）";
      bool short_ = false, missing = false;
      for (const auto& [key, who] : {std::pair<const char*, const char*>{"form_designer_grade", "設計者"},
                                     std::pair<const char*, const char*>{"form_supervisor_grade", "工事監理者"}}) {
        const auto it = outline.find(key);
        if (it == outline.end()) {
          if (a.required != "none") missing = true;
          details += std::string("\n") + who + "の資格：未入力";
          continue;
        }
        const bool ok = gradeMeets(it->second, a.required);
        short_ |= !ok;
        details += std::string("\n") + who + "の資格：" + projectOutlineText(key, it->second) + "建築士 → " + (ok ? "足りる" : "足りない");
      }
      if (!a.problem.empty()) details += "\n" + a.problem;
      state = short_ ? "要確認" : missing ? "未入力" : "入力済み";
      attention = short_ || missing || !a.problem.empty();
    }
    details += std::string("\n第3条の2第3項により、都道府県の条例で木造以外の延べ面積が別に定められていることがあります。\n条文：") +
               kArchitectActSource + "（" + kArchitectActCheckedOn + " 確認）";
    out.push_back({"設計・工事監理ができる建築士（建築士法第3条）", state, details, {}, attention});
  }
  // docs/212: the stages a person marked as looked at (1-11; this stage's own mark is not counted).
  {
    std::vector<std::string> unchecked, again;
    for (int stage = 1; stage <= 11; ++stage) {
      const auto mark = permitConfirmation(document, stage);
      if (mark.state == "要再確認") again.push_back(std::to_string(stage));
      else if (mark.state != "確認済み") unchecked.push_back(std::to_string(stage));
    }
    const auto join = [](const std::vector<std::string>& list) {
      std::string text;
      for (const auto& s : list) text += (text.empty() ? "" : "・") + s;
      return text;
    };
    const int confirmed = 11 - static_cast<int>(unchecked.size() + again.size());
    std::string details = "工程 1〜11 のうち、人が確認した印のある工程 " + std::to_string(confirmed) + "。";
    if (!again.empty()) details += "\n要再確認（確認の後にモデルが変わった）：" + join(again);
    if (!unchecked.empty()) details += "\n未確認：" + join(unchecked);
    details += "\n印は人が見たという記録で、審査の判定ではありません。";
    out.push_back({"人の確認", !again.empty() ? "要再確認" : confirmed == 11 ? "確認済み" : "未確認", details, {},
                   confirmed != 11});
  }
  return out;
}

SitePlanTitle sitePlanTitle(const Document& document) {
  // Lane permitspeed: stages 1 and 10 as made (permitSiteChecks, permitElevationChecks), kept with the document.
  return sitePlanTitle(permitStageRows(document, 1), permitStageRows(document, 10));
}

SitePlanTitle sitePlanTitle(const std::vector<PermitCheck>& stage1, const std::vector<PermitCheck>& stage10) {
  SitePlanTitle t;
  const auto look = [&](const char* stage, const std::vector<PermitCheck>& rows) {
    for (const PermitCheck& c : rows)
      if (c.state == "未入力" || c.state == "入力不足" || c.state == "規定外" || c.state.rfind("超過", 0) == 0 ||  // lane codereview3: over a height limit
          c.state == "条件変更")  // docs/lanes/heightstale.md: a study or line kept for other conditions is not a check
        t.blocking.push_back(std::string(stage) + " " + c.item + "（" + c.state + "）");
  };
  look("工程 1", stage1);
  look("工程 10", stage10);
  t.study = !t.blocking.empty();
  t.title = t.study ? "配置図（検討用）" : "配置図";
  if (!t.study) {
    t.reason = "工程 1（敷地）と工程 10（高さ・延焼）の照合に「未入力」「規定外」が無いので、題名は「配置図」です。"
               "照合は参考の比べで、申請先の審査に代わる物ではありません。";
  } else {
    t.reason = "工程 1（敷地）・工程 10（高さ・延焼）に「未入力」「規定外」「超過」などの行が残るので、題名は「配置図（検討用）」です。"
               "次の行がそろうと「配置図」になります：";
    const std::size_t shown = std::min<std::size_t>(t.blocking.size(), 5);
    for (std::size_t i = 0; i < shown; ++i) t.reason += "\n・" + t.blocking[i];
    if (t.blocking.size() > shown) t.reason += "\n・ほか " + std::to_string(t.blocking.size() - shown);
  }
  return t;
}

namespace {
// Lane formcheck1 (docs/lanes/formcheck1.md): 第二面 3・5 欄の「その他の設計者・その他の工事監理者」 (three each, as the form prints
// them) and 4 欄 the 意見を聴いた者 (the 代表 and three others): the same items as the 代表's, by keys form_designer2_name ...
void addOtherPeople(std::vector<ProjectOutlineField>& fields) {
  const std::vector<std::pair<std::string, std::string>> grades = {{"first", "一級"}, {"second", "二級"}, {"wood", "木造"}};
  for (const auto& [role, who, item, documents] :
       {std::tuple{"designer", "その他の設計者", "第二面 3", "作成又は確認した設計図書"},
        std::tuple{"supervisor", "その他の工事監理者", "第二面 5", "工事と照合する設計図書"}})
    for (int n = 2; n <= 4; ++n) {
      const std::string key = "form_" + std::string(role) + std::to_string(n) + "_";
      const std::string name = std::string(who) + (n == 2 ? "" : " " + std::to_string(n - 1)) + "の氏名（" + item + "。いない時は空のまま）";
      fields.push_back({key + "name", "氏名", name, {}, true});
      fields.push_back({key + "grade", "建築士の資格", "資格証の区分", grades, true});
      fields.push_back({key + "authority", "建築士の登録先", "様式の括弧に入る登録先", {}, true});
      fields.push_back({key + "number", "建築士の登録番号", "「第」「号」を除く番号", {}, true});
      fields.push_back({key + "office", "建築士事務所名", "登録された事務所名。属していない時は「なし」", {}, true});
      fields.push_back({key + "office_grade", "事務所の区分", "事務所登録の区分", grades, true});
      fields.push_back({key + "office_prefecture", "事務所登録の都道府県", "例：神奈川県", {}, true});
      fields.push_back({key + "office_number", "事務所登録番号", "「第」「号」を除く番号", {}, true});
      fields.push_back({key + "postcode", "郵便番号", "例：231-0005", {}, true});
      fields.push_back({key + "address", "所在地", "事務所に属していないときは本人の住所", {}, true});
      fields.push_back({key + "phone", "電話番号", "様式に記載する連絡先", {}, true});
      fields.push_back({key + "documents", documents, "この人が作成・確認又は照合する図書の名前", {}, true});
    }
  for (int n = 1; n <= 4; ++n) {
    const std::string key = "form_consulted" + (n == 1 ? std::string() : std::to_string(n)) + "_";
    fields.push_back({key + "name", "氏名", "建築士法第20条第5項により、建築設備の設計に関し意見を聴いた者（第二面 4。いない時は空のまま）", {}, true});
    fields.push_back({key + "office", "勤務先", "勤務先の名称", {}, true});
    fields.push_back({key + "postcode", "郵便番号", "例：231-0005", {}, true});
    fields.push_back({key + "address", "所在地", "勤務先の所在地。勤務していない時は本人の住所", {}, true});
    fields.push_back({key + "phone", "電話番号", "様式に記載する連絡先", {}, true});
    fields.push_back({key + "number", "登録番号", "建築士法施行規則第17条の35第1項の登録を受けている時の番号", {}, true});
    fields.push_back({key + "documents", "意見を聴いた設計図書", "例：給排水設備図", {}, true});
  }
}
}  // namespace

const std::vector<ProjectOutlineField>& projectOutlineFields() {
  static const std::vector<ProjectOutlineField> fields = [] {
  std::vector<ProjectOutlineField> list = {
      // docs/231: in the order and with the choices of the application form (建築基準法施行規則 第二号様式
      // 第二面・第三面, as published 2026-04-01 by 長野県, read 2026-11-21).
      {"project_name", "工事名", "図面の表題欄の工事名にも使います（図面一式の設定で別に入れた時はそちら）", {}},
      {"client", "建築主", "氏名・名称（第二面 1）", {}},
      {"agent", "代理者", "建築士の資格・氏名・事務所（第二面 2。いない時は空のまま）", {}, true},
      {"designer", "設計者", "建築士の資格・氏名・事務所（第二面 3）", {}},
      {"supervisor", "工事監理者", "建築士の資格・氏名・事務所（第二面 5。未定なら「未定」）", {}},
      {"contractor", "工事施工者", "氏名・営業所・建設業の許可（第二面 6。未定なら空のまま）", {}, true},
      // docs/232: 第二面 7・8 (which applies is the person's call: not worked out from the model).
      {"structural_review", "構造計算適合性判定の申請", "（第二面 7）",
       {{"submitted", "申請済"}, {"not_yet", "未申請"}, {"not_required", "申請不要"}}},
      // Lane formcheck1: the 括弧 of 第二面 7・8 (様式の注意 3⑨・⑩).
      {"form_structural_review_to", "構造計算適合性判定の申請先",
       "申請済・未申請の時：都道府県名か指定構造計算適合性判定機関の名称と、事務所の所在地（市町村まで。第二面 7）", {}, true},
      {"energy_plan", "建築物エネルギー消費性能確保計画の提出", "（第二面 8）",
       {{"submitted", "提出済"}, {"not_yet", "未提出"}, {"not_required", "提出不要"}}},
      {"form_energy_plan_detail", "確保計画の提出先・提出不要の理由",
       "提出済・未提出：所管行政庁名か判定機関の名称と所在地。提出不要：理由（例：規則第2条第1項第1号イ（仕様基準））（第二面 8）", {}, true},
      // docs/lanes/energy4.md (A3-2 段3): the national web program's result (filled when it is sent from the app; may be
      // corrected by hand) and where the official calculation sheet is (a person's word: the program's PDF, 適判用 PDF).
      {"energy_web_result", "省エネ計算の結果（外皮・Web プログラム）", "Web プログラムに送った時に入ります（UA・ηAC・ηAH・版・日時）", {}, true},
      // docs/lanes/energy5.md: the 一次エネ (住宅版) result, filled when it is sent.
      {"energy_house_result", "省エネ計算の結果（一次エネ・Web プログラム）", "Web プログラムに送った時に入ります（BEI・達成・版・日時）", {}, true},
      {"energy_report", "省エネ計算書（PDF）の在りか", "Web プログラムの結果 PDF・適判用 PDF の場所や整理番号を手で入れます", {}, true},
      // A5-3 (docs/lanes/intake.md): 第四面 11 イ (the form's text, second.txt 0340); the fee worksheet's ② (ルート２).
      {"review_exception", "審査の特例の適用（法第6条の3第1項ただし書等）", "（第四面 11 イ。横浜市の受付書式の「ルート２」）",
       {{"yes", "有"}, {"no", "無"}}, true},
      // Lane smallfix7: 法第6条第1項 の号 and whether a 建築士 designed it (法第6条の4第1項第3号), the person's inputs (the
      // model's storeys and floor area are told beside them in the submission review, never put in their place).
      {"building_class", "建物の区分（法第6条第1項）",
       "新2号・新3号など。提出図書の照合に、モデルの階数・延べ面積から読んだ区分も並べて出します",
       {{"1", "第1号（特殊建築物で用途の床面積 200㎡超）"}, {"2", "第2号（2 階以上又は延べ 200㎡超）"},
        {"3", "第3号（平屋かつ延べ 200㎡以下、都市計画区域等の内）"}}, true},
      {"architect_designed", "建築士の設計（法第6条の4第1項第3号）",
       "第3号の建築物を建築士が設計した時は、添付を要しない図書があります（施行規則 第1条の3 第5項）",
       {{"yes", "建築士の設計"}, {"no", "建築士の設計でない"}}, true},
      {"address", "地名地番", "登記上の地名地番（第三面 1）", {}},
      // docs/390 (A10-2): which region's data (fees, height districts, intake forms ...) applies; not given: from
      // the 地名地番 (or the height district).
      {"region", "地域のデータ", "市町村ごとの決まり（手数料・高度地区・受付書式など）。未入力は地名地番から自動", regionOutlineChoices(), true},
      {"residence", "住居表示", "（第三面 2）", {}, true},
      {"city_planning", "都市計画区域等", "（第三面 3）",
       {{"urbanization", "都市計画区域内（市街化区域）"}, {"control", "都市計画区域内（市街化調整区域）"},
        {"non_divided", "都市計画区域内（区域区分非設定）"}, {"quasi", "準都市計画区域内"},
        {"outside", "都市計画区域及び準都市計画区域外"}}},
      // Lane persona4 (ペルソナ再点検 F-07): the 用途地域 by its name (第三面 5 の用途地域、計画概要 A-02). The heights are measured
      // by the 高さ制限の条件's own (敷地 › 高さ制限の条件); A-02 writes that one when given, this one otherwise, and says when they differ.
      {"use_district", "用途地域", "都市計画図の用途地域（第三面 5）。高さ制限の条件の用途地域と同じ物を選びます", heightZoneChoices(), true},
      // Lane persona1b (U-18): one way for a 法22条区域 - chosen here, it is written in 第三面 5 as well (PermitForms).
      {"fire_zone", "防火地域", "（第三面 4。法 22 条区域は「指定なし（法 22 条区域）」を選びます。第三面 5「その他の区域」にも自動で書きます）",
       {{"fire", "防火地域"}, {"quasi_fire", "準防火地域"}, {"none", "指定なし"}, {"article22", "指定なし（法 22 条区域）"}}},
      {"other_zones", "その他の区域、地域、地区又は街区", "例：景観地区（第三面 5。法 22 条区域は防火地域の欄で選ぶと自動で入ります）", {}, true},
      // Lane sitedraw (例題H の抜け 1・2, 熊本県 作成例 0-1 の行): the city plan's values, as the person reads them (never guessed).
      {"designated_coverage", "指定建蔽率（%）", "都市計画で定めた建蔽率（例：50）。角地などの緩和は入れない", {}, true},
      {"designated_far", "指定容積率（%）", "都市計画で定めた容積率（例：100）", {}, true},
      // Lane wronganswer1 (docs/406 その 46, B): a site in two 用途地域: 法第52条第7項・法第53条第2項 by the area of each part.
      {"zone_straddle", "用途地域のまたがり", "敷地が 2 つの用途地域にまたがる時は「またがる」を選び、下の「もう一つの…」と「境の線」も入れます（都市計画図で確かめます）",
       {{"one", "1 つの用途地域だけ"}, {"two", "2 つの用途地域にまたがる"}}, true},
      {"zone2_district", "もう一つの用途地域", "またがる時だけ。上の「用途地域」でない方", heightZoneChoices(), true},
      {"zone2_area", "もう一つの用途地域の部分の面積（㎡）", "またがる時だけ。敷地のうちその用途地域に入る面積（道路の後退を引いた後。例：40.25）", {}, true},
      {"zone2_coverage", "もう一つの用途地域の指定建蔽率（%）", "またがる時だけ（例：60）", {}, true},
      {"zone2_far", "もう一つの用途地域の指定容積率（%）", "またがる時だけ（例：200）", {}, true},
      // Lane twozones1: what is asked by the part of the building in each zone (法第56条第5項・法第55条・法第58条・法第65条).
      {"zone2_height_limit", "もう一つの用途地域の高さの限度（法第55条）", "またがる時で、もう一つが低層住居専用地域・田園住居地域の時だけ",
       {{"10", "10 m"}, {"12", "12 m"}}, true},
      {"zone2_wall_setback", "もう一つの用途地域の外壁の後退距離の限度（法第54条）", "またがる時で、もう一つが低層住居専用地域・田園住居地域の時だけ",
       {{"1.0", "1.0 m"}, {"1.5", "1.5 m"}, {"none", "定めなし"}}, true},  // lane blankwalk4
      {"zone2_height_district", "もう一つの用途地域の部分の高度地区", "またがる時だけ。高さ制限の条件の高度地区と同じなら「同じ」", [] {
         auto choices = heightDistrictChoices();
         choices.erase(std::remove_if(choices.begin(), choices.end(), [](const auto& c) { return c.first.empty(); }), choices.end());
         choices.insert(choices.begin(), {"same", "同じ（高さ制限の条件の高度地区）"});
         return choices;
       }(), true},
      {"zone_line_from", "用途地域の境の線：どこから測るか", "またがる時だけ。都市計画図の境の線を、敷地の辺からの距離か 2 点で入れます（方角は図面の上を北とした敷地の辺）",
       {{"road", "道路境界線から"}, {"north", "敷地の北の辺から"}, {"south", "敷地の南の辺から"}, {"east", "敷地の東の辺から"}, {"west", "敷地の西の辺から"},
        {"points", "2 点の座標で"}}, true},
      {"zone_line_distance", "用途地域の境の線：辺からの距離（m）", "またがる時だけ（例：25）。その辺と平行な線になります", {}, true},
      {"zone_line_points", "用途地域の境の線：2 点の座標（mm）", "「2 点の座標で」の時だけ。モデルの X, Y を続けて 4 つ（例：0, 12000, 9000, 12000）", {}, true},
      {"zone_line_side", "用途地域の境の線：辺の側にある用途地域", "またがる時だけ。2 点で入れた時は、1 点目から 2 点目を見て左の側",
       {{"main", "上の「用途地域」"}, {"other", "「もう一つの用途地域」"}}, true},
      // Lane blankwalk4 (規則第1条の3 表二 「高度地区の境界線」): the site plan said 未入力 with no place to answer it.
      {"height_district_line", "高度地区の境界線", "高度地区の敷地だけ。都市計画図で、境界線が敷地を通るか確かめて選びます",
       {{"none", "敷地を通らない（敷地の全部が同じ高度地区）"}, {"zone", "用途地域の境の線と同じ"}}, true},
      {"fire_zone2", "もう一つの防火地域", "敷地が 2 つの防火地域の区分（防火・準防火・法 22 条区域・指定なし）にまたがる時だけ。またがらなければ「またがらない」",
       {{"same", "またがらない"}, {"fire", "防火地域"}, {"quasi_fire", "準防火地域"}, {"none", "指定なし"}, {"article22", "指定なし（法 22 条区域）"}}, true},
      // Lane formcheck1: 第三面 7 ヘ・ト・チ (様式の注意 4⑨〜⑪): only where the article applies; the person's figure after it.
      {"form_far_special", "緩和などの後の容積率の限度（%）", "法第52条第7項・第8項・第9項・第12項が掛かる時だけ（第三面 7 ヘ）", {}, true},
      {"form_coverage_special", "緩和などの後の建蔽率の限度（%）",
       "法第53条第2項・第3項（角地の指定、防火・準防火地域の耐火・準耐火建築物など）・第5項・第6項の時だけ（第三面 7 ト）", {}, true},
      {"form_site_remarks", "敷地面積の備考", "特例容積率の限度の公告がある時など（第三面 7 チ）", {}, true},
      {"height_limit", "建築物の高さの限度（法第55条）", "第一種・第二種低層住居専用地域、田園住居地域で都市計画に定めた値",
       {{"10", "10 m"}, {"12", "12 m"}}, true},
      {"wall_setback", "外壁の後退距離の限度（法第54条）",
       "第一種・第二種低層住居専用地域、田園住居地域で都市計画に定めた値。定めが無ければ「定めなし」",
       {{"1.0", "1.0 m"}, {"1.5", "1.5 m"}, {"none", "定めなし"}}, true},
      {"scenic_district", "風致地区", "例：指定なし、〇〇風致地区 第2種", {}, true},
      // Lane wronganswer1 (docs/406 その 46, I): every sheet that shows the place says it, 「未決定」 until it is chosen.
      {"bath_floor", "1 階の浴室の下", "ユニットバスを基礎に据えるか、床を組むか。決めるまで、図には「未決定」と書きます",
       {{"unit_on_foundation", "ユニットバスを基礎の上に据える（床は組まない）"}, {"floor_framed", "床（大引・根太・床板）を組む"}}, true},
      {"supply_water", "設備概要（給水）", "例：給水本管より", {}, true},
      {"supply_hot_water", "設備概要（給湯）", "例：ガス給湯器より", {}, true},
      {"supply_drainage", "設備概要（排水）", "例：汚水雑排水〜下水道本管", {}, true},
      {"supply_gas", "設備概要（ガス）", "例：厨房用・給湯用〜都市ガス13A", {}, true},
      {"main_use", "主要用途", "例：一戸建ての住宅（第三面 8）", {}},
      {"use_code", "主要用途の区分", "様式の別紙の区分の番号（第三面 8）", {}, true},
      {"work_kind", "工事種別", "（第三面 9）",
       {{"new", "新築"}, {"extension", "増築"}, {"rebuild", "改築"}, {"relocation", "移転"}, {"use_change", "用途変更"},
        {"major_repair", "大規模の修繕"}, {"major_remodel", "大規模の模様替"}}},
      // Lane auditfix2 (審査の目 A-9): whether a 改築・移転 is of the whole building: then the 申請部分 of the areas is the building.
      {"work_extent", "改築・移転の範囲", "改築・移転の時だけ（第三面 10・11 の申請部分）。建物の全部なら、新築と同じように面積を書きます",
       {{"whole", "建築物の全部"}, {"part", "建築物の一部"}}, true},
      {"structure", "構造", "例：木造、木造一部鉄筋コンクリート造（第三面 13 ハ）", {}},
      // Lane formcheck1: 第三面 13 ニ・ホ (様式の注意 4: 第56条第7項第1号 道路・第2号 隣地・第3号 北側).
      {"form_slant_exception", "高さの制限の特例の適用（法第56条第7項）", "天空率で斜線の制限を適用しない時は「有」（第三面 13 ニ）",
       {{"yes", "有"}, {"no", "無"}}, true},
      {"form_slant_exception_kind", "特例の区分（法第56条第7項）", "「有」の時に、適用しない制限（第三面 13 ホ）",
       {{"road", "道路"}, {"neighbor", "隣地"}, {"north", "北側"}, {"road_neighbor", "道路・隣地"}, {"road_north", "道路・北側"},
        {"neighbor_north", "隣地・北側"}, {"road_neighbor_north", "道路・隣地・北側"}}, true},
      // Lane submitset: whether the building was checked by a structural calculation (the person's word, never read from
      // the model): a timber building without one is a 特定木造建築物 (施行規則 第1条の3 第1項第1号イ(2)).
      {"structural_method", "構造の確かめ方",
       "木造で構造計算をしない（仕様規定）時は特定木造建築物：提出用の図面一式から伏図・軸組図を外し、仕様表に書きます",
       {{"specification", "仕様規定（構造計算をしない）"}, {"calculation", "構造計算で安全性を確かめた"}}, true},
      {"permissions", "許可・認定等", "（第三面 14。無い時は空のまま）", {}, true},
      {"start_date", "工事着手予定年月日", "例：2027-04-01（第三面 15）", {}},
      {"finish_date", "工事完了予定年月日", "例：2027-10-31（第三面 16）", {}},
      {"specific_process", "特定工程", "特定工程（中間検査）の工程の名前。例：屋根工事（第三面 17。無い時は空のまま）", {}, true},
      // Lane formcheck1: 17 欄 is 「（第 回）年月日（特定工程）」, three of them.
      {"form_specific_process_date", "特定工程の終了予定年月日", "例：2027-07-15（第三面 17 の 1 つ目）", {}, true},
      {"form_specific_process_2", "特定工程 2", "2 つ目の工程の名前（無い時は空のまま）", {}, true},
      {"form_specific_process_2_date", "特定工程 2 の終了予定年月日", "例：2027-07-15", {}, true},
      {"form_specific_process_3", "特定工程 3", "3 つ目の工程の名前（無い時は空のまま）", {}, true},
      {"form_specific_process_3_date", "特定工程 3 の終了予定年月日", "例：2027-07-15", {}, true},
      {"other_matters", "その他必要な事項", "（第三面 18。無い時は空のまま）", {}, true},
      // Lane formcheck1: the 建築計画概要書 第二面 18・19.
      {"form_periodic_survey", "定期の調査の要否（法第12条第1項）", "特定行政庁に報告する調査（建築計画概要書 第二面 18）",
       {{"required", "要"}, {"not_required", "否"}}, true},
      {"form_periodic_fire_equipment", "定期の検査を要する防火設備（法第12条第3項）", "（建築計画概要書 第二面 19）",
       {{"yes", "有"}, {"no", "無"}}, true},
      {"source", "確認資料", "項目を確かめた資料（登記事項証明書・都市計画図など）", {}},
      // Lane forms1: the 確認申請書 第一面's 宛先 and 日付 (the sheet of the application writes them; 未入力 there when empty).
      {"form_application_to", "申請先", "建築主事等又は指定確認検査機関の名称（確認申請書 第一面）", {}, true},
      {"form_application_date", "申請の年月日", "YYYY-MM-DD（確認申請書 第一面）", {}, true},
      {"form_client_kana", "フリガナ", "建築主氏名のフリガナ", {}, true},
      {"form_client_postcode", "郵便番号", "例：231-0005", {}, true},
      {"form_client_address", "住所", "建築主の住所", {}, true},
      {"form_client_phone", "電話番号", "確認申請書に記載", {}, true},
      {"form_agent_name", "氏名", "代理者の氏名", {}, true},
      {"form_agent_grade", "建築士の資格", "資格証の区分", {{"first", "一級"}, {"second", "二級"}, {"wood", "木造"}}, true},
      {"form_agent_authority", "建築士の登録先", "様式の括弧に入る登録先", {}, true},
      {"form_agent_number", "建築士の登録番号", "「第」「号」を除く番号", {}, true},
      {"form_agent_office", "建築士事務所名", "登録された事務所名", {}, true},
      {"form_agent_office_grade", "事務所の区分", "事務所登録の区分", {{"first", "一級"}, {"second", "二級"}, {"wood", "木造"}}, true},
      {"form_agent_office_prefecture", "事務所登録の都道府県", "例：神奈川県", {}, true},
      {"form_agent_office_number", "事務所登録番号", "「第」「号」を除く番号", {}, true},
      {"form_agent_postcode", "郵便番号", "例：231-0005", {}, true},
      {"form_agent_address", "所在地", "事務所に属していないときは本人の住所", {}, true},
      {"form_agent_phone", "電話番号", "様式に記載する連絡先", {}, true},
      {"form_designer_name", "氏名", "代表設計者の氏名", {}, true},
      {"form_designer_grade", "建築士の資格", "資格証の区分", {{"first", "一級"}, {"second", "二級"}, {"wood", "木造"}}, true},
      {"form_designer_authority", "建築士の登録先", "様式の括弧に入る登録先", {}, true},
      {"form_designer_number", "建築士の登録番号", "「第」「号」を除く番号", {}, true},
      {"form_designer_office", "建築士事務所名", "登録された事務所名", {}, true},
      {"form_designer_office_grade", "事務所の区分", "事務所登録の区分", {{"first", "一級"}, {"second", "二級"}, {"wood", "木造"}}, true},
      {"form_designer_office_prefecture", "事務所登録の都道府県", "例：神奈川県", {}, true},
      {"form_designer_office_number", "事務所登録番号", "「第」「号」を除く番号", {}, true},
      {"form_designer_postcode", "郵便番号", "例：231-0005", {}, true},
      {"form_designer_address", "所在地", "事務所に属していないときは本人の住所", {}, true},
      {"form_designer_phone", "電話番号", "様式に記載する連絡先", {}, true},
      // Lane forms2: 第二面 3ト (the 図面一式 writes the drawing list's 案 until it is given here).
      {"form_designer_documents", "作成又は確認した設計図書", "例：図面リスト（提出用）に掲げる図書（第二面 3ト）", {}, true},
      {"form_supervisor_name", "氏名", "代表工事監理者の氏名", {}, true},
      {"form_supervisor_grade", "建築士の資格", "資格証の区分", {{"first", "一級"}, {"second", "二級"}, {"wood", "木造"}}, true},
      {"form_supervisor_authority", "建築士の登録先", "様式の括弧に入る登録先", {}, true},
      {"form_supervisor_number", "建築士の登録番号", "「第」「号」を除く番号", {}, true},
      {"form_supervisor_office", "建築士事務所名", "登録された事務所名", {}, true},
      {"form_supervisor_office_grade", "事務所の区分", "事務所登録の区分", {{"first", "一級"}, {"second", "二級"}, {"wood", "木造"}}, true},
      {"form_supervisor_office_prefecture", "事務所登録の都道府県", "例：神奈川県", {}, true},
      {"form_supervisor_office_number", "事務所登録番号", "「第」「号」を除く番号", {}, true},
      {"form_supervisor_postcode", "郵便番号", "例：231-0005", {}, true},
      {"form_supervisor_address", "所在地", "事務所に属していないときは本人の住所", {}, true},
      {"form_supervisor_phone", "電話番号", "様式に記載する連絡先", {}, true},
      {"form_supervisor_documents", "工事と照合する設計図書", "例：図面リスト（提出用）に掲げる図書（第二面 5ト）", {}, true},
      {"form_contractor_name", "氏名・名称", "代表工事施工者の氏名・名称", {}, true},
      {"form_contractor_office", "営業所名", "代表工事施工者の営業所", {}, true},
      {"form_contractor_license_authority", "建設業の許可の別", "様式の括弧に入る言葉（例：神奈川県知事 般-5）。許可が無い時は「なし」（第二面 6 ロ）", {}, true},
      {"form_contractor_license_number", "建設業の許可の番号", "「第」「号」を除く番号", {}, true},
      {"form_contractor_postcode", "郵便番号", "例：231-0005", {}, true},
      {"form_contractor_address", "所在地", "営業所の所在地", {}, true},
      {"form_contractor_phone", "電話番号", "営業所の連絡先", {}, true},
      {"form_building_above", "地上階数", "確認済みの階数（整数）", {}, true},
      {"form_building_below", "地下階数", "地下なしは 0", {}, true},
      {"form_building_other", "同一敷地の他の建築物の数", "他の建築物なしは 0", {}, true},
      // Lane formcheck1: 第三面 10・11 の「申請以外の部分」 and 13 の「他の建築物」 (the largest of them: 様式の注意 4⑲).
      {"form_building_other_area", "他の建築物の建築面積（㎡）", "同一敷地の他の建築物の合計（第三面 10 の申請以外の部分）", {}, true},
      {"form_building_other_floor", "他の建築物の延べ面積（㎡）", "同一敷地の他の建築物の合計（第三面 11 の申請以外の部分）", {}, true},
      {"form_building_other_height", "他の建築物の最高の高さ（m）", "2 以上ある時は最大の物（第三面 13 イ）", {}, true},
      {"form_building_other_above", "他の建築物の地上階数", "2 以上ある時は最大の物（第三面 13 ロ）", {}, true},
      {"form_building_other_below", "他の建築物の地下階数", "地下なしは 0（第三面 13 ロ）", {}, true},
      {"form_building_height", "建築物の最高の高さ（m）", "地盤面と算定対象を確認した値", {}, true},
      {"form_building_eaves", "最高の軒の高さ（m）", "地盤面と算定対象を確認した値", {}, true},
      {"form_building_floor_height", "居室の床の高さ（mm）", "最下階の居室の床の、直下の地面からの高さ（第四面 16）", {}, true},
      {"form_building_toilet", "便所の種類", "（第四面 17）", {{"flush", "水洗"}, {"vault", "くみ取り"}, {"vault_improved", "くみ取り（改良）"}}, true},
      // Lane formcheck1: 第四面 5・6 (様式の注意 5⑥・⑦): the person's reading; until given, the 案 of the inputs where there is one.
      {"form_building_main_structure", "主要構造部", "（第四面 5）",
       {{"fireproof", "耐火構造（防火上及び避難上支障がない主要構造部なし）"}, {"fireproof_part", "耐火構造（防火上及び避難上支障がない主要構造部あり）"},
        {"r108_4", "令第108条の4第1項第1号イ・ロの基準"}, {"quasi", "準耐火構造"}, {"ro1", "準耐火と同等（ロ―1）"},
        {"ro2", "準耐火と同等（ロ―2）"}, {"other", "その他"}}, true},
      {"form_building_article21_27", "建築基準法第21条・第27条の規定の適用", "（第四面 6）",
       {{"r109_5", "令第109条の5第1号の基準"}, {"proviso21", "法第21条第1項ただし書"}, {"r109_7", "令第109条の7第1項第1号の基準"},
        {"r110", "令第110条第1号の基準"}, {"other", "その他"}, {"not_applicable", "適用を受けない"}}, true},
      // Lane forms2: 第四面 7 (様式の注意 4⑧: 延焼防止建築物 = 令第136条の2第1号ロ, 準延焼防止建築物 = 同条第2号ロ). The person's
      // reading of 法第61条; until given, the 図面一式 writes the 案 of the fire inputs.
      {"form_building_article61", "建築基準法第61条の規定の適用", "（第四面 7）",
       {{"fireproof", "耐火建築物"}, {"fire_prevention", "延焼防止建築物"}, {"quasi_fireproof", "準耐火建築物"},
        {"quasi_fire_prevention", "準延焼防止建築物"}, {"other", "その他"}, {"not_applicable", "適用を受けない"}}, true},
      // Lane formcheck1: 第四面 8 ハ・ニ, 11 ハ〜ト, 18・19, 第五面 6 ロ・8, 第六面 4〜6.
      {"form_building_rooftop_storeys", "昇降機塔等の階の数", "階数に算入しない屋上部分がある時だけ（第四面 8 ハ）", {}, true},
      {"form_building_cellar_storeys", "地階の倉庫等の階の数", "階数に算入しない地階の倉庫などがある時だけ（第四面 8 ニ）", {}, true},
      {"form_building_article6_4", "確認の特例の適用（法第6条の4第1項）", "認定型式、又は第3号の建築物で建築士の設計の時は「有」（第四面 11 ハ）",
       {{"yes", "有"}, {"no", "無"}}, true},
      {"form_building_article6_4_item", "特例の建築物の区分（令第10条）", "「有」の時に、当たる号（第四面 11 ニ）",
       {{"1", "第1号"}, {"2", "第2号"}, {"3", "第3号"}, {"4", "第4号"}}, true},
      {"form_building_type_approval", "認定型式の認定番号", "令第10条第1号・第2号の時だけ。「第」「号」を除く（第四面 11 ホ）", {}, true},
      {"form_building_type_rules", "適合する一連の規定の区分", "令第10条第1号の時だけ（第四面 11 ヘ、令第136条の2の11第1号）",
       {{"i", "イ"}, {"ro", "ロ"}, {"ha", "ハ"}}, true},
      {"form_building_certified_parts", "認証型式部材等の認証番号", "認証型式部材等の時だけ（第四面 11 ト）", {}, true},
      {"form_building_special_ceiling", "特定天井（令第39条第3項）", "（第五面 6 ロ。どの階も同じ）", {{"yes", "有"}, {"no", "無"}}, true},
      {"form_building_matters", "建築物のその他必要な事項", "特に確認を受けようとする事項（第四面 18）", {}, true},
      {"form_building_remarks", "建築物の備考", "燃えしろ設計・高床式住宅の床下・火熱遮断壁等など（第四面 19）", {}, true},
      {"form_building_storey_matters", "階のその他必要な事項", "特に確認を受けようとする事項（第五面 8。どの階も同じ）", {}, true},
      {"form_building_calc_kind", "構造計算の区分", "構造計算で確かめた時だけ（第六面 5、令第81条）",
       {{"r81_1", "第1項各号の基準"}, {"r81_2_1_i", "第2項第1号イ"}, {"r81_2_1_ro", "第2項第1号ロ"}, {"r81_2_2_i", "第2項第2号イ"},
        {"r81_3", "第3項"}}, true},
      {"form_building_calc_standard", "構造計算基準の別", "特定構造計算基準・特定増改築構造計算基準の時だけ（第六面 4）",
       {{"special", "特定構造計算基準"}, {"special_extension", "特定増改築構造計算基準"}}, true},
      {"form_building_calc_program", "構造計算のプログラムの名称", "版まで。使っていない時は「なし」（第六面 6 イ）", {}, true},
      {"form_building_calc_program_kind", "構造計算のプログラムの区分", "（第六面 6 ロ）",
       {{"certified", "大臣の認定を受けたプログラム"}, {"other", "その他のプログラム"}}, true},
      {"form_building_calc_program_number", "プログラムの大臣認定番号", "認定を受けたプログラムの時だけ（第六面 6 ロ）", {}, true},
      {"form_building_ratio_site", "算定に使う敷地面積（㎡）", "法令上算入する敷地面積。両方の率で同じ面積を使う場合", {}, true},
      {"form_building_ratio_coverage", "建蔽率の基礎となる建築面積（㎡）", "特例軒等の取扱いを確認した値", {}, true},
      {"form_building_ratio_floor", "容積率の基礎となる延べ面積（㎡）", "不算入部分を控除した確認済みの値", {}, true},
      {"form_building_ratio_source", "建蔽率・容積率の確認資料", "面積・控除を確認した図書名など", {}, true},
      // Lane sheetnotes (docs/lanes/sheetnotes.md): what the model does not draw, for the 外部仕上表 (熊本 0-2) and the
      // ventilation table (熊本 0-8). Optional: each only when the person gives it.
      {"power_frequency", "電源周波数", "換気設備の表に書く（東日本 50 Hz・西日本 60 Hz。電力会社で確かめる）",
       {{"50", "50 Hz"}, {"60", "60 Hz"}}, true},
      {"ext_foundation", "外部仕上げ：基礎", "例：モルタル刷毛引き（外部仕上表）", {}, true},
      {"ext_soffit", "外部仕上げ：軒天", "例：ケイ酸カルシウム板 t6 EP（外部仕上表）", {}, true},
      {"ext_fascia", "外部仕上げ：破風・鼻隠し", "例：窯業系 破風板（外部仕上表）", {}, true},
      {"ext_gutter", "外部仕上げ：雨樋", "例：塩化ビニル製 半丸 105（外部仕上表）", {}, true},
      {"ext_shutter", "外部仕上げ：雨戸・シャッター", "例：アルミ製 雨戸（外部仕上表）", {}, true},
      {"ext_canopy", "外部仕上げ：庇", "例：ガルバリウム鋼板 t0.35（外部仕上表）", {}, true},  // lane reviewfix1
      {"ext_porch", "外部仕上げ：ポーチ", "例：磁器質タイル貼り（外部仕上表）", {}, true},
      {"ext_balcony", "外部仕上げ：ベランダ・バルコニー", "例：FRP 防水 トップコート仕上げ（外部仕上表）", {}, true},
  };
  addOtherPeople(list);
  return list;
  }();
  return fields;
}

OutlineWhen projectOutlineWhen(const std::string& key) {
  static const std::set<std::string> now = {
      "address", "region", "city_planning", "use_district", "fire_zone", "fire_zone2", "other_zones", "designated_coverage", "designated_far",
      "zone_straddle", "height_district_line", "height_limit", "wall_setback", "main_use", "structure", "structural_method"};
  static const std::set<std::string> known = {
      "project_name", "residence", "scenic_district", "bath_floor", "supply_water", "supply_hot_water", "supply_drainage", "supply_gas",
      "work_kind", "work_extent", "building_class", "architect_designed", "start_date", "finish_date", "source", "power_frequency"};
  if (now.count(key) || key.rfind("zone2_", 0) == 0 || key.rfind("zone_line_", 0) == 0) return OutlineWhen::Now;
  if (known.count(key) || key.rfind("ext_", 0) == 0) return OutlineWhen::Known;
  return OutlineWhen::Later;
}

bool projectOutlineAsked(const std::string& key, const std::map<std::string, std::string>& values) {
  const auto value = [&](const char* k) {
    const auto it = values.find(k);
    return it == values.end() ? std::string() : it->second;
  };
  if (key == "height_limit" || key == "wall_setback") {
    const std::string zone = value("use_district");
    return zone == "low_1" || zone == "low_2" || zone == "rural_residential";
  }
  if (key == "zone2_district" || key == "zone2_area" || key == "zone2_coverage" || key == "zone2_far") return value("zone_straddle") == "two";
  static const std::set<std::string> always = {"address", "city_planning", "use_district", "fire_zone", "designated_coverage",
                                               "designated_far", "zone_straddle", "main_use", "structure", "structural_method"};
  return always.count(key) > 0;
}

std::map<std::string, std::string> projectOutline(const Document& document) {
  std::map<std::string, std::string> out;
  const nlohmann::json j = nlohmann::json::parse(document.settings().projectOutline, nullptr, false);
  if (!j.is_object()) return out;
  for (const ProjectOutlineField& f : projectOutlineFields())
    if (j.contains(f.key) && j.at(f.key).is_string() && !j.at(f.key).get<std::string>().empty())
      out[f.key] = j.at(f.key).get<std::string>();
  return out;
}

std::string projectOutlineText(const std::string& key, const std::string& value) {
  for (const ProjectOutlineField& f : projectOutlineFields())
    if (f.key == key)
      for (const auto& [code, label] : f.choices)
        if (code == value) return label;
  return value;
}

namespace {
// docs/214: the project outline items as a stage 1 row.
PermitCheck projectOutlineCheck(const Document& document) {
  const auto given = projectOutline(document);
  std::string missing, done;
  for (const ProjectOutlineField& f : projectOutlineFields()) {
    // Form contacts and confirmed building dimensions are shown in the Word transfer review.
    if (f.key.compare(0, 5, "form_") == 0) continue;
    const auto explicitName = given.find("form_" + f.key + "_name");
    const auto it = explicitName == given.end() ? given.find(f.key) : explicitName;
    if (it == given.end()) {
      if (!f.optional) missing += (missing.empty() ? "" : "、") + f.label;  // docs/231: optional ones not counted
    } else {
      done += "\n" + f.label + "：" + projectOutlineText(it->first, it->second);
    }
  }
  if (given.empty())
    return {"計画概要の項目", "未入力", "建築主・地名地番・主要用途・工事種別など、モデルに無い項目を入れます。計画概要の表に出ます。", {}, true};
  return {"計画概要の項目", missing.empty() ? "入力済み" : "入力不足",
          (missing.empty() ? std::string("要る項目は全部入っています（代理者・工事施工者・住居表示・その他の区域・用途の区分・許可等は無い時は空のまま）。")
                           : "未入力：" + missing) + done, {}, !missing.empty()};
}
}  // namespace

std::string confirmedBuildingDiffers(const Document& document) {
  const auto given = projectOutline(document);
  const auto figure = [&](const char* key) -> std::optional<double> {
    const auto it = given.find(key);
    if (it == given.end()) return std::nullopt;
    char* end = nullptr;
    const double v = std::strtod(it->second.c_str(), &end);
    return end != it->second.c_str() && *end == '\0' ? std::optional<double>(v) : std::nullopt;
  };
  const auto height = figure("form_building_height"), eaves = figure("form_building_eaves"), above = figure("form_building_above"),
             below = figure("form_building_below");
  if (!height && !eaves && !above && !below) return {};
  const ShadowMeasure m = shadowMeasure(document);
  std::string out;
  const auto say = [&](const std::string& line) { out += (out.empty() ? "" : "\n") + line; };
  const auto heights = [&](const char* name, const std::optional<double>& confirmed, const std::optional<double>& mm) {
    if (confirmed && mm && *mm > 0 && std::abs(*confirmed * 1000.0 - *mm) > 10.0)
      say(std::string(name) + "：確認した値 " + number(*confirmed, 3) + " m、今のモデル " + number(*mm / 1000.0, 3) + " m（" + m.groundName + "から）");
  };
  heights("最高の高さ", height, m.heightMm);
  heights("最高の軒の高さ", eaves, m.eaveMm);
  if (above && m.storeys > 0 && std::abs(*above - m.storeys) > 0.5)
    say("地上階数：確認した値 " + number(*above, 0) + "、今のモデル " + std::to_string(m.storeys));
  if (const auto floors = buildingStoreys(document); below && !floors.empty()) {  // lane codereview4
    const auto under = std::count_if(floors.begin(), floors.end(), [&](const FloorLevel& l) { return levelIsBasement(document, l); });
    if (std::abs(*below - static_cast<double>(under)) > 0.5) say("地下階数：確認した値 " + number(*below, 0) + "、今のモデル " + std::to_string(under));
  }
  return out.empty() ? out : out + "\n申請書には確認した値を書きます。モデルを変えた後なら、計画概要で値を確かめて入れ直します。";
}

// docs/390: regionCheck is in Region.cpp (docs/lanes/region-layers.md).

std::vector<PermitCheck> permitSiteChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto confirmed = [&] {
    // Lane codereview3: the heights and storeys confirmed for the application, against the model as it is now: the house raised after
    // that kept the old figures on the form without a word.
    if (const std::string differs = confirmedBuildingDiffers(document); !differs.empty())
      out.push_back({"申請書の高さ・階数（確認した値）", "要確認", differs, {}, true});
  };
  const auto& settings = document.settings();
  const auto& site = settings.siteBoundary;
  const auto metres = [](double mm) { return number(mm / 1000.0, 3) + " m"; };
  std::optional<SiteBoundaryGeometry> geometry;
  if (!site) {
    out.push_back({"敷地境界", "未入力", "敷地の閉じた折れ線か水平面を登録します。まだ無い時は、線か矩形で敷地の形を描いて閉じ、それを選びます。", {}, true});
  } else if (auto g = document.siteBoundaryGeometry(site->outline); !g) {
    out.push_back({"敷地境界", "要再照合", g.error(), {site->outline}, true});
  } else {
    geometry = *g;
    std::string points;
    for (const gp_Pnt& p : geometry->vertices) points += " (" + number(p.X(), 1) + ", " + number(p.Y(), 1) + ")";
    out.push_back({"敷地境界", "入力済み",
                   "敷地境界 " + number(geometry->outlineAreaMm2 / 1e6, 3) + " m²" +
                       (geometry->setbackMm2 > 0 ? "（敷地面積 " + number(geometry->areaMm2 / 1e6, 3) + " m²：法42条2項道路の後退部分 " +
                                                       number(geometry->setbackMm2 / 1e6, 3) + " m² を除く）"
                                                 : std::string()) +
                       "\n確認資料 " + site->source + "\n頂点" + points,
                   {site->outline}});
  }
  if (const auto& north = settings.siteNorth)
    out.push_back({"真北", "入力済み",
                   "モデルの +Y から時計回り " + number(north->angle, 6) + "°\n確認資料 " + north->source + "\n確認日 " +
                       north->checkedOn,
                   {}});
  else
    out.push_back({"真北", "未入力", "真北の角度と確認資料・日付を入力します。", {}, true});
  if (!geometry) {
    for (const char* item : {"道路・接道", "接地外周・高さ", "用途地域の区分"})
      out.push_back({item, "敷地境界待ち", "敷地境界を登録すると入力できます。", {}});
    for (PermitCheck& c : porchSiteChecks(document)) out.push_back(std::move(c));  // docs/lanes/porch.md (no site needed)
    for (PermitCheck& c : siteOrdinanceChecks(document)) out.push_back(std::move(c));  // docs/lanes/region2.md
    for (PermitCheck& c : districtSiteChecks(document)) out.push_back(std::move(c));  // lane district
    out.push_back(regionCheck(document));  // docs/390
    confirmed();
    out.push_back(projectOutlineCheck(document));  // the last row, as below (the panel reads it)
    return out;
  }
  if (!site->road) {
    out.push_back({"道路・接道", "未入力", "道路側の辺と確認資料・寸法を入力します。", {}, true});
  } else if (!document.siteRoadsOnOutline(*geometry)) {
    out.push_back({"道路・接道", "要再照合", "道路側の辺が変わりました。", {}, true});
  } else {
    // docs/369: every road of the site (a corner site has more than one).
    const auto roads = document.siteRoadEdges(*geometry);
    bool partial = false;
    std::string details;
    int n = 0;
    for (const auto& r : roads) {
      const auto& road = *r.road;
      partial = partial || road.kind.empty() || road.widthMm <= 0 || road.frontageMm <= 0;
      details += std::string(details.empty() ? "" : "\n") + (roads.size() > 1 ? "道路 " + std::to_string(++n) + "：" : "") +
                 "種別 " + (road.kind.empty() ? std::string("未入力") : road.kind) + "\n幅員 " +
                 (road.widthMm > 0 ? metres(road.widthMm) : std::string("未入力")) + "　接道長 " +
                 (road.frontageMm > 0 ? metres(road.frontageMm) : std::string("未入力"));
      // Lane auditfix1 (A-3): the road surface's height, and the study's slant against it.
      const RoadSurface surface = roadSurfaceOf(document, road);
      if (surface.zMm)
        details += "\n路面の中心の高さ Z " + number(*surface.zMm, 0) + " mm" + (surface.fromStudy ? "（高さの検討の道路の高さから）" : "");
      if (const std::string issue = roadSurfaceIssue(document, road); !issue.empty()) {
        details += "\n" + issue;
        partial = true;
      }
      details += "\n確認資料 " + road.source;
    }
    const std::string touching = roadContactIssue(roads);  // lane lawsafe1
    if (!touching.empty()) details += "\n" + touching;
    out.push_back({"道路・接道", partial ? "入力不足" : !touching.empty() ? "要確認" : "入力済み", details, {}, partial || !touching.empty()});
  }
  if (!site->ground) {
    out.push_back({"接地外周・高さ", "未入力", "建物の接地外周を選び、基準点と測点の高さを入力します。", {}, true});
  } else {
    const auto& ground = *site->ground;
    const auto placement = document.checkSiteGroundPlacement(ground);
    const auto report = document.siteGroundReport(ground);
    if (!placement || !report) {
      out.push_back({"接地外周・高さ", "要再照合", !placement ? placement.message() : report.error(), {ground.outline}, true});
    } else {
      const bool linked = ground.placement.has_value();
      out.push_back({"接地外周・高さ", linked ? "参考値あり" : "建物未関連",
                     "参考平均 " + metres(report->averageMm()) + "（基準点 " + ground.datum + "）\n確認資料 " + ground.source +
                         (linked ? "" : "\n参考平均はこのまま使えます。「関連する建物」を選ぶと、建物を動かした時に測点の照合をやり直すよう知らせます（木造架構を作ると、その架構に自動で関連付けます）。"),
                     {ground.outline}, !linked});
    }
  }
  const Object* outline = document.find(site->outline);
  const auto value = [&](const char* key) {
    if (!outline) return std::string();
    const auto it = outline->attributes.find(key);
    return it == outline->attributes.end() ? std::string() : it->second;
  };
  const std::string zone = value("use_zone");
  if (zone.empty()) {
    out.push_back({"用途地域の区分", "未入力", "住居系・工業系・商業系（指定なしを含む）のどれかと確認資料を入れます。", {}, true});
  } else {
    const std::string name = zone == "residential" ? "住居系" : zone == "industrial" ? "工業系" : "商業系・指定なし";
    out.push_back({"用途地域の区分", "入力済み", name + "\n確認資料 " + value("use_zone_source"), {}});
  }
  // docs/369 (A8-4): the site plan's drainage and retaining walls.
  {
    const auto drainage = siteDrainageCheck(document);
    out.push_back({"配置図の排水・擁壁", drainage.state, drainage.details, {}, drainage.attention});
  }
  for (PermitCheck& c : siteFenceChecks(document)) out.push_back(std::move(c));  // docs/lanes/fence.md
  for (PermitCheck& c : porchSiteChecks(document)) out.push_back(std::move(c));  // docs/lanes/porch.md
  for (PermitCheck& c : siteOrdinanceChecks(document)) out.push_back(std::move(c));  // docs/lanes/region2.md
  for (PermitCheck& c : districtSiteChecks(document)) out.push_back(std::move(c));  // lane district
  out.push_back(regionCheck(document));  // docs/390
  // Lane auditfix2 (審査の目 A-8): the 付近見取図 (施行規則 第1条の3 第1項 表一（い）; 新3号 keeps it: 第5項第2号 表二).
  if (vicinityMapOf(document))
    out.push_back({"付近見取図", "入力済み", "位置が入っています。図面一式と建築計画概要書の第三面に描きます（方位・道路・目標となる地物が読めるかは図で確かめます）。", {}});
  else
    out.push_back({"付近見取図", "未入力",
                   "位置が入っていないので、図面一式に付近見取図が入りません。申請 › 敷地・配置図 › 付近見取図の位置 で入れます（AI は set_vicinity_map）。"
                   "申請に要る図書です（施行規則 第1条の3 第1項 表一（い）。新3号の一戸建ての住宅でも省けません：同 第5項第2号 表二）。",
                   {}, true});
  confirmed();
  out.push_back(projectOutlineCheck(document));
  return out;
}

std::vector<PermitCheck> permitRoomChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto data = roomOpeningInputs(document);
  const auto settled = [](const std::string& state) {
    return state == "参考値内" || state == "対象外" || state == "換気設備";
  };
  for (const auto& entry : data.rooms) {
    const RoomDaylightCheck check = roomDaylightCheck(entry);
    const std::string name = entry.room.name + (entry.room.level.empty() ? std::string() : "（" + entry.room.level + "）");
    std::string details = "採光：" + check.daylightText + "\n換気：" + check.ventilationState + "　" + check.ventilationText +
                          "\n機械換気：" + check.mechanicalState + "　" + check.mechanicalText;
    // docs/lanes/permit-gaps.md: what to do, in words, and the walls to go to (the row selects them).
    std::vector<ObjectId> targets{entry.room.id};
    std::string lacking;
    const bool daylightOpen = check.daylightState == "未評価" && entry.factorsMissing > 0;
    const bool ventilationOpen = check.ventilationState == "未評価" && entry.ventilationMissing > 0;
    if (daylightOpen || ventilationOpen)
      for (const std::size_t i : entry.openingIndices) {
        const OpeningRow& o = data.openings[i];
        if (!((daylightOpen && o.daylightFactor < 0 && o.noDaylight.empty()) || (ventilationOpen && o.ventilationM2 < 0))) continue;
        lacking += (lacking.empty() ? "" : "・") + o.mark + "（" + o.hostName + "）";
        if (std::find(targets.begin(), targets.end(), o.host) == targets.end()) targets.push_back(o.host);
      }
    if (!lacking.empty())
      details += "\nすること：外気に面する開口 " + lacking +
                 " の壁を選び、プロパティの開口の「採光係数」「換気」で値と根拠を入れます（AI では set_opening_daylight）。";
    if (const std::string text = noDaylightText(entry, data.openings); !text.empty()) details += "\n" + text + "。";
    if (const std::string text = wholeDoorText(entry, data.openings); !text.empty())  // lane reviewfix1
      details += "\n" + text + "。すること：扉の壁を選び、プロパティの開口の「ガラス」に面積を入れます（AI では set_opening_daylight の glass_m2）。";
    if (!entry.innerIndices.empty()) {
      std::string inner;
      for (const std::size_t i : entry.innerIndices) inner += (inner.empty() ? "" : "・") + data.openings[i].mark;
      details += "\n外気に面しない開口（室の中の戸など。数えない）：" + inner +
                 "。ふすま・障子などで隣の室と一続きの時は、室のプロパティの「一続きの室」で選ぶと合わせて照らします（法 28 条 4 項）。";
    }
    // Lane auditfix2 (A-2): a unit short of what its rooms need is the row's own state, not only in its words.
    const bool airShort = check.mechanicalState == "参考値を外れる";
    // Lane codereview3: nor is it 参考値内 while the air is not worked out: the window's or the unit's state is the row's.
    const bool airOpen = !check.mechanicalState.empty() && !settled(check.mechanicalState);
    // Lane lawsafe1 (令第20条の2第一号ロ(1)): V = 20 Af / N, N at most 10: 「換気設備」 alone does not say its airflow is enough.
    std::string equipment;
    if (entry.room.ventilation == "equipment" && entry.room.counted &&
        (entry.room.daylightKind == "dwelling" || entry.room.daylightKind == "other")) {
      const double af = (entry.room.centreArea + entry.pairedFloor - 20.0 * (entry.ventilationArea + entry.pairedVentilation)) / 1e6;
      if (af > 1e-9) {
        const double least = 2.0 * af;
        const bool known = entry.ventilationMissing + entry.pairedVentilationMissing == 0 && entry.pairedName.empty();
        equipment = known && entry.room.fanM3h > 0 && entry.room.fanM3h + 1e-9 < least ? "参考値を外れる" : "要確認";
        details += "\n換気設備の量（令第20条の2第一号ロ(1)、20×Af÷N）：少なくとも " + number(least, 1) +
                   " m³/h（N＝10 の時）。N は 1 人当たりの面積です。すること：使う人数から N を決め、換気設備の量を確かめます。";
        if (entry.ventilationMissing + entry.pairedVentilationMissing > 0)
          details += "換気の面積が未入力の窓は数えていません（入れると必要な量が減ります）。";
      }
    }
    std::string state = check.daylightState;
    if (settled(state)) {
      if (airShort) state = "換気 参考値を外れる";
      else if (!settled(check.ventilationState)) state = "換気 " + check.ventilationState;
      else if (airOpen) state = "機械換気 " + check.mechanicalState;
      else if (!equipment.empty()) state = "換気 " + equipment;
    }
    out.push_back({name, state, details, targets,
                   airShort || airOpen || !equipment.empty() || !settled(check.daylightState) || !settled(check.ventilationState)});
  }
  if (data.rooms.empty()) out.push_back({"居室", "未入力", "室がありません。", {}, true});
  if (!data.unmatched.empty())
    out.push_back({"室に入らない開口", "要確認", std::to_string(data.unmatched.size()) + " 個の開口が、どの室にも入りません。", {}, true});
  for (auto& c : permitRoomLawChecks(document)) out.push_back(std::move(c));  // docs/368
  for (auto& c : toiletRoomChecks(document)) out.push_back(std::move(c));  // docs/lanes/fixtures.md (令第28条)
  for (auto& c : bayWindowDaylightChecks(document)) out.push_back(std::move(c));  // docs/lanes/baywindow.md
  return out;
}

namespace {
// The storeys' floor levels ("1FL", "2FL" ...), low to high.
std::vector<FloorLevel> floorLevels(const Document& document) {
  std::vector<FloorLevel> out;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name)) out.push_back(l);  // lane bugfix5: 「1階」 too
  std::stable_sort(out.begin(), out.end(), [](const FloorLevel& a, const FloorLevel& b) { return a.elevation < b.elevation; });
  // Lane lawaudit1: one per storey (1FL and 「木造架構 1 1FL」 are the same one), as the 「階（レベル）」 row counts them:
  // a two-storey house with a frame's own levels was 「階数 4」, over 令第117条's 3.
  std::set<int> seen;
  out.erase(std::remove_if(out.begin(), out.end(), [&](const FloorLevel& l) {
              const int storey = floorLevelStorey(l.name);
              return storey != 0 && !seen.insert(storey).second;
            }), out.end());
  return out;
}
bool isHouse(const Document& document) {
  const auto outline = projectOutline(document);
  const auto use = outline.find("main_use");
  // Lane codereview2: 「共同住宅」 is a 特殊建築物 (法別表第一（い）欄（二）), and a house with a shop or an office may be one.
  if (use == outline.end() || use->second.find("住宅") == std::string::npos) return false;
  for (const char* other : {"共同住宅", "兼", "併用", "店舗", "事務所"})
    if (use->second.find(other) != std::string::npos) return false;
  return true;
}
}  // namespace

// 令116条の2第1項第1号: a 居室 whose windows' daylight area (令20条) is under 1/20 of its floor. The factors given on
// the openings, else the ones worked out from the model (daylightFactorEstimates); a room whose windows reach
// 1/20 even so is not one; one that cannot be told is named.
WindowlessRooms daylightWindowlessRooms(const Document& document) {
  WindowlessRooms out;
  std::string &windowless = out.windowless, &unknown = out.unknown;
  const auto habitable = [](const RoomRow& r) { return r.daylightKind == "dwelling" || r.daylightKind == "other"; };
  const RoomOpeningInputs inputs = roomOpeningInputs(document);
  std::map<std::string, double> estimated;
  for (const DaylightFactorEstimate& e : daylightFactorEstimates(document))
    if (e.factor >= 0) estimated[e.openingId] = e.factor;
  for (const RoomOpeningInput& entry : inputs.rooms) {
    if (!habitable(entry.room)) continue;
    const double floor = entry.room.centreArea;  // lane lawsafe1: 床面積 by the walls' centre lines (令2条1項3号), as 法28条's row
    double area = 0;
    bool missing = false;
    for (const std::size_t i : entry.openingIndices) {
      if (i >= inputs.openings.size()) continue;
      const OpeningRow& o = inputs.openings[i];
      if (!o.noDaylight.empty()) continue;  // smallfix5: a door without glass
      double f = o.daylightFactor;
      if (f < 0) {
        const auto it = estimated.find(o.openingId);
        if (it == estimated.end()) {
          missing = true;
          continue;
        }
        f = it->second;
      }
      area += o.daylightMm2() * std::min(f, 3.0);
    }
    area += skylightDaylight(document, entry.room.id, entry.room.name);  // docs/lanes/roofparts1.md
    if (floor > 0 && area >= floor / 20 - 1e-6) continue;
    (missing || floor <= 0 ? unknown : windowless) += std::string((missing || floor <= 0 ? unknown : windowless).empty() ? "" : "、") +
                                                      entry.room.name;
  }
  return out;
}

std::vector<PermitCheck> permitRoomLawChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto rooms = roomSchedule(document).rows;
  const auto habitable = [](const RoomRow& r) { return r.daylightKind == "dwelling" || r.daylightKind == "other"; };
  // 令21条: 2.1 m or more, from the floor (the average where it differs).
  {
    std::string low, missing, sloped, undecided, unread;
    std::vector<ObjectId> ids;
    int count = 0;
    for (const RoomRow& r : rooms) {
      if (r.daylightKind.empty() && !isVoidRoom(r.name, r.use)) {  // lane lawsafe1: it may be a 居室: said, not left out
        undecided += (undecided.empty() ? "" : "、") + r.name;
        ids.push_back(r.id);
      }
      if (!habitable(r)) continue;
      ++count;
      const double height = r.ceilingSloped ? r.ceilingAverage : r.ceilingHeight;  // lane lawsafe1: not rounded up to 2.1 m
      if (!r.ceilingProblem.empty()) {  // lane lawsafe1
        unread += (unread.empty() ? "" : "、") + r.name + "（" + r.ceilingProblem + "）";
        ids.push_back(r.id);
      } else if (height <= 0) {
        missing += (missing.empty() ? "" : "、") + r.name;
        ids.push_back(r.id);
      } else if (height < 2100 - 1e-6) {
        low += (low.empty() ? "" : "、") + r.name + "（" + (r.ceilingSloped ? "勾配天井の平均 " : "") +
               std::to_string(static_cast<long long>(std::floor(height + 1e-6))) + " mm）";
        ids.push_back(r.id);
      }
      if (r.ceilingSloped)  // lane nobori4
        sloped += (sloped.empty() ? "" : "、") + r.name + "（平均 " + std::to_string(std::llround(r.ceilingHeight)) + " mm、" +
                  std::to_string(std::llround(r.ceilingLowest)) + "〜" + std::to_string(std::llround(r.ceilingHighest)) + " mm）";
    }
    const std::string state = count == 0 ? "未入力" : !low.empty() ? "規定外" : !missing.empty() || !unread.empty() ? "未入力" : !undecided.empty() ? "未評価" : "参考値内";
    std::string details = count == 0 ? "居室（採光の区分を住宅等の居室・その他の居室にした室）がありません。"
                                     : "居室 " + std::to_string(count) + " 室の天井の高さを 2.1 m 以上と照らしました。";
    if (!low.empty()) details += "\n2.1 m 未満：" + low;
    if (!missing.empty()) details += "\n天井高の入力が無い室：" + missing;
    if (!unread.empty())
      details += "\n勾配天井の平均の高さを出せない室：" + unread + "\nすること：室の上に屋根を架ける・壁を閉じる。勾配天井でなければ、室のプロパティで平らな天井にして天井高を入れます。";
    if (!undecided.empty())
      details += "\n居室の区分が決まっていないので照らしていない室：" + undecided + "。室のプロパティの「居室の区分」を入れます。";
    // lane nobori4: the rooms with a sloped ceiling use the average worked out from it (not the height typed in).
    if (!sloped.empty()) details += "\n勾配天井の室（屋根なりの天井の下の容積÷床面積を平均の高さとした）：" + sloped;
    details += "\n一室で天井の高さが違う所（勾配天井など）は平均の高さによります。ここでは室に入れた天井高を使っています（令第21条、e-Gov 2026-11-30 確認）。";
    out.push_back({"居室の天井の高さ", state, details, ids, state != "参考値内"});
  }
  // 令128条の4第4項・第128条の5第6項: a house of 2 or more storeys: a room with fire (こんろ…) below its top floor; its
  // walls and ceiling by the materials' fire class, or 告示225号 (docs/lanes/fire.md, FireEnvelope.cpp).
  out.push_back(interiorFireCheck(document));
  // Lane smoke2 (docs/lanes/smoke2.md): 排煙上の無窓居室 (令116条の2第1項第二号), 排煙設備 (令126条の2), 内装 (令128条の3の2).
  for (auto& c : smokeWindowlessChecks(document)) out.push_back(std::move(c));
  out.push_back(sitePassageCheck(document));  // lane refcompare1: 敷地内の通路 (令127・128条)
  // 令117条: the evacuation section (令126条 the handrails of balconies on the 2nd floor or above ...) applies only to
  // 法別表第1 (い)(1)-(4) buildings, 3 storeys or more, a floor with a 居室 without windows of 1/20 for daylight
  // (令116条の2第1項第1号), or over 1,000 m².
  {
    const auto floors = buildingStoreys(document);  // lane lawaudit1: not RFL nor a loft's floor
    const auto second = std::find_if(floors.begin(), floors.end(), [](const FloorLevel& l) { return floorLevelStorey(l.name) >= 2; });
    const AreaTable areas = areaTable(document);
    const double total = areas.legalTotal / 1e6;
    const bool areaKnown = legalFloorKnown(areas);  // lane lawsafe1: not a part of the storeys as the whole
    const bool house = isHouse(document);
    const auto [windowless, unknown] = daylightWindowlessRooms(document);  // 令116条の2第1項第1号
    std::vector<std::string> reasons;
    const auto outline = projectOutline(document);  // lane struct1: a use not written is not 「住宅でない」
    const bool useOpen = !house && (!outline.count("main_use") || outline.at("main_use").empty());
    if (!house) reasons.push_back(useOpen ? "主要用途が未入力（特殊建築物かを確かめる）" : "主要用途が住宅でない（特殊建築物かを確かめる）");
    if (floors.size() >= 3) reasons.push_back("階数 " + std::to_string(floors.size()));
    if (total > 1000) reasons.push_back("延べ面積 1,000 m² 超");
    char area[64];
    std::snprintf(area, sizeof area, "%.2f", total > 0 ? permitTotalFloorArea(document, areas) : total);  // lane hlast (見12)
    if (!windowless.empty()) reasons.push_back("採光に有効な窓が床面積の1/20未満の居室：" + windowless);
    // Lane codereview3: no 居室 to look at (no room, or none said to be one or not) is not 「どの居室も」.
    std::string undecided;
    int habitableRooms = 0;
    for (const RoomRow& r : rooms) {
      if (r.daylightKind == "dwelling" || r.daylightKind == "other") ++habitableRooms;
      else if (r.daylightKind.empty()) undecided += (undecided.empty() ? "" : "、") + r.name;
    }
    if (reasons.empty() && (habitableRooms == 0 || !undecided.empty())) {
      out.push_back({"避難施設の規定（令第5章第2節）", "未評価",
                     habitableRooms == 0 && undecided.empty()
                         ? "居室がまだ無いので、令第117条で当たるか（採光に有効な窓が床面積の1/20未満の居室があるか）を決められません。室を作ります。"
                         : "居室の区分が決まっていない室（" + undecided + "）があるので、令第117条で当たるか（採光に有効な窓が床面積の1/20未満の居室が"
                           "あるか）を決められません。室のプロパティの「居室の区分」か、計画概要の主要用途を入れます。",
                     {}, true});
    } else if (reasons.empty() && unknown.empty() && areaKnown) {
      out.push_back({"避難施設の規定（令第5章第2節）", "対象外",
                     "住宅・階数 " + std::to_string(floors.size()) + "・延べ面積 " + area +
                         " m²・どの居室も採光に有効な窓が床面積の1/20以上（係数は入れた値、無い所はモデルから求めた値）なので、令第117条により第5章第2節（廊下・階段・"
                         "屋上広場等の手すり 令第126条など）は当たりません（e-Gov 2026-11-30 確認）。",
                     {}});
    } else {
      std::string why;
      for (const auto& r : reasons) why += (why.empty() ? "" : "、") + r;
      if (!unknown.empty())
        why += std::string(why.empty() ? "" : "、") + "採光補正係数が分からず、窓が床面積の1/20以上かを決められない居室：" + unknown;
      if (!areaKnown)
        why += std::string(why.empty() ? "" : "、") + "床面積を読めない階があり、延べ面積が 1,000 m² を超えるかを決められない（壁の囲いを閉じます）";
      out.push_back({"避難施設の規定（令第5章第2節）", useOpen && reasons.size() == 1 && areaKnown ? "未評価" : "要確認",
                     "令第117条で当たるかもしれません：" + why +
                         "。当たる時は、2階以上のバルコニー等の周りに高さ 1.1 m 以上の手すり壁・さく・金網（令第126条）などを照らします。",
                     {}, true});
      // docs/397 (A7-3): 令第126条 第1項 (e-Gov 2026-11-30): the balconies on the 2nd floor or above, their parapets or
      // rails 1.1 m high or more (from each balcony's floor).
      if (second != floors.end()) {
        std::vector<ObjectId> low, without, reshaped;
        int upper = 0;
        std::string lines;
        for (const Object& o : document.objects()) {
          if (attribute(o, "kind") != "balcony") continue;
          const nlohmann::json b = nlohmann::json::parse(attribute(o, "balcony"), nullptr, false);
          if (!b.is_object()) continue;
          // Lane lawsafe1: moved up or down or squashed by hand (as Modeler::balconyParts tells): its kept sizes are not its own.
          const auto kept = [&](const char* key) -> std::optional<double> {
            if (!b.contains(key) || !b.at(key).is_array() || b.at(key).size() != 3 || !b.at(key)[2].is_number()) return std::nullopt;
            return b.at(key)[2].get<double>();
          };
          const auto z0 = kept("min"), z1 = kept("max");
          const Bnd_Box box = z0 && z1 && !o.shape.IsNull() ? geom::exactBounds(document.worldShape(o)) : Bnd_Box();
          if (!box.IsVoid() && (std::abs(box.CornerMin().Z() - *z0) > 0.5 || std::abs(box.CornerMax().Z() - *z1) > 0.5)) {
            if (box.CornerMax().Z() < second->elevation - 500.0) continue;
            ++upper;
            reshaped.push_back(o.id);
            lines += "\n" + o.name + "：手で上下に動かしたか高さを変えたので、手すりの高さを読めない（バルコニーを作り直すか、1,100 mm 以上を確かめます）";
            continue;
          }
          if (b.value("top", 0.0) < second->elevation - 500.0) continue;  // below the 2nd floor
          ++upper;
          const std::string rail = b.value("rail", std::string("wall"));
          const double height = b.value("rail_height", 1100.0);
          if (rail == "none") {
            without.push_back(o.id);
            lines += "\n" + o.name + "：手すりが無い";
          } else if (height < 1100.0 - 1e-6) {
            low.push_back(o.id);
            lines += "\n" + o.name + "：手すりの高さ " + besideLimitMm(height, 1100.0, true) + " mm（1,100 mm 未満）";
          }
        }
        if (upper > 0) {
          std::vector<ObjectId> targets = low;
          targets.insert(targets.end(), without.begin(), without.end());
          const std::string state = !targets.empty() ? "規定外" : !reshaped.empty() ? "要確認" : "参考値内";
          targets.insert(targets.end(), reshaped.begin(), reshaped.end());
          out.push_back({"バルコニー等の手すり（令第126条）", state,
                         "2階以上のバルコニー " + std::to_string(upper) + " 個の周りの手すり壁・さく・金網を高さ 1.1 m 以上と照らしました"
                         "（令第126条第1項、e-Gov 2026-11-30 確認。第5章第2節が当たる時の規定）。" +
                             (targets.empty() ? std::string("どれも 1.1 m 以上です。") : lines),
                         targets, !targets.empty()});
        }
      }
    }
  }
  return out;
}

std::optional<double> lowestFloorHeightOf(const Document& document) {
  const auto floors = floorLevels(document);
  std::optional<double> gl;
  for (const FloorLevel& l : document.settings().levels)
    if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) gl = l.elevation;
  if (floors.empty() || !gl || floors.front().elevation <= *gl) return std::nullopt;
  return floors.front().elevation - *gl;
}

PermitCheck permitFloorHeightCheck(const Document& document) {
  const auto floors = floorLevels(document);
  // docs/369: a frame's own ground level too ("木造架構 1 GL"), as everywhere else (isGroundLevelName).
  const FloorLevel* gl = nullptr;
  for (const FloorLevel& l : document.settings().levels)
    if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) gl = &l;
  bool slab = false, strip = false;
  for (const Object& o : document.objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end()) slab |= k->second == "foundation_slab", strip |= k->second == "foundation_footing";
  const std::string law = "（令第22条、e-Gov 2026-11-30 確認）";
  if (slab && strip)  // lane lawsafe1: a slab under one part covers that part only
    return {"最下階の居室の床の高さ・防湿", "要確認",
            "べた基礎と布基礎があります。床下をコンクリートで覆わない部分は、床の高さ 45 cm 以上と換気孔が要ります。その部分の居室を確かめます" + law + "。", {}, true};
  if (slab)
    return {"最下階の居室の床の高さ・防湿", "対象外",
            "床下をコンクリートで覆うべた基礎なので、床の高さ 45 cm・換気孔の規定は当たりません" + law + "。", {}};
  if (floors.empty() || !gl)
    return {"最下階の居室の床の高さ・防湿", "未入力", "レベル「GL」と「1FL」から床の高さを照らします" + law + "。", {}, true};
  const double height = floors.front().elevation - gl->elevation;
  const bool ok = height >= 450 - 1e-6;
  // Lane lawsafe1: a 居室 there whose own floor is lower (室の「床の高さ（FL から）」).
  std::string lowered;
  std::vector<ObjectId> loweredIds;
  if (ok)
    for (const RoomRow& r : roomSchedule(document).rows) {
      if ((r.daylightKind != "dwelling" && r.daylightKind != "other") || std::abs(r.at.Z() - floors.front().elevation) > 1.0) continue;
      const double own = height + r.floorOffset.value_or(0.0);
      if (own >= 450 - 1e-6) continue;
      lowered += (lowered.empty() ? "" : "・") + r.name + " " + std::to_string(static_cast<long long>(std::floor(own + 1e-6))) + " mm";
      loweredIds.push_back(r.id);
    }
  const std::string floorLine = "木造の床：" + (lowered.empty() ? std::string() : "床を下げた居室は GL から " + lowered + "で 45 cm に足りない、") +
                                floors.front().name + " は GL から " + besideLimit(height, 450.0, 0, !ok) +
                                " mm（直下の地面から床の上面まで " + (ok ? "45 cm 以上" : "45 cm 未満") + "。直下の地面は GL として照らしました）。";
  // docs/397 (A7-2): the outer walls' underfloor ventilation as given (構造・材料の入力 › 構造の仕様).
  const StructuralSpecs specs = structuralSpecsOf(document);
  std::string vent;
  bool ventOk = false, ventGiven = !specs.underfloorVent.empty();
  if (specs.underfloorVent == "vents") {
    const bool spacing = specs.ventSpacingMm > 0 && specs.ventSpacingMm <= 5000 + 1e-6;
    const bool area = specs.ventAreaCm2 >= 300 - 1e-6;
    ventOk = spacing && area && specs.rodentGuard;
    vent = "換気孔：" + underfloorVentText(specs) + (spacing ? "" : "（間隔は 5 m 以下）") + (area ? "" : "（1 か所 300 cm² 以上）") +
           (specs.rodentGuard ? "" : "（ねずみの侵入を防ぐ設備が要る）");
  } else if (specs.underfloorVent == "packing") {
    const bool area = specs.packingCm2PerM >= 60 - 1e-6;
    ventOk = area && specs.rodentGuard;
    vent = "基礎パッキン：" + underfloorVentText(specs) + (area ? "" : "（1 m あたり 60 cm² 以上）") +
           (specs.rodentGuard ? "" : "（ねずみの侵入を防ぐ設備が要る）") +
           "。令第22条の「壁の長さ 5 m 以下ごとに 300 cm² 以上」を 1 m あたり 60 cm² 以上と読み替えて照らしました。"
           "読み替えは本文ではなく扱いなので、確認検査機関に確かめます";
  } else if (specs.underfloorVent == "airtight") {  // lane sheetnotes: 基礎断熱, no vents
    ventOk = false;
    vent = "気密パッキン（基礎断熱）：床下に換気孔を設けません。令第22条ただし書き（床下をコンクリート等で覆う場合）に当たるかを"
           "確かめます（べた基礎・土間コンクリートなど）";
  } else {
    vent = "外壁の床下部分の換気孔（壁の長さ 5 m 以下ごとに 300 cm² 以上、ねずみの侵入を防ぐ設備）が未入力です。"
           "構造・材料の入力の「構造の仕様」で、換気孔か基礎パッキンを入れます";
  }
  const std::string state = !ok ? "規定外" : !ventGiven ? "要確認" : !ventOk ? "規定外" : !lowered.empty() ? "要確認" : "参考値内";
  if (!lowered.empty()) vent = "床を下げた居室の床下をコンクリートなどで覆うか、床を上げます。\n" + vent;
  return {"最下階の居室の床の高さ・防湿", state, floorLine + "\n" + vent + law + "。", loweredIds, state != "参考値内"};
}

namespace {
std::vector<PermitCheck> permitChecksMade(const Document& document, int stage) {
  static const char* const names[] = {"permit stage ?", "permit stage 1", "permit stage 2", "permit stage 3", "permit stage 4",
                                      "permit stage 5", "permit stage 6", "permit stage 7", "permit stage 8", "permit stage 9",
                                      "permit stage 10", "permit stage 11", "permit stage 12"};
  SBR_PROBE(names[stage >= 1 && stage <= 12 ? stage : 0]);  // lane perfprobe
  switch (stage) {
    case 1: return permitSiteChecks(document);
    case 2: return permitGridChecks(document);
    case 3: return permitPlanChecks(document);
    case 4: return permitRoomChecks(document);
    case 5: return permitStairChecks(document);
    case 6: return permitRoofChecks(document);
    case 7: return permitBraceChecks(document);
    case 8: return permitFoundationChecks(document);
    case 9: return permitEnergyChecks(document);
    case 10: return permitElevationChecks(document);
    case 11: return permitSetChecks(document);
    case 12: return permitOutputChecks(document);
    default: return {};
  }
}
}  // namespace

// Lane permitspeed: kept with the document while it is the same (Document::kept): the rows of a stage do not change unless
// the model does. Stage 12 reads the marks of stages 1-11 (人の確認): a mark given or taken makes it again, not the others.
std::vector<PermitCheck> permitStageRows(const Document& document, int stage) {
  return document.kept<std::vector<PermitCheck>>(
      "permit_stage_rows:" + std::to_string(stage),
      [&] {
        std::vector<PermitCheck> rows = permitChecksMade(document, stage);
        // Lane persona4 (U-05): the screen's rows (the 工程 panel reads these) without the AI's tools: 「（AI では …）」.
        for (PermitCheck& r : rows) r.details = withoutToolHints(std::move(r.details));
        // Lane codereview3: here, for the screen, the counts of stages 11 and 12 and the marks too (permitChecks alone had it).
        // Lane otherlaw2: off the 壁量の道 (a building that needs an allowable-stress calculation, or a structural calculation
        // recorded: StructureRoute, OtherLaws.h) the structure rows say 参考, never 参考値内・規定外・要確認; the stage begins
        // with the route's own row. Stage 7: 耐力壁・N値・柱の小径; stage 8: the 横架材 rows.
        if (stage == 7 || stage == 8) {
          const StructureRouteState route = structureRoute(document);
          if (route.reference()) {
            bool any = false;
            for (PermitCheck& r : rows) {
              if (stage == 8 && r.item.find("横架材") == std::string::npos && r.item.find("柱を受ける梁") == std::string::npos) continue;
              r.state = "参考";
              r.attention = false;
              any = true;
            }
            if (any || stage == 7)
              rows.insert(rows.begin(), PermitCheck{"構造の確かめ方（建築基準法 第20条）", route.rowState(), route.sentence(), {},
                                                    route.route != StructureRoute::CalculationAttached});
          }
        }
        return rows;
      },
      stage == 12);
}

std::string readerWords(const Document& document, std::string s) {
  // The app's own names: an English kind and a number (isAppDefaultName) said as the kind in Japanese, the number kept (the
  // row's targets select it). Lane wording2: shownNames, the same for the sheets, the screen and the AI.
  s = shownNames(s);
  // A member's key after its role's English name ("column column/0/1/2"): the role said, the key in brackets.
  static const std::regex member(R"(\bcolumn (column/[0-9/]+))");
  s = std::regex_replace(s, member, "柱（$1）");
  // The input keys said as what they are, the key itself kept after them where the AI's way is named (「AI では …」).
  static const std::vector<std::pair<std::string, std::string>> keys{
      {"lean_to_cm_m2", "下屋の必要壁量（cm/m²）"}, {"wd_n_m2", "柱の小径の Wd"}, {"wd_source", "Wd の出典"},
      {"side_areas_m2", "側端部分の床面積"},      {"lean_to_source", "下屋の必要壁量の出典"},      {"weight_source", "Σwi の出典"},      {"foundation_edge_footing", "基礎の端の布基礎"}};
  for (const auto& [key, said] : keys) {
    if (s.find(key) == std::string::npos) continue;
    std::string done;
    std::size_t from = 0;
    for (std::size_t at = s.find(key); at != std::string::npos; at = s.find(key, from)) {
      // Kept as it is in the AI's own way (「AI は set_… の … の wd_n_m2」): the words a person reads come before it.
      const std::size_t ai = s.rfind("AI", at);
      const bool forAi = ai != std::string::npos && s.find("）", ai) > at && at - ai < 160;
      done += s.substr(from, at - from) + (forAi ? key : said);
      from = at + key.size();
    }
    s = done + s.substr(from);
  }
  // With one frame in the model, its name before the storeys' (「木造架構 1 1FL」) is left off, as on the paper.
  return frameNameOff(document)(std::move(s));
}

std::vector<PermitCheck> permitChecks(const Document& document, int stage) {
  // Lane hlast (例題H の 3 回目の比べ 見2): the rows in the reader's words, as the paper (the app's own names, input keys
  // and a lone frame's name were left in the rows: 「Wall 8」「lean_to_cm_m2」「木造架構 1 1FL」).
  // Lane permitspeed: kept with the document as the stage's rows are (the marks ask for them on every refresh).
  return document.kept<std::vector<PermitCheck>>("permit_checks:" + std::to_string(stage), [&] {
    Counted::add("permit checks");
    std::vector<PermitCheck> rows = permitStageRows(document, stage);
    for (PermitCheck& r : rows) {
      r.item = readerWords(document, r.item);
      r.details = readerWords(document, r.details);
    }
    return rows;
  }, stage == 12);
}

std::string withoutToolHints(std::string s) {
  static const std::string open = "（", close = "）", stop = "。", comma = "、";
  const auto at = [&](std::size_t i, const std::string& w) { return s.compare(i, w.size(), w) == 0; };
  for (;;) {
    std::size_t p = std::string::npos;
    for (const char* hint : {"AI では ", "AI は "}) p = std::min(p, s.find(hint));
    if (p == std::string::npos) return s;
    // the bracket the hint opens: taken away whole (its spaces before it too)
    if (p >= open.size() && at(p - open.size(), open)) {
      std::size_t i = p, depth = 1;
      while (i < s.size() && depth > 0) {
        if (at(i, open)) ++depth, i += open.size();
        else if (at(i, close)) --depth, i += close.size();
        else ++i;
      }
      std::size_t from = p - open.size();
      while (from > 0 && s[from - 1] == ' ') --from;
      s.erase(from, i - from);
      continue;
    }
    // else to the end of its sentence (kept), the bracket it is in closing (kept, the 。 or 、 before it away), or the line
    std::size_t i = p, depth = 0;
    bool closes = false, ends = false;
    while (i < s.size() && s[i] != '\n') {
      if (at(i, open)) ++depth, i += open.size();
      else if (at(i, close)) {
        if (depth == 0) {
          closes = true;
          break;
        }
        --depth, i += close.size();
      } else if (depth == 0 && at(i, stop)) {
        i += stop.size();
        ends = true;
        break;
      } else ++i;
    }
    std::size_t from = p;
    while (from > 0 && s[from - 1] == ' ') --from;
    if (closes) {
      for (const std::string* sep : {&stop, &comma})
        if (from >= sep->size() && at(from - sep->size(), *sep)) {
          from -= sep->size();
          break;
        }
    } else if (ends && from >= comma.size() && at(from - comma.size(), comma)) {
      from -= comma.size();  // 「…、AI では x。次」 → 「…。次」: the sentence ends where the hint began
      i -= stop.size();
    }
    s.erase(from, i - from);
  }
}

namespace {
std::string fnv(const std::string& text) {
  std::uint64_t h = 1469598103934665603ULL;
  for (unsigned char c : text) {
    h ^= c;
    h *= 1099511628211ULL;
  }
  char buffer[17];
  std::snprintf(buffer, sizeof buffer, "%016llx", static_cast<unsigned long long>(h));
  return buffer;
}
std::string rowText(const PermitCheck& c) {
  std::string text = c.item + '\x1f' + c.state + '\x1f' + c.details + '\x1f';
  for (const auto& id : c.targets) text += id + ',';
  return text;
}
}  // namespace

std::string permitStageFingerprint(const std::vector<PermitCheck>& rows) {
  std::string text = "permit-v1";
  for (const PermitCheck& c : rows) text += '\x1e' + rowText(c);
  return fnv(text);
}

std::map<std::string, std::string> permitRowFingerprints(const std::vector<PermitCheck>& rows) {
  std::map<std::string, std::string> out;
  std::map<std::string, int> seen;
  for (const PermitCheck& c : rows) {
    const int n = ++seen[c.item];
    out[n == 1 ? c.item : c.item + "#" + std::to_string(n)] = fnv(rowText(c));
  }
  return out;
}

PermitConfirmation permitConfirmation(const Document& document, int stage) {
  PermitConfirmation out;
  out.stage = stage;
  out.state = "未確認";
  const nlohmann::json all = nlohmann::json::parse(document.settings().permitConfirmations, nullptr, false);
  if (!all.is_object()) return out;
  const auto it = all.find(std::to_string(stage));
  if (it == all.end() || !it->is_object()) return out;
  const nlohmann::json record = *it;
  out.on = record.value("on", std::string());
  out.by = record.value("by", std::string());
  out.note = record.value("note", std::string());
  const auto rows = permitChecks(document, stage);
  if (permitStageFingerprint(rows) == record.value("fingerprint", std::string())) {
    out.state = "確認済み";
    return out;
  }
  out.state = "要再確認";
  const auto now = permitRowFingerprints(rows);
  std::map<std::string, std::string> then;
  if (record.contains("rows") && record.at("rows").is_object())
    for (const auto& [item, print] : record.at("rows").items())
      if (print.is_string()) then[item] = print.get<std::string>();
  for (const auto& [item, print] : now) {
    const auto old = then.find(item);
    if (old == then.end()) out.changed.push_back(item + "（増えた）");
    else if (old->second != print) out.changed.push_back(item);
  }
  for (const auto& [item, print] : then)
    if (!now.count(item)) out.changed.push_back(item + "（無くなった）");
  return out;
}

namespace {
// Lane ifix (例題I 誤-1): the words of 「階段：対象外」 when the model has one storey with walls (the storeys counted the
// way the outline's 階数 counts them: a level with a closed region of walls), one floor level only (a level named …FL:
// a 2FL given before its walls are drawn is a second storey to come, and a stair would climb to it), and no attic storage
// (小屋裏物置) reached by a fixed stair. Nothing otherwise: the line stays 未入力.
std::optional<std::string> singleStoreyWithoutStair(const Document& document) {
  if (buildingStoreys(document).size() > 1) return std::nullopt;  // lane smallfix9: not a loft's floor (ロフトFL)
  int storeys = 0;
  for (const AreaRow& row : areaTable(document).rows)
    if (row.enclosedKnown && row.regions > 0) ++storeys;
  if (storeys != 1) return std::nullopt;
  for (const AtticStorage& a : atticStoragesOf(document).items)
    if (a.access == "fixed_stair") return std::nullopt;
  return std::string("平屋（壁で閉じた範囲のある階が 1 つ）で、階段がありません。照らす階段がありません。"
                     "小屋裏などへ固定の階段を設ける時は、階段ツールで置くと照らします。");
}
}  // namespace

std::vector<PermitCheck> permitStairChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const auto label = [](const std::string& item) -> std::string {
    if (item == "riser") return "蹴上げ";
    if (item == "going") return "踏面";
    if (item == "winder_going") return "回り段の踏面";
    if (item == "width") return "幅";
    if (item == "landing") return "踊場";
    if (item == "handrail") return "手すり";
    return item;
  };
  // How a line reads: the value against the limit (mm), or what the comparison found.
  const auto line = [&](const geom::StairCheck& c) {
    const std::string state = c.state == "ok" ? "参考値内" : c.state == "ng" ? "参考値を外れる" : "未評価";
    std::string limit;
    if (c.item == "riser") limit = "230 以下";
    else if (c.item == "going" || c.item == "winder_going") limit = "150 以上";
    else if (c.item == "width") limit = "750 以上";
    else if (c.item == "landing") limit = "高さ 4000 以内ごと";
    else if (c.item == "handrail") limit = "設ける";
    std::string value;
    if (c.item == "landing" || c.item == "handrail") value = "";
    else if (c.value > 0) value = number(c.value, 1) + " mm　";
    return label(c.item) + "　" + value + "（" + limit + "）　" + state;
  };
  int stairs = 0;
  for (const Object& o : document.objects()) {
    if (attribute(o, "kind") != "stair") continue;
    ++stairs;
    std::string name = o.name;
    if (const std::string level = levelName(document, attribute(o, "base_level")); !level.empty()) name = level + "　" + name;
    const auto spec = stairInWorld(document, o);
    if (!spec) {
      out.push_back({name, "未評価", "形を直接変えた階段は、寸法を読めません。階段ツールで作り直すと照らせます。", {o.id}, true});
      continue;
    }
    const auto shape = geom::makeStair(*spec);
    if (!shape) {
      out.push_back({name, "未評価", "寸法を読めません：" + shape.error(), {o.id}, true});
      continue;
    }
    bool off = false, open = false;
    std::string details = std::to_string(shape->risers) + " 段　上がる高さ " + number(spec->rise, 0) + " mm";
    for (const auto& c : shape->checks) {
      details += "\n" + line(c);
      off = off || c.state == "ng";
      open = open || (c.state != "ok" && c.state != "ng");
    }
    // Lane wronganswer1: where it comes up against the floor it goes to (a stair drawn before the levels were changed ends short of it:
    // its last step is another height than the ones compared above).
    {
      const double top = spec->base + spec->rise;
      const FloorLevel* floor = nullptr;
      for (const FloorLevel& l : document.settings().levels)
        if (floorLevelStorey(l.name) >= 2 && l.elevation > spec->base + 1000 && std::abs(l.elevation - top) <= 600 &&
            (!floor || std::abs(l.elevation - top) < std::abs(floor->elevation - top)))
          floor = &l;
      if (floor && std::abs(floor->elevation - top) > 1.0) {
        off = true;
        details += "\n上がった高さが " + floor->name + " より " + number(std::abs(floor->elevation - top), 0) + " mm " + (top < floor->elevation ? "低い" : "高い") +
                   "　要確認（最後の段だけ蹴上げが変わる。階段の上がる高さか、階の高さを合わせる）";
      }
    }
    out.push_back({name, off ? "要確認" : open ? "未評価あり" : "参考値内", details, {o.id}, off || open});
  }
  // Lane frame5 (G-09): a stair whose floor above it has no opening (the frame's floor boards or a slab still cover it).
  for (const auto& issue : Modeler::stairFloorIssues(document)) {
    std::vector<ObjectId> targets{issue.stair};  // lane mcpwalk1: the stair, then the floor members in the way
    targets.insert(targets.end(), issue.closers.begin(), issue.closers.end());
    out.push_back({"階段の上の床の開口（" + issue.name + "）", "要確認",
                   "階段「" + issue.name + "」が着く階の床を、床の部材 " + std::to_string(issue.closing) +
                       " 枚が塞いでいます（階段の頭上に床がある状態）。2 階平面図にも階段が描かれません。架構を作り直すと階段の範囲を床の開口にします"
                       "（ツール › 木造 › 木造架構を作成・作り直し、または壁から架構を作る）。スラブは open_floor_for_stair（階段の上の床を開ける）で開けます。",
                   targets, true});
  }
  if (stairs == 0) {
    // Lane ifix (例題I 誤-1): a one-storey building with no stair is 対象外 (nothing to climb), not 未入力.
    if (const auto one = singleStoreyWithoutStair(document)) {
      out.push_back({"階段", "対象外", *one, {}, false});
      return out;
    }
    out.push_back({"階段", "未入力", "2 階以上の建物は、階段ツールで階段を置くと、段・幅・踊場・手すりを照らせます。", {}, true});
    return out;
  }
  out.push_back({"照らした値", "参考",
                 "住宅の階段（共同住宅の共用の階段を除く）として照らした参考値。合否の判定ではありません。\n"
                 "蹴上げ・踏面：建築基準法施行令 第 23 条第 1 項ただし書き。幅：同項の表（四）。回り段の踏面は狭い方の端から "
                 "30 cm の位置（同条第 2 項。ここでは段の角度の弦で測る）。踊場：第 24 条第 1 項。手すり：第 25 条第 1 項（高さ "
                 "1 m 以下の部分は除く、同条第 4 項）。\n確認：e-Gov 法令検索（令和8年11月1日施行版）、2026-11-20。",
                 {}});
  out.push_back({"まだ照らしていない事", "未評価",
                 "表の（一）〜（三）に当たる階段か（直上階の居室の床面積の合計が 200 m² を超える時など）。幅は、高さ 50 cm "
                 "以下の手すり等を 10 cm まで無いものとして測る（第 23 条第 3 項）。直階段の踊場の踏幅 1.2 m 以上（第 24 条第 2 項）。"
                 "両側の側壁またはこれに代わるもの（第 25 条第 2 項）。国土交通大臣が定めた構造方法の階段（第 23 条第 4 項）。",
                 {}});
  return out;
}

namespace {
// docs/141: areas in plan as 1 mm thick slices (z 0 to 1), so that unions and overlaps are solids
// and their volume is the area (mm2).
std::optional<TopoDS_Shape> slice(const std::vector<gp_Pnt>& outline) {
  if (outline.size() < 3) return std::nullopt;
  BRepBuilderAPI_MakePolygon polygon;
  for (const gp_Pnt& p : outline) polygon.Add(gp_Pnt(p.X(), p.Y(), 0.0));
  polygon.Close();
  if (!polygon.IsDone()) return std::nullopt;
  BRepBuilderAPI_MakeFace face(polygon.Wire(), Standard_True);
  if (!face.IsDone()) return std::nullopt;
  BRepPrimAPI_MakePrism prism(face.Face(), gp_Vec(0, 0, 1));
  if (!prism.IsDone()) return std::nullopt;
  return prism.Shape();
}

// A solid's plan at height z, as such a slice.
std::optional<TopoDS_Shape> sliceOf(const TopoDS_Shape& solid, double z) {
  const Bnd_Box box = geom::exactBounds(solid);
  if (box.IsVoid()) return std::nullopt;
  const gp_Pnt lo(box.CornerMin().X() - 10, box.CornerMin().Y() - 10, z - 0.5), hi(box.CornerMax().X() + 10, box.CornerMax().Y() + 10, z + 0.5);
  KeptArguments<BRepAlgoAPI_Common> cut(solid, BRepPrimAPI_MakeBox(lo, hi).Shape());
  if (!cut.IsDone() || cut.HasErrors()) return std::nullopt;
  gp_Trsf down;
  down.SetTranslation(gp_Vec(0, 0, -(z - 0.5)));
  const TopoDS_Shape moved = BRepBuilderAPI_Transform(cut.Shape(), down, Standard_True).Shape();
  if (!TopExp_Explorer(moved, TopAbs_SOLID).More()) return std::nullopt;
  return moved;
}

std::optional<TopoDS_Shape> joined(const std::vector<TopoDS_Shape>& parts) {
  if (parts.empty()) return std::nullopt;
  if (parts.size() == 1) return parts.front();
  const auto all = geom::booleanCombine(geom::BooleanOp::Union, parts);
  if (!all) return std::nullopt;
  return all.value();
}

double areaOf(const std::optional<TopoDS_Shape>& slice) { return slice ? geom::volume(*slice) : 0.0; }

// Lane ifix (例題I 誤-5): how much of the plan parts lies within the storeys' wall-core plan (mm2).
double overlapWith(const std::vector<std::vector<gp_Pnt>>& parts, const std::optional<TopoDS_Shape>& storeys) {
  if (!storeys) return 0.0;
  double overlap = 0.0;
  for (const auto& part : parts) {
    const auto s = slice(part);
    if (!s) continue;
    KeptArguments<BRepAlgoAPI_Common> common(*s, *storeys);
    if (!common.IsDone() || common.HasErrors()) continue;
    overlap += geom::volume(common.Shape());
  }
  return overlap;
}

// Lane ifix (例題I 誤-5): a porch's building part that lies within the storeys' wall-core plan is counted there once
// (the building area is the union); the porch adds only the rest. Its words say both numbers, so that the area table's
// porch row, the 求積図's E and the total can be followed. A recessed porch reaching into the walls is a thing to look
// at (its place, its width, or the sign of its shift: 「外から見て右が＋」), and so is a floor part added over the walls.
void porchOverlapWithStoreys(const PorchCount& c, const std::optional<TopoDS_Shape>& storeys, AreaTable::PorchArea& a) {
  const double building = overlapWith(c.building, storeys);
  if (building >= 1e4) {  // 0.01 m2 and more
    a.buildingOverlapMm2 = building;
    a.buildingText += "うち " + m2(building) + " は各階の壁芯の範囲と重なり、そちらで一度だけ数えた（ポーチとして足すのは " +
                      m2(std::max(0.0, c.buildingMm2 - building)) + "）。";
    if (c.type == "recessed")
      a.lookAt.push_back("寄り付き型のポーチの範囲が、壁芯の内側に " + m2(building) +
                         " 入っています。ポーチの位置・間口・扉の中心からのずれ（外から見て右が＋）を確かめます。");
  }
  const double floor = overlapWith(c.floorParts, storeys);
  if (floor >= 1e4)
    a.lookAt.push_back("床面積に足したポーチの部分 " + m2(c.floorMm2) + " のうち " + m2(floor) +
                       " が、壁芯で囲まれた範囲と重なっています（二重に数えています）。ポーチの位置を確かめます。");
}

// The outline with each side moved out by its offset (corners where the moved sides meet).
std::vector<gp_Pnt> grownOutline(std::vector<gp_Pnt> p, std::vector<double> offsets) {
  double twice = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) twice += p[i].X() * p[(i + 1) % p.size()].Y() - p[(i + 1) % p.size()].X() * p[i].Y();
  if (twice < 0) {
    std::reverse(p.begin(), p.end());
    std::vector<double> o(offsets.size());
    for (std::size_t k = 0; k < offsets.size(); ++k) o[k] = offsets[(2 * offsets.size() - 2 - k) % offsets.size()];
    offsets = o;
  }
  const std::size_t n = p.size();
  std::vector<gp_Pnt> out;
  for (std::size_t i = 0; i < n; ++i) {
    auto line = [&](std::size_t k) {
      const gp_Vec d = gp_Vec(p[k], p[(k + 1) % n]).Normalized();
      return std::make_pair(p[k].Translated(gp_Vec(d.Y(), -d.X(), 0) * offsets[k]), d);
    };
    const auto [a, da] = line((i + n - 1) % n);
    const auto [b, db] = line(i);
    const double den = da.X() * db.Y() - da.Y() * db.X();
    if (std::abs(den) < 1e-9) {
      out.push_back(b);
      continue;
    }
    const gp_Vec w(a, b);
    out.push_back(a.Translated(da * ((w.X() * db.Y() - w.Y() * db.X()) / den)));
  }
  return out;
}
}  // namespace

// Lane lawsafe1: walls (over 1,500: not a parapet) standing on a numbered floor, or going up through it where it has a slab.
// Called where they close nothing: a storey whose floor area is not read.
static bool wallsStandOn(const Document& document, const FloorLevel& level, bool slab) {
  if (floorLevelStorey(level.name) == 0 || atticFloorLevel(document, level)) return false;
  for (const Object& o : document.objects()) {
    if (attribute(o, "kind") != "wall" || o.shape.IsNull()) continue;
    const Bnd_Box box = geom::exactBounds(document.worldShape(o));
    if (box.IsVoid() || box.CornerMax().Z() - std::max(box.CornerMin().Z(), level.elevation) <= 1500.0) continue;
    if (box.CornerMin().Z() <= level.elevation + 300.0 && (slab || box.CornerMin().Z() >= level.elevation - 100.0)) return true;
  }
  return false;
}

// Owner's decision 29 (docs/406): what stands over a roof deck (a roof, a canopy, a floor), in plan by its bounds: what is under
// it is read as before. Larger than the thing itself where that is not a rectangle, so never less floor area.
static std::vector<TopoDS_Shape> coversOver(const Document& document, double floor) {
  static const std::set<std::string> kinds = {"", "unclassified", "roof", "roof_part", "canopy", "slab", "balcony", "ceiling", "porch", "stair"};
  std::vector<TopoDS_Shape> out;
  for (const Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if (o.shape.IsNull() || !kinds.count(kind)) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid() || box.CornerMax().Z() <= floor + 1100.0) continue;
    if (kind != "roof" && box.CornerMin().Z() < floor + 1100.0) continue;
    const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
    if (const auto s = slice({{lo.X(), lo.Y(), 0}, {hi.X(), lo.Y(), 0}, {hi.X(), hi.Y(), 0}, {lo.X(), hi.Y(), 0}})) out.push_back(*s);
  }
  return out;
}

static AreaTable measureAreasMade(const Document& document, detail::AreaGeometry* evidence) {
  AreaTable out;
  const RoomSchedule rooms = roomSchedule(document);
  std::vector<FloorLevel> levels = document.settings().levels;
  std::stable_sort(levels.begin(), levels.end(), [](const FloorLevel& a, const FloorLevel& b) { return a.elevation < b.elevation; });
  auto addRooms = [&](AreaRow& row, const auto& here) {
    for (const RoomRow& r : rooms.rows) {
      if (!r.counted || !here(r.level)) continue;
      ++row.rooms;
      row.roomCentre += r.centreArea;
      if (r.innerKnown) row.roomInner += r.innerArea;
      else ++row.innerMissing;
    }
  };
  // Two levels at one height (GL and 1FL) are one storey: the one named "...FL", else the first.
  auto isFloor = [](const FloorLevel& l) { return isFloorLevelName(l.name); };  // lane bugfix5
  // Lane codereview4: and two of one storey number a little apart (a frame's own 1FL 20 mm over the model's), whose floor area was
  // counted twice: the one of the shorter name.
  auto storeyOf = [&](const FloorLevel& level) -> const FloorLevel& {
    const FloorLevel* chosen = nullptr;
    const int number = floorLevelStorey(level.name);
    for (const FloorLevel& l : levels) {
      const double apart = std::abs(l.elevation - level.elevation);
      if (apart > 1e-6 && (number == 0 || floorLevelStorey(l.name) != number || apart > 100.0)) continue;
      if (!chosen || (isFloor(l) && !isFloor(*chosen)) ||
          (isFloor(l) && std::abs(l.elevation - chosen->elevation) > 1e-6 && l.name.size() < chosen->name.size()))
        chosen = &l;
    }
    return *chosen;
  };
  const auto onStorey = [&](const std::string& name, const FloorLevel& level) {
    return name == level.name || std::any_of(levels.begin(), levels.end(), [&](const FloorLevel& l) { return l.name == name && &storeyOf(l) == &level; });
  };
  // docs/166: the ground (地盤面) is the level named GL; the top of a storey the next level up.
  auto isGround = [](const FloorLevel& l) { return isGroundLevelName(l.name); };
  std::optional<double> ground;
  for (const FloorLevel& l : levels)
    if (isGround(l)) ground = l.elevation;
  if (ground) out.groundKnown = true, out.ground = *ground;
  out.grounds = basementGrounds(document);  // A4-4: the parts of the ground when worked out, else GL
  if (out.grounds.calculated) out.groundKnown = true, out.ground = out.grounds.grounds.front().z;  // lane tablefix 6
  // The next floor up (the ground level is not a floor).
  auto nextAbove = [&](double z) -> std::optional<double> {
    std::optional<double> best;
    for (const FloorLevel& l : levels)
      if (!isGround(l) && l.elevation > z + 1.0 && storeyOf(l).elevation > z + 1.0 && (!best || l.elevation < *best)) best = l.elevation;
    return best;
  };
  std::vector<std::string> basementsLeftOut, basementsKept;
  std::vector<TopoDS_Shape> storeyPlans;  // within the wall lines, per storey (for the building area)
  std::vector<std::string> noSlab, voids, noWalls, withoutFloor, roofDecks, stepped;
  const auto insideOutline = [](const std::vector<gp_Pnt>& outline, const gp_Pnt& at) {
    bool inside = false;
    for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
      const gp_Pnt& a = outline[i];
      const gp_Pnt& b = outline[j];
      if ((a.Y() > at.Y()) != (b.Y() > at.Y()) && at.X() < (b.X() - a.X()) * (at.Y() - a.Y()) / (b.Y() - a.Y()) + a.X()) inside = !inside;
    }
    return inside;
  };
  bool stairsArriving = false;
  // Lane lawsafe1: a room at a height that is no storey's (a garage on GL, a sunken floor) belongs to the floor level within
  // 1 m of it (the nearest), unless its own level is a row.
  const auto standsOn = [&](const RoomRow& r, const FloorLevel& level) {
    if (onStorey(r.level, level)) return true;
    if (isFloorLevelName(r.level) || !isFloor(level)) return false;
    if (!r.level.empty() && std::any_of(out.rows.begin(), out.rows.end(), [&](const AreaRow& a) { return a.level == r.level; })) return false;
    const double apart = std::abs(level.elevation - r.at.Z());
    return apart <= 1000.0 && std::none_of(levels.begin(), levels.end(), [&](const FloorLevel& l) {
      return isFloor(l) && &storeyOf(l) != &level && std::abs(l.elevation - r.at.Z()) < apart - 1e-6; });
  };
  // Lane refbuild1: a floor whose top is on no level (a living room some steps down, a raised floor) is the floor of the floor
  // level within 1 m of it (the nearest, as standsOn reads a room there): it was left out of the 床面積 as if a 吹抜け.
  const auto stepOf = [&](const Object& slab, const Bnd_Box& box, const FloorLevel& level) -> std::optional<double> {
    if (!attribute(slab, "top_level").empty() || !isFloor(level)) return std::nullopt;
    const double top = box.CornerMax().Z(), apart = std::abs(level.elevation - top);
    if (apart > 1000.0 || std::any_of(levels.begin(), levels.end(), [&](const FloorLevel& l) {
          return isFloor(l) && &storeyOf(l) != &level && std::abs(l.elevation - top) < apart - 1e-6; })) return std::nullopt;
    return top - level.elevation;
  };
  for (const FloorLevel& level : levels) {
    if (&storeyOf(level) != &level) continue;
    if (!levelIsStorey(levels, level)) continue;  // docs/295: 基礎天端, 桁天端 ... are not storeys
    // The ground level alone at its height is not a floor (docs/166): a storey only where walls
    // stand on it or a slab's top lies on it.
    if (isGround(level)) {
      bool floor = false;
      for (const Object& o : document.objects()) {
        const std::string kind = attribute(o, "kind");
        if (kind != "wall" && kind != "slab") continue;
        if (kind == "slab" && attribute(o, "top_level") == level.id) floor = true;
        if (kind == "wall" && !o.shape.IsNull()) {
          const Bnd_Box box = geom::exactBounds(document.worldShape(o));
          if (!box.IsVoid() && std::abs(box.CornerMin().Z() - level.elevation) < 1.0) floor = true;
        }
        if (floor) break;
      }
      if (!floor) continue;
    }
    AreaRow row;
    row.level = level.name;
    row.elevation = level.elevation;
    const Modeler::EnclosedArea enclosed = Modeler::enclosedAt(document, level.elevation);
    row.enclosedKnown = true;
    row.enclosedArea = enclosed.area;
    row.regions = enclosed.regions;
    row.unreadableWalls = enclosed.unreadableWalls;
    addRooms(row, [&](const std::string& name) { return onStorey(name, level); });
    for (const Object& o : document.objects()) {
      if (attribute(o, "kind") != "slab" || o.shape.IsNull()) continue;
      const std::string top = attribute(o, "top_level");
      bool here = false;
      for (const FloorLevel& l : levels) here |= l.id == top && &storeyOf(l) == &level;
      if (!here) continue;
      const Bnd_Box box = geom::exactBounds(o.shape);
      if (box.IsVoid()) continue;
      const double thickness = box.CornerMax().Z() - box.CornerMin().Z();
      if (thickness < 1e-6) continue;
      row.slabArea += geom::volume(o.shape) / thickness;
      ++row.slabs;
      // Lane doma (docs/lanes/doma.md): a floor opened for an earth floor (土間) is floor there too.
      if (const auto* cut = std::get_if<BooleanFeature>(&o.recipe.base))
        for (const EarthFloorShape& e : earthFloorsIn(document)) {
          if (std::abs(e.floorZ - level.elevation) > 1.0) continue;
          bool opened = false;
          for (const BooleanOperand& op : cut->operands) opened |= op.id == "doma:" + e.room;
          if (!opened) continue;
          double twice = 0.0;
          for (std::size_t k = 0; k < e.outline.size(); ++k)
            twice += e.outline[k].X() * e.outline[(k + 1) % e.outline.size()].Y() - e.outline[(k + 1) % e.outline.size()].X() * e.outline[k].Y();
          row.slabArea += std::abs(twice) / 2;
        }
    }
    // Owner's decision 29: a roof deck behind parapets (over 1,100, so closed at the plan's cut) on a storey below is no floor area,
    // but for what a roof or a canopy stands over. One with a room on it that is not named as an outdoor place is read as before.
    std::vector<std::vector<gp_Pnt>> decks;
    std::vector<TopoDS_Shape> deckCovered;
    double deckEnclosed = 0.0;  // within the wall lines, for the building area as before
    if (std::any_of(out.rows.begin(), out.rows.end(), [](const AreaRow& r) { return r.regions > 0; })) {
      const auto outdoor = [](const std::string& name) {
        for (const char* word : {"屋上", "ルーフ", "テラス", "バルコニー", "ベランダ", "デッキ"})
          if (name.find(word) != std::string::npos) return true;
        return namedAsVoid(name);
      };
      for (const auto& outline : Modeler::parapetOutlines(document, level.elevation)) {
        if (std::any_of(rooms.rows.begin(), rooms.rows.end(), [&](const RoomRow& r) {
              return r.counted && onStorey(r.level, level) && insideOutline(outline, r.at) && !outdoor(r.name) && !isVoidRoom(r.name, r.use); })) continue;
        const auto deck = slice(outline);
        if (!deck) continue;
        std::vector<TopoDS_Shape> parts;
        bool read = true;
        for (const TopoDS_Shape& cover : coversOver(document, level.elevation)) {
          KeptArguments<BRepAlgoAPI_Common> common(*deck, cover);
          if (!common.IsDone() || common.HasErrors()) read = false;
          else if (geom::volume(common.Shape()) > 1e4) parts.push_back(common.Shape());
        }
        if (!read) continue;
        const auto covered = joined(parts);
        if (!parts.empty() && !covered) continue;
        const double whole = areaOf(deck), under = areaOf(covered);
        if (whole - under <= 1e4) continue;  // all of it covered
        decks.push_back(outline);
        deckEnclosed += whole;
        if (covered) deckCovered.push_back(*covered);
        else --row.regions;
        row.enclosedArea = std::max(0.0, row.enclosedArea - (whole - under));
      }
      if (!decks.empty()) roofDecks.push_back(level.name + "（" + m2(deckEnclosed - areaOf(joined(deckCovered))) + "）");
    }
    const bool openWalls = decks.empty() && row.regions == 0 && row.unreadableWalls == 0 && wallsStandOn(document, level, row.slabs > 0);  // lane lawsafe1
    row.wallsOpen = openWalls;
    if (row.regions == 0 && row.rooms == 0 && row.slabs == 0 && row.unreadableWalls == 0 && !openWalls) continue;
    row.regionsWithoutRoom = std::max(0, row.regions - row.rooms);
    // 床面積 (令 2 条 1 項 3 号, docs/141): within the wall lines, where there is a floor.
    std::vector<TopoDS_Shape> enclosedParts;
    for (const auto& outline : Modeler::enclosedOutlines(document, level.elevation))
      if (const auto s = slice(outline)) enclosedParts.push_back(*s);
    const auto wallLines = joined(enclosedParts);  // for the building area, a roof deck too
    if (!decks.empty()) {
      enclosedParts = deckCovered;
      for (const auto& outline : Modeler::enclosedOutlines(document, level.elevation)) {
        const bool deck = std::any_of(decks.begin(), decks.end(), [&](const std::vector<gp_Pnt>& d) {
          if (d.size() != outline.size()) return false;
          for (std::size_t k = 0; k < d.size(); ++k)
            if (d[k].Distance(outline[k]) > 1e-6) return false;
          return true;
        });
        if (deck) continue;
        if (const auto s = slice(outline)) enclosedParts.push_back(*s);
      }
    }
    const auto enclosedSlice = joined(enclosedParts);
    // docs/166: its ceiling height, and whether it is a basement.
    if (const auto above = nextAbove(level.elevation)) row.top = *above, row.hasTop = true;
    {
      double area = 0.0, weighted = 0.0;
      bool all = row.rooms > 0;
      for (const RoomRow& r : rooms.rows) {
        if (!r.counted || !onStorey(r.level, level)) continue;
        if (r.ceilingHeight <= 0.0) all = false;
        area += r.centreArea;
        weighted += r.centreArea * r.ceilingHeight;
      }
      if (all && area > 0.0) row.ceiling = weighted / area, row.ceilingFromRooms = true;
      else if (row.hasTop) row.ceiling = row.top - level.elevation;
    }
    // A4-4: against the ground or its parts (the lowest where they differ), with the designer's word.
    row.judgement = judgeBasement(out.grounds, level, row.ceiling, row.hasTop ? std::optional<double>(row.top) : std::nullopt);
    row.basement = row.judgement.basement;
    // 令 2 条 1 項 2 号: a basement 1 m or less above the ground is not in the building area.
    const bool lowBasement = row.judgement.lowTop;
    if (wallLines) {
      if (lowBasement) basementsLeftOut.push_back(level.name);
      else {
        storeyPlans.push_back(*wallLines);
        if (row.basement) basementsKept.push_back(level.name);
      }
    }
    const std::vector<LoweredFloorShape> lowered = loweredFloorsIn(document);
    std::vector<TopoDS_Shape> floorParts;
    // Lane doma (docs/lanes/doma.md): an earth floor (玄関の土間) is a floor of its storey: its floor area counts (the
    // floor made by the slab tool is opened there, the 土間コンクリート is the floor).
    for (const EarthFloorShape& e : earthFloorsIn(document))
      if (std::abs(e.floorZ - level.elevation) < 1.0)
        if (const auto s = slice(e.outline)) floorParts.push_back(*s);
    for (const Object& o : document.objects()) {
      const std::string kind = attribute(o, "kind");
      if (kind == "slab" && !o.shape.IsNull()) {
        const std::string top = attribute(o, "top_level");
        bool here = false;
        for (const FloorLevel& l : levels) here |= l.id == top && &storeyOf(l) == &level;
        if (!here && !top.empty()) continue;
        const TopoDS_Shape world = document.worldShape(o);
        const Bnd_Box box = geom::exactBounds(world);
        if (box.IsVoid()) continue;
        const std::optional<double> step = here ? std::nullopt : stepOf(o, box, level);
        if (!here && !step) continue;
        auto s = sliceOf(world, (box.CornerMin().Z() + box.CornerMax().Z()) / 2);
        // Lane houses6: a floor let down is laid inside the stems, but it is the room's floor up to the walls' centre lines
        // (令2条1項3号), as an earth floor above: the strip under the walls was left out of the floor area.
        if (const std::string of = attribute(o, "lowered_floor_room"); step && !of.empty())
          for (const LoweredFloorShape& low : lowered)
            if (low.room == of && std::abs(low.top() - box.CornerMax().Z()) < 1.0)
              if (const auto whole = slice(low.outline)) s = whole;
        if (!s) continue;
        floorParts.push_back(*s);
        // Lane stairfix1: what the slab is open for a stair is the stair's, floor in the area (the gaps beside its treads too, now
        // that it is open as the frame is), but for a 吹抜け in the same hole.
        if (const auto* cut = std::get_if<BooleanFeature>(&o.recipe.base))
          for (const BooleanOperand& op : cut->operands) {
            const auto* tool = op.id.rfind("stair:", 0) == 0 && op.recipe ? std::get_if<ImportedShape>(&op.recipe->base) : nullptr;
            if (!tool || tool->shape.IsNull()) continue;
            const TopoDS_Shape hole = BRepBuilderAPI_Transform(tool->shape, document.worldTransform(o), Standard_True).Shape();
            const Bnd_Box at = geom::exactBounds(hole);
            if (at.IsVoid()) continue;
            const gp_Pnt lo = at.CornerMin(), hi = at.CornerMax();
            bool open = false;
            for (const VoidRoom& v : voidRooms(document))
              for (const auto& p : v.parts) open = open || (p[0] < hi.X() - 1 && p[2] > lo.X() + 1 && p[1] < hi.Y() - 1 && p[3] > lo.Y() + 1);
            if (open) continue;
            if (const auto of = sliceOf(hole, (lo.Z() + hi.Z()) / 2)) floorParts.push_back(*of);
          }
        if (step && enclosedSlice)  // told, when some of it is within the walls
          if (KeptArguments<BRepAlgoAPI_Common> common(*enclosedSlice, *s); common.IsDone() && !common.HasErrors() && geom::volume(common.Shape()) > 1e4) {
            char high[32];
            std::snprintf(high, sizeof high, "%+.0f mm", *step);
            stepped.push_back((o.name.empty() ? "床" : o.name) + "（" + level.name + " " + high + "、" + m2(geom::volume(common.Shape())) + "）");
          }
      } else if (kind == "stair") {
        // A stair arriving at this floor: its plan counts here too (the opening it needs is floor).
        const auto spec = stairInWorld(document, o);
        if (!spec || std::abs(spec->base + spec->rise - level.elevation) > 1.0) continue;
        double riser = 0;  // (lane guispeed1: the treads alone)
        if (const auto treads = geom::stairTreads(*spec, riser))
          for (const auto& t : treads.value())
            if (const auto s = slice(t.outline)) floorParts.push_back(*s);
        stairsArriving = true;
      }
    }
    if (enclosedSlice) {
      row.legalKnown = true;
      if (row.slabs == 0) {
        // Lane houses2: with no slab on the storey its 吹抜け was counted as floor too, unsaid (例題K: 9.94 m² more in the
        // 延べ面積). A closed region whose rooms are all named so is left out, as where the storey has a slab.
        TopoDS_Shape counted = *enclosedSlice;
        for (const auto& outline : Modeler::enclosedOutlines(document, level.elevation)) {
          bool any = false, all = true;
          for (const RoomRow& r : rooms.rows)
            if (r.counted && onStorey(r.level, level) && insideOutline(outline, r.at)) any = true, all = all && isVoidRoom(r.name, r.use);
          if (!any || !all) continue;
          if (const auto region = slice(outline))
            if (const auto left = geom::booleanCombine(geom::BooleanOp::Subtract, {counted, *region})) counted = left.value();
        }
        // Lane structaudit3: and a 吹抜け parted from the room beside it by a drawn line, not by walls (its weight and live load
        // were laid on the storey, against what the beams of the same model carry).
        if (std::any_of(rooms.rows.begin(), rooms.rows.end(), [&](const RoomRow& r) { return r.counted && onStorey(r.level, level) && isVoidRoom(r.name, r.use); }))
          for (const RoomInfo& room : Modeler::roomsIn(document)) {
            if (!room.closed || room.centre.size() < 3) continue;
            const auto r = std::find_if(rooms.rows.begin(), rooms.rows.end(), [&](const RoomRow& one) { return one.id == room.id; });
            if (r == rooms.rows.end() || !r->counted || !onStorey(r->level, level) || !isVoidRoom(r->name, r->use)) continue;
            if (const auto region = slice(room.centre))
              if (const auto left = geom::booleanCombine(geom::BooleanOp::Subtract, {counted, *region})) counted = left.value();
          }
        row.legalFloor = geom::volume(counted);
        if (areaOf(enclosedSlice) - row.legalFloor > 1e4) {
          voids.push_back(level.name);
          row.voidArea = areaOf(enclosedSlice) - row.legalFloor;
        } else row.legalFloor = areaOf(enclosedSlice);
        if (evidence) {
          auto& item = evidence->floors[level.name];
          item.counted = counted;
          item.assumedFloor = true;
        }
        noSlab.push_back(level.name);
      } else if (auto floor = joined(floorParts)) {
        // Lane persona3a (K-02): a closed region with a room (not a 吹抜け) and no floor anywhere in it is floor too, as a
        // storey with no floor at all is (a room added later, its slab not drawn, was left out of the floor area on 1F
        // and counted on 2F): counted, and said. A region with some floor keeps its void out (a 吹抜け beside a hall).
        std::vector<TopoDS_Shape> assumed;
        for (const auto& outline : Modeler::enclosedOutlines(document, level.elevation)) {
          std::vector<std::string> names;
          for (const RoomRow& r : rooms.rows) {
            if (!r.counted || !standsOn(r, level) || isVoidRoom(r.name, r.use)) continue;
            if (insideOutline(outline, r.at)) names.push_back(r.name);
          }
          if (names.empty()) continue;
          const auto region = slice(outline);
          if (!region) continue;
          KeptArguments<BRepAlgoAPI_Common> common(*region, *floor);
          if (!common.IsDone() || common.HasErrors() || geom::volume(common.Shape()) > 1e4) continue;  // some floor in it
          assumed.push_back(*region);
          row.roomsWithoutFloorArea += geom::volume(*region);
          for (auto& n : names) row.roomsWithoutFloor.push_back(std::move(n));
        }
        if (!assumed.empty()) {
          floorParts.insert(floorParts.end(), assumed.begin(), assumed.end());
          if (const auto more = joined(floorParts)) floor = more;
          if (evidence) evidence->floors[level.name].roomsWithoutFloor = row.roomsWithoutFloor;
          std::string names;
          for (const auto& n : row.roomsWithoutFloor) names += (names.empty() ? "" : "・") + n;
          withoutFloor.push_back(level.name + "（" + names + "）");
        }
        const auto both = geom::booleanCombine(geom::BooleanOp::Intersect, {*enclosedSlice, *floor});
        if (both) {
          row.legalFloor = geom::volume(both.value());
          if (evidence) evidence->floors[level.name].counted = *both;
        }
        else row.legalKnown = false;
        if (both && areaOf(enclosedSlice) - row.legalFloor > 1e4) {  // more than 0.01 m2 without floor
          voids.push_back(level.name);
          row.voidArea = areaOf(enclosedSlice) - row.legalFloor;
        }
      }
    } else if (row.unreadableWalls == 0 && !openWalls) {
      // No walls enclose anything on this storey (a floor only, a roof deck): no floor area.
      row.legalKnown = true;
      row.legalFloor = 0.0;
      if (row.slabs > 0 && decks.empty()) noWalls.push_back(level.name);
    }
    if (row.unreadableWalls > 0) row.legalKnown = false;
    if (evidence && enclosedSlice) evidence->floors[level.name].enclosed = *enclosedSlice;
    out.rows.push_back(std::move(row));
  }
  // Lane lawsafe1: walls that do not close make a storey only beside one that does (else nothing is read: no rows, as before).
  if (std::none_of(out.rows.begin(), out.rows.end(), [](const AreaRow& r) { return r.regions > 0; }))
    out.rows.erase(std::remove_if(out.rows.begin(), out.rows.end(), [](const AreaRow& r) {
                     return r.regions == 0 && r.rooms == 0 && r.slabs == 0 && r.unreadableWalls == 0; }), out.rows.end());
  std::vector<std::string> notClosed;  // lane codereview4: told together (the row above says so of each)
  for (const AreaRow& r : out.rows)
    if (r.wallsOpen) notClosed.push_back(r.level);
  // A room at no storey's height and within 1 m of none (中2階): a floor the storeys' areas do not hold.
  for (const RoomRow& r : rooms.rows) {
    if (!r.counted || isVoidRoom(r.name, r.use)) continue;
    if (std::any_of(out.rows.begin(), out.rows.end(), [&](const AreaRow& a) { return a.level == r.level || std::abs(a.elevation - r.at.Z()) < 1.0; })) continue;
    if (std::any_of(levels.begin(), levels.end(), [&](const FloorLevel& l) {
          if (l.name == r.level && atticFloorLevel(document, l)) return true;
          if (!standsOn(r, l)) return false;
          const auto outlines = Modeler::enclosedOutlines(document, l.elevation);
          return std::any_of(outlines.begin(), outlines.end(), [&](const std::vector<gp_Pnt>& at) { return insideOutline(at, r.at); });
        })) continue;
    const AtticStorages lofts = atticStoragesOf(document);
    if (std::any_of(lofts.items.begin(), lofts.items.end(), [&](const AtticStorage& s) { return std::abs(s.floorZ - r.at.Z()) <= 50.0; })) continue;
    AreaRow* under = nullptr;
    for (AreaRow& a : out.rows)
      if (a.enclosedKnown && (!under || (a.elevation <= r.at.Z() && a.elevation > under->elevation))) under = &a;
    if (!under) continue;
    under->legalKnown = false;
    under->unread.push_back("室「" + r.name + "」の床が、どの階の高さでもない（中2階など）ので、床面積は未評価。その床の高さに階（FL）を作ります。");
  }
  AreaRow loose;  // rooms whose marker is at no level's height
  addRooms(loose, [](const std::string& name) { return name.empty(); });
  if (loose.rooms > 0) out.rows.push_back(std::move(loose));
  // docs/163: balconies. Floor area only where the person said "count": added to the storey
  // whose level is at the balcony's floor.
  int balconiesLoose = 0, balconiesInBuilding = 0, balconiesOnPosts = 0;
  bool balconyReshaped = false;  // lane lawsafe1
  for (const Object& o : document.objects()) {
    if (attribute(o, "kind") != "balcony") continue;
    const nlohmann::json b = nlohmann::json::parse(attribute(o, "balcony"), nullptr, false);
    if (!b.is_object()) continue;
    const double area = b.value("plan_area", b.value("width", 0.0) * b.value("depth", 0.0));  // docs/168: an L's own area
    ++out.balconies;
    out.balconyArea += area;
    // Lane lawsafe1: stretched by hand since it was made (its box is not the one it was made with): its sizes are not its own.
    if (b.contains("min") && b.contains("max") && !o.shape.IsNull()) {
      const Bnd_Box now = geom::exactBounds(document.worldShape(o));
      const auto made = [&](int k) { return b.at("max")[k].get<double>() - b.at("min")[k].get<double>(); };
      bool other = false;
      if (!now.IsVoid()) {  // turned a quarter it is still the same
        const gp_XYZ is = now.CornerMax().XYZ() - now.CornerMin().XYZ();
        other = std::abs(is.Z() - made(2)) > 1.0 || std::abs(std::min(is.X(), is.Y()) - std::min(made(0), made(1))) > 1.0 ||
                std::abs(std::max(is.X(), is.Y()) - std::max(made(0), made(1))) > 1.0;
      }
      if (other) {
        balconyReshaped = true;
        AreaRow* storey = nullptr;
        for (AreaRow& r : out.rows)
          if (r.enclosedKnown && (!storey || std::abs(r.elevation - b.value("top", 0.0)) < std::abs(storey->elevation - b.value("top", 0.0)))) storey = &r;
        if (storey) {
          storey->legalKnown = false;
          storey->unread.push_back(o.name + "：形を手で変えたので、床面積・建築面積は未評価。元に戻し、寸法を変えて作り直します。");
        }
      }
    }
    const std::string how = b.value("floor_area", std::string());
    if (how == "exclude") ++out.balconiesExcluded;
    double counted = how == "count" ? area : 0.0;
    if (how.empty()) {
      // docs/175: by the notice (住指発第 115 号 1 (5) → (4)). Its ceiling: the underside of what
      // lies over it (a floor, a roof, a balcony above); nothing: open to the sky.
      ++out.balconiesByNotice;
      const double top = b.value("top", 0.0);
      const Bnd_Box mine = document.worldBounds(o);
      double above = 1e300;
      for (const Object& x : document.objects()) {
        if (x.id == o.id || x.shape.IsNull()) continue;
        const std::string k = attribute(x, "kind");
        if (k != "slab" && k != "roof" && k != "balcony" && k != "canopy" && k != "ceiling") continue;
        const Bnd_Box box = document.worldBounds(x);
        if (box.IsVoid() || mine.IsVoid()) continue;
        const bool over = box.CornerMin().X() < mine.CornerMax().X() - 1 && box.CornerMax().X() > mine.CornerMin().X() + 1 &&
                          box.CornerMin().Y() < mine.CornerMax().Y() - 1 && box.CornerMax().Y() > mine.CornerMin().Y() + 1;
        if (over && box.CornerMin().Z() > top + 1.0) above = std::min(above, box.CornerMin().Z());
      }
      const std::string rail = b.value("rail", std::string("wall"));
      const double opening = above - top - (rail == "wall" ? b.value("rail_height", 1100.0) : 0.0);
      const bool open = above >= 1e299 || (opening >= 1100.0 - 1e-6 && opening >= (above - top) / 2 - 1e-6);
      double within = b.value("within_2m_area", -1.0);
      if (within < 0.0) within = b.value("width", 0.0) * std::max(0.0, std::min(b.value("depth", 0.0), 2000.0 - b.value("behind", 0.0)));
      counted = open ? std::max(0.0, area - within) : area;
    }
    if (counted <= 0.0) continue;
    AreaRow* storey = nullptr;
    // Lane codereview3: the storey it is entered from: the level nearest its floor (one 100 mm under the FL was left out, and the
    // total still read as known). Nearer than 1 m to none: that storey's area is not known.
    double apart = 1e300;
    for (AreaRow& r : out.rows)
      if (const double d = std::abs(r.elevation - b.value("top", 0.0)); r.enclosedKnown && d < apart) apart = d, storey = &r;
    if (!storey || apart > 1000.0) {
      ++balconiesLoose;
      if (storey) storey->legalKnown = false;
      continue;
    }
    storey->legalFloor += counted;
    if (evidence) evidence->floors[storey->level].balconyMm2 += counted;
    out.balconyFloorArea += counted;
    ++out.balconiesCounted;
  }
  // Lane porch (docs/lanes/porch.md): porches and outside steps (Porch.h). The floor part (enclosed, or a recess deeper than
  // it is wide) is added to the lowest storey; the building part is joined below, in place of its canopy's own.
  const std::optional<TopoDS_Shape> storeysJoined = joined(storeyPlans);
  std::optional<BRepClass3d_SolidClassifier> where;  // lane guispeed1: one for all the points (made for each, half of the areas' time)
  if (storeysJoined) where.emplace(*storeysJoined);
  const PlanTest inBuilding = [&](double x, double y) {
    if (!where) return false;
    where->Perform(gp_Pnt(x, y, 0.5), 1e-3);
    return where->State() == TopAbs_IN;
  };
  const std::vector<PorchCount> porches = porchCounts(document, inBuilding);
  for (const PorchCount& c : porches) {
    AreaTable::PorchArea a;
    a.id = c.id;
    a.behind = c.behind;
    a.name = c.name;
    a.type = c.type;
    a.floorMm2 = c.floorMm2;
    a.buildingMm2 = c.buildingMm2;
    a.floorText = c.floorText;
    a.buildingText = c.buildingText;
    a.lookAt = c.lookAt;
    if (c.floorMm2 > 0.0) {
      // Lane codereview4: the storey nearest the porch's floor, not a basement (its area was added to the basement's).
      AreaRow* lowest = nullptr;
      double floorZ = -1e300;
      if (const Object* porch = document.find(c.id); porch && !porch->shape.IsNull())
        if (const Bnd_Box box = document.worldBounds(*porch); !box.IsVoid()) floorZ = box.CornerMax().Z();
      const bool onGround = std::any_of(out.rows.begin(), out.rows.end(), [](const AreaRow& r) { return r.enclosedKnown && !r.basement; });
      for (AreaRow& r : out.rows)
        if (r.enclosedKnown && !(onGround && r.basement) && (!lowest || std::abs(r.elevation - floorZ) < std::abs(lowest->elevation - floorZ))) lowest = &r;
      if (lowest) {
        lowest->legalFloor += c.floorMm2;
        a.level = lowest->level;
        out.porchFloorArea += c.floorMm2;
        if (evidence) evidence->floors[lowest->level].porchMm2 += c.floorMm2;
      } else {
        a.lookAt.push_back("床面積を足す階がありません（壁で閉じた階が無い）。");
      }
    }
    porchOverlapWithStoreys(c, storeysJoined, a);  // lane ifix (例題I 誤-5)
    out.porchAreas.push_back(std::move(a));
  }
  // Lane baywindow (docs/lanes/baywindow.md): the bay windows (BayWindow.h). One that misses a condition of 住指発第115号
  // 1(10) / 神奈川県取扱基準 1-2-10 (or its shelf's part) is added to its storey's floor area and joined to the building
  // area below (同 2-2-6); one that meets them is in neither, and says the values it met.
  const std::vector<BayWindowCount> bays = bayWindowCounts(document);
  for (const BayWindowCount& c : bays) {
    AreaTable::BayWindowArea a;
    a.id = c.id;
    a.name = c.name;
    a.state = c.state;
    a.text = c.text;
    a.note = c.note;
    a.lookAt = c.lookAt;
    AreaRow* storey = nullptr;
    for (AreaRow& r : out.rows)
      if (r.enclosedKnown && std::abs(r.elevation - c.floorLevel) < 1.0) storey = &r;
    if (storey) a.storey = storey->level;
    if (c.floorMm2 > 0.0) {
      if (storey) {
        storey->legalFloor += c.floorMm2;
        a.level = storey->level;
        a.floorMm2 = c.floorMm2;
        out.bayWindowFloorArea += c.floorMm2;
        if (evidence) evidence->floors[storey->level].bayMm2 += c.floorMm2;
      } else {
        a.state = "要確認";
        a.lookAt.push_back("床面積を足す階がありません（出窓の壁が階のレベルに載っていない）。");
      }
    }
    out.bayWindowAreas.push_back(std::move(a));
  }
  bool everyKnown = std::any_of(out.rows.begin(), out.rows.end(), [](const AreaRow& r) { return r.enclosedKnown; });
  for (const AreaRow& r : out.rows) {
    out.enclosedTotal += r.enclosedArea;
    out.roomCentreTotal += r.roomCentre;
    out.slabTotal += r.slabArea;
    if (!r.enclosedKnown) continue;  // rooms at no level's height: no storey
    out.legalTotal += r.legalFloor;
    everyKnown = everyKnown && r.legalKnown;
  }
  // 建築面積 (令 2 条 1 項 2 号): every storey's plan within the wall lines, and roofs' eaves beyond
  // 1 m from the line they bear on, back 1 m from their ends.
  std::vector<TopoDS_Shape> plan = storeyPlans;
  bool eavesUnknown = false;
  int eaves = 0;
  // Lane lawsafe1 (令2条1項2号「外壁又はこれに代わる柱の中心線」): a car port: posts under the roof outside the storeys' plan, and
  // less than half of its outline over that plan. A main roof running out over a porch's posts is not one.
  std::vector<std::string> carports;
  const auto carport = [&](const std::vector<gp_Pnt>& outline) {
    if (!storeysJoined) return false;  // no storey read: the building area stays not known
    const bool posts = std::any_of(document.objects().begin(), document.objects().end(), [&](const Object& c) {
      const std::string kind = attribute(c, "kind");
      if ((kind != "column" && kind != "through_column") || c.shape.IsNull()) return false;
      const Bnd_Box box = document.worldBounds(c);
      if (box.IsVoid() || box.CornerMax().Z() - box.CornerMin().Z() < 1500.0) return false;
      const double x = (box.CornerMin().X() + box.CornerMax().X()) / 2, y = (box.CornerMin().Y() + box.CornerMax().Y()) / 2;
      bool under = false, inside = false;
      for (const double dx : {-200.0, 0.0, 200.0})
        for (const double dy : {-200.0, 0.0, 200.0}) under |= insideOutline(outline, gp_Pnt(x + dx, y + dy, 0.0));
      if (!under) return false;
      for (const double dx : {-200.0, 0.0, 200.0})
        for (const double dy : {-200.0, 0.0, 200.0}) inside |= inBuilding(x + dx, y + dy);
      return !inside;
    });
    if (!posts) return false;
    const double whole = areaOf(slice(outline));
    return whole > 0.0 && overlapWith({outline}, storeysJoined) < whole / 2;
  };
  for (const Object& o : document.objects()) {
    if (attribute(o, "kind") != "roof") continue;
    const nlohmann::json spec = nlohmann::json::parse(attribute(o, "roof_spec"), nullptr, false);
    if (!spec.is_object() || !spec.contains("outline")) {
      eavesUnknown = true;
      continue;
    }
    const gp_Trsf world = document.worldTransform(o);
    std::vector<gp_Pnt> outline;
    for (const auto& p : spec.at("outline")) {
      const gp_Pnt q = gp_Pnt(p.at(0).get<double>(), p.at(1).get<double>(), 0.0).Transformed(world);
      if (outline.empty() || outline.back().Distance(q) > 0.01) outline.emplace_back(q.X(), q.Y(), 0.0);
    }
    if (outline.size() > 1 && outline.front().Distance(outline.back()) <= 0.01) outline.pop_back();
    if (outline.size() < 3) continue;
    const std::string kind = spec.value("kind", std::string("gable"));
    const double eave = spec.value("eave", 600.0), verge = spec.value("gable_eave", 300.0);
    // docs/160: sides with an overhang of their own.
    std::map<int, double> own;
    if (spec.contains("sides") && spec.at("sides").is_array())
      for (const auto& one : spec.at("sides"))
        if (one.is_object() && one.contains("side") && one.contains("eave")) own[one.at("side").get<int>()] = one.at("eave").get<double>();
    double furthest = std::max(eave, verge);
    for (const auto& [side, out] : own) furthest = std::max(furthest, out);
    if (carport(outline))
      if (const auto s = slice(outline)) {
        plan.push_back(*s);
        carports.push_back(o.name);
      }
    if (furthest < 1000.0) continue;  // nothing 1 m out or more
    const std::size_t n = outline.size();
    auto dir = [&](std::size_t i) { return gp_Vec(outline[i], outline[(i + 1) % n]).Normalized(); };
    std::vector<double> overhang(n, eave);
    bool slanted = false;
    for (std::size_t i = 0; i < n; ++i) slanted |= std::abs(dir(i).X()) > 1e-6 && std::abs(dir(i).Y()) > 1e-6 &&
                                                   std::abs(dir(i).Dot(dir(0))) > 1e-6 && std::abs(dir(i).Dot(dir(0))) < 1 - 1e-6;
    if (kind == "shed") {
      gp_Vec fall(spec.value("fall", nlohmann::json::array({0.0, -1.0}))[0].get<double>(),
                  spec.value("fall", nlohmann::json::array({0.0, -1.0}))[1].get<double>(), 0);
      fall.Transform(world);
      if (fall.Magnitude() < 1e-9) {
        eavesUnknown = true;
        continue;
      }
      fall.Normalize();
      for (std::size_t i = 0; i < n; ++i) overhang[i] = std::abs(gp_Vec(dir(i).Y(), -dir(i).X(), 0).Dot(fall)) >= 0.5 ? eave : verge;
    } else if (kind == "gable") {
      const std::vector<int> sides = spec.value("gable_sides", std::vector<int>{});
      if (!sides.empty()) {
        for (const int g : sides)
          if (g >= 0 && g < static_cast<int>(n)) overhang[static_cast<std::size_t>(g)] = verge;
      } else if (n == 4 && !slanted) {
        // One rectangle: the gables at the ends of the ridge (along the longer side, or the shorter one).
        const double a = outline[0].Distance(outline[1]), b = outline[1].Distance(outline[2]);
        const bool ridgeShort = spec.value("ridge", std::string("long")) == "short";
        const bool firstAlong = (a >= b) != ridgeShort;  // side 0 runs along the ridge
        for (std::size_t i = 0; i < n; ++i) overhang[i] = (i % 2 == 0) == firstAlong ? eave : verge;
      } else {
        eavesUnknown = true;  // which sides end in gables is the roof's working-out: not read here
        continue;
      }
    }
    for (const auto& [side, out] : own)
      if (side >= 0 && side < static_cast<int>(n)) overhang[static_cast<std::size_t>(side)] = out;
    for (const int side : spec.value("wall_sides", std::vector<int>{}))  // docs/161: against a wall: none
      if (side >= 0 && side < static_cast<int>(n)) overhang[static_cast<std::size_t>(side)] = 0.0;
    std::vector<double> beyond(n);
    bool any = false;
    for (std::size_t i = 0; i < n; ++i) {
      beyond[i] = std::max(0.0, overhang[i] - 1000.0);
      any |= beyond[i] > 0.0;
    }
    if (!any) continue;
    if (const auto s = slice(grownOutline(outline, beyond))) {
      plan.push_back(*s);
      ++eaves;
    }
  }
  // Canopies (ひさし, docs/147) standing out 1 m or more from the wall's line: back 1 m from their ends.
  // Lane porch: from every end (令2条1項2号「その端から」, 神奈川県取扱基準 図2-8), not the front alone; a side against the
  // building is not an end. A porch's canopy is counted with the porch (its posts, 図2-9).
  std::set<std::string> canopiesOfPorches;
  for (const PorchCount& c : porches)
    if (!c.canopy.empty()) canopiesOfPorches.insert(c.canopy);
  int canopies = 0;
  for (const Object& o : document.objects()) {
    if (attribute(o, "kind") != "canopy") continue;
    if (canopiesOfPorches.count(o.id)) continue;
    bool any = false;
    for (const auto& part : canopyCounted(document, o, inBuilding))
      if (const auto s = slice(part)) {
        plan.push_back(*s);
        any = true;
      }
    canopies += any;
  }
  // Balconies (はね出し縁の類, docs/163) standing out 1 m or more from the wall's line. Lane smallfix6: back 1 m from every
  // end (the front and both sides, 令2条1項2号「その端から」, 神奈川県取扱基準 図2-8) as canopies and porches, not the front
  // alone (docs/168); on posts, to their centre lines (図2-9). BalconyArea.h.
  for (const Object& o : document.objects()) {
    if (attribute(o, "kind") != "balcony") continue;
    const auto c = balconyCounted(document, o, inBuilding);
    if (!c) continue;
    bool any = false;
    for (const auto& part : c->parts)
      if (const auto s = slice(part)) {
        plan.push_back(*s);
        any = true;
      }
    if (!any) continue;
    ++balconiesInBuilding;
    if (c->onPosts) ++balconiesOnPosts;
  }
  for (const PorchCount& c : porches)  // lane porch
    for (const auto& part : c.building)
      if (const auto s = slice(part)) plan.push_back(*s);
  for (const BayWindowCount& c : bays)  // lane baywindow: what counts as floor counts as building area
    for (const auto& part : c.parts)
      if (const auto s = slice(part)) plan.push_back(*s);
  if (const auto all = joined(plan)) {
    out.buildingArea = areaOf(all);
    // Lane codereview3: nor with a wall that cannot be read (its storey's plan is not all there).
    // Lane lawsafe1: nor with walls that do not close, or a balcony reshaped by hand.
    out.buildingKnown = !eavesUnknown && !balconyReshaped && std::none_of(out.rows.begin(), out.rows.end(), [](const AreaRow& r) {
      return r.unreadableWalls > 0 || r.wallsOpen || (r.regions == 0 && !r.unread.empty()); });
    if (evidence) {
      evidence->building = *all;
      if (const auto storeys = joined(storeyPlans)) evidence->storeys = *storeys;
    }
  }
  // What was taken as given, and what was not looked at.
  out.legalNotes.push_back("根拠：建築基準法施行令 第 2 条 第 1 項 第 2 号（建築面積）・第 3 号（床面積）・第 4 号（延べ面積）、e-Gov 法令検索で 2026-11-16 に読んだ版（令和 8 年 11 月 1 日施行）。");
  out.legalNotes.push_back("床面積：壁の中心線で囲まれた所のうち、床（その階のスラブ）のある所。吹抜けは入れない。階段は、着く上の階でも入れた（一般的な扱い。特定行政庁の取扱いを確かめます）。");
  if (!noSlab.empty()) {
    std::string names;
    for (const auto& n : noSlab) names += (names.empty() ? "" : "・") + n;
    out.legalNotes.push_back(names + "：床（スラブ）が無いので、壁で囲まれた所を全部床として数えた。");
  }
  if (!notClosed.empty()) {
    std::string names;
    for (const auto& n : notClosed) names += (names.empty() ? "" : "・") + n;
    out.legalNotes.push_back("要確認：" + names + " は、壁が立っていますが閉じた範囲が無いので、床面積を出せません（延べ面積も未評価）。壁のすき間を閉じます。");
  }
  for (const AreaRow& r : out.rows)  // lane lawsafe1
    for (const std::string& why : r.unread) out.legalNotes.push_back("要確認：" + r.level + "：" + why);
  if (!carports.empty()) {
    std::string names;
    for (const auto& n : carports) names += (names.empty() ? "" : "・") + n;
    out.legalNotes.push_back(names + "：外の柱で支える屋根なので、屋根を受ける線で囲まれた所を建築面積に入れた。高い開放性の扱い（同 2 号ただし書）と床面積は要確認。");
  }
  if (!roofDecks.empty()) {
    std::string names;
    for (const auto& n : roofDecks) names += (names.empty() ? "" : "・") + n;
    out.legalNotes.push_back(names + "：パラペットだけで囲まれ、上に屋根や庇の無い屋上なので、床面積に入れていない。");
  }
  if (!noWalls.empty()) {
    std::string names;
    for (const auto& n : noWalls) names += (names.empty() ? "" : "・") + n;
    out.legalNotes.push_back(names + "：床（スラブ）はあるが、壁で囲まれた所が無いので、床面積は 0 とした（屋上・バルコニーなどなら、その扱いは未評価）。");
  }
  if (!withoutFloor.empty()) {  // lane persona3a (K-02)
    std::string names;
    for (const auto& n : withoutFloor) names += (names.empty() ? "" : "・") + n;
    out.legalNotes.push_back(names + "：室があるのに床（スラブ）が無いので、壁で囲まれた所を床として数えた（床の無い階と同じ扱い）。"
                                     "吹抜けなら室を外し、床ならスラブを描く（工程 3 で要確認）。");
  }
  if (!stepped.empty()) {  // lane refbuild1
    std::string names;
    for (const auto& n : stepped) names += (names.empty() ? "" : "・") + n;
    out.legalNotes.push_back("段差のある床：階の高さから 1 m 以内で上下する床を、その階の床面積に入れた：" + names + "。");
  }
  if (!voids.empty()) {
    std::string names;
    for (const auto& n : voids) names += (names.empty() ? "" : "・") + n;
    out.legalNotes.push_back(names + "：壁の中に床の無い所（吹抜けなど）があり、入れていない。");
  }
  // Lane porch: the porches are worked out below when there are some (the note as it was when there are none).
  out.legalNotes.push_back(porches.empty()
      ? "未評価：壁で囲まれていない所（バルコニー・ポーチ・ピロティなど、開放性による扱い）、柱だけで囲まれた部分、特例軒等、高い開放性の指定（同 2 号ただし書）。"
      : "未評価：壁で囲まれていない所（バルコニー・ピロティなど、開放性による扱い）、ポーチ以外の柱だけで囲まれた部分、特例軒等、高い開放性の指定（同 2 号ただし書）。");
  for (const AreaTable::PorchArea& a : out.porchAreas)
    out.legalNotes.push_back(a.name + "（ポーチ）：床面積 " + a.floorText + "　建築面積 " + a.buildingText);
  for (const AreaTable::BayWindowArea& a : out.bayWindowAreas) out.legalNotes.push_back(a.note);  // lane baywindow
  // docs/162: the total the floor area ratio is worked out from.
  std::vector<std::string> unreadRooms, notBasement, notDwelling;
  out.dwelling = dwellingShare(document, rooms.rows, out.legalTotal);  // A4-4: 法52条3項's limit from the uses
  for (const FloorRatioPart& kind : floorRatioParts()) {
    AreaTable::RatioPart part;
    part.code = kind.code;
    part.label = kind.label;
    part.basis = kind.basis;
    for (const RoomRow& r : rooms.rows) {
      if (r.ratioPart != kind.code) continue;
      if (!r.counted) {
        unreadRooms.push_back(r.name);
        continue;
      }
      if (part.code == "basement_dwelling") {
        // In a basement whose ceiling is 1 m or less above the ground (法 52 条 3 項).
        const AreaRow* storey = nullptr;
        for (const AreaRow& row : out.rows)
          if (row.enclosedKnown && row.level == r.level) storey = &row;
        const double ceiling = r.ceilingHeight > 0.0 ? ceilingUndersideZ(0.0, r.floorOffset, r.ceilingHeight) : storey ? storey->ceiling : 0.0;
        if (!storey || !storey->basement || !storey->judgement.used || ceiling <= 0.0 ||
            storey->elevation + ceiling > storey->judgement.used->groundZ + 1000.0 + 1e-6) {
          notBasement.push_back(r.name);
          continue;
        }
        // A4-4: a room whose use is not 住宅・老人ホーム等 is not this part.
        const std::string use = r.useName.empty() ? out.dwelling.mainUse : r.useName;
        const std::string useKind = dwellingUseKind(use);
        if (!use.empty() && useKind != "住宅" && useKind != "老人ホーム等") {  // no use at all: the limit is not evaluated
          notDwelling.push_back(r.name + (use.empty() ? std::string("（用途が未入力）") : "（" + use + "）"));
          continue;
        }
      }
      ++part.rooms;
      part.area += r.centreArea;
    }
    if (part.rooms == 0) continue;
    if (kind.share > 0.0) part.limit = out.legalTotal * kind.share;
    if (part.code == "basement_dwelling") part.limit = out.dwelling.limit;  // A4-4: 1/3 of the 住宅等 parts
    part.excluded = part.limit >= 0.0 ? std::min(part.area, part.limit) : part.area;
    out.ratioParts.push_back(part);
  }
  out.ratioKnown = everyKnown && unreadRooms.empty();
  // Lane lawsafe1: a 小屋裏物置 that stage 3 takes as a storey (over 1.4 m, or half the storey's floor area or more: 住指発第682号)
  // is a floor the total does not hold.
  {
    const AtticStorages lofts = atticStoragesOf(document);
    for (const AreaRow& r : out.rows) {
      double sum = 0.0;
      bool high = false;
      for (const AtticStorage& s : lofts.items)
        if (s.level == r.level) sum += s.countedM2(), high |= s.hMax > 1400.0 + 1e-6;
      if (sum <= 0.0 || (!high && (!r.legalKnown || sum < permitAreaValue(document, r.legalFloor) / 2 - 1e-9))) continue;
      out.ratioKnown = false;
      out.legalNotes.push_back("要確認：" + r.level + " の小屋裏物置は階として扱う大きさなのに、延べ面積に入っていない。"
                               "高さ 1.4 m 以下・その階の床面積の 1/2 未満にするか、階として作ります。");
    }
  }
  for (const AreaTable::RatioPart& part : out.ratioParts)  // A4-4: no use, no limit: not evaluated
    if (part.code == "basement_dwelling" && out.dwelling.state != "算出") out.ratioKnown = false;
  out.ratioTotal = out.legalTotal;
  for (const AreaTable::RatioPart& part : out.ratioParts) out.ratioTotal -= part.excluded;
  out.ratioTotal = std::max(0.0, out.ratioTotal);
  out.legalNotes.push_back("延べ面積は各階の床面積の合計。容積率の算定の延べ面積は、そこから「容積率の区分」を付けた室の面積（壁芯）を引いた値"
                           "（区分ごとに、延べ面積に割合を掛けた面積まで）。根拠：施行令 第 2 条 第 1 項 第 4 号ただし書・第 3 項、建築基準法 第 52 条 第 6 項 "
                           "第 1 号・第 2 号、施行令 第 135 条の 16、e-Gov 法令検索で 2026-11-17 に読んだ版（令：令和 8 年 11 月 1 日施行、法：令和 8 年 5 月 27 日施行）。");
  if (out.ratioParts.empty()) {
    out.legalNotes.push_back("容積率の区分を付けた室が無いので、容積率の算定の延べ面積は延べ面積と同じ（車庫・備蓄倉庫・昇降路・共用廊下などの区分を付けた室があれば、分けて算定します）。");
  } else {
    for (const AreaTable::RatioPart& part : out.ratioParts) {
      std::string line = "容積率の算定で入れない部分：" + part.label + " " + std::to_string(part.rooms) + " 室 " + number(part.area / 1e6, 2) + " ㎡";
      if (part.limit >= 0.0)
        line += "、限度 " + number(part.limit / 1e6, 2) + " ㎡ → " + number(part.excluded / 1e6, 2) + " ㎡ を引いた";
      else
        line += "（限度なし）を引いた";
      out.legalNotes.push_back(line + "（" + part.basis + "）。");
    }
    out.legalNotes.push_back("区分を付けた室は、室の面積（壁芯）をそのまま引いた（室の中に床の無い所があれば、その分多く引いている）。その部分が条文の用途に当たるか"
                             "（専ら駐車のため、専ら防災のため、床に据え付ける蓄電池、など）は見ていない。");
  }
  if (!unreadRooms.empty()) {
    std::string names;
    for (const std::string& n : unreadRooms) names += (names.empty() ? "" : "・") + n;
    out.legalNotes.push_back("容積率の算定の延べ面積は未評価：区分を付けた室（" + names + "）が閉じていない、または同じ所に室が 2 つある。");
  }
  if (!notBasement.empty()) {
    std::string names;
    for (const std::string& n : notBasement) names += (names.empty() ? "" : "・") + n;
    out.legalNotes.push_back("「地階の住宅等」を付けた室のうち " + names + " は、地階で天井が地盤面から 1 m 以下の室でない（または地盤面・天井の高さが分からない）ので引いていない。");
  }
  if (!notDwelling.empty()) {
    std::string names;
    for (const std::string& n : notDwelling) names += (names.empty() ? "" : "・") + n;
    out.legalNotes.push_back("「地階の住宅等」を付けた室のうち " + names + " は、用途が住宅・老人ホーム等でないので引いていない（法52条3項）。");
  }
  bool dwellingMarked = false;
  for (const RoomRow& r : rooms.rows) dwellingMarked |= r.counted && r.ratioPart == "basement_dwelling";
  if (dwellingMarked) {
    // A4-4: the limit from the uses (法52条3項「住宅及び老人ホーム等の用途に供する部分の床面積の合計の三分の一」).
    if (out.dwelling.state == "算出")
      out.legalNotes.push_back("地階の住宅等の限度：住宅等の部分の床面積 " + number(out.dwelling.area / 1e6, 2) + " ㎡ の 1/3 = " +
                               number(out.dwelling.limit / 1e6, 2) + " ㎡（" + kBasementLaw + "）。天井の高さは室の天井高、無ければ階の天井の高さ。");
    else
      out.legalNotes.push_back("地階の住宅等の限度は未評価：主要用途が未入力（計画概要で入れます）。容積率の算定の延べ面積も未評価。");
    if (out.dwelling.state == "算出")
      for (const std::string& n : out.dwelling.notes) out.legalNotes.push_back(n);
  }
  out.legalNotes.push_back("未評価：特定行政庁が認める機械室等（同 第 6 項 第 3 号）、同じ敷地のほかの建築物の床面積、容積率の最低限度の算定。");
  if (eaves > 0) out.legalNotes.push_back("建築面積：1 m 以上出た軒は、その先から 1 m 下がった線まで入れた（屋根を載せた線から測った）。");
  if (canopies > 0)  // lane porch: from every end, not the front alone
    out.legalNotes.push_back("建築面積：壁の中心線から 1 m 以上出た庇は、その端（先と両側。建物の壁に付く側を除く）から 1 m 後退した線の内側を入れた"
                             "（令2条1項2号、神奈川県建築基準法取扱基準 p48 図2-8" + kanagawaRuleAside(document) + "）。");
  // docs/166: the ground and the basements.
  if (!out.grounds.problem.empty()) out.legalNotes.push_back("地盤面の区分：" + out.grounds.problem + "。");
  if (out.grounds.grounds.empty()) {
    out.legalNotes.push_back("地盤面：「GL」という名前のレベルが無いので、地階かどうかは見ていない（未評価。地階の建築面積・法 52 条 3 項）。");
  } else {
    if (out.grounds.zoned) {
      std::string parts;
      for (const BasementGround& g : out.grounds.grounds) parts += (parts.empty() ? "" : "・") + g.name + " Z " + number(g.z, 0);
      out.legalNotes.push_back("地盤面：" + out.grounds.source + "（" + parts + "）。階ごとに、指定した区分、無ければいちばん低い区分で地階を判定した（判定されにくい側）。"
                               "地階は令 1 条 2 号（床が地盤面下で、床から地盤面までが天井の高さの 1/3 以上）。" + kBasementLaw + "。");
    } else {
      out.legalNotes.push_back((out.grounds.calculated
                                   ? "地盤面：" + out.grounds.source + "、Z " + number(out.grounds.grounds.front().z, 0) + " とした（建物が周りの地面と接する位置の平均の高さ、令 2 条 2 項）。"
                                   : "地盤面：レベル「GL」の高さ " + number(out.grounds.grounds.front().z, 0) +
                                         " とした（建物が周りの地面と接する位置の平均の高さ、令 2 条 2 項。高低差が 3 m を超える時の扱いは見ていない）。") +
                               std::string(
                               "地階は令 1 条 2 号（床が地盤面下で、床から地盤面までが天井の高さの 1/3 以上）、e-Gov 法令検索で 2026-11-17 に読んだ版。"));
    }
    for (const AreaRow& r : out.rows)
      if (r.basement)
        out.legalNotes.push_back(r.level + "：地階（床から地盤面まで " + number(r.judgement.used->depth, 0) + "、天井の高さ " + number(r.ceiling, 0) +
                                 (r.ceilingFromRooms ? "（室の天井高の平均）" : "（次のレベルまで）") + "）。");
    // A4-4: the numbers of every storey whose floor is under a ground, or with a word from the designer.
    for (const AreaRow& r : out.rows) {
      if (!r.enclosedKnown) continue;
      bool under = !r.judgement.designation.empty();
      for (const BasementAgainst& a : r.judgement.against) under |= a.depth > 1e-6;
      if (under) out.legalNotes.push_back("地階の判定　" + basementNumbers(r.level, r.ceiling, r.judgement));
    }
    if (!basementsLeftOut.empty()) {
      std::string names;
      for (const std::string& n : basementsLeftOut) names += (names.empty() ? "" : "・") + n;
      out.legalNotes.push_back("建築面積：地階で地盤面上 1 m 以下の " + names + " は入れていない（上の階で覆われている所は、上の階として入る）。");
    }
    if (!basementsKept.empty()) {
      std::string names;
      for (const std::string& n : basementsKept) names += (names.empty() ? "" : "・") + n;
      out.legalNotes.push_back("建築面積：地階の " + names + " は、上の端（次のレベル）が地盤面から 1 m を超えるので入れた。");
    }
  }
  if (balconiesInBuilding > balconiesOnPosts) out.legalNotes.push_back("建築面積：壁の中心線から 1 m 以上出たバルコニーは、その端（先と両側）から 1 m 下がった線の内側を入れた（はね出し縁の類として。令 2 条 1 項 2 号「その端から」、神奈川県 建築基準法取扱基準 図2-8。建物に付く側は端としない）。");
  if (balconiesOnPosts > 0)
    out.legalNotes.push_back("建築面積：柱で支えたバルコニー " + std::to_string(balconiesOnPosts) + " 個は、柱の中心線まで全部入れた（令 2 条 1 項 2 号「外壁又はこれに代わる柱の中心線」。特定行政庁の取扱いを確かめます）。");
  if (out.balconies > 0) {
    std::string line = "バルコニー " + std::to_string(out.balconies) + " 個（床の合計 " + number(out.balconyArea / 1e6, 2) + " ㎡）：";
    line += "床面積に入れた " + std::to_string(out.balconiesCounted) + " 個（" + number(out.balconyFloorArea / 1e6, 2) + " ㎡）。通達どおりに数えた " +
            std::to_string(out.balconiesByNotice) + " 個、手で「入れない」とした " + std::to_string(out.balconiesExcluded) + " 個。";
    out.legalNotes.push_back(line);
    out.legalNotes.push_back("バルコニーの床面積：昭和 61 年 4 月 30 日 建設省住指発第 115 号「床面積の算定方法について」1 (5)（吹きさらしの廊下に準じる）・(4)"
                             "（外気に有効に開放されている部分の高さが 1.1 m 以上かつ天井の高さの 1/2 以上なら、幅 2 m までは算入しない）。国土交通省の通達のページで "
                             "2026-11-18 に読んだ。2 m は壁の中心線から、天井の高さは真上の床・屋根・バルコニーの下の面まで（上に何も無ければ開放とした）、"
                             "開放の高さは腰壁の上から（手すり・手すりなしは床から）。");
    out.legalNotes.push_back("未評価（バルコニー）：隣地・ほかの建物からの離れ（外気に有効に開放か）、2 面以上開放の角、手すりの開放の割合。特定行政庁の取扱いを確かめます。");
    if (balconiesLoose > 0)
      out.legalNotes.push_back("床面積に入れるとしたバルコニーのうち " + std::to_string(balconiesLoose) + " 個は、床の高さの近く（1 m 以内）にレベル（階）が無いので入れていない（いちばん近い階の床面積は未評価）。");
  }
  if (eavesUnknown) out.legalNotes.push_back("建築面積は未評価：1 m 以上出た軒のどこが妻かを読めない屋根がある（L 字などの切妻）。");
  if (!everyKnown) out.legalNotes.push_back("床面積を出せない階がある（形を直接変えて壁として読めない壁がある）：その階と延べ面積は未評価。");
  (void)stairsArriving;
  return out;
}
// Lane perf7: the table, the floors' extents and the 求積図 of one making (the shapes are read only).
static AreaTable measureAreas(const Document& document, detail::AreaGeometry* evidence = nullptr) {
  using Measured = std::pair<AreaTable, detail::AreaGeometry>;
  const auto measured = document.keptButDevices<std::shared_ptr<const Measured>>("measured_areas", [&] {
    auto made = std::make_shared<Measured>();
    made->first = measureAreasMade(document, &made->second);
    return std::shared_ptr<const Measured>(std::move(made));
  });
  if (evidence) *evidence = measured->second;
  return measured->first;
}

// Lane permitspeed: kept with the document (Document::kept): the permit workflow's stages ask for it 7-16 times each.
AreaTable areaTable(const Document& document) {
  return document.keptButDevices<AreaTable>("area_table", [&] { return measureAreas(document); });
}

namespace detail {
std::map<std::string, std::array<double, 4>> legalFloorExtents(const Document& document) {  // lane guidefix1
  using Extents = std::map<std::string, std::array<double, 4>>;
  return document.keptButDevices<Extents>("legal_floor_extents", [&] {
    AreaGeometry geometry;
    measureAreas(document, &geometry);
    Extents out;
    for (const auto& [level, floor] : geometry.floors) {
      const TopoDS_Shape& shape = floor.counted.IsNull() ? floor.enclosed : floor.counted;
      if (shape.IsNull()) continue;
      Bnd_Box box;
      BRepBndLib::AddOptimal(shape, box, false, false);  // straight wall lines: exact, no triangulation, no tolerance
      if (box.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      box.Get(x0, y0, z0, x1, y1, z1);
      const auto tenth = [](double v) { return std::round(v * 10.0) / 10.0 + 0.0; };
      out[level] = {tenth(x0), tenth(x1), tenth(y0), tenth(y1)};
    }
    return out;
  });
}

double legalFloorWithin(const Document& document, const std::string& level, const std::array<double, 4>& rect) {  // lane houses6a
  using Floors = std::map<std::string, TopoDS_Shape>;
  const Floors& floors = document.keptButDevices<Floors>("legal_floor_shapes", [&] {
    AreaGeometry geometry;
    measureAreas(document, &geometry);
    Floors out;
    for (const auto& [name, floor] : geometry.floors) out[name] = floor.counted.IsNull() ? floor.enclosed : floor.counted;
    return out;
  });
  const auto it = floors.find(level);
  if (it == floors.end() || it->second.IsNull() || rect[1] - rect[0] < 1.0 || rect[3] - rect[2] < 1.0) return -1.0;
  Bnd_Box box;
  BRepBndLib::Add(it->second, box);
  if (box.IsVoid()) return -1.0;
  double x0, y0, z0, x1, y1, z1;
  box.Get(x0, y0, z0, x1, y1, z1);
  try {
    const TopoDS_Shape part = BRepPrimAPI_MakeBox(gp_Pnt(rect[0], rect[2], z0 - 100.0), gp_Pnt(rect[1], rect[3], z1 + 100.0)).Shape();
    TopTools_ListOfShape arguments, tools;
    arguments.Append(it->second);
    tools.Append(part);
    BRepAlgoAPI_Common common;
    common.SetArguments(arguments);
    common.SetTools(tools);
    common.SetNonDestructive(true);
    common.Build();
    if (!common.IsDone() || common.HasErrors()) return -1.0;
    return geom::volume(common.Shape());  // the storeys' floors are plates 1 mm thick: mm3 = mm2
  } catch (const Standard_Failure&) {
    return -1.0;
  }
}
}  // namespace detail

Result<std::vector<draw::Sheet>> areaEvidenceSheets(const Document& document, double scale) {
  using R = Result<std::vector<draw::Sheet>>;
  if (!(scale > 0) || !std::isfinite(scale)) return R::failure("縮尺を指定します");
  detail::AreaGeometry geometry;
  const auto areas = measureAreas(document, &geometry);
  std::vector<draw::Sheet> sheets;
  draw::SheetSpec spec;
  spec.scale = scale;
  const auto project = projectOutline(document);
  if (const auto name = project.find("project_name"); name != project.end()) spec.title.project = name->second;
  spec.title.author = designerOnDrawings(document);  // docs/363
  spec.labelPlacements = labelPlacementsOf(document);   // docs/392
  spec.labelEdits = labelEditsOf(document);  // lane f6
  const auto advance = [&](const std::string& title) {
    spec.title.drawing = title;
    const auto number = sheets.size() + 1;
    spec.title.number = std::string(number < 10 ? "A-0" : "A-") + std::to_string(number);
  };
  for (const auto& page : detail::areaEvidencePages(document, areas, geometry, scale)) {
    advance(page.view.spec.title);
    auto laid = draw::layoutSheetWithTables(page.view, page.tables, spec);
    if (!laid) return R::failure(laid.error());
    sheets.push_back(std::move(*laid));
    for (const auto& table : page.continuation) {
      advance(table.title);
      auto continued = draw::tableSheet(table, spec);
      if (!continued) return R::failure(continued.error());
      sheets.push_back(std::move(*continued));
    }
  }
  if (sheets.empty()) return R::failure("求積図の範囲がありません。階レベルと壁の囲いを確認します。");
  return sheets;
}

std::string roomTagText(const RoomRow& room) {
  if (!room.closed) return room.name + "（閉じていない）";
  if (!room.counted) return room.name;
  return room.name + "  " + number(writtenRoomArea(room), 2) + " m²";
}
double writtenRoomArea(const RoomRow& room) {
  return room.writtenAreaM2 >= 0 ? room.writtenAreaM2 : std::floor(room.centreArea / 1e4 + 1e-6) / 100.0;
}
// Lane ifix (例題I 誤-2): on the permit's papers, the area as they write it (permitArea: 切り捨て or as chosen).
std::string roomTagText(const Document& document, const RoomRow& room) {
  if (!room.closed || !room.counted) return roomTagText(room);
  return room.name + "  " + permitArea(document, room.centreArea);
}

bool tableHasContent(const draw::Table& table, int which) {
  if (table.rows.empty() || (which == 0 && table.rows.size() <= 1)) return false;  // the openings' total only
  if (which == 3) {
    bool any = false;
    for (const auto& row : table.rows)
      for (std::size_t c = 2; c < row.size(); ++c)
        any |= !row[c].empty() && row[c] != "―" && row[c] != "未入力" && row[c] != "対象外";  // lane draftfix2: written for blanks
    return any;  // no finishes given: nothing
  }
  return true;
}

// Lane handcheck3: the area of the section of `solid` by the plane through `at` with the normal `n`. Of flat faces with straight edges:
// half the sum, over the section's sides, of their distance from a point times their length (the divergence theorem); any other shape by
// cutting the plane with it. None when neither gives one.
static std::optional<double> sectionArea(const TopoDS_Shape& solid, const gp_Pnt& at, const gp_Dir& n) {
  double twice = 0.0;
  bool straight = true;
  for (TopExp_Explorer f(solid, TopAbs_FACE); f.More() && straight; f.Next()) {
    const TopoDS_Face face = TopoDS::Face(f.Current());
    const BRepAdaptor_Surface surface(face, false);
    straight = surface.GetType() == GeomAbs_Plane;
    if (!straight) break;
    const gp_Dir axis = surface.Plane().Axis().Direction();
    gp_Vec across = gp_Vec(face.Orientation() == TopAbs_REVERSED ? axis.Reversed() : axis);
    // A face whose frame is left-handed has its axis' other side out.
    if (!surface.Plane().Position().Direct()) across.Reverse();
    across -= gp_Vec(n) * across.Dot(gp_Vec(n));
    const bool parallel = across.Magnitude() < 1e-9;
    if (!parallel) across.Normalize();
    const gp_Vec along = gp_Vec(n).Crossed(across);
    std::vector<std::pair<double, double>> crossings;  // along the cut, and its distance from `at`
    for (TopExp_Explorer e(face, TopAbs_EDGE); e.More(); e.Next()) {
      const TopoDS_Edge edge = TopoDS::Edge(e.Current());
      if (BRep_Tool::Degenerated(edge)) continue;
      if (BRepAdaptor_Curve(edge).GetType() != GeomAbs_Line) {
        straight = false;
        break;
      }
      if (parallel) continue;
      const gp_Vec a(at, BRep_Tool::Pnt(TopExp::FirstVertex(edge))), b(at, BRep_Tool::Pnt(TopExp::LastVertex(edge)));
      const double da = a.Dot(gp_Vec(n)), db = b.Dot(gp_Vec(n));
      if ((da >= 0) == (db >= 0)) continue;
      const gp_Vec p = a + (b - a) * (da / (da - db));
      crossings.emplace_back(p.Dot(along), p.Dot(across));
    }
    std::sort(crossings.begin(), crossings.end());
    if (crossings.size() % 2 != 0) straight = false;
    for (std::size_t k = 0; straight && k + 1 < crossings.size(); k += 2) twice += crossings[k].second * (crossings[k + 1].first - crossings[k].first);
  }
  if (straight) return twice / 2;
  try {
    Bnd_Box box = geom::exactBounds(solid);
    if (box.IsVoid()) return std::nullopt;
    const double reach = at.Distance(box.CornerMin()) + box.CornerMin().Distance(box.CornerMax());
    const TopoDS_Shape plane = BRepBuilderAPI_MakeFace(gp_Pln(at, n), -reach, reach, -reach, reach);
    TopTools_ListOfShape arguments, tools;
    arguments.Append(plane), tools.Append(solid);
    BRepAlgoAPI_Common common;
    common.SetArguments(arguments), common.SetTools(tools);
    common.SetNonDestructive(true);
    common.Build();
    if (!common.IsDone() || common.HasErrors()) return std::nullopt;
    return geom::area(common.Shape());
  } catch (const Standard_Failure&) {
    return std::nullopt;
  }
}

// Lane handcheck3: the area of each layer of a wall in the layer's own middle plane. At an outer corner the outer layers are longer than the
// inner ones, and a roof cuts them lower; the volume over the thickness gave every layer the area in the middle of the wall. None when they
// do not make up the wall's volume.
static std::vector<double> wallLayerAreas(const Document& document, const Object& wall, const Modeler::LayerUsage& usage, const TopoDS_Shape& shape, double volume) {
  const auto line = Modeler::wallReferenceLine(document, wall);
  if (!line || line->first.Distance(line->second) < 1e-6) return {};
  const gp_Dir left = gp::DZ().Crossed(gp_Dir(gp_Vec(line->first, line->second)));
  std::vector<double> areas;
  double across = usage.offset, total = 0.0;
  const double way = usage.towardsLeft ? 1.0 : -1.0;
  for (const auto& l : usage.layers) {
    const auto area = sectionArea(shape, line->first.Translated(gp_Vec(left) * (across + way * l.thickness / 2)), left);
    if (!area || *area < 0) return {};
    areas.push_back(*area);
    total += *area * l.thickness;
    across += way * l.thickness;
  }
  return std::abs(total - volume) <= volume * 0.01 ? areas : std::vector<double>{};
}

LayerQuantities layerQuantities(const Document& document) {
  LayerQuantities out;
  std::map<std::tuple<int, std::string, long long>, std::size_t> at;  // (part order, name, thickness in 0.01 mm) -> row
  for (const Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if (kind != "wall" && kind != "slab" && kind != "roof") continue;
    if (o.shape.IsNull()) continue;
    const auto usage = Modeler::layerUsage(document, o);
    if (!usage) {
      ++out.withoutLayers;
      continue;
    }
    double thickness = 0.0;
    for (const auto& l : usage->layers) thickness += l.thickness;
    if (thickness <= 0.0) continue;
    const TopoDS_Shape shape = document.worldShape(o);
    const double bodyVolume = geom::volume(shape), bodyArea = bodyVolume / thickness;
    const std::vector<double> own = usage->wall ? wallLayerAreas(document, o, *usage, shape, bodyVolume) : std::vector<double>{};  // lane handcheck3
    const auto written = writtenLayers(document, o);  // lane panelfix2: the area by the body's own layers, the 野地板 as the frame has it
    const int order = kind == "wall" ? 0 : kind == "slab" ? 1 : 2;
    const std::string part = kind == "wall" ? "壁" : kind == "slab" ? "床" : "屋根";
    std::set<std::size_t> counted;
    std::size_t nth = 0;
    for (const auto& l : written ? written->layers : usage->layers) {
      const double area = nth < own.size() ? own[nth] : bodyArea;
      ++nth;
      const auto key = std::make_tuple(order, l.name, std::llround(l.thickness * 100));
      auto found = at.find(key);
      if (found == at.end()) {
        found = at.emplace(key, out.rows.size()).first;
        out.rows.push_back({part, l.name, l.thickness, 0, 0.0, 0.0});
      }
      LayerQuantityRow& row = out.rows[found->second];
      if (counted.insert(found->second).second) ++row.elements;  // a layer twice in one element (board both sides): one element
      row.area += area;
      row.volume += area * l.thickness;
    }
  }
  // Lane modeler-c (C1-1): the roofs' sheet metal, by length.
  {
    std::map<std::pair<int, std::string>, std::size_t> metal;
    for (const Object& o : document.objects()) {
      if (attribute(o, "kind") != "roof_flashing" || o.shape.IsNull()) continue;
      const nlohmann::json length = nlohmann::json::parse(attribute(o, "flashing_length"), nullptr, false);
      const nlohmann::json spec = nlohmann::json::parse(attribute(o, "flashing_spec"), nullptr, false);
      if (!length.is_array() || length.empty() || !length[0].is_number()) continue;
      const double rise = spec.is_array() && spec.size() > 1 && spec[0].is_number() ? spec[0].get<double>() : 0.0;
      const double width = spec.is_array() && spec.size() > 1 && spec[1].is_number() ? spec[1].get<double>() : 0.0;
      const double valley = length.size() > 2 && length[2].is_number() ? length[2].get<double>() : 0.0;
      auto add = [&](int order, const char* name, const std::string& sizes, double mm) {
        if (mm < 1.0) return;
        auto found = metal.find({order, sizes});
        if (found == metal.end()) {
          found = metal.emplace(std::make_pair(order, sizes), out.sheetMetal.size()).first;
          out.sheetMetal.push_back({name, sizes, 0, 0.0});
        }
        ++out.sheetMetal[found->second].roofs;
        out.sheetMetal[found->second].length += mm;
      };
      add(0, "雨押さえ", "立上り " + number(rise, 0) + "・幅 " + number(width, 0), length[0].get<double>());
      add(1, "谷板金", "幅 " + number(width, 0) + "（谷の両側に）", valley);
    }
    if (!out.sheetMetal.empty())
      out.notes.push_back("屋根板金（雨押さえ・谷板金）は長さ。屋根の上の面に沿って測った値で、重ね・継手・役物・ロスは入っていない。");
  }
  std::stable_sort(out.rows.begin(), out.rows.end(), [](const LayerQuantityRow& a, const LayerQuantityRow& b) {
    auto rank = [](const std::string& p) { return p == "壁" ? 0 : p == "床" ? 1 : 2; };
    return rank(a.part) < rank(b.part);
  });
  // Lane handcheck3: how they are counted, where it is not how 公共建築数量積算基準（令和5年改定）第5編第2章 counts (an opening of 0.5 m2 or
  // less left in, a room's wall up to its ceiling): https://www.mlit.go.jp/common/001178206.pdf
  out.notes.push_back("壁の面積は、層ごとに、その層の厚さの中央の面で測った値（外の角では外側の層ほど長い）。床・屋根は体積÷厚さ（屋根は勾配なり）。体積は、面積×層の厚さ。");
  out.notes.push_back("数え方：開口は、小さい物（0.5 ㎡ 以下）も全部引く。壁は壁の高さいっぱい（天井の裏・床の厚さの所も）で、天井までの仕上げの面積ではない。重ね・割付・ロスは入っていない概算。");
  // Lane roofux1fix: a frame's 野地板 (inputs.roof_parts) and the roof's 野地板 layer are one thing, in this table and in the take-off.
  if (std::any_of(out.rows.begin(), out.rows.end(), [](const LayerQuantityRow& r) { return r.part == "屋根" && r.name.find("野地板") != std::string::npos; }) &&
      std::any_of(document.objects().begin(), document.objects().end(),
                  [](const Object& o) { return attribute(o, "kind") == "roof_sheathing" && !attribute(o, "frame_key").empty(); }))
    out.notes.push_back("屋根の「野地板」の行は、木材の拾い出しの「野地板」（架構の部材）と同じ板。両方を足さない（どちらか 1 つで数える）。");
  if (std::string differs = roofBoardNote(document); !differs.empty()) out.notes.push_back(std::move(differs));  // lane panelfix2
  out.notes.push_back("同じ部材に同じ層が 2 枚ある時（石膏ボード両面など）は、面積を 2 回数え、部材の数は 1 つ。");
  if (out.withoutLayers > 0)
    out.notes.push_back("層の無い壁・床・屋根（仕様・種類の層が無い、または厚さを変えて層の合計と合わない物）" + std::to_string(out.withoutLayers) + " 個は入っていない。");
  return out;
}

// Lane uxwalk1: the room a device is in. A vent goes through the outer wall, and one pressed on the wall's outer half was in
// no room (「給気口が室にありません」): then the room its air comes to (a supply) or leaves (an exhaust), as the undercut's.
template <typename RoomOf>
int ventRoom(const Modeler::DeviceInfo& d, const RoomOf& roomOf) {
  const int at = roomOf(d.position);
  if (at >= 0 || !d.airflow || (d.kind != "supply_vent" && d.kind != "exhaust_fan" && d.kind != "range_hood")) return at;
  return roomOf(d.position.Translated(gp_Vec(*d.airflow) * (d.kind == "supply_vent" ? 400.0 : -400.0)));
}

// Lane drawreview5: whether a cooking appliance uses fire, one rule for the 換気 and the 内装制限 (例題K's IH: 「器具が無い」 on the
// plan, 準不燃 in the 仕上げ表). An electric one does not; one whose fuel is not given counts. A sealed one uses fire: it is out of
// the 換気 alone (令第20条の3 第1項第一号).
static bool cookingUsesFire(const Modeler::DeviceInfo& d) { return d.kind == "cooking_appliance" && d.fuel != "electric"; }

std::vector<FireRoomRow> fireRoomVentilation(const Document& document) {
  std::vector<FireRoomRow> out;
  const auto devices = Modeler::devicesIn(document);
  if (std::none_of(devices.begin(), devices.end(), [](const auto& d) { return d.kind == "cooking_appliance"; })) return out;
  // The closed rooms with their floor heights, as the ventilation paths find them.
  struct Room {
    RoomInfo info;
    double z0 = 0, z1 = 0;
  };
  std::vector<Room> rooms;
  std::vector<double> floors;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name)) floors.push_back(l.elevation);
  std::sort(floors.begin(), floors.end());
  for (RoomInfo& r : Modeler::roomsIn(document)) {
    if (!r.closed || r.centre.size() < 3) continue;
    Room room;
    room.z0 = r.at.Z() - 1.0;
    room.z1 = r.at.Z() + 3000.0;
    for (double f : floors)
      if (f > r.at.Z() + 1.0) {
        room.z1 = f;
        break;
      }
    room.info = std::move(r);
    rooms.push_back(std::move(room));
  }
  const auto inside = [](const std::vector<gp_Pnt>& outline, double x, double y) {
    bool in = false;
    for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
      const gp_Pnt& a = outline[i];
      const gp_Pnt& b = outline[j];
      if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
    }
    return in;
  };
  const auto roomOf = [&](const gp_Pnt& p) -> int {
    for (std::size_t i = 0; i < rooms.size(); ++i)
      if (p.Z() >= rooms[i].z0 && p.Z() < rooms[i].z1 && inside(rooms[i].info.centre, p.X(), p.Y())) return static_cast<int>(i);
    return -1;
  };
  std::map<int, std::vector<const Modeler::DeviceInfo*>> byRoom;
  for (const auto& d : devices)
    if (d.kind == "cooking_appliance" || d.kind == "range_hood" || d.kind == "exhaust_fan" || d.kind == "supply_vent")
      byRoom[ventRoom(d, roomOf)].push_back(&d);
  const auto fuelName = [](const std::string& f) {
    return f == "city_gas" ? "都市ガス" : f == "lpg" ? "LPガス" : f == "kerosene" ? "灯油" : f == "electric" ? "電気" : "燃料未入力";
  };
  for (const auto& [index, list] : byRoom) {
    if (std::none_of(list.begin(), list.end(), [](const auto* d) { return d->kind == "cooking_appliance"; })) continue;
    FireRoomRow row;
    if (index >= 0) {
      row.name = rooms[index].info.name.empty() ? "（室名なし）" : rooms[index].info.name;
      row.level = rooms[index].info.level;
    } else {
      row.name = "（閉じた室の外）";
    }
    double kq = 0, heatKw = 0;
    bool fire = false, missing = false;
    std::string lines;
    for (const auto* d : list) {
      if (d->kind == "supply_vent") continue;  // looked at by fireRoomFindings, not selected
      row.devices.push_back(d->id);
      if (d->kind != "cooking_appliance") continue;
      std::string line = "こんろ等：" + std::string(fuelName(d->fuel));
      if (d->heat) line += " " + number(*d->heat, 2) + (d->fuel == "kerosene" ? " kg/h" : " kW");
      if (d->sealed) {
        line += "（密閉式：令第20条の3 第1項第一号で数えない）";
      } else if (!cookingUsesFire(*d)) {
        line += "（電気：火を使用する設備として数えない。令・告示の本文ではなく実務の扱い）";
      } else if (d->fuel.empty() || !d->heat) {
        line += "（燃料・発熱量を入れます）";
        missing = true;
        fire = true;
      } else {
        const double k = d->fuel == "kerosene" ? 12.1 : 0.93;
        kq += k * *d->heat;
        heatKw += d->fuel == "kerosene" ? *d->heat * 43.1 / 3.6 : *d->heat;  // 告示1826号 別表: 灯油 1kg 43.1MJ
        fire = true;
        line += "　K " + number(k, 2);
      }
      lines += "\n" + line;
    }
    if (!fire) {
      row.state = "対象外";
      const bool sealed = std::any_of(list.begin(), list.end(), [](const auto* d) { return cookingUsesFire(*d); });
      row.details = std::string(sealed ? "換気の量を計算する" : "火を使用する") + "設備器具が無い（密閉式・電気だけ）" + lines;
      out.push_back(std::move(row));
      continue;
    }
    // docs/lanes/vent2.md (A2-1): 第1項第二号・第三号 from the room's windows, and the places of its vents (第2項第一号イ).
    const FireRoomFindings findings =
        fireRoomFindings(document, index >= 0 ? rooms[index].info.id : ObjectId(), list, heatKw, !missing);
    if (findings.exempt) {
      row.state = "対象外";
      row.details = findings.exemptText + lines;
      out.push_back(std::move(row));
      continue;
    }
    for (const std::string& l : findings.lines) lines += "\n" + l;
    // N: the hood's form; a fan without a hood 40. A hood whose form is not given: 30 (the larger of the hoods'),
    // said so.
    int n = 0;
    bool hoodUnknown = false, flowMissing = false;
    double effective = 0;
    int exhausts = 0;
    for (const auto* d : list) {
      if (d->kind != "range_hood" && d->kind != "exhaust_fan") continue;
      ++exhausts;
      int thisN = 40;
      std::string form = "フードなし";
      if (d->kind == "range_hood") {
        if (d->hood == "i") thisN = 30, form = "排気フード イ形";
        else if (d->hood == "ro") thisN = 20, form = "排気フード ロ形";
        else if (d->hood == "none") thisN = 40, form = "フードなし";
        else thisN = 30, form = "排気フード（形が未入力：イ形とみなす）", hoodUnknown = true;
      }
      n = std::max(n, thisN);
      std::string line = std::string(d->kind == "range_hood" ? "レンジフード：" : "換気扇：") + form;
      if (d->flowM3h) {
        effective += *d->flowM3h;
        line += "　有効換気量 " + number(*d->flowM3h, 1) + " m³/h";
        if (!d->flowSource.empty()) line += "（" + d->flowSource + "）";
      } else {
        line += "　有効換気量が未入力";
        flowMissing = true;
      }
      lines += "\n" + line;
    }
    if (exhausts == 0) {
      row.state = missing ? "入力不足" : "不足";
      row.attention = true;
      row.details = "火を使用する室に換気扇・レンジフードがありません（令第20条の3 第2項）" + lines;
      out.push_back(std::move(row));
      continue;
    }
    row.requiredM3h = n * kq;
    // Lane readfix (見直し 8): K·Q with as many figures as make the product come out as written (「30 × 8.00 = 239.9」 did
    // not): two when they do.
    const auto factorShown = [](double factor, int times, double product) {
      for (int places = 2; places < 5; ++places)
        if (const std::string shown = number(factor, places); number(std::stod(shown) * times, 1) == number(product, 1)) return shown;
      return number(factor, 5);
    };
    row.effectiveM3h = effective;
    std::string formula = "必要換気量 V = N·K·Q = " + std::to_string(n) + " × " + factorShown(kq, n, row.requiredM3h) + " = " + number(row.requiredM3h, 1) +
                          " m³/h（告示第1826号 第三）";
    if (missing || flowMissing) {
      row.state = "入力不足";
      row.attention = true;
    } else if (effective + 1e-9 >= row.requiredM3h) {
      row.state = hoodUnknown || findings.attention ? "要確認" : "足りる";
      row.attention = hoodUnknown || findings.attention;
    } else {
      row.state = "不足";
      row.attention = true;
    }
    row.details = formula + "／有効換気量の合計 " + number(effective, 1) + " m³/h" + lines;
    if (hoodUnknown) row.details += "\nフードの形（イ形・ロ形）を入れます。決まらない時はイ形（N 30）で計算しています";
    if (index < 0 && row.state == "足りる") {  // lane codereview3: outside the rooms, the fans of anywhere are counted together
      row.state = "要確認";
      row.attention = true;
      row.details += "\n閉じた室の外なので、どの換気扇がこのこんろの物かは決められません（室の外にある換気扇を全部足しています）";
    }
    out.push_back(std::move(row));
  }
  return out;
}

static std::vector<VentilationPathRow> ventilationPathsMade(const Document& document) {
  std::vector<VentilationPathRow> out;
  const auto devices = Modeler::devicesIn(document);
  if (devices.empty()) return out;
  // The closed rooms, each with its floor height and the next floor level above it.
  struct Room {
    RoomInfo info;
    double z0 = 0, z1 = 0;
  };
  std::vector<Room> rooms;
  std::vector<double> floors;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name)) floors.push_back(l.elevation);
  std::sort(floors.begin(), floors.end());
  for (RoomInfo& r : Modeler::roomsIn(document)) {
    if (!r.closed || r.centre.size() < 3) continue;
    Room room;
    room.z0 = r.at.Z() - 1.0;
    room.z1 = r.at.Z() + 3000.0;
    for (double f : floors)
      if (f > r.at.Z() + 1.0) {
        room.z1 = f;
        break;
      }
    room.info = std::move(r);
    rooms.push_back(std::move(room));
  }
  const auto inside = [](const std::vector<gp_Pnt>& outline, double x, double y) {
    bool in = false;
    for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
      const gp_Pnt& a = outline[i];
      const gp_Pnt& b = outline[j];
      if ((a.Y() > y) != (b.Y() > y) && x < (b.X() - a.X()) * (y - a.Y()) / (b.Y() - a.Y()) + a.X()) in = !in;
    }
    return in;
  };
  const auto roomOf = [&](const gp_Pnt& p) -> int {
    for (std::size_t i = 0; i < rooms.size(); ++i)
      if (p.Z() >= rooms[i].z0 && p.Z() < rooms[i].z1 && inside(rooms[i].info.centre, p.X(), p.Y())) return static_cast<int>(i);
    return -1;
  };
  std::vector<int> supply(rooms.size(), 0), exhaust(rooms.size(), 0), cooking(rooms.size(), 0), electricCooking(rooms.size(), 0);
  std::vector<double> fanFlow(rooms.size(), 0.0);  // lane auditfix2
  std::vector<int> hoods(rooms.size(), 0);
  // A2-2 (docs/lanes/drawsmall.md): the next rooms with the undercut that leads there (the first one placed), and the
  // supply vents' and exhausts' places, for the plan's arrows.
  std::vector<std::map<int, gp_Pnt>> leadsTo(rooms.size());
  std::vector<std::vector<gp_Pnt>> supplyAt(rooms.size()), exhaustAt(rooms.size());
  for (const auto& d : devices) {
    if (d.kind == "undercut") {
      if (!d.airflow) continue;
      const gp_Vec step = gp_Vec(*d.airflow) * 400.0;  // either side of the door
      const int from = roomOf(d.position.Translated(-step)), to = roomOf(d.position.Translated(step));
      if (from >= 0 && to >= 0 && from != to) leadsTo[static_cast<std::size_t>(from)].emplace(to, d.position);
      continue;
    }
    const int r = ventRoom(d, roomOf);
    if (r < 0) continue;
    supply[static_cast<std::size_t>(r)] += d.kind == "supply_vent";
    exhaust[static_cast<std::size_t>(r)] += d.kind == "exhaust_fan" || d.kind == "range_hood";
    cooking[static_cast<std::size_t>(r)] += d.kind == "cooking_appliance";
    electricCooking[static_cast<std::size_t>(r)] += d.kind == "cooking_appliance" && d.fuel == "electric";
    hoods[static_cast<std::size_t>(r)] += d.kind == "range_hood";
    if (d.kind == "exhaust_fan" && d.flowM3h) fanFlow[static_cast<std::size_t>(r)] += *d.flowM3h;
    if (d.kind == "supply_vent") supplyAt[static_cast<std::size_t>(r)].push_back(d.position);
    if (d.kind == "exhaust_fan" || d.kind == "range_hood") exhaustAt[static_cast<std::size_t>(r)].push_back(d.position);
  }
  // Lane refbuild2: over a room_line the air passes as it is, both ways; a supply or an exhaust there is this room's too.
  std::vector<bool> supplyBeside(rooms.size(), false), exhaustBeside(rooms.size(), false);
  for (std::size_t i = 0; i < rooms.size(); ++i)
    for (const auto& to : rooms[i].info.openTo)
      for (std::size_t j = 0; j < rooms.size(); ++j) {
        if (rooms[j].info.id != to.id) continue;
        if (to.at) leadsTo[i].emplace(static_cast<int>(j), *to.at);
        supplyBeside[i] = supplyBeside[i] || supply[j] > 0;
        exhaustBeside[i] = exhaustBeside[i] || exhaust[j] > 0;
      }
  // Lane blankwalk6: where the air passes with no undercut drawn: an opening with no leaf between two rooms, a stair from a storey to
  // the next, a 吹抜け and the room it is over. Asked only when the undercuts lead to no fan that runs all day.
  auto openTo = leadsTo;
  {
    const auto both = [&](int a, int b, const gp_Pnt& at) {
      if (a < 0 || b < 0 || a == b) return;
      openTo[static_cast<std::size_t>(a)].emplace(b, at);
      openTo[static_cast<std::size_t>(b)].emplace(a, at);
    };
    for (const OpeningRow& o : openingSchedule(document).rows) {
      if (!o.noFitting) continue;  // (one whose fitting is not told yet may get a door)
      const gp_Vec n(o.normal);
      const auto beside = [&](double along) {
        const gp_Pnt p = o.center.Translated(n * along);
        return roomOf(gp_Pnt(p.X(), p.Y(), std::max(p.Z() - o.height / 2, o.bottom) + 10.0));
      };
      both(beside(300.0), beside(-o.depth - 300.0), o.center);
    }
    for (const Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || kind->second != "stair") continue;
      const auto stair = stairInWorld(document, o);
      if (!stair || stair->path.size() < 2) continue;
      // The room at each end: past the end of the walking line, else the one the end itself is in.
      const auto at = [&](const gp_Pnt& end, const gp_Pnt& before, double z) {
        gp_Vec way(before, end);
        way.SetZ(0);
        if (way.Magnitude() < 1e-6) return -1;
        way.Normalize();
        for (const double along : {300.0, -50.0})
          if (const int r = roomOf(gp_Pnt(end.X() + way.X() * along, end.Y() + way.Y() * along, z + 10.0)); r >= 0) return r;
        return -1;
      };
      const auto& p = stair->path;
      both(at(p.front(), p[1], stair->base), at(p.back(), p[p.size() - 2], stair->base + stair->rise), p.back());
    }
  }
  // The middle of a room's floor (its outline's centroid; the marker when the outline has no area).
  const auto middleOf = [&](const Room& room) {
    const auto& c = room.info.centre;
    double a = 0, x = 0, y = 0;
    for (std::size_t k = 0, j = c.size() - 1; k < c.size(); j = k++) {
      const double cross = c[j].X() * c[k].Y() - c[k].X() * c[j].Y();
      a += cross;
      x += (c[j].X() + c[k].X()) * cross;
      y += (c[j].Y() + c[k].Y()) * cross;
    }
    if (std::abs(a) < 1e-6) return room.info.at;
    return gp_Pnt(x / (3 * a), y / (3 * a), room.info.at.Z());
  };
  const auto nearest = [](const std::vector<gp_Pnt>& points, const gp_Pnt& to) {
    gp_Pnt best = points.front();
    for (const gp_Pnt& p : points)
      if (gp_Pnt(p.X(), p.Y(), 0).Distance(gp_Pnt(to.X(), to.Y(), 0)) < gp_Pnt(best.X(), best.Y(), 0).Distance(gp_Pnt(to.X(), to.Y(), 0)))
        best = p;
    return best;
  };
  std::map<ObjectId, const RoomRow*> rowOf;
  const RoomSchedule schedule = roomSchedule(document);
  for (const RoomRow& r : schedule.rows) rowOf[r.id] = &r;
  for (std::size_t i = 0; i < rooms.size(); ++i)
    for (const auto& below : rowOf.count(rooms[i].info.id) ? rowOf.at(rooms[i].info.id)->voidOver : std::vector<ObjectId>{})
      for (std::size_t j = 0; j < rooms.size(); ++j)
        if (rooms[j].info.id == below) openTo[i].emplace(static_cast<int>(j), rooms[i].info.at), openTo[j].emplace(static_cast<int>(i), rooms[i].info.at);
  for (std::size_t i = 0; i < rooms.size(); ++i) {
    VentilationPathRow row;
    row.room = rooms[i].info.id;
    row.name = rooms[i].info.name;
    const RoomRow* given = rowOf.count(row.room) ? rowOf.at(row.room) : nullptr;
    if (given) row.level = given->level;
    row.habitable = given && (given->daylightKind == "dwelling" || given->daylightKind == "other");
    row.cooking = cooking[i] > 0;
    row.cookingElectric = row.cooking && electricCooking[i] == cooking[i];
    row.supply = supply[i];
    row.exhaust = exhaust[i];
    row.exhaustM3h = fanFlow[i];
    // The shortest chain of undercuts to a room with an exhaust (breadth first). Lane houses2: one with a fan before one with
    // a range hood only: an LDK's own hood ended the way there, and the way on to the 24 時間 fan was not seen.
    std::vector<int> before;
    const auto fanFrom = [&](const std::vector<std::map<int, gp_Pnt>>& leads) {
      before.assign(rooms.size(), -2);
      std::vector<int> queue{static_cast<int>(i)};
      before[i] = -1;
      int hood = -1;
      for (std::size_t q = 0; q < queue.size(); ++q) {
        const int at = queue[q];
        if (exhaust[static_cast<std::size_t>(at)] > hoods[static_cast<std::size_t>(at)]) return at;
        if (hood < 0 && hoods[static_cast<std::size_t>(at)] > 0) hood = at;
        for (const auto& lead : leads[static_cast<std::size_t>(at)])
          if (const int next = lead.first; before[static_cast<std::size_t>(next)] == -2) {
            before[static_cast<std::size_t>(next)] = at;
            queue.push_back(next);
          }
      }
      return hood;
    };
    const auto allDay = [&](int at) { return at >= 0 && exhaust[static_cast<std::size_t>(at)] > hoods[static_cast<std::size_t>(at)]; };
    int found = fanFrom(leadsTo);
    const bool open = !allDay(found) && allDay(fanFrom(openTo));
    found = fanFrom(open ? openTo : leadsTo);
    const auto& leads = open ? openTo : leadsTo;
    std::vector<int> chain;
    for (int at = found; at >= 0; at = before[static_cast<std::size_t>(at)]) {
      row.path.insert(row.path.begin(), rooms[static_cast<std::size_t>(at)].info.name);
      row.pathRooms.insert(row.pathRooms.begin(), rooms[static_cast<std::size_t>(at)].info.id);
      chain.insert(chain.begin(), at);
    }
    // A2-2: the way across each room of the chain, from a 居室 or a room the air comes in by (a supply vent): the
    // other rooms are on a 居室's way, not the start of one.
    gp_Pnt in = supplyAt[i].empty() ? middleOf(rooms[i]) : nearest(supplyAt[i], middleOf(rooms[i]));
    const bool starts = row.habitable || !supplyAt[i].empty();
    for (std::size_t k = 0; starts && k < chain.size(); ++k) {
      const auto r = static_cast<std::size_t>(chain[k]);
      const gp_Pnt out = k + 1 < chain.size() ? leads[r].at(chain[k + 1]) : nearest(exhaustAt[r], in);
      if (gp_Pnt(in.X(), in.Y(), 0).Distance(gp_Pnt(out.X(), out.Y(), 0)) > 1.0)
        row.steps.push_back({rooms[r].info.name, in, out, rooms[r].z0 + 1.0, rooms[r].info.centre});
      in = out;
    }
    const bool anything = row.supply + row.exhaust + static_cast<int>(row.cooking) > 0 || !leadsTo[i].empty();
    if (!row.habitable && !anything) continue;  // a room the ventilation does not touch
    // Lane reviewfix1: whether the way gets to an exhaust that runs all day, before what is said of the room (a 居室 with a cooking
    // appliance and no exhaust of its own was told of that only, and its cut way went unseen by ventilationUnits).
    const bool hoodOnly = found >= 0 && exhaust[static_cast<std::size_t>(found)] == hoods[static_cast<std::size_t>(found)];
    row.reaches = !row.habitable || (!row.path.empty() && !hoodOnly);
    if (row.cooking && row.exhaust == 0 && !exhaustBeside[i]) {
      row.attention = true;
      row.note = "こんろ等があるのに、この室に換気扇・レンジフードがありません（令第20条の3）";
      if (!row.reaches) row.note += "。24 時間換気の排気まで、この室からの経路もつながっていません";
    } else if (row.habitable && row.path.empty()) {
      row.attention = true;
      row.note = "排気（換気扇・レンジフード）まで、この室からアンダーカット等でつながっていません";
    } else if (row.habitable && hoodOnly) {
      // Lane auditfix2 (審査の目 B-13): the way ends at a range hood only: the kitchen's own exhaust, not run for 24 hours.
      row.attention = true;
      row.note = "経路の先の排気がレンジフードだけです（24 時間換気の排気機が平面図にありません。換気扇を置くか、レンジフードを常時運転する仕様を機器表に書きます）";
    } else if (row.habitable && row.supply == 0 && row.exhaust == 0 && !supplyBeside[i]) {
      row.attention = true;
      row.note = "給気口がありません（排気のある室へ空気が流れるだけ）";
    } else if (row.habitable && open) {
      row.note = "経路の途中は、アンダーカット等でなく、階段・吹抜け・建具の無い開口を空気が通るとしています";
    }
    out.push_back(std::move(row));
  }
  return out;
}
std::vector<VentilationPathRow> ventilationPaths(const Document& document) {  // lane perf7: worked out once while the model stays
  return document.kept<std::vector<VentilationPathRow>>("ventilation_paths", [&] { return ventilationPathsMade(document); });
}

namespace {
// Lane readfix (例題H の紙の見直し 7): where a line stands by the grid's names (「Y2」, 「Y2+455」 off it), as the framing plans
// say it: the coordinates of the model (「X -0〜7280」) are on no drawing. By mm when there is no grid square to the model.
struct GridNames {
  std::vector<std::pair<double, std::string>> x, y;  // where (world mm), the name
};
GridNames gridNamesOf(const Document& document) {
  GridNames out;
  for (const Object& o : document.objects()) {
    const auto* node = std::get_if<GroupNode>(&o.recipe.base);
    if (!node || !node->grid || !document.isVisible(o.id)) continue;
    const gp_Trsf w = document.worldTransform(o);
    if (gp_Vec(1, 0, 0).Transformed(w).Magnitude() < 1e-9 || std::abs(gp_Dir(1, 0, 0).Transformed(w).X() - 1.0) > 1e-9) continue;
    for (const GridAxis& a : node->grid->x) out.x.push_back({gp_Pnt(a.offset, 0, 0).Transformed(w).X(), a.name});
    for (const GridAxis& a : node->grid->y) out.y.push_back({gp_Pnt(0, a.offset, 0).Transformed(w).Y(), a.name});
    break;  // the first grid, as the plans' names
  }
  return out;
}
std::string placeByGrid(const std::vector<std::pair<double, std::string>>& axes, double at) {
  const long mm = std::lround(at);  // (never 「-0」)
  if (axes.empty()) return std::to_string(mm);
  const auto nearest = std::min_element(axes.begin(), axes.end(), [&](const auto& a, const auto& b) { return std::abs(a.first - at) < std::abs(b.first - at); });
  const long off = std::lround(at - nearest->first);
  if (std::labs(off) <= 1) return nearest->second;
  return nearest->second + (off > 0 ? "+" : "−") + std::to_string(std::labs(off));
}
}  // namespace
// Lane wallasd1 (docs/lanes/structurecalc.md): the same names for the wall lines.
std::string placeOnGrid(const Document& document, bool xAxis, double at) {
  const GridNames grid = gridNamesOf(document);
  const auto& axes = xAxis ? grid.x : grid.y;
  return (axes.empty() ? std::string(xAxis ? "X " : "Y ") : std::string()) + placeByGrid(axes, at);
}

// Lane beams3: 横架材の検討表: a row per 横架材 from allBeamChecks (the same values as check_beams), by storey and kind.
// Lane readfix (見直し 5): `missingFirst`: the set's sheets: the rows without a value (未評価: no load to reckon with) that share
// their storey, kind, section and missing inputs are one row with every beam's place, after the rows with values; and
// the missing inputs are a table of their own, before it: those the most beams wait for first. The values are the same.
draw::Table beamReviewTable(const Document& document, draw::Table* missingFirst = nullptr) {
  draw::Table t;
  t.title = "横架材の検討表";
  t.headers = {"階", "種類", "位置", "断面 (mm)", "最大の支えの間 (mm)", "荷重 (kN)", "曲げ 応力/許容", "せん断 応力/許容", "たわみ", "判定", "理由・直し方"};
  t.keyColumns = 3;  // lane readfix: 階・種類・位置 name the beam
  const GridNames grid = gridNamesOf(document);
  const nlohmann::json all = nlohmann::json::parse(allBeamChecks(document), nullptr, false);
  if (!all.is_object()) return t;
  const nlohmann::json beams = all.value("beams", nlohmann::json::array());
  t.keyColumns = 3;  // lane sheetfix1: when the columns are split, the place goes with the reasons
  std::vector<const nlohmann::json*> order;
  for (const auto& b : beams) order.push_back(&b);
  std::stable_sort(order.begin(), order.end(), [](const nlohmann::json* x, const nlohmann::json* y) {
    const auto key = [](const nlohmann::json& b) { return std::make_tuple(b.value("storey", std::string()), b.value("name", std::string()), b.value("axis", std::string()), b.value("line_mm", 0.0), b.value("start_mm", 0.0)); };
    return key(*x) < key(*y);
  });
  const auto n1 = [](double v) { return number(v, 2); };
  const auto whole = [](double v) { return number(std::round(v) + 0.0, 0); };  // (never "-0")
  // A 未評価 reason can name many missing parts (each wall on the beam, inside and outside: 「…／…／…」). The cell keeps it
  // short (the distinct parts once, numbered as the table's notes), so that the table stays on its sheet; the notes say
  // each missing part once, with where to give it (owner 2026-12-21: no 読み替え, so these reasons are the common case).
  std::vector<std::string> missingParts;
  std::vector<bool> isFix;  // lane sheetfix1: a numbered 直し方 (no "where to give it" after it)
  const auto noteNumber = [&](const std::string& words, bool fix) {
    auto it = std::find(missingParts.begin(), missingParts.end(), words);
    if (it == missingParts.end()) it = missingParts.insert(missingParts.end(), words), isFix.push_back(fix);
    return static_cast<std::size_t>(it - missingParts.begin()) + 1;
  };
  const auto partsOf = [](const std::string& reason) {
    std::vector<std::string> parts;
    for (std::size_t from = 0;;) {
      const std::size_t at = reason.find("／", from);
      std::string part = reason.substr(from, at == std::string::npos ? std::string::npos : at - from);
      if (!part.empty() && std::find(parts.begin(), parts.end(), part) == parts.end()) parts.push_back(part);
      if (at == std::string::npos) break;
      from = at + std::string("／").size();
    }
    return parts;
  };
  std::map<std::string, std::map<std::string, int>> waiting;  // missing input -> the beams that wait for it, by storey and kind
  if (missingFirst) {
    std::map<std::string, int> beamsOf;
    for (const nlohmann::json* b : order)
      if (b->value("status", std::string()) == "not_evaluated")
        for (const std::string& part : partsOf(b->value("reason", std::string()))) {
          if (std::find(missingParts.begin(), missingParts.end(), part) == missingParts.end()) missingParts.push_back(part);
          ++beamsOf[part];
          ++waiting[part][b->value("storey", std::string()) + " " + b->value("name", std::string())];
        }
    std::stable_sort(missingParts.begin(), missingParts.end(), [&](const auto& a, const auto& b) { return beamsOf[a] > beamsOf[b]; });
    isFix.assign(missingParts.size(), false);
  }
  const auto shortReason = [&](const std::string& reason, bool numbered = false) {
    const std::vector<std::string> parts = partsOf(reason);
    if (!missingFirst && !numbered && parts.size() <= 1 && reason.size() <= 90) return reason;
    if (parts.empty()) return reason;
    std::string cell = "足りない入力：";
    std::vector<std::size_t> marks;
    for (const std::string& part : parts) {
      marks.push_back(noteNumber(part, false));
    }
    if (missingFirst) std::sort(marks.begin(), marks.end());  // the same inputs in another order are the same reason
    for (std::size_t i = 0; i < marks.size(); ++i) cell += (i ? "・" : "") + std::string("※") + std::to_string(marks[i]);
    return cell;
  };
  struct Same {  // the beams of one grouped row: their lines by where they run from and to
    std::string storey, kind, section, why;
    int count = 0;
    double shortest = 0.0, longest = 0.0;  // of their widest spans between supports (lane sheetfix1 A-2), 0: not known
    std::vector<std::pair<std::string, std::vector<std::string>>> lines;
  };
  std::vector<Same> groups;
  bool anyLong = false;
  const auto groupedMm = [](double v) {
    std::string s = number(v, 0);
    for (int k = static_cast<int>(s.size()) - 3; k > 0; k -= 3) s.insert(static_cast<std::size_t>(k), ",");
    return s;
  };
  for (const nlohmann::json* bp : order) {
    const nlohmann::json& b = *bp;
    const std::string status = b.value("status", std::string());
    const nlohmann::json sec = b.value("section", nlohmann::json::object());
    const bool alongX = b.value("axis", std::string("x")) == "x";
    const auto place = [&](bool x, const char* key) { return (grid.x.empty() ? std::string(x ? "X " : "Y ") : std::string()) + placeByGrid(x ? grid.x : grid.y, b.value(key, 0.0)); };
    const std::string on = place(!alongX, "line_mm"), run = "（" + place(alongX, "start_mm") + "〜" + place(alongX, "end_mm") + "）";
    const std::string at = on + run;
    std::string span, load, bend, shear, sag, why;
    if (b.contains("worst_span") && b.at("worst_span").is_object()) {
      const nlohmann::json w = b.at("worst_span");
      span = number(w.value("span_mm", 0.0), 0);
      load = number(w.value("load_kn", 0.0), 2);
      bend = n1(w.at("bending").value("stress", 0.0)) + "/" + n1(w.at("bending").value("allowable", 0.0));
      shear = n1(w.at("shear").value("stress", 0.0)) + "/" + n1(w.at("shear").value("allowable", 0.0));
      if (w.value("deflection_open", false)) sag = "ヤング係数が未入力";
      else if (w.contains("deflection_ratio") && w.at("deflection_ratio").is_number()) sag = "1/250 の " + besideLimit(w.at("deflection_ratio").get<double>() * 100, 100, 0, w.at("deflection_ratio").get<double>() > 1) + "%";
      else if (const auto roof = b.value("roof_sag", nlohmann::json::object()); roof.contains("ratio_denominator")) sag = "参考 1/" + number(roof.at("ratio_denominator").get<double>(), 0);  // base500
      else sag = w.value("deflection", std::string()).find("対象外") != std::string::npos ? "対象外" : "検証不要";
    }
    if (status == "over") why = b.value("fix", std::string()).size() > 90 ? "直し方 ※" + std::to_string(noteNumber(b.value("fix", std::string()), true)) : b.value("fix", std::string());
    else if (status == "not_evaluated") why = shortReason(b.value("reason", std::string()), b.contains("long_span"));
    // Lane sheetfix1 (A-2): the widest span between supports, not the widest that could be worked out. The numbers of a
    // shorter span are not put beside it as if they were its own.
    if (const double widest = b.value("max_span_mm", 0.0); widest > 0) {
      const nlohmann::json w = b.value("worst_span", nlohmann::json::object());
      const double shown = w.value("span_mm", 0.0);
      if (widest > shown + 1) {
        span = number(widest, 0);
        if (shown > 0 && (b.value("max_span_known", true) || status == "over")) span += "（右の数値は " + number(shown, 0) + " の間）";
        else {
          if (shown > 0) why = "計算は " + number(shown, 0) + " の間だけ" + (why.empty() ? "" : "。") + why;
          load = bend = shear = sag = "未計算";
        }
      }
    }
    if (const auto cut = b.value("joint_loss", nlohmann::json::object()); cut.contains("text")) {  // base505: not in the verdict
      why = "仕口の欠きで超える（要確認）" + std::string(why.empty() ? "" : "。") + why;
    }
    if (b.contains("long_span")) {  // A-3: the length in the cell, the rest once in the notes
      anyLong = true;
      why = "支えの間 " + groupedMm(b.at("long_span").value("span_mm", 0.0)) + " mm（4 m 超）" + (why.empty() ? "" : "。") + why;
    }
    const std::string section = number(sec.value("width_mm", 0.0), 0) + "×" + number(sec.value("depth_mm", 0.0), 0);
    if (missingFirst && status == "not_evaluated" && (span.empty() || load == "未計算")) {
      const std::string storey = b.value("storey", std::string()), kind = b.value("name", std::string());
      auto same = std::find_if(groups.begin(), groups.end(), [&](const Same& g) { return g.storey == storey && g.kind == kind && g.section == section && g.why == why; });
      if (same == groups.end()) same = groups.insert(groups.end(), Same{storey, kind, section, why, 0, 0.0, 0.0, {}});
      ++same->count;
      if (const double widest = b.value("max_span_mm", 0.0); widest > 0) {
        same->shortest = same->shortest > 0 ? std::min(same->shortest, widest) : widest;
        same->longest = std::max(same->longest, widest);
      }
      auto line = std::find_if(same->lines.begin(), same->lines.end(), [&](const auto& l) { return l.first == run; });
      if (line == same->lines.end()) line = same->lines.insert(same->lines.end(), {run, {}});
      line->second.push_back(on);
      continue;
    }
    t.rows.push_back({b.value("storey", std::string()), b.value("name", std::string()), at, section,
                      span, load, bend, shear, sag, status == "within" ? "内" : status == "over" ? "超える" : "未評価", why});
  }
  for (const Same& g : groups) {
    std::string places;
    for (const auto& [run, lines] : g.lines) {
      places += places.empty() ? "" : "、";
      for (std::size_t k = 0; k < lines.size(); ++k) places += (k ? "・" : "") + lines[k];
      places += run;
    }
    // The widest span between supports of each, as the shortest〜the longest of them; its numbers were not worked out.
    const std::string spans = g.longest <= 0 ? std::string() : number(g.shortest, 0) + (g.longest > g.shortest + 1 ? "〜" + number(g.longest, 0) : std::string());
    const std::string none = g.longest <= 0 ? "" : "未計算";
    t.rows.push_back({g.storey, g.kind + (g.count > 1 ? " " + std::to_string(g.count) + " 本" : ""), places, g.section, spans, none, none, none, none, "未評価", g.why});
  }
  t.notes.push_back(all.value("notice", std::string()));
  if (missingFirst && !missingParts.empty()) {
    draw::Table& m = *missingFirst;
    m.title = t.title + "（足りない入力）";
    m.headers = {"番号", "足りない入力", "入れる所", "これを待つ横架材"};
    for (std::size_t i = 0; i < missingParts.size(); ++i) {
      if (isFix[i]) {  // lane sheetfix1: no input to give: with the table's own notes
        t.notes.push_back("※" + std::to_string(i + 1) + " " + missingParts[i]);
        continue;
      }
      const std::string& part = missingParts[i];
      const std::string where = part.find("載る柱・梁の荷重") != std::string::npos ? "上に載る梁の行が埋まると出ます"
                                : part.find("床と手すりの重さ") != std::string::npos ? "ツール › 木造 › 建物の重さと地震力 の「バルコニーの床と手すり」"
                                : part.find("ヤング係数") != std::string::npos    ? "構造・材料の入力 › 梁の材"
                                : part.find("令第84条") != std::string::npos      ? "構造・材料の入力 › 荷重 で行を選ぶか、値と出典を入れます"
                                                                                  : "—";
      std::string beamsWaiting;
      int count = 0;
      for (const auto& [kind, n] : waiting[part]) beamsWaiting += (beamsWaiting.empty() ? "" : "・") + kind + " " + std::to_string(n), count += n;
      m.rows.push_back({"※" + std::to_string(i + 1), part, where, std::to_string(count) + " 本（" + beamsWaiting + "）"});
    }
    if (m.rows.empty()) {  // only 直し方: no sheet of missing inputs
      m = draw::Table{};
    } else {
      m.notes = {"待つ横架材の多い順です。入れると「" + t.title + "」の「未評価」の行が計算されます（一つの横架材が二つ以上を待つことがあります）。"};
      t.notes.push_back("値の無い「未評価」の横架材は、階・種類・断面・足りない入力が同じものを一行にまとめました。※の中身は「" + m.title + "」にあります。");
    }
  }
  for (std::size_t i = 0; !missingFirst && i < missingParts.size(); ++i)
    t.notes.push_back("※" + std::to_string(i + 1) + " " + missingParts[i] + (isFix[i] ? "" : "（構造・材料の入力 › 荷重 で行を選ぶか、値と出典を入れます）"));
  if (anyLong) t.notes.push_back("支えの間が 4 m を超える梁は、計算できない時も長さを知らせます（4 m は目安で、法令の限度ではありません）。途中に柱を足すか、荷重と梁の材を入れて計算します");
  for (const auto& e : all.value("unsupported_roof_edges", nlohmann::json::array())) t.notes.push_back(e.value("text", std::string()));  // lane sheetfix1 (A-4)
  for (const auto& a : all.value("assumptions", nlohmann::json::array())) t.notes.push_back(a.get<std::string>());
  t.notes.push_back(all.value("basis", std::string()));
  return t;
}

namespace {
draw::Table scheduleTableMade(const Document& document, int which);
}
// Lane otherlaw2: the structure tables (7 壁量計算表, 9 四分割, 15 柱頭柱脚金物算定表, 20 横架材の検討表) say 参考 in their
// 照合・判定 cells off the 壁量の道 (StructureRoute, OtherLaws.h).
draw::Table scheduleTable(const Document& document, int which) {
  draw::Table t = scheduleTableMade(document, which);
  if (which == 7 || which == 9 || which == 15 || which == 20) structureTableAsReference(t, structureRoute(document));
  return t;
}
namespace {
// Lane drawreview5: whether the outer walls' 構造用合板 (their build-up) is counted in the wall quantity, from what the walls of
// the calculation are made of. Empty without such a layer, without counted walls, or with one whose make-up is not known.
std::string plywoodCountNote(const Document& document, const nlohmann::json& report, const nlohmann::json& inputs, const nlohmann::json& entries,
                             const std::function<std::string(const nlohmann::json&)>& symbolOf) {
  using nlohmann::json;
  const auto text = [](const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string(); };
  // 1 with plywood, 0 without, -1 not known
  const std::function<int(const std::string&)> plywood = [&](const std::string& spec) -> int {
    if (!entries.is_object() || !entries.contains(spec) || !entries.at(spec).is_object()) return -1;
    const json& e = entries.at(spec);
    if (e.contains("specs") && e.at("specs").is_array()) {  // 筋かい and 面材 together, by each
      int most = 0;
      for (const auto& one : e.at("specs")) {
        const int is = one.is_string() ? plywood(one.get<std::string>()) : -1;
        if (is < 0) return -1;
        most = std::max(most, is);
      }
      return most;
    }
    const std::string name = text(e, "name"), item = text(e, "table2_item");
    if (item == "4" || name.find("合板") != std::string::npos) return 1;
    if (e.contains("brace") && e.at("brace").is_boolean() && e.at("brace").get<bool>() && name.find("＋") == std::string::npos) return 0;
    if (!item.empty()) return 0;  // another board of 告示1100号 別表第二
    for (const char* other : {"せっこうボード", "石膏ボード", "石こうボード", "木ずり", "土塗", "パーティクルボード"})
      if (name.find(other) != std::string::npos && name.find("＋") == std::string::npos) return 0;
    return -1;
  };
  std::set<std::string> with;
  bool any = false;
  for (const auto& w : report.value("walls", json::array())) {
    if (!w.is_object() || !w.contains("spec")) continue;
    any = true;
    json given = json::object();
    for (const auto& i : inputs.value("walls", json::array()))
      if (i.is_object() && w.contains("id") && i.value("id", json()) == w.at("id")) given = i;
    std::vector<int> made;
    if (text(w, "kind") == "semi") {
      const json semi = given.value("semi", json::object());
      const json layers = semi.is_object() ? semi.value("layers", json::array()) : json::array();
      if (layers.empty()) made.push_back(-1);
      for (const auto& l : layers) {
        const std::string item = text(l, "table2_item");
        made.push_back(text(l, "material") != "board" ? 0 : item == "4" ? 1 : item == "5" || item == "12" ? 0 : -1);
      }
    } else {
      const std::string first = text(given, "spec"), second = text(given, "spec2");
      made.push_back(plywood(first.empty() ? text(w, "spec") : first));
      if (!second.empty()) made.push_back(plywood(second));
    }
    if (std::count(made.begin(), made.end(), -1) > 0) return {};
    if (std::count(made.begin(), made.end(), 1) > 0) with.insert(symbolOf(w));
  }
  if (!any) return {};
  std::vector<std::string> layers;
  for (const BuildUp& b : buildUps(document).list) {
    if (b.part != "外壁") continue;
    const std::string mark = "＋";
    for (std::size_t from = 0; from <= b.layers.size();) {
      const std::size_t to = std::min(b.layers.find(mark, from), b.layers.size());
      const std::string layer = b.layers.substr(from, to - from);
      if (layer.find("構造用合板") != std::string::npos && std::find(layers.begin(), layers.end(), layer) == layers.end()) layers.push_back(layer);
      from = to + mark.size();
    }
  }
  if (layers.empty()) return {};
  std::string words;
  for (const std::string& l : layers) words += (words.empty() ? "" : "・") + l + (std::isdigit(static_cast<unsigned char>(l.back())) ? " mm" : "");
  if (with.empty()) return "外壁の構成にある " + words + " は、耐力壁・準耐力壁等に数えていません（この表の仕様に合板は無い）。";
  std::string marks;
  for (const std::string& s : with) marks += (marks.empty() ? "" : "・") + s;
  return "この表で合板を数えたのは壁記号 " + marks + " の壁だけです。外壁の構成にある " + words + " は、ほかの壁では数えていません。";
}

draw::Table scheduleTableMade(const Document& document, int which) {
  draw::Table t;
  if (which == 17) return envelopeInputTable(document);   // docs/lanes/energy1.md: 外皮の入力表
  if (which == 20) return beamReviewTable(document);      // lane beams3: 横架材の検討表 (保存用)
  if (which == 18) return floorAreaClassTable(document);  // docs/lanes/energy1.md: 床面積の区分
  if (which == 19) return envelopePerformanceTable(document);  // docs/lanes/energy2b.md: 外皮の参考計算
  if (which == 16) return ventilationCapacityTable(document);  // A2-6 (docs/lanes/vent3.md): 換気能力の計算書
  if (which == 15) {
    // docs/358: 柱頭柱脚金物算定表 (the MLIT manual's N値計算表, 10-1): a row per column and direction.
    t.title = "柱頭柱脚金物算定表";
    t.headers = {"階", "柱番号", "位置 (mm)", "出隅", "方向", "壁倍率 左／右", "筋かい 左／右", "補正値", "A1", "B1", "H1/2.7",
                 "A2", "B2", "H2/2.7", "L", "N", "決定 N", "柱頭", "柱脚", "告示の表による仕口（参考）"};  // lane drawlabels (D-28): not 「表の道」
    const auto made = construction::columnNValues(document);
    if (!made) return t;
    const nlohmann::json n = nlohmann::json::parse(*made);
    const nlohmann::json columns = n.value("columns", nlohmann::json::array());
    const auto num = [](const nlohmann::json& d, const char* key, int places) {
      return d.contains(key) && d.at(key).is_number() ? number(d.at(key).get<double>(), places) : std::string();
    };
    // Lane fix3 (docs/lanes/fix3.md): once a 金物 is entered at some column end (set_column_joints, the properties panel),
    // the table says what is put against what is needed, each end: two columns before the last (none entered: as before).
    bool anyPut = false;
    for (const auto& c : columns) {
      const nlohmann::json put = c.value("installed", nlohmann::json::object());  // a local: items() of a temporary dangles
      for (const auto& [end, v] : put.items()) anyPut = anyPut || v.is_string();
    }
    if (anyPut) t.headers.insert(t.headers.end() - 1, {"付けた金物 柱頭／柱脚", "照合"});
    const auto installedCells = [](const nlohmann::json& c) -> std::vector<std::string> {
      const nlohmann::json put = c.value("installed", nlohmann::json::object());
      if (put.empty()) return {"", ""};
      const auto have = [&](const char* end) {
        return !put.contains(end) ? std::string("―") : put.at(end).is_string() ? put.at(end).get<std::string>() : std::string("未入力");
      };
      std::vector<std::string> bad;
      const auto rank = [](const std::string& mark) {
        const auto& methods = construction::jointMethods();
        for (std::size_t k = 0; k < methods.size(); ++k)
          if (methods[k].mark == mark) return static_cast<int>(k);
        return -1;
      };
      for (const char* end : {"head", "foot"})
        if (put.contains(end) && put.at(end).is_string() && rank(put.at(end).get<std::string>()) < rank(c.value(end, std::string())))
          bad.push_back(std::string(end) == "head" ? "柱頭" : "柱脚");
      const std::string state = c.value("installed_status", std::string());
      std::string verdict = state == "ok" ? "OK" : state == "missing" ? "未評価（未入力の端あり）" : "OK";
      if (!bad.empty()) {
        verdict = "NG（";
        for (std::size_t k = 0; k < bad.size(); ++k) verdict += (k ? "・" : "") + bad[k];
        verdict += "が要るより低い）";
      }
      return {have("head") + "／" + have("foot"), verdict};
    };
    for (const auto& c : columns) {
      const nlohmann::json dirs = c.value("directions", nlohmann::json::object());
      const bool ok = c.value("status", std::string()) == "evaluated";
      // Lane wallsafe1: an N a little over a joint's limit (0.652 and 0.65) is not written as the limit beside the next joint.
      const auto nText = [&](const nlohmann::json& j) {
        if (!j.contains("N") || !j.at("N").is_number()) return std::string();
        const double n = j.at("N").get<double>();
        for (const auto& m : construction::jointMethods())
          if (n > m.upTo + 1e-9 && number(n, 2) == number(m.upTo, 2)) return besideLimit(n, m.upTo, 2, true);
        return number(n, 2);
      };
      std::string why;
      for (const auto& r : c.value("reasons", nlohmann::json::array())) why += (why.empty() ? "" : "／") + r.get<std::string>();
      const std::string at = number(c.at("at").at(0).get<double>(), 0) + ", " + number(c.at("at").at(1).get<double>(), 0);
      const std::string corner = c.contains("corner") && c.at("corner").is_boolean() ? (c.at("corner").get<bool>() ? "出隅" : "") : "?";
      // docs/359: the column by its number on the storey's bracing plan (耐力壁配置図), a through column marked.
      const std::string columnName = (c.contains("number") ? std::to_string(c.at("number").get<int>()) : std::string("?")) +
                                     (c.value("column", std::string()).find("通し柱") != std::string::npos ? "（通し柱）" : "");
      for (const auto& [dir, d] : dirs.items())
        t.rows.push_back({c.value("floor", std::string()), columnName, at, corner, dir,
                          num(d, "wall_left", 1) + "／" + num(d, "wall_right", 1),
                          d.value("brace_left", std::string()) + "／" + d.value("brace_right", std::string()),
                          num(d, "correction", 1), num(d, "A1", 2), num(d, "B1", 1), num(d, "H1/2.7", 2), num(d, "A2", 2),
                          num(d, "B2", 1), num(d, "H2/2.7", 2), num(d, "L", 1), nText(d), ok ? nText(c) : "",
                          ok ? c.value("head", std::string()) : "未評価：" + why, ok ? c.value("foot", std::string()) : "",
                          construction::jointTableCell(c.dump())});
      if (anyPut) {
        const auto cells = installedCells(c);
        for (std::size_t k = t.rows.size() - dirs.size(); k < t.rows.size(); ++k) t.rows[k].insert(t.rows[k].end() - 1, cells.begin(), cells.end());
      }
    }
    if (anyPut)
      t.notes.push_back("付けた金物：柱の端ごとに入れた接合方法の記号。"
                        "照合：要る接合方法（N値）より低い端は NG、入れていない端は未評価。");
    t.notes.push_back(n.value("basis", std::string()));
    t.notes.push_back(n.value("table_basis", std::string()));
    for (const auto& note : n.value("notes", nlohmann::json::array())) t.notes.push_back(note.get<std::string>());
    for (const auto& why : n.value("reasons", nlohmann::json::array())) t.notes.push_back(why.get<std::string>());
    {  // docs/382: the marks as the 使用金物一覧 (the manual's abbreviations)
      std::string marks;
      for (const auto& m : construction::jointMethods()) marks += (marks.empty() ? "" : " ") + m.mark + m.abbreviation;
      t.notes.push_back(marks + "。いずれも又はこれらと同等以上の接合方法（使用金物一覧）。");
      if (const std::string others = otherColumnNote(document); !others.empty()) t.notes.push_back(others);  // lane housefix2
    }
    return t;
  }
  if (which == 14) {
    // docs/338: the air's way through the rooms.
    t.title = "換気経路の表";
    // docs/384 (A2-2): with the required airflow of each 居室 (Vr = n A h, 令20条の8, docs/211) and the ventilation unit
    // given for it (its effective airflow; a unit serving several rooms compared with their sum, docs/213).
    t.headers = {"階", "室", "居室", "給気口", "排気", "排気までの経路", "必要換気量 (m³/h)", "換気設備（有効換気量 m³/h）", "確認事項"};
    const RoomOpeningInputs inputs = roomOpeningInputs(document);
    std::map<ObjectId, const RoomOpeningInput*> byRoom;
    for (const auto& in : inputs.rooms) byRoom[in.room.id] = &in;
    const auto routes = ventilationRoutes(document);  // lane auditfix2: the rooms on a way have their own Vr
    bool anyRoute = false;
    std::set<ObjectId> listed;  // lane sheeteyes2
    for (const VentilationPathRow& r : ventilationPaths(document)) {
      listed.insert(r.room);
      std::string path;
      for (const std::string& p : r.path) path += (path.empty() ? "" : " → ") + p;
      std::string required, unit, note = r.note;
      if (const auto it = byRoom.find(r.room); it != byRoom.end()) {
        const RoomOpeningInput& in = *it->second;
        if (const auto vr = requiredAirflow(in.room)) required = number(*vr, 1);
        else if (const auto way = routes.find(r.room); way != routes.end()) {
          required = number(way->second.rate * roomAirVolume(in.room), 1) + way->second.mark();
          anyRoute = true;
        }
        const bool summed = r.habitable && (!in.fanUnitOthers.empty() || !in.fanUnitRoutes.empty());
        const double airflow = summed ? in.fanUnitAirflow : in.room.fanM3h;
        if (!in.room.fanUnit.empty() || airflow > 0)
          unit = (in.room.fanUnit.empty() ? std::string("（名前なし）") : in.room.fanUnit) + "　" +
                 (airflow > 0 ? number(airflow, 1) : airflow < 0 ? std::string("室ごとに違う値") : std::string("未入力"));
        if (summed && airflow != 0) {
          std::string others;
          for (const auto* list : {&in.fanUnitOthers, &in.fanUnitRoutes})
            for (const auto& o : *list) others += (others.empty() ? "" : "・") + o;
          unit += "（" + others + " と 1 台、必要の合計 " + (in.fanUnitProblem.empty() ? number(in.fanUnitRequired, 1) : in.fanUnitProblem) + "）";
        }
        // The comparison (of the unit's airflow with the room's, or the rooms' sum, need).
        const double need = summed ? (in.fanUnitProblem.empty() ? in.fanUnitRequired : 0.0)
                                   : (requiredAirflow(in.room) ? *requiredAirflow(in.room) : 0.0);
        const bool together = in.fanUnitGroupAirflow > 0 && in.fanUnitGroupAirflow + 1e-9 < in.fanUnitGroupRequired;
        if (r.habitable && airflow > 0 && need > 0 && (airflow + 1e-9 < need || together))
          note += std::string(note.empty() ? "" : "／") + "有効換気量が必要換気量より小さい" +
                  (airflow + 1e-9 < need ? "" : "（経路を共にする設備と合わせて " + number(in.fanUnitGroupAirflow, 1) + "／" +
                                                    number(in.fanUnitGroupRequired, 1) + "）");
        if (r.habitable && airflow == 0 && in.room.ventilation == "equipment")
          note += std::string(note.empty() ? "" : "／") + "換気設備の有効換気量が未入力";
      }
      t.rows.push_back({r.level, r.name, r.habitable ? "居室" : "", std::to_string(r.supply), std::to_string(r.exhaust),
                        r.path.empty() ? "なし" : path, required, unit, note.empty() ? "経路あり" : "要確認：" + note});
    }
    t.notes = {"平面図に置いた給気口・換気扇・レンジフード・アンダーカット等から読んだ経路です。室は壁芯の輪郭で、その階の床から上の階の床まで。",
               "アンダーカット等は、その向きの手前の室から先の室への空気の道として数えています。",
               "必要換気量は居室の 換気回数（住宅等の居室 0.5、その他 0.3）×床面積×天井高（上が吹抜けの室は吹抜けの気積を足す。施行令 第 20 条の 8、e-Gov 2026-11-21 確認）。"
               "換気設備と有効換気量は室に入れた値。同じ名前の室は 1 台として合計で比べます。"
               "給排気の経路の圧力損失、機器の資料は見ていません。"};
    // Lane sheeteyes2 (例題E: 便所 was in the plan and the 室の表, and nowhere here): the rooms not in the table, and why.
    std::string without;
    std::map<std::string, int> sameName;  // 「収納・収納」 read as one room written twice
    std::vector<std::string> names;
    for (const RoomRow& r : roomSchedule(document).rows)
      if (r.closed && r.counted && !listed.count(r.id) && ++sameName[r.name] == 1) names.push_back(r.name);
    for (const std::string& name : names) without += (without.empty() ? "" : "・") + name + (sameName[name] > 1 ? "（" + std::to_string(sameName[name]) + " 室）" : "");
    if (!without.empty())
      t.notes.push_back("この表に無い室：" + without + "（居室でなく、居室から排気までの経路にも入らず、給気口・換気扇も置いていない室）。");
    if (anyRoute)
      t.notes.push_back("（経路）：居室から排気までの経路に入る廊下などの室。令第20条の7 第1項第一号の括弧書きで居室に含むので、その経路の"
                        "居室をまかなう設備の必要の合計に入れました（必要換気量の計算の表と同じ）。");
    return t;
  }
  if (which == 0) {
    const OpeningSchedule s = openingSchedule(document);
    t.title = "建具表";
    t.headers = {"符号", "種類", "建具", "幅", "高さ", "数", "腰高", "品番", "防火設備", "注"};
    int total = 0;
    for (const OpeningTypeRow& r : s.types) {
      std::string sills;
      for (double v : r.sills) sills += (sills.empty() ? "" : " / ") + number(v, 0);
      // docs/336: the 防火設備 as given (its specification and certification), as plans mark it 防.
      const std::string fire = r.fireSpec.empty() ? std::string()
                                                  : r.fireSpec + (r.fireCertification.empty() ? std::string() : "（" + r.fireCertification + "）");
      t.rows.push_back({r.mark, kindName(r.kind), r.fitting, number(r.width, 0), r.shape().heightWords(), std::to_string(r.count), sills,
                        r.product, fire, r.mixed ? "大きさ・建具・品番・防火設備の違う開口が混ざっています" : ""});
      total += r.count;
    }
    t.rows.push_back({"合計", "", "", "", "", std::to_string(total), "", "", "", ""});
    t.notes = {"寸法は mm。符号は、手で決めたものはそのまま、ほかは種類・建具・幅・高さ・防火設備が同じ開口に同じものを付けています。",
               "平面図の開口の横の符号と同じです。モデルから読んだ今の値です。"};
    if (std::any_of(s.types.begin(), s.types.end(), [](const OpeningTypeRow& r) { return r.shape().raked(); }))  // lane slopewin1
      t.notes.push_back("高さが「左…・右…」の開口は、上の辺が傾いた形（左右は開口を切った面から見て。0 は三角の先）。面積は形どおり。"
                        "その形の製品があるか、開けられるかは製品で確かめる（未評価）。");
    if (std::any_of(s.types.begin(), s.types.end(), [](const OpeningTypeRow& r) {  // lane housefix2
          return r.fitting.find("内開き") != std::string::npos || r.fitting.find("外開き") != std::string::npos;
        }))
      t.notes.push_back("内開き・外開きは、その戸を使う室から見た向き（室の中へ開く＝内開き）。外壁の戸は屋内から、室と廊下・玄関の間は室から、"
                        "浴室・便所・収納の戸はその中から見る。吊元の左右は、戸が開いて来る側から見る。");
    // Lane draftfix2 (製図レビュー A-10): no blank cell; 品番・注 only when some opening has one, the 防火設備 always.
    tidyTableCells(t, {"防火設備"}, {"品番"});  // 防火設備・注: 「―」 (none); 品番 not chosen: 「未入力」
  } else if (which == 1) {
    const RoomSchedule s = roomSchedule(document);
    t.title = "室の表";
    t.headers = {"室名", "階", "壁芯 (m2)", "内法 (m2)", "内法の周長 (m)", "天井高 (mm)", "状態"};  // 天井高: lane review10 (the plans' notes send the reader here for it)
    for (const RoomRow& r : s.rows)
      // Lane hlast (例題H の 3 回目の比べ 見12): the areas as every permit paper writes them (permitArea: the project's rule).
      t.rows.push_back({r.name, r.level, r.closed ? permitArea(document, r.centreArea, false) : "",
                        r.closed ? (r.innerKnown ? permitArea(document, r.innerArea, false) : "未評価") : "",
                        r.closed && r.innerKnown ? number(r.innerPerimeter / 1e3, 2) : "", roomCeilingWords(r),
                        r.counted ? "閉じている" : !r.closed ? "閉じていない" : "ほかの室と同じ場所"});
    // The totals the sums of what is written (of the rooms counted).
    double centreWritten = 0, innerWritten = 0;
    for (const RoomRow& r : s.rows)
      if (r.counted) {
        centreWritten += permitAreaValue(document, r.centreArea);
        if (r.innerKnown) innerWritten += permitAreaValue(document, r.innerArea);
      }
    t.rows.push_back({"合計（閉じている室だけ）", "", number(centreWritten, 2), s.innerMissing == 0 ? number(innerWritten, 2) : "未評価", "", "", ""});
    t.notes = {"壁芯＝壁を描いた線の内側、内法＝壁の面の内側。法の床面積（算入・不算入の決まり）ではありません。"};
  } else if (which == 11) {
    // docs/210: the energy specification as given: each part's insulation and each opening's performance.
    t.title = "省エネ仕様の表";
    t.headers = {"部位", "名前", "数", "断熱・性能", "資料"};
    std::map<std::pair<std::string, std::string>, std::pair<int, std::pair<std::string, std::string>>> parts;
    for (const Object& o : document.objects()) {
      const std::string kind = attribute(o, "kind");
      const bool stem = kind == "foundation_stem";  // docs/467 §5: 基礎断熱, as the 断熱仕様表 has it
      if (!stem && kind != "wall" && kind != "slab" && kind != "roof" && kind != "ceiling") continue;  // docs/236
      const std::string text = insulationText(o);
      if (text.empty()) continue;
      const std::string part = stem ? "外皮：基礎" : kind == "wall" ? "外皮：壁" : kind == "slab" ? "外皮：床" : kind == "ceiling" ? "外皮：天井" : "外皮：屋根";
      std::string name = kind == "wall" ? attribute(o, "wall_type_name") : attribute(o, "type_name");
      if (name.empty()) name = stem ? "基礎の立上り" : kind == "wall" ? "（仕様なし）" : o.name;
      const nlohmann::json j = nlohmann::json::parse(attribute(o, "insulation"), nullptr, false);
      auto& entry = parts[{part, name + "｜" + text}];
      ++entry.first;
      entry.second = {text, j.is_object() ? j.value("source", std::string()) : std::string()};
    }
    for (const auto& [key, value] : parts)
      t.rows.push_back({key.first, key.second.substr(0, key.second.find("｜")), std::to_string(value.first), value.second.first, value.second.second});
    std::map<std::string, std::pair<int, std::pair<std::string, std::string>>> rated;
    for (const OpeningRow& o : openingSchedule(document).rows) {
      if (o.uValue < 0) continue;
      auto& entry = rated[o.mark + "｜" + number(o.uValue, 2) + "｜" + number(o.solarGain, 2) + "｜" + o.glass];
      ++entry.first;
      entry.second = {"熱貫流率 " + number(o.uValue, 2) + " W/(m2K)" +
                          (o.solarGain >= 0 ? "　日射熱取得率 " + number(o.solarGain, 2) : std::string()) +  // docs/227
                          (o.glass.empty() ? std::string() : "　" + o.glass),
                      o.performanceSource};
    }
    for (const auto& [key, value] : rated)
      t.rows.push_back({"開口部", key.substr(0, key.find("｜")), std::to_string(value.first), value.second.first, value.second.second});
    t.notes = {"入れた仕様と資料の一覧です。熱抵抗 R は厚さ÷熱伝導率（入れた時はその値）。",
               "仕様基準の値（地域ごとの断熱材の熱抵抗・開口部の熱貫流率など）との比較、外皮・一次エネルギーの計算はしていません。"
               "基準は申請先と申請時点の告示で確かめます。"};
  } else if (which == 10) {
    // docs/209: the outline of the project for the cover, read from the model's data.
    t.title = "計画概要";
    t.headers = {"項目", "内容", "根拠・注"};
    const auto& settings = document.settings();
    const auto& site = settings.siteBoundary;
    const auto geometry = site ? document.siteBoundaryGeometry(site->outline) : Result<SiteBoundaryGeometry>::failure("");
    const AreaTable areas = areaTable(document);
    const std::string missing = "未入力";
    // docs/214: the items given for the project (not in the model).
    const auto given = projectOutline(document);
    const auto item = [&](const char* key, const std::string& label, const std::string& note) {
      const auto it = given.find(key);
      t.rows.push_back({label, it == given.end() ? missing : projectOutlineText(key, it->second), note});
    };
    const std::string source = given.count("source") ? "入力した項目。確認資料 " + given.at("source") : "入力した項目";
    item("project_name", "工事名", given.count("project_name") ? source : "計画概要の項目（図面一式の工事名）");
    item("client", "建築主", source);
    for (const auto& [key, label] : {std::pair{"agent", "代理者"}, {"designer", "設計者"},
                                     {"supervisor", "工事監理者"}, {"contractor", "工事施工者"}}) {
      const std::string explicitName = std::string("form_") + key + "_name";
      if (given.count(explicitName)) item(explicitName.c_str(), label, source);
      else if (std::string(key) != "agent" || given.count(key)) item(key, label, source);
    }
    item("structural_review", "構造計算適合性判定の申請", source);                  // docs/232
    item("energy_plan", "建築物エネルギー消費性能確保計画の提出", source);       // docs/232
    // docs/lanes/energy4.md: only when given (the national web program's result, where the calculation sheet is)
    if (given.count("energy_web_result")) item("energy_web_result", "省エネ計算の結果（外皮）", "国の Web プログラム（API）の結果");
    if (given.count("energy_house_result")) item("energy_house_result", "省エネ計算の結果（一次エネ）", "国の Web プログラム（API）の結果");
    if (given.count("energy_report")) item("energy_report", "省エネ計算書（PDF）の在りか", source);
    item("address", "地名地番", source);
    // Lane hdraw (例題H の最後の比べ #8・#7): 住居表示 only when given (申請書 第二面: where one is set; 「未入力」 was written on
    // the sheet), its row's room taken by the 住宅用防災機器・換気設備 row (the outline is one sheet, as 熊本の作成例 0-1).
    if (given.count("residence")) item("residence", "住居表示", source);
    item("city_planning", "都市計画区域等", source + "。法の区域の確認は申請先で");
    item("fire_zone", "防火地域", source + "。外壁・軒裏・開口部の照合は延焼確認の表");
    {  // lane district2: the district's name added to the words given (第三面 5)
      const std::string zones = permitOtherZones(document);  // lane sheeteyes1: as the 申請書's (it read 未入力 beside it)
      // the district's and the agreement's state in the basis (a row of its own ran the outline onto more sheets)
      t.rows.push_back({"その他の区域、地域、地区又は街区", zones.empty() ? missing : zones, source + "。" + districtOutlineRow(document)[1]});
    }
    item("main_use", "主要用途", source + (given.count("use_code") ? "。区分 " + given.at("use_code") : std::string()));
    item("work_kind", "工事種別", source);
    if (given.count("permissions")) item("permissions", "許可・認定等", source);
    item("start_date", "工事着手予定年月日", source);
    item("finish_date", "工事完了予定年月日", source);
    if (given.count("specific_process")) item("specific_process", "特定工程", source);  // docs/232
    if (given.count("other_matters")) item("other_matters", "その他必要な事項", source);
    if (geometry) {
      // Lane draw5 (令第2条第1項第1号 ただし書): the outline less the 法42条2項 roads' setback parts.
      t.rows.push_back({"敷地面積", permitArea(document, geometry->areaMm2),
                        geometry->setbackMm2 > 0
                            ? "指定した敷地境界の輪郭の面積 " + number(geometry->outlineAreaMm2 / 1e6, 3) + " m² から、法42条2項道路の道路後退線と道路の間 " +
                                  number(geometry->setbackMm2 / 1e6, 3) + " m² を除いた面積（令第2条第1項第1号ただし書）。" + kSecondRoadSetbackNote +
                                  "。確認資料 " + site->source
                            : (setbackNotTaken(*site) ? std::string("要確認：2項道路の幅員が無く、後退部分を引いていない。") : std::string()) +
                                  "指定した敷地境界の輪郭の面積。確認資料 " + site->source});
    } else {
      t.rows.push_back({"敷地面積", missing, "敷地境界を登録します"});
    }
    std::string zone, zoneSource;
    if (site)
      if (const Object* outline = document.find(site->outline)) {
        zone = attribute(*outline, "use_zone");
        zoneSource = attribute(*outline, "use_zone_source");
      }
    // Lane sitedraw: the 採光 zone (用途地域の区分) is said in the 用途地域 row's note (Zoning.h), the sheet kept to one page.
    const std::string daylightZone = zone.empty() ? std::string() : zone == "residential" ? "住居系" : zone == "industrial" ? "工業系" : "商業系・指定なし";
    // Lane formcheck1 (様式の注意 4⑤): the widest of the site's roads, as 第三面 6 writes it.
    if (const SiteRoad* widest = widestSiteRoad(document)) {
      const auto& road = *widest;
      t.rows.push_back({"道路", (road.kind.empty() ? missing : road.kind) + "　幅員 " + (road.widthMm > 0 ? number(road.widthMm / 1000, 2) + " m" : missing) +
                                    "　接道長 " + (road.frontageMm > 0 ? number(road.frontageMm / 1000, 2) + " m" : missing),
                        (site->otherRoads.empty() ? std::string() : "最も幅員の大きい道路。") +
                            (roadFloorAreaRatio(document).otherReading.empty() ? "" : "要確認：接する長さが 2 m 未満のもっと広い道路は数えていない。") + "確認資料 " + road.source + "。法上の道路・接道は未評価"});
    } else {
      t.rows.push_back({"道路", missing, "配置図の道路・接道情報"});
    }
    // Lane hdraw (#21): in the words of the sheets (the plans' up is the model's +Y), not the model's axis.
    t.rows.push_back({"真北", settings.siteNorth ? (units::formatBearing(settings.siteNorth->angle) == "0°" ? std::string("図面の上（0°）") : "図面の上から" + units::formatBearing(settings.siteNorth->angle)) : missing,
                      settings.siteNorth ? "確認資料 " + settings.siteNorth->source : ""});
    if (areas.buildingKnown) {
      t.rows.push_back({"建築面積", permitArea(document, areas.buildingArea), "建築面積求積図（令 2 条 1 項 2 号）"});
    } else {
      t.rows.push_back({"建築面積", "未評価", "面積の表で出せません"});
    }
    // Lane hdraw (例題H の最後の比べ #7): each storey's floor area with it, as 熊本の作成例 0-1 writes them (in the row: a row of
    // its own ran the outline onto a second sheet).
    {
      std::vector<const AreaRow*> storeys;
      for (const AreaRow& row : areas.rows)
        if (row.legalKnown && row.regions > 0) storeys.push_back(&row);
      std::sort(storeys.begin(), storeys.end(), [](const AreaRow* l, const AreaRow* r) { return l->elevation < r->elevation; });
      std::string each;
      // Lane codereview3: each by its level's own number (a basement as 地下), by its place only where the levels have none.
      for (std::size_t i = 0; i < storeys.size() && storeys.size() > 1; ++i) {
        const int named = floorLevelStorey(storeys[i]->level);
        const std::string which = named < 0 ? "地下" + std::to_string(-named) + "階" : std::to_string(named > 0 ? named : static_cast<int>(i) + 1) + "階";
        each += (each.empty() ? "" : "・") + which + " " + permitArea(document, storeys[i]->legalFloor);
      }
      // Lane sectab (見12): the storeys as written, added (so the total is the sum of what is written beside it).
      double written = 0;
      for (const AreaRow* s : storeys) written += permitAreaValue(document, s->legalFloor);
      if (!legalFloorKnown(areas))
        t.rows.push_back({"延べ面積", "未評価", "床面積を出せない階があるか、壁で閉じた階がありません（面積の表）"});
      else
        t.rows.push_back({"延べ面積", (storeys.size() > 1 ? number(written, 2) + " m²" : permitArea(document, areas.legalTotal)) +
                                        (each.empty() ? std::string() : "（" + each + "）"),
                        "床面積求積図の各階の和（令 2 条 1 項 4 号・3 号。面積は" + permitAreaRule(document) + "）"});
    }
    if (areas.ratioKnown) {
      // Lane sectab (見12): the same as the total above when nothing is left out of it (the sum of the storeys as written).
      t.rows.push_back({"容積率の算定の延べ面積", number(permitRatioFloorArea(document, areas), 2) + " m²", "面積の表"});
    }
    // Lane sitedraw (例題H の抜け 1): the zoning rows of 熊本 0-1 (Zoning.h).
    {
      const bool siteArea = geometry && geometry->areaMm2 > 0;
      const auto ratio = [&](bool known, double area) {
        return known && siteArea ? std::optional<double>(permitRatioPercent(document, area, geometry->areaMm2)) : std::nullopt;
      };
      // Lane formcheck1 (法第52条第1項・第53条第1項「同一敷地内に二以上の建築物がある場合においては、その…合計」).
      const OtherSiteBuildings others = otherSiteBuildings(document);
      auto rows = zoningOutlineRows(document, ratio(areas.buildingKnown && others.known, areas.buildingArea + others.buildingMm2),
                                    ratio(areas.ratioKnown && others.known, permitRatioFloorArea(document, areas) * 1e6 + others.floorMm2));  // lane persona5 (C-4)
      if (!rows.empty() && !daylightZone.empty()) rows.front()[2] += "。採光の区分 " + daylightZone;
      for (auto& row : rows) t.rows.push_back(std::move(row));
    }
    int storeys = 0, basements = 0;
    // Lane codereview3: a storey once, as buildingStoreys counts it: the frame's own 1FL beside the model's, a little higher, is the same one.
    std::set<int> counted;
    for (const AreaRow& row : areas.rows) {
      if (!row.enclosedKnown || row.regions == 0) continue;
      if (const int number = floorLevelStorey(row.level); number != 0 && !counted.insert(number).second) continue;
      ++storeys;
      if (row.basement) ++basements;
    }
    t.rows.push_back({"階数", storeys > 0 ? "地上 " + std::to_string(storeys - basements) + (basements > 0 ? "　地下 " + std::to_string(basements) : std::string()) : missing,
                      "壁で閉じた範囲のある階を数えた（法の階数の数え方ではありません）"});
    // Lane sitedraw: 「最も高い所（参考）」 (the model's top over GL) gave way to the heights from the 地盤面 (Zoning.h).
    if (given.count("structure"))  // docs/231: as given (第三面 13 ハ)
      t.rows.push_back({"構造", given.at("structure"), source});
    else
      t.rows.push_back({"構造", settings.wallCalculation != "{}" ? "木造（在来軸組、壁量の計算の入力から）" : missing, "構造の種別"});
    for (auto& row : outlineEquipmentRows(document)) t.rows.push_back(std::move(row));  // lane hdraw (#7)
    // Lane sectab (例題H の 2 回目の比べ 見7): the same basis down the rows written once (then 「同上」): sixteen rows of 「入力した
    // 項目。確認資料 …」 read as one column of noise. And no general note (each line of notes takes a row's room: the outline
    // ran onto a second sheet for one row): what it said is in the rows' bases (入力した項目・面積の表・参考。緩和は見ていない).
    for (std::size_t k = t.rows.size(); k-- > 1;)
      if (t.rows[k].size() > 2 && !t.rows[k][2].empty() && t.rows[k][2] == t.rows[k - 1][2]) t.rows[k][2] = "同上";
    t.notes.clear();
    // Lane sitedraw: the supply's outline as a note (a row of its own takes a row's room off the sheet).
    if (const std::string supply = supplyOutlineText(document); !supply.empty()) t.notes.push_back(supply);
  } else if (which == 7 || which == 8 || which == 9 || which == 12 || which == 13) {
    // docs/208: the wall quantity forms, from the same calculation as check_wall_quantity.
    const auto made = construction::checkWallQuantity(document);
    nlohmann::json report = made ? nlohmann::json::parse(*made, nullptr, false) : nlohmann::json();
    const bool worked = report.is_object();
    if (!worked) report = nlohmann::json::object();  // lane uifuzz1: inputs it cannot be worked out of (a height of 0): no rows, said below
    const nlohmann::json inputs = report.is_object() ? report.value("inputs", nlohmann::json::object()) : nlohmann::json::object();
    std::map<std::string, nlohmann::json> floors;
    for (const auto& f : inputs.value("floors", nlohmann::json::array()))
      if (f.is_object() && f.contains("id")) floors[f.at("id").is_string() ? f.at("id").get<std::string>() : f.at("id").dump()] = f;
    const auto num = [](const nlohmann::json& j, const char* key, int decimals) {
      return j.is_object() && j.contains(key) && j.at(key).is_number() ? number(j.at(key).get<double>(), decimals) : std::string();
    };
    const auto state = [](const nlohmann::json& row) { return construction::wallRowState(row, "参考値内", "要確認"); };  // lane wallpart1
    const auto reasons = [](const nlohmann::json& row) {
      std::string text;
      for (const auto& r : row.value("reasons", nlohmann::json::array()))
        if (r.is_string()) text += (text.empty() ? "" : "／") + r.get<std::string>();
      return text;
    };
    const bool table = report.contains("table_snapshot") && report.at("table_snapshot").is_object();  // null: no table chosen yet
    const nlohmann::json entries = table ? report.at("table_snapshot").value("entries", nlohmann::json::object()) : nlohmann::json::object();
    // docs/332: lengths of wall in cm, as 令第46条 gives the coefficients (cm/m2) and the MLIT manual's 壁量判定 writes them.
    const auto cm = [](const nlohmann::json& j, const char* key) {
      return j.is_object() && j.contains(key) && j.at(key).is_number() ? number(j.at(key).get<double>() * 100, 2) : std::string();
    };
    const auto symbols = made ? construction::wallSymbols(*made) : std::map<std::string, std::string>();
    // Lane hdraw (例題H の最後の比べ #1・#2): the symbols by wallSymbolKey (a 準耐力壁等 by its boards / laths and ratio, not by
    // its 'spec'), the order capitals then small letters.
    const auto symbolOf = [&](const nlohmann::json& w) {
      const std::string key = construction::wallSymbolKey(report, w);
      return symbols.count(key) ? symbols.at(key) : w.value("spec", std::string());
    };
    const auto symbolOrder = [](const std::string& l, const std::string& r) {
      const bool ls = !l.empty() && std::islower(static_cast<unsigned char>(l[0])), rs = !r.empty() && std::islower(static_cast<unsigned char>(r[0]));
      if (ls != rs) return rs;
      return l.size() != r.size() ? l.size() < r.size() : l < r;
    };
    const auto semiOf = [&](const nlohmann::json& w) -> nlohmann::json {
      for (const auto& i : inputs.value("walls", nlohmann::json::array()))
        if (i.is_object() && w.contains("id") && i.value("id", nlohmann::json()) == w.at("id") && i.contains("semi")) return i.at("semi");
      return nlohmann::json();
    };
    // Lane sectab (申1): the effective ratios are cut (or rounded) to these two decimals before they are multiplied.
    const std::string ratioRoundingNote =
        std::string("有効壁倍率は小数第2位未満を") + (inputs.value("ratio_rounding", std::string("floor")) == "round" ? "四捨五入" : "切り捨て") +
        "、その倍率で存在壁量を計算（法令に端数の決まりは無い。壁量の計算の入力で選べる）。";
    if (which == 12) {
      // docs/332: 耐力壁仕様一覧 (the manual's 8-8). Lane hdraw: 熊本の作成例 0-10 表1 耐力壁・準耐力壁仕様一覧: a row per symbol,
      // the 準耐力壁等's ratio worked out in the row (基準倍率 × 係数 × 面材の高さ ÷ 横架材間内法寸法, 告示1100号 別表第十).
      t.title = "耐力壁仕様一覧";  // the name the set and its list use (its rows both kinds)
      t.headers = {"種類", "壁記号", "仕様名", "基準倍率", "係数", "面材の高さ (cm)", "横架材間内法 (cm)", "有効壁倍率"};
      std::vector<std::string> letters;
      std::map<std::string, nlohmann::json> first;   // symbol -> its first wall
      std::map<std::string, std::set<std::string>> ratios;  // symbol -> the ratios its walls come to
      for (const auto& w : report.value("walls", nlohmann::json::array())) {
        if (!w.is_object() || !w.contains("spec")) continue;
        const std::string letter = symbolOf(w);
        if (!first.count(letter)) {
          first[letter] = w;
          letters.push_back(letter);
        }
        if (w.contains("ratio") && w.at("ratio").is_number()) ratios[letter].insert(num(w, "ratio", 2));
      }
      std::sort(letters.begin(), letters.end(), symbolOrder);
      const std::string none = "—";
      for (const std::string& letter : letters) {
        const nlohmann::json& w = first.at(letter);
        const std::string effective = ratios[letter].size() == 1 ? *ratios[letter].begin() : ratios[letter].empty() ? std::string("未評価") : "壁ごと（存在壁量の算定）";
        if (w.value("kind", std::string()) != "semi") {
          const std::string spec = w.value("spec", std::string());
          const nlohmann::json entry = entries.contains(spec) ? entries.at(spec) : nlohmann::json::object();
          t.rows.push_back({"耐力壁", letter, entry.value("name", spec), num(entry, "ratio", 2), none, none, none, effective});
          continue;
        }
        // The layers as given: their material (告示1100号 別表第十 (一) 面材 / (二) 木ずり), faces, heights; the clear height.
        const nlohmann::json found = semiOf(w);
        const nlohmann::json s = found.is_object() ? found : nlohmann::json::object();
        std::string name, base, factor, heights;
        for (const auto& l : s.value("layers", nlohmann::json::array())) {
          const bool board = l.value("material", std::string()) == "board";
          const std::string item = l.value("table2_item", std::string());
          std::string words = !board ? std::string("木ずり")
                              : item == "12" ? std::string("せっこうボード（別表第二(十二)項）")
                              : item == "4"  ? std::string("構造用合板等（別表第二(四)項）")
                              : item == "5"  ? std::string("パーティクルボード等（別表第二(五)項）")
                                             : std::string("面材");
          words += l.value("faces", 1) == 2 ? " 両面" : " 片面";
          double h = 0;
          for (const auto& x : l.value("heights_mm", nlohmann::json::array()))
            if (x.is_number()) h += x.get<double>();
          const auto join = [](std::string& to, const std::string& part) { to += (to.empty() ? "" : "＋") + part; };
          join(name, words);
          join(base, board ? num(l, "base_ratio", 1) : std::string("—"));
          join(factor, board ? "0.6" : "0.5");
          join(heights, number(h / 10, 2));
        }
        if (w.value("semi_part", std::string()) == "腰壁・垂れ壁") name += "（腰壁・垂れ壁）";
        const std::string clear = s.contains("clear_height_mm") && s.at("clear_height_mm").is_number() ? number(s.at("clear_height_mm").get<double>() / 10, 2) : none;
        t.rows.push_back({"準耐力壁等", letter, name.empty() ? w.value("spec", std::string()) : name, base.empty() ? none : base,
                          factor.empty() ? none : factor, heights.empty() ? none : heights, clear, effective});
      }
      t.notes = {"壁記号は壁量の図（耐力壁図）で壁の脇に書いた英字。耐力壁は大文字（壁倍率の低い仕様から A、B…）、準耐力壁等は小文字（a、b…）。同じ区間の耐力壁と準耐力壁等は「A・a」。",
                 "準耐力壁等の有効壁倍率＝基準倍率（別表第二(は)欄の数値）×係数×面材の高さ÷横架材間内法寸法（告示1100号 別表第十：面材 0.6、木ずり 0.5、両面は2倍、組み合わせは和）。",
                 ratioRoundingNote};
      if (const std::string note = plywoodCountNote(document, report, inputs, entries, symbolOf); !note.empty())
        t.notes.push_back(note);
      if (const std::string note = construction::panelCornerNote(document); !note.empty()) t.notes.push_back(note);  // lane refbuild4
      return t;
    }
    if (which == 13) {
      // docs/332: 存在壁量の算定 (the manual's 8-7, 8-10). Lane hdraw: 熊本の作成例 0-10 表3: a row per storey, direction, symbol and
      // ratio (so 壁倍率 × 壁長 ＝ 存在壁量 on every row), the 耐力壁's and the 準耐力壁等's quantities in columns of their own,
      // the sum per storey and direction.
      t.title = "存在壁量の算定";
      t.headers = {"階", "方向", "壁記号", "有効壁倍率", "壁長 (cm)", "存在壁量 耐力壁 (cm)", "存在壁量 準耐力壁等 (cm)", "存在壁量 合計 (cm)"};
      struct Sum {
        double length = 0, quantity = 0;
        bool semi = false;
      };
      using Row = std::pair<std::string, std::string>;  // symbol, ratio (2 decimals)
      std::map<std::pair<std::string, std::string>, std::map<Row, Sum>> sums;  // (floor, dir) -> (symbol, ratio) -> sum
      std::vector<std::pair<std::string, std::string>> order;
      for (const auto& w : report.value("walls", nlohmann::json::array())) {
        if (w.value("status", std::string()) != "evaluated" || !w.contains("length_mm") || !w.at("length_mm").is_number() ||
            !w.contains("effective_m") || !w.at("effective_m").is_number() || !w.contains("ratio") || !w.at("ratio").is_number())
          continue;
        const std::pair<std::string, std::string> key{w.value("floor", std::string()), w.value("direction", std::string())};
        if (!sums.count(key)) order.push_back(key);
        Sum& s = sums[key][{symbolOf(w), num(w, "ratio", 2)}];
        s.length += w.at("length_mm").get<double>() / 10;
        s.quantity += w.at("effective_m").get<double>() * 100;
        s.semi = w.value("kind", std::string()) == "semi";
      }
      // Storeys from the top down and X before Y, as the sample.
      std::vector<std::string> floorOrder;
      for (const auto& f : inputs.value("floors", nlohmann::json::array()))
        if (f.is_object() && f.contains("id")) floorOrder.push_back(f.at("id").is_string() ? f.at("id").get<std::string>() : f.at("id").dump());
      const auto rank = [&](const std::string& id) {
        const auto it = std::find(floorOrder.begin(), floorOrder.end(), id);
        return it == floorOrder.end() ? -1 : static_cast<int>(it - floorOrder.begin());
      };
      std::stable_sort(order.begin(), order.end(), [&](const auto& l, const auto& r) {
        return rank(l.first) != rank(r.first) ? rank(l.first) > rank(r.first) : l.second < r.second;
      });
      for (const auto& key : order) {
        const nlohmann::json floor = floors.count(key.first) ? floors.at(key.first) : nlohmann::json::object();
        std::vector<std::pair<Row, Sum>> rows(sums.at(key).begin(), sums.at(key).end());
        std::stable_sort(rows.begin(), rows.end(), [&](const auto& l, const auto& r) {
          return l.first.first != r.first.first ? symbolOrder(l.first.first, r.first.first) : l.first.second < r.first.second;
        });
        double total = 0;
        for (const auto& [row, s] : rows) total += s.quantity;
        bool firstRow = true;
        for (const auto& [row, s] : rows) {
          // The quantity as 壁長 × 有効壁倍率 of the row (the calculation's own sum, the same to its digits).
          t.rows.push_back({firstRow ? floor.value("name", key.first) : std::string(), firstRow ? key.second : std::string(), row.first,
                            row.second, number(s.length, 2), s.semi ? std::string() : number(s.quantity, 2), s.semi ? number(s.quantity, 2) : std::string(),
                            firstRow ? number(total, 2) : std::string()});
          firstRow = false;
        }
      }
      t.notes = {"壁量の計算に入れた耐力壁・準耐力壁等だけ。存在壁量＝壁長×有効壁倍率（高さによる係数を掛けた壁は、掛けた倍率の行）。",
                 ratioRoundingNote};
      // docs/339: 告示1100号 第三 第1項一号 後段: the 耐力壁 other than the 準耐力壁等 give half the required quantity at least.
      for (const auto& row : report.value("rows", nlohmann::json::array()))
        if (row.contains("semi_rule") && row.at("semi_rule").is_string())
          t.notes.push_back(row.value("name", std::string()) + " " + row.value("direction", std::string()) + " 方向：" + row.at("semi_rule").get<std::string>() +
                            "（耐力壁 " + cm(row, "bearing_m") + " cm、必要壁量 " + cm(row, "required_m") + " cm。告示1100号 第三 第1項一号）");
      for (const auto& f : inputs.value("floors", nlohmann::json::array()))  // lane wallpart1: the walls not in this table
        if (f.is_object() && f.contains("id") && f.at("id").is_string())
          if (const std::string left = construction::leftOutNote(report, f.at("id").get<std::string>()); !left.empty())
            t.notes.push_back(f.value("name", f.at("id").get<std::string>()) + "　" + left);
      return t;
    }
    if (which == 7) {
      t.title = "壁量計算表";
      t.headers = {"階", "方向", "床面積 (m2)", "地震 係数 (cm/m2)", "地震 必要 (cm)", "見付面積 (m2)", "風 係数 (cm/m2)", "風 必要 (cm)",
                   "必要壁量 (cm)", "存在壁量 (cm)", "照合", "理由"};
      const std::string windCoefficient = num(inputs, "wind_coefficient_cm_m2", 0);
      const auto shortfalls = windAreaShortfalls(document);  // lane auditfix1 (審査 A-1)
      bool roundedProduct = false;  // lane reviewfix1 (review10 §2 の 13)
      bool cutArea = false;         // lane mockreview3
      for (const auto& row : report.value("rows", nlohmann::json::array())) {
        const std::string id = row.value("floor", std::string()), direction = row.value("direction", std::string());
        if (id.empty()) {  // lane lawsafe1: a storey the inputs do not have
          if (report.at("rows").size() > 1) t.notes.push_back("未評価：" + reasons(row));
          continue;
        }
        const nlohmann::json floor = floors.count(id) ? floors.at(id) : nlohmann::json::object();
        const auto shortfall = std::find_if(shortfalls.begin(), shortfalls.end(),
                                            [&](const WindAreaShortfall& s) { return s.floor == id && s.direction == direction; });
        if (shortfall != shortfalls.end()) t.notes.push_back("要確認：" + shortfall->text);
        else if (construction::wallRowModelShort(row))  // lane oneanswer1
          t.notes.push_back(row.value("name", id) + " " + direction + " 方向：" + row.at("model_check").value("text", std::string()));
        // Lane reviewfix1 (review10 §2 の 13): the coefficient with two decimals where one does not say it (例題K: 30.3 here, 30.29
        // under the table), and said when the written numbers' product is not the written quantity.
        std::string coefficient = num(row, "earthquake_cm_m2", 1);
        if (row.contains("earthquake_cm_m2") && row.at("earthquake_cm_m2").is_number()) {
          const double value = row.at("earthquake_cm_m2").get<double>();
          if (std::abs(value * 10 - std::round(value * 10)) > 1e-6) coefficient = num(row, "earthquake_cm_m2", 2);
          if (floor.contains("area_m2") && floor.at("area_m2").is_number() && row.contains("earthquake_m") && row.at("earthquake_m").is_number() &&
              !row.contains("attic_m2")) {
            const double written = std::round(floor.at("area_m2").get<double>() * 100) / 100 * std::round(value * 100) / 100;
            roundedProduct = roundedProduct || std::abs(written - row.at("earthquake_m").get<double>() * 100) > 0.005;
          }
        }
        // Lane houses3 (家 B-9・C-10): no area given: the model's, that the 必要壁量 is reckoned with (the cell was empty).
        const bool modelArea = !floor.contains("area_m2") && row.contains("area_used_m2");
        if (modelArea && direction == "X")
          t.notes.push_back(row.value("name", id) + "：床面積 " + permitArea(document, row.value("area_model_m2", row.at("area_used_m2").get<double>()) * 1e6) + " はモデルの階の床面積（壁量計算の床面積は未入力）");
        // Lane mockreview3 (例題E・N: 66.25 here, 66.24 on every other sheet): the storey's area as the permit's papers write it
        // (permitArea); the reckoning keeps the area before it was cut, said under the table.
        const nlohmann::json& areaFrom = modelArea ? row : floor;
        const char* areaKey = modelArea ? "area_used_m2" : "area_m2";
        std::string areaCell = num(areaFrom, areaKey, 2);
        if (areaFrom.contains(areaKey) && areaFrom.at(areaKey).is_number()) {
          const double used = areaFrom.at(areaKey).get<double>(), m2 = row.value("area_model_m2", used);
          if (direction == "X" && permitArea(document, m2 * 1e6, false) != permitArea(document, used * 1e6, false))
            t.notes.push_back(row.value("name", id) + "：床面積 " + permitArea(document, m2 * 1e6) + "（求積図と同じ。端数を切る前は " + number(m2, 3) +
                              " m²）。計算の値は四捨五入した " + number(used, 2) + " m²");
          areaCell = permitArea(document, m2 * 1e6, false);
          if (std::abs(m2 * 100 - std::round(m2 * 100)) > 1e-4) cutArea = true;
        }
        t.rows.push_back({row.value("name", id), direction, areaCell, coefficient, cm(row, "earthquake_m"),
                          num(floor, direction == "X" ? "wind_x_m2" : "wind_y_m2", 2), windCoefficient, cm(row, "wind_m"),
                          cm(row, "required_m"), cm(row, "existing_m"),
                          // lane persona3a (K-04): inputs that differ from the model are looked at, not 参考値内
                          // (lane oneanswer1: judged with the model's values by the one function; enough with both is enough)
                          state(row),
                          // Lane drawlabels (D-28「理由が空欄」): what the 照合 is, when no reason was given.
                          shortfall != shortfalls.end()                      ? std::string(shortfall->toConfirm ? "見付面積を算定図の区画の和にすると要確認（表の下）"  // lane wallpart1
                                                                                                                : "見付面積を算定図の区画の和にすると不足（表の下）")
                          : construction::wallRowModelShort(row)             ? row.value("state_text", std::string("要確認")) + "（表の下）"
                          : !reasons(row).empty()                            ? reasons(row)
                          : row.contains("uncounted_walls")                  ? std::string("数えていない壁を除いて足りる（表の下）")
                          : row.value("status", std::string()) == "pass"     ? std::string("存在壁量 ≧ 必要壁量（地震・風の大きい方）")
                          : row.value("status", std::string()) == "fail"     ? std::string("存在壁量が必要壁量に足りない")
                                                                              : std::string("入力が足りず照合していない")});
        if (row.contains("uncounted_walls"))  // lane houses6a
          t.notes.push_back(row.value("name", id) + " " + direction + " 方向：" + row.at("uncounted_walls").at("text").get<std::string>());
        for (const auto& d : row.value("input_differs", nlohmann::json::array()))  // lane persona3a (K-04)
          if (std::find(t.notes.begin(), t.notes.end(), "要確認：入力がモデルと違う：" + d.get<std::string>()) == t.notes.end())
            t.notes.push_back("要確認：入力がモデルと違う：" + d.get<std::string>());
        // The floor area's product differs by the 小屋裏面積 added to it (例題H A-28: 69.14 x 35.0 is not 2,541.35).
        if (row.contains("attic_m2") && row.at("attic_m2").is_number() && direction == "X")
          t.notes.push_back(row.value("name", id) + "：地震の必要壁量は、床面積 " + num(floor, "area_m2", 2) + " m² に小屋裏物置の小屋裏面積 a " +
                            num(row, "attic_m2", 2) + " m² を足した面積に係数を掛けた（告示1100号 第三 第1項一号・第2項。a は小屋裏物置の表）");
        // Lane gridframe: Lw given as it is (the person's value and its source), said under the table once per storey.
        if (row.value("lw_given", false) && direction == "X")
          t.notes.push_back(row.value("name", id) + "：" + row.value("lw_basis", std::string()));
        // Lane lawaudit3: with an upper floor, two live loads stand in the set (600 and 1,300): which is for what.
        const std::string liveNote = inputs.value("floors", nlohmann::json::array()).size() < 2 ? std::string()
                                     : "。床の積載は地震用（令第85条の表の（は）、住宅の居室 600 N/m²）。柱の小径の Wd は同じ表の（ろ）（1,300 N/m²）で別に出す（柱の小径の表）";
        // Lane lw1: Lw worked out from the model's loads (令第84条・第85条（は）): Σwi's parts, Ai, Lw, under the table.
        if (row.value("lw_route", std::string()) == "model" && direction == "X") {
          t.notes.push_back(row.value("name", id) + "：地震の係数 Lw はモデルの荷重から計算（告示1100号 第三、令和7年国交告第215号）" + liveNote);
          for (const auto& l : row.value("lw_lines", nlohmann::json::array()))
            if (l.is_string()) t.notes.push_back("　" + l.get<std::string>());
        }
        // Lane mockreview3: the Σwi given with where it is from (the figure all of Lw rests on), and the formula's lines (α, T, Ai,
        // Lw) as for the model's: 26.18 cm/m² could not be followed from the sheet.
        if (row.value("lw_route", std::string()) == "given_weight" && direction == "X") {
          const std::string from = floor.contains("weight_source") && floor.at("weight_source").is_string() ? floor.at("weight_source").get<std::string>() : std::string();
          t.notes.push_back(row.value("name", id) + "：地震の係数 Lw は入力の Σwi（累積荷重 " + num(floor, "weight_kn", 1) + " kN、出典：" +
                            (from.empty() ? std::string("未入力。固定荷重・積載荷重の内訳を添える") : from) + "）から告示1100号 第三の式で計算" + liveNote);
          const auto lines = row.value("lw_lines", nlohmann::json::array());
          for (std::size_t k = 1; k < lines.size(); ++k)  // (the first says the given Σwi again)
            if (lines[k].is_string()) t.notes.push_back("　" + lines[k].get<std::string>());
        }
      }
      if (cutArea) t.notes.push_back("床面積は求積図・面積の表と同じ書き方（" + permitAreaRule(document) + "）。計算は書く前の値による。");
      if (roundedProduct)
        t.notes.push_back("地震の必要壁量は、丸める前の床面積と係数を掛けた値（書いた値どうしの掛け算とは、最後の桁が違うことがある）");
    } else if (which == 8) {
      t.title = "耐力壁の一覧";
      t.headers = {"階", "方向", "符号", "壁記号", "仕様", "長さ (cm)", "倍率", "高さの係数", "存在壁量 (cm)", "状態", "条件・理由"};
      t.keyColumns = 3;  // lane houses7: split by its columns, the page of the reasons names each wall
      for (const auto& w : report.value("walls", nlohmann::json::array())) {
        const std::string id = w.value("floor", std::string());
        const nlohmann::json floor = floors.count(id) ? floors.at(id) : nlohmann::json::object();
        const std::string spec = w.value("spec", std::string());
        // Lane hdraw: a 準耐力壁等 is not named by its 'spec' (the braced bay's, as a person may give it).
        const std::string specName = w.value("kind", std::string()) == "semi" ? "準耐力壁等（" + w.value("semi_part", std::string("準耐力壁")) + "）"
                                     : entries.contains(spec)                 ? entries.at(spec).value("name", spec)
                                                                              : spec;
        const std::string why = reasons(w);
        t.rows.push_back({floor.value("name", id), w.value("direction", std::string()), w.contains("id") && w.at("id").is_string() ? w.at("id").get<std::string>() : std::string(),
                          symbols.count(construction::wallSymbolKey(report, w)) ? symbols.at(construction::wallSymbolKey(report, w)) : std::string(),
                          specName, w.contains("length_mm") && w.at("length_mm").is_number() ? number(w.at("length_mm").get<double>() / 10, 2) : std::string(),
                          // two decimals where one does not say it (a 準耐力壁等's 0.46: 0.5 x the length was not the quantity)
                          w.contains("ratio") && w.at("ratio").is_number() &&
                                  std::abs(w.at("ratio").get<double>() * 10 - std::round(w.at("ratio").get<double>() * 10)) > 1e-6
                              ? num(w, "ratio", 2)
                              : num(w, "ratio", 1),
                          num(w, "height_factor", 2), cm(w, "effective_m"),
                          w.value("status", std::string()) == "evaluated" ? "計算に入れた" : "数えていない",  // lane wallpart1
                          why.empty() ? w.value("conditions", std::string()) : why});
      }
    } else {
      t.title = "四分割（側端部分）";
      // The 下屋's value: its formula or its source; the weight's own sum (the next line) is in the application's stage 7.
      const auto firstLine = [](const std::string& w) { return w.substr(0, w.find('\n')); };
      // Lane wallsafe1: a 充足率 a little under 1 and a 壁率比 a little under 0.5 are not written as 1.00 and 0.50.
      const auto beside = [](const nlohmann::json& j, const char* key, double limit) {
        if (!j.contains(key) || !j.at(key).is_number()) return std::string();
        const double v = j.at(key).get<double>();
        return besideLimit(v, limit, 2, v < limit - 1e-10);
      };
      t.headers = {"階", "方向", "側端", "面積 (m2)", "必要 (m)", "存在 (m)", "充足率", "壁率比", "照合", "見た決まり・理由"};
      for (const auto& row : report.value("quarter_balance", nlohmann::json::array())) {
        bool first = true;
        for (const auto& s : row.value("strips", nlohmann::json::array())) {
          const std::string side = s.value("side", std::string());
          t.rows.push_back({first ? row.value("name", std::string()) : "", first ? row.value("direction", std::string()) : "",
                            stripSideWord(document, row.value("direction", std::string()), side), num(s, "area_m2", 2), num(s, "required_m", 2),
                            num(s, "existing_m", 2), beside(s, "ratio", 1), first ? beside(row, "wall_ratio", 0.5) : "",
                            !first ? std::string() : state(row),  // (lane oneanswer1)
                            (first ? row.value("basis", std::string()) + (row.contains("uncounted_walls") ? "（数えていない壁を除いて：表の下）" : "") + (reasons(row).empty() ? "" : "／" + reasons(row)) : std::string()) +
                                (s.value("upper_floor", std::string()) == "none" && s.contains("lw_basis")  // docs/467 §5
                                     ? (first ? "／" : "") + firstLine(s.value("lw_basis", std::string()))
                                     : std::string())});
          first = false;
        }
        if (row.contains("uncounted_walls"))  // lane houses6a
          t.notes.push_back(row.value("name", std::string()) + " " + row.value("direction", std::string()) + " 方向：" +
                            row.at("uncounted_walls").at("text").get<std::string>());
        if (first)
          t.rows.push_back({row.value("name", std::string()), row.value("direction", std::string()), "", "", "", "", "", "",
                            state(row), reasons(row)});
      }
      // Lane mockreview3 (例題H: a on the 壁量計算表 and none here, read as left out): the 小屋裏面積 is over no side part.
      const auto withAttic = [](const nlohmann::json& rows) {
        return std::any_of(rows.begin(), rows.end(), [](const nlohmann::json& r) { return r.contains("attic_m2"); });
      };
      const nlohmann::json quarters = report.value("quarter_balance", nlohmann::json::array());
      if (!quarters.empty() && withAttic(report.value("rows", nlohmann::json::array())) &&
          std::none_of(quarters.begin(), quarters.end(), [&](const nlohmann::json& q) { return withAttic(q.value("strips", nlohmann::json::array())); }))
        t.notes.push_back("小屋裏物置の小屋裏面積 a は側端部分に掛かる分だけを足す（告示1100号 第四 一号）。この建物の小屋裏物置はどの側端部分にも掛からないので、足す分は無い");
    }
    if (const std::string off = construction::panelContactNote(report, "", "", true); !off.empty()) t.notes.push_back(off);  // lane outerface1
    if (worked) t.notes.push_back(report.value("notice", std::string()));
    else t.notes.push_back("未評価：壁量の計算の入力に足りない所か合わない所があり、計算できません。");
    t.notes.push_back("建物全体の安全・法適合の判定ではありません。入力は壁量の計算の入力（ツール › 木造 › 木造の壁量...）のとおりです。");
  } else if (which == 6) {
    // docs/207: daylight and ventilation of the rooms (法 28 条, 令 19・20 条; docs/203, 205).
    const RoomOpeningInputs inputs = roomOpeningInputs(document);
    bool skylights = false;  // docs/lanes/roofparts1.md
    t.title = "採光・換気計算表";
    t.headers = {"室名", "階", "区分", "床面積 (m2)", "開口", "開口の面積 (m2)", "採光補正係数", "採光に有効な面積 (m2)",
                 "換気に有効な面積 (m2)", "排煙に有効な面積 (m2)", "照合", "係数の根拠"};
    // Lane smoke2: the 排煙 column (令116条の2第1項第二号): each opening's part that opens inside the band (告示992号).
    const SmokeReview smoke = smokeWindowlessReview(document);
    const auto smokeRoom = [&](const ObjectId& id) -> const SmokeRoom* {
      for (const SmokeRoom& s : smoke.rooms)
        if (s.id == id) return &s;
      return nullptr;
    };
    // Lane energyfix: how a 無窓 room is handled, in the cell in short and in the notes with its source.
    const auto smokeHandled = [](const SmokeRoom& s) -> std::string {
      if (smokeHandlingText(s).empty()) return "";
      return s.decision.empty() ? "（扱い 未入力）" : s.decision == "equipment" ? "（排煙設備を設ける）" : s.decision == "other" ? "（ほかの除外）" : "（告示1436号 第三号イ）";
    };
    const auto daylightKindName = [](const std::string& k) {
      return k == "dwelling" ? std::string("住宅の居室") : k == "other" ? std::string("その他の居室") : k == "none" ? std::string("居室でない") : std::string("未入力");
    };
    for (const RoomOpeningInput& entry : inputs.rooms) {
      const RoomRow& r = entry.room;
      if (r.daylightKind.empty() || r.daylightKind == "none") continue;
      const RoomDaylightCheck check = roomDaylightCheck(entry);
      // Lane ifix (例題I 誤-2): the areas as the permit's papers write them (permitArea: 小数第3位以下切り捨て, or as chosen);
      // what is needed (1/7, 1/20 of the floor as written) rounded up, on the safe side.
      const std::string floor = r.counted ? permitArea(document, r.centreArea, false) : "未評価";
      // Lane codereview3: a room joined to another is compared with it as one (roomDaylightCheck): so are the figures written.
      const bool paired = !entry.pairedName.empty() && entry.pairedCounted;
      const std::string joined = paired ? "（" + entry.pairedName + " と一室）" : std::string();
      const auto need = [&](double part) {
        const double whole = permitAreaValue(document, r.centreArea) + (paired ? permitAreaValue(document, entry.pairedFloor) : 0.0);
        return number(std::ceil(whole / part * 100.0 - 1e-7) / 100.0, 2);
      };
      bool first = true;
      const SmokeRoom* sr = smokeRoom(r.id);
      const auto smokeCell = [&](const OpeningRow& o) -> std::string {
        if (!sr) return "";
        for (const SmokeOpening& s : sr->openings)
          if (s.openingId == o.openingId) return s.ratio < 0 ? std::string("未判定") : permitArea(document, s.area, false);
        return "";
      };
      for (std::size_t i : entry.openingIndices) {
        const OpeningRow& o = inputs.openings[i];
        const double area = o.daylightMm2() / 1e6;  // lane reviewfix1: the glass's when given
        const bool none = !o.noDaylight.empty();  // smallfix5: a door without glass: not counted for daylight
        t.rows.push_back({first ? r.name : "", first ? r.level : "", first ? daylightKindName(r.daylightKind) : "", first ? floor : "",
                          o.mark, permitArea(document, area * 1e6, false), none ? "数えない" : o.daylightFactor >= 0 ? number(o.daylightFactor, 2) : "未入力",
                          none ? "0" : o.daylightFactor >= 0 ? permitArea(document, area * o.daylightFactor * 1e6, false) : "",
                          o.ventilationM2 >= 0 ? permitArea(document, o.ventilationM2 * 1e6, false) : "未入力", smokeCell(o), "",
                          none ? o.noDaylight + "。採光のための開口部に当たらない（法 28 条 1 項）"
                               : (o.glassOverOpening() ? "要確認：入力のガラスの面積 " + permitArea(document, o.glassM2 * 1e6, false) + " が開口より大きいので、開口の面積で数えた。"
                                  : o.glassM2 >= 0 ? "面積はガラスの部分（開口 " + permitArea(document, o.clearShape().area(), false) + "）。" : o.wholeDoorCounted() ? "面積は戸の全面（ガラスの部分の面積 未入力）。" : std::string()) +
                                     (o.frameWide > 0 && o.glassM2 < 0 ? "開口は枠の外形。面積はサッシの内のり " + number(o.clearShape().width, 0) + "×" + o.clearShape().heightWords() + "。" : std::string()) +
                                     o.daylightBasis +
                                     (o.cover.empty() ? "" : o.cover == "amado" ? "　雨戸付き：開けた時の面積。扱いは条文に無い（要確認）。" : "　窓シャッター付き：開けた時の面積。扱いは条文に無い（要確認）。")});
        first = false;
      }
      // docs/lanes/roofparts1.md: the トップライト said to light this room.
      for (const PlacedRoofPart& p : skylightsOf(document, r.id, r.name)) {
        const double area = p.spec.width * p.spec.length;
        t.rows.push_back({first ? r.name : "", first ? r.level : "", first ? daylightKindName(r.daylightKind) : "", first ? floor : "",
                          p.name, permitArea(document, area, false), p.spec.daylightFactor ? number(*p.spec.daylightFactor, 2) : "未入力",
                          p.spec.daylightFactor ? permitArea(document, area * *p.spec.daylightFactor, false) : "", "数えない", "", "",
                          p.spec.daylightFactor ? "天窓：入れた採光補正係数（施行令 第 20 条 2 項：天窓は算定した数値に 3.0 を乗じ、3.0 を限度）"
                                                : "天窓：採光補正係数が未入力なので数えていない"});
        skylights = true;
        first = false;
      }
      if (first)
        t.rows.push_back({r.name, r.level, daylightKindName(r.daylightKind), floor, "（開口候補なし）", "", "", "", "", "", "", ""});
      const bool dwelling = r.daylightKind == "dwelling";
      t.rows.push_back({"", "", "", "", "計", "", "",
                        dwelling && entry.factorsMissing + (paired ? entry.pairedFactorsMissing : 0) == 0 && r.counted
                            ? permitArea(document, entry.daylightArea + (paired ? entry.pairedDaylight : 0.0), false) + "／必要 " + need(7.0) + joined
                            : "",
                        r.ventilation != "equipment" && entry.ventilationMissing + (paired ? entry.pairedVentilationMissing : 0) == 0 && r.counted
                            ? permitArea(document, entry.ventilationArea + (paired ? entry.pairedVentilation : 0.0), false) + "／必要 " + need(20.0) + joined
                            : "",
                        // lane smoke2: the band's openable area against 1/50 (the joined room's too: the room as one)
                        sr && sr->state != "未判定" && sr->joined.empty() ? permitArea(document, sr->area, false) + "／必要 " + need(50.0)
                        : sr && sr->state != "未判定" ? permitArea(document, sr->area, false) + "（" + sr->joined.front() + " と一室）"
                                                     : std::string(),
                        "採光 " + check.daylightState + "・換気 " + check.ventilationState + "・機械換気 " + check.mechanicalState +
                            (sr ? "・排煙 " + sr->state + smokeHandled(*sr) : std::string()),
                        ""});
    }
    t.notes = {"面積は" + permitAreaRule(document) + "（必要な面積は切り上げ）。床面積は室の壁芯の面積。開口は、室の壁の区間に収まる矩形の開口（候補）で、外気に面する物（内壁の戸など室の中の開口は数えない）。開口の面積は建具表の幅×高さ。",
               "採光：住宅の居住のための居室は、採光に有効な面積の合計を床面積の 1/7 と比べる（建築基準法 第 28 条 1 項、施行令 第 19 条 3 項 表（三））。"
               "有効な面積＝開口の面積×採光補正係数（施行令 第 20 条）。",
               "換気：換気に有効な面積の合計を床面積の 1/20 と比べる（建築基準法 第 28 条 2 項）。換気設備の室は、設備の基準を見ていない。",
               "法令は e-Gov 法令検索で 2026-11-20 に確認（建築基準法 令和8年5月27日施行版、施行令 令和8年11月1日施行版）。",
               "機械換気：必要有効換気量＝回数（住宅等の居室 0.5、その他 0.3）×床面積×天井高と、入れた有効換気量を比べる（施行令 第 20 条の 8、2026-11-21 確認）。",
               "ふすま・障子などで一続きにした二室は、合わせて一室として照らす（法 28 条 4 項）。",
               "排煙：天井又は壁の帯（天井高 2.6 m 以下は天井から下方 80 cm 以内、2.6 m 超は床から 1.8 m 以上。令和7年国交告第992号）にある開放できる部分を、"
               "床面積の 1/50 と比べる（施行令 第 116 条の 2 第 1 項第二号、e-Gov 2026-12-21 確認）。1/50 未満は排煙上の無窓居室。"
               "引違い・片引きは半分、開き戸は全部、FIX は 0。開き方の分からない開口は未判定（すべり出しはメーカーの角度で人が割合を入れる）。",
               skylights ? "照合は参考で、合否の判定ではない。天窓は、照らす室と採光補正係数を入れた物だけを数え、面積はトップライトの幅×長さ（換気には数えない）。大臣の定める緩和・"
                           "1台で複数の室をまかなう換気設備の合計は見ていない。"
                         : "照合は参考で、合否の判定ではない。天窓・大臣の定める緩和・1台で複数の室をまかなう換気設備の合計は見ていない。"};
    for (const InputDiffer& d : inputDiffers(document))
      if (d.kind == "daylight_factor_differs") t.notes.push_back("要確認：" + d.text);
    if (std::string note = givenDaylightFactorNote(document); !note.empty()) t.notes.push_back(std::move(note));  // lane permitread2
    for (std::string& note : toiletRoomNotes(document)) t.notes.push_back(std::move(note));  // lane permitread2 (令第28条)
    // docs/467 §6: a kitchen left out of the 居室 but open (no door) to one: read as one room, what the daylight comes to.
    for (const RoomOpeningInput& k : inputs.rooms) {
      if (k.room.daylightKind != "none" || !k.room.counted || !isKitchenRoom(k.room)) continue;
      for (const RoomOpeningInput& h : inputs.rooms) {
        if (h.room.daylightKind != "dwelling" || !h.room.counted) continue;
        const bool open = std::any_of(k.innerIndices.begin(), k.innerIndices.end(), [&](std::size_t i) {
          return inputs.openings[i].kind == "opening" && std::count(h.innerIndices.begin(), h.innerIndices.end(), i) > 0;
        });
        if (!open) continue;
        const double both = permitAreaValue(document, h.room.centreArea) + permitAreaValue(document, k.room.centreArea);
        const double need = std::ceil(both / 7.0 * 100.0 - 1e-7) / 100.0;
        std::string text = "要確認：" + k.room.name + "は「居室でない」の入力なので表に入れていません。" + h.room.name +
                           "と戸の無い開口でつながるので、一室と見る扱いなら、床面積 " + number(both, 2) + " の 1/7 ＝ 必要 " + number(need, 2);
        if (h.factorsMissing == 0 && k.factorsMissing == 0) {
          const double have = permitAreaValue(document, h.daylightArea + k.daylightArea);
          text += " に対し有効 " + number(have, 2) + (have + 1e-9 >= need ? "（足りる）" : "（足りない）");
        }
        t.notes.push_back(text + "。別の室とする扱いを申請先に確かめます。");
        break;
      }
    }
    for (const SmokeRoom& s : smoke.rooms) {  // lane energyfix
      const std::string how = smokeHandlingText(s);
      if (how.empty()) continue;
      t.notes.push_back("排煙上の無窓居室の扱い（施行令 第 126 条の 2）：" + s.name + (s.level.empty() ? "" : "（" + s.level + "）") +
                        (s.state == "未判定" ? "［無窓かは未判定］" : "") + "　" + how +
                        (s.decision.empty() ? "。排煙設備を設けるか、設けない根拠（除外の条文・告示）を設計者が決めて記入する。" : "。"));
    }
  } else if (which == 5) {
    // docs/172: the quantities of the layers.
    const LayerQuantities q = layerQuantities(document);
    t.title = "層の数量";
    t.headers = {"部位", "層", "厚さ (mm)", "部材の数", "面積 (m2)", "体積 (m3)"};
    for (const LayerQuantityRow& r : q.rows)
      t.rows.push_back({r.part, r.name, number(r.thickness, r.thickness == std::floor(r.thickness) ? 0 : 1), std::to_string(r.elements),
                        number(r.area / 1e6, 2), number(r.volume / 1e9, 3)});
    // Lane modeler-c (C1-1): the roofs' sheet metal, by length (in the area column, with its unit).
    for (const SheetMetalRow& r : q.sheetMetal)
      t.rows.push_back({"屋根板金", r.name + "（" + r.sizes + "）", "—", std::to_string(r.roofs), "長さ " + number(r.length / 1000.0, 2) + " m", "—"});
    t.notes = q.notes;
  } else if (which == 4) {
    // Types of floors and roofs (docs/134, docs/136): read from the objects as they are now.
    t.title = "種類の表";
    t.headers = {"種類名", "部位", "数", "厚さ", "勾配", "軒の出", "けらばの出", "注"};
    struct Values {
      int count = 0;
      // Lane housefix1 (docs/lanes/houses2.md §6 5): the floors / roofs of the type by their own sizes and insulation: a row each.
      struct Same {
        std::vector<double> v;  // thickness[, pitch, eave, gable eave]
        std::string insulation;
        std::vector<std::string> names;
        bool differs = false;  // from the registered values
      };
      std::vector<Same> each;
      bool registered = false, differs = false;
      std::vector<std::optional<double>> want;  // the registered values (docs/149)
    };
    constexpr const char* kNone = "―（けらば無し）";
    constexpr double kNoVerge = -1.0;  // a 寄棟 has no けらば (its gable_eave is not used)
    int fittings = 0;  // lane tablefix 7
    std::map<std::pair<int, std::string>, Values> types;  // (0 floor / 1 roof, name)
    const nlohmann::json reg = nlohmann::json::parse(document.settings().elementTypes, nullptr, false);
    if (reg.is_object())
      for (const auto& [name, entry] : reg.items()) {
        if (!entry.is_object()) continue;
        // Lane tablefix 7: a registered 建具 (docs/lanes/fittype.md) is not a floor nor a roof: the 建具表 has them.
        if (entry.value("part", std::string()) == "fitting") {
          ++fittings;
          continue;
        }
        const bool roof = entry.value("part", "") == "roof";
        Values& at = types[{roof ? 1 : 0, name}];
        at.registered = true;
        for (const char* key : {"thickness", "pitch", "eave", "gable_eave"}) {
          if (!roof && at.want.size() == 1) break;
          at.want.push_back(entry.contains(key) ? std::optional<double>(entry.at(key).get<double>()) : std::nullopt);
        }
      }
    int unnamed = 0;
    for (const Object& o : document.objects()) {
      const auto kind = o.attributes.find("kind");
      if (kind == o.attributes.end() || (kind->second != "slab" && kind->second != "roof")) continue;
      const auto name = o.attributes.find("type_name");
      if (name == o.attributes.end() || name->second.empty()) {
        ++unnamed;
        continue;
      }
      std::vector<double> v;
      if (kind->second == "slab") {
        const Bnd_Box box = document.worldBounds(o);
        if (box.IsVoid()) continue;
        v = {box.CornerMax().Z() - box.CornerMin().Z()};
      } else {
        const auto spec = o.attributes.find("roof_spec");
        const nlohmann::json j = spec == o.attributes.end() ? nlohmann::json() : nlohmann::json::parse(spec->second, nullptr, false);
        if (!j.is_object()) continue;
        v = {j.value("thickness", 0.0), j.value("pitch", 0.0), j.value("eave", 0.0),
             !roofHasVerge(o) ? kNoVerge : j.value("gable_eave", 0.0)};
      }
      Values& at = types[{kind->second == "slab" ? 0 : 1, name->second}];
      const std::string insulation = Modeler::insulationText(o);
      auto same = std::find_if(at.each.begin(), at.each.end(), [&](const Values::Same& s) {
        if (s.insulation != insulation || s.v.size() != v.size()) return false;
        for (std::size_t i = 0; i < v.size(); ++i)
          if (std::abs(v[i] - s.v[i]) > (i == 1 ? 0.005 : 0.5)) return false;  // the pitch is in 寸
        return true;
      });
      if (same == at.each.end()) at.each.push_back({v, insulation, {}, false}), same = at.each.end() - 1;
      same->names.push_back(o.name);
      for (std::size_t i = 0; i < v.size() && i < at.want.size(); ++i)
        same->differs |= v[i] != kNoVerge && at.want[i] && std::abs(v[i] - *at.want[i]) > (i == 1 ? 0.005 : 0.5);
      at.differs |= same->differs;
      ++at.count;
    }
    bool anyRegistered = false, split = false;
    for (const auto& [key, at] : types) {
      const bool roof = key.first == 1;
      anyRegistered |= at.registered;
      if (at.each.size() > 1) {  // lane housefix1: as they are, one row for each
        for (const Values::Same& s : at.each) {
          std::string note = at.registered ? (s.differs ? "登録した値と違う" : "登録済み") : std::string();
          std::string names;
          for (const std::string& n : s.names) names += (names.empty() ? "" : "・") + n;
          note += (note.empty() ? "" : "。") + names;
          if (!s.insulation.empty()) note += "。断熱 " + s.insulation;
          const auto of = [&](std::size_t i, int digits) {
            return i >= s.v.size() ? std::string() : s.v[i] == kNoVerge ? std::string(kNone) : number(s.v[i], digits);
          };
          const double pitch = roof && s.v.size() > 1 ? s.v[1] : 0.0;
          t.rows.push_back({key.second, roof ? "屋根" : "床", std::to_string(s.names.size()), s.v.empty() ? std::string() : thicknessText(s.v[0]),
                            roof ? number(pitch, std::abs(pitch * 10.0 - std::round(pitch * 10.0)) > 0.05 ? 2 : 1) + " 寸" : "",
                            roof ? of(2, 0) : "", roof ? of(3, 0) : "", note});
        }
        split = true;
        continue;
      }
      const std::vector<double> only = at.each.empty() ? std::vector<double>() : at.each.front().v;
      // A registered type shows its registered values; otherwise those of its objects.
      auto value = [&](std::size_t i, int digits) -> std::string {
        if (i < at.want.size() && at.want[i]) return number(*at.want[i], digits);
        return i < only.size() ? number(only[i], digits) : std::string();
      };
      std::string note;
      if (at.registered) note = at.count == 0 ? "登録だけ（まだ使っていない）" : at.differs ? "登録済み・登録した値と違う物があります" : "登録済み";
      const std::string pitch = roof ? value(1, 1) : "";
      const std::string thickness = !at.want.empty() && at.want[0] ? thicknessText(*at.want[0])  // lane tablefix 5
                                    : only.empty()                 ? std::string()
                                                                   : thicknessText(only[0]);
      t.rows.push_back({key.second, roof ? "屋根" : "床", std::to_string(at.count), thickness,
                        pitch.empty() ? "" : pitch + " 寸", roof ? value(2, 0) : "", !roof ? std::string()
                        : only.size() > 3 && only[3] == kNoVerge ? std::string(kNone)
                                                                 : value(3, 0),
                        note});
    }
    t.notes = {"床（スラブ）・屋根に付けた種類名ごとです。寸法は mm。数は同じ種類名の物の数です。"};
    if (split) t.notes.push_back("同じ種類名でも、厚さ・勾配・軒の出・けらばの出・断熱が違う物は行を分けています（注に物の名前）。断熱の厚さは「厚さ」に入れていません（層に断熱がある物を除く）。");
    if (anyRegistered) t.notes.push_back("登録した種類は、その種類名を付けた床・屋根がその値になります。");
    if (fittings > 0) t.notes.push_back("建具の種類（登録 " + std::to_string(fittings) + "）はこの表に入れていません。使っている建具は建具表にあります。");
    // The build-ups of floor types with layers (docs/151), top to bottom.
    if (reg.is_object())
      for (const auto& [name, entry] : reg.items()) {
        if (!entry.is_object() || !entry.contains("layers") || !entry.at("layers").is_array() || entry.at("layers").empty()) continue;
        if (entry.value("part", std::string()) == "fitting") continue;
        std::string text = name + " の構成（上から）：";
        double sum = 0.0;
        bool first = true;
        for (const auto& l : entry.at("layers")) {
          text += (first ? "" : "・") + l.value("name", std::string()) + " " + thicknessText(l.value("thickness", 0.0));
          sum += l.value("thickness", 0.0);
          first = false;
        }
        text += "（計 " + thicknessText(sum) + "）";
        if (entry.contains("thickness") && std::abs(entry.at("thickness").get<double>() - sum) > 0.5)
          text += "。厚さと合いません（図面に層の線は出ません）";
        t.notes.push_back(text + "。");
      }
    if (unnamed > 0) t.notes.push_back("種類名の無い床・屋根が " + std::to_string(unnamed) + " 個あります（この表には入っていません）。");
  } else if (which == 3) {
    const RoomSchedule s = roomSchedule(document);
    t.title = "仕上げ表";
    t.headers = {"室名", "階", "用途", "床", "壁", "天井", "天井高", "床高"};
    // docs/322: the room's floor from its storey's FL (docs/321), when given.
    const auto floorText = [](const std::optional<double>& offset) {
      if (!offset) return std::string();
      const long long f = std::llround(*offset);
      return f == 0 ? std::string("±0") : std::string(f > 0 ? "+" : "-") + std::to_string(std::llabs(f));
    };
    for (const RoomRow& r : s.rows)
      t.rows.push_back({r.name, r.level, r.use, isVoidRoom(r.name, r.use) ? std::string("―（床なし）") : r.floor, r.wall, r.ceiling, r.ceilingHeight > 0 ? number(r.ceilingHeight, 0) : r.noCeiling ? "天井なし" : "",
                        floorText(r.floorOffset)});
    t.notes = {"室ごとに入れた用途・仕上げ・天井高・床高です。天井高は床から mm、床高は階の FL から mm。"};  // lane draftfix2: no blank cell now
    for (const RoomRow& r : s.rows)  // lane workset2: the one number read as the height everywhere
      if (r.ceilingSloped) t.notes.push_back("「" + r.name + "」は勾配天井で、天井高は平均です（低い所 " + number(r.ceilingLowest, 0) + "〜高い所 " + number(r.ceilingHighest, 0) + "）。");
    finishScheduleColumns(document, s, t);  // lane sheetnotes: 下地・巾木・廻り縁・内装制限 (SheetNotes.cpp)
    // Lane houses2: a void has no floor: nothing to give for its 下地 and 巾木 (they read 「未入力」).
    for (std::size_t c = 0; c < t.headers.size(); ++c)
      if (t.headers[c] == "床の下地" || t.headers[c] == "巾木")
        for (auto& r : t.rows)
          if (r.size() > 2 && isVoidRoom(r[0], r[2]) && c < r.size() && r[c].empty()) r[c] = "―";
    earthFloorFinishRows(document, s, t);  // lane housefix2
    // Lane draftfix2 (製図レビュー A-10): the 下地・巾木・廻り縁 always (a 仕上げ表 shows the finish with what it is on), no
    // blank cell, the 床高 only when some room has one.
    // The finishes' own columns (床・壁・天井 with their 下地, 巾木・廻り縁, 天井高) always, 「未入力」 where not given.
    tidyTableCells(t, {"用途", "床", "床の下地", "巾木", "壁", "壁の下地", "天井", "天井の下地", "廻り縁", "天井高"}, {"*"}, "室のプロパティ");
  } else {
    const AreaTable a = areaTable(document);
    t.title = "面積の表";
    t.headers = {"階", "壁で囲まれた面積・壁芯 (m2)", "室の数", "室のない閉じた所", "室の合計・壁芯 (m2)", "室の合計・内法 (m2)",
                 "床スラブ (m2)", "法の床面積"};
    // Lane hlast (例題H の 3 回目の比べ 見12): every area column by the permit's rule (69.15 beside 69.14 read as two
    // areas), the totals the sums of what is written.
    const auto cut = [&](double mm2) { return permitArea(document, mm2, false); };
    double enclosedWritten = 0, centreWritten = 0, slabWritten = 0;
    for (const AreaRow& r : a.rows) {
      t.rows.push_back({r.level.empty() ? "（レベルなし）" : r.level, r.enclosedKnown ? cut(r.enclosedArea) : "",
                        std::to_string(r.rooms), r.enclosedKnown ? std::to_string(r.regionsWithoutRoom) : "",
                        cut(r.roomCentre), r.innerMissing == 0 ? cut(r.roomInner) : "未評価",
                        r.slabArea > 0 ? cut(r.slabArea) : std::string("―"),  // lane draftfix2: no slab, not 「0.00」
                        !r.enclosedKnown ? "" : r.legalKnown ? permitArea(document, r.legalFloor, false) : "未評価"});
      if (r.enclosedKnown) enclosedWritten += permitAreaValue(document, r.enclosedArea);
      centreWritten += permitAreaValue(document, r.roomCentre);
      slabWritten += permitAreaValue(document, r.slabArea);
    }
    // Lane sectab (例題H の 2 回目の比べ 見12): the legal areas as every permit paper writes them (permitArea), the total the
    // sum of the storeys written (so it reads as the outline's and the 求積図's).
    double written = 0;
    for (const AreaRow& r : a.rows)
      if (r.enclosedKnown && r.legalKnown) written += permitAreaValue(document, r.legalFloor);
    const bool allKnown = legalFloorKnown(a);
    t.rows.push_back({"合計（延べ面積）", number(enclosedWritten, 2), "", "", number(centreWritten, 2), "", number(slabWritten, 2),
                      allKnown ? number(written, 2) : "未評価"});
    t.rows.push_back({"容積率の算定の延べ面積", "", "", "", "", "", "",
                      !a.ratioKnown ? "未評価" : allKnown && std::abs(a.ratioTotal - a.legalTotal) < 1.0 ? number(written, 2) : permitArea(document, a.ratioTotal, false)});
    t.rows.push_back({"建築面積", "", "", "", "", "", "", a.buildingKnown ? permitArea(document, a.buildingArea, false) : "未評価"});
    // Lane draftfix2 (製図レビュー A-6・A-10): the site's area and the plan's ratios against the designated ones, as the 計画概要.
    const OtherSiteBuildings others = otherSiteBuildings(document);  // lane formcheck1
    addSiteRatioRows(document, a.buildingKnown && others.known, a.buildingArea + others.buildingMm2, a.ratioKnown && others.known,
                     permitRatioFloorArea(document, a) * 1e6 + others.floorMm2, t);  // lane persona5
    t.notes = {"モデルから測った面積です。法の床面積・延べ面積・建築面積は、下の決まりで出しました（確認申請に使う時は、特定行政庁・確認検査機関の取扱いを確かめます）。法の床面積の列は申請の紙の値（" + permitAreaRule(document) + "、延べ面積は各階の和）。"};
    // On a sheet a note is one line: long ones are broken after a 。 or a 、 (about 100 characters a line).
    for (const std::string& n : a.legalNotes) {
      std::string line;
      std::size_t count = 0, breakAt = 0;  // characters in `line`; bytes of `line` up to the last 。/、
      for (std::size_t i = 0; i < n.size();) {
        const unsigned char c = static_cast<unsigned char>(n[i]);
        const std::size_t bytes = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        const std::string ch = n.substr(i, bytes);
        i += bytes;
        line += ch;
        ++count;
        if (ch == "。" || ch == "、") breakAt = line.size();
        if (count >= 100 && breakAt > 0 && i < n.size()) {
          t.notes.push_back(line.substr(0, breakAt));
          line = "　" + line.substr(breakAt);
          count = 0;
          for (std::size_t k = 0; k < line.size(); ++k) count += (static_cast<unsigned char>(line[k]) & 0xC0) != 0x80;
          breakAt = 0;
        }
      }
      if (!line.empty()) t.notes.push_back(line);
    }
    tidyTableCells(t, {}, {}, {}, false);  // lane draftfix2 (A-10): the totals' rows' other cells (「―」 says itself: no note)
  }
  // Lane draftfix2 (製図レビュー C): one unit, m², on the 建具表・室の表・面積の表・仕上げ表 (the structural tables are another lane's).
  if (which >= 0 && which <= 3) squareMetres(t);
  return t;
}
}  // namespace

// docs/233: the vicinity map as a drawing: the picture of the tiles with the site in the middle
// (view mm = ground mm, north up), the site marked, at the smallest usual scale at which the picture
// is at most 200 x 140 mm on paper; the 出典 lines as its notes. Without a picture: an empty frame of
// that size saying where the map goes.
draw::View vicinityView(const Document& document, const VicinityMap& map, const std::optional<VicinityPicture>& picture,
                                double& scale) {
  draw::View view;
  view.spec.kind = draw::ViewKind::Plan;  // north mark up (the map's north is true north)
  view.spec.title = "付近見取図";
  view.spec.grid = false;
  double mpp = 0.0, width = 0.0, height = 0.0, siteX = 0.0, siteY = 0.0;
  if (picture && picture->width > 0 && picture->height > 0 && picture->rgba) {
    mpp = picture->metresPerPixel;
    width = picture->width;
    height = picture->height;
    siteX = picture->siteX;
    siteY = picture->siteY;
  } else {
    const VicinityTiles tiles = vicinityTiles(map);
    mpp = tiles.metresPerPixel;
    width = tiles.cols * 256.0;
    height = tiles.rows * 256.0;
    siteX = tiles.siteX;
    siteY = tiles.siteY;
  }
  const double unit = mpp * 1000.0;  // view mm per pixel
  const double x0 = -siteX * unit, x1 = (width - siteX) * unit, y1 = siteY * unit, y0 = -(height - siteY) * unit;
  scale = 25000.0;
  for (const double s : {1000.0, 1500.0, 2000.0, 2500.0, 3000.0, 5000.0, 7500.0, 10000.0, 15000.0, 20000.0, 25000.0})
    if ((x1 - x0) / s <= 200.0 && (y1 - y0) / s <= 140.0) {
      scale = s;
      break;
    }
  draw::Item frame;
  frame.kind = draw::Item::Kind::Polyline;
  frame.pen = draw::Pen::Visible;
  frame.closed = true;
  frame.points = {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y0), gp_Pnt2d(x1, y1), gp_Pnt2d(x0, y1)};
  if (picture && picture->rgba) {
    draw::Item image;
    image.kind = draw::Item::Kind::Image;
    image.points = {gp_Pnt2d(x0, y0), gp_Pnt2d(x1, y1)};
    image.imageWidth = picture->width;
    image.imageHeight = picture->height;
    image.rgba = picture->rgba;
    view.items.push_back(std::move(image));
  } else {
    draw::Item note;
    note.kind = draw::Item::Kind::Text;
    note.pen = draw::Pen::Text;
    // docs/356: near the frame's foot, away from the site's mark and name at the middle (it sat on "敷地"), in two
    // lines of 2.5 mm: in one line of 3 mm it was wider than the frame of a small map.
    note.height = 2.5;
    note.hAlign = 1;
    note.vAlign = 1;
    note.points = {gp_Pnt2d((x0 + x1) / 2, y0 + 13 * scale)};
    note.text = "地図は、図面一式を書き出す時に";
    view.items.push_back(note);
    note.points = {gp_Pnt2d((x0 + x1) / 2, y0 + 9 * scale)};
    note.text = "国土地理院の地図タイルから入ります";
    // docs/406 その 46, J: a sheet without its map is not finished: counted with the 未完.
    view.calculationNotes.push_back("未入力：地図（国土地理院の地図を取れる時に、もう一度書き出す）");
    view.items.push_back(std::move(note));
  }
  view.items.push_back(frame);
  // docs/234: the site's boundary turned to true north, its centre on the map's (the position given),
  // when there are a boundary and a true north and it is 5 mm or more across on paper.
  std::string siteNote;
  bool outlined = false;
  const auto& settings = document.settings();
  if (settings.siteBoundary && settings.siteNorth) {
    if (const auto g = document.siteBoundaryGeometry(settings.siteBoundary->outline); g && g->vertices.size() >= 3) {
      const double a = std::remainder(settings.siteNorth->angle, 360.0) * 3.14159265358979323846 / 180.0;
      const gp_Vec2d north(std::sin(a), std::cos(a)), east(std::cos(a), -std::sin(a));
      double cx = 0.0, cy = 0.0;
      for (const gp_Pnt& v : g->vertices) {
        cx += v.X();
        cy += v.Y();
      }
      cx /= g->vertices.size();
      cy /= g->vertices.size();
      draw::Item outline;
      outline.kind = draw::Item::Kind::Polyline;
      outline.pen = draw::Pen::Cut;
      outline.closed = true;
      double e0 = 1e300, e1 = -1e300, n0 = 1e300, n1 = -1e300;
      for (const gp_Pnt& v : g->vertices) {
        const gp_Vec2d d(v.X() - cx, v.Y() - cy);
        const double e = d.Dot(east), n = d.Dot(north);
        outline.points.push_back(gp_Pnt2d(e, n));
        e0 = std::min(e0, e);
        e1 = std::max(e1, e);
        n0 = std::min(n0, n);
        n1 = std::max(n1, n);
      }
      if (std::max(e1 - e0, n1 - n0) / scale >= 5.0) {
        view.items.push_back(std::move(outline));
        outlined = true;
        siteNote = "太線：敷地境界（真北に合わせて回し、重心を入れた緯度・経度に置いた。位置は入れた値のとおり。地図と合わない時は「付近見取図の位置」で地図の上の敷地を動かして直す）";
      } else {
        siteNote = "敷地は紙の上で 5 mm に満たないので、丸で示した（ズームを上げると敷地境界の形が出る）";
      }
    }
  } else if (settings.siteBoundary) {
    siteNote = "真北が入っていないので、敷地境界の形は描いていない（丸で示した）";
  }
  // The site: a ring 4 mm on paper and its name beside it (docs/234: or its outline, above).
  draw::Item ring;
  ring.kind = draw::Item::Kind::Arc;
  ring.pen = draw::Pen::Cut;
  ring.centre = gp_Pnt2d(0, 0);
  ring.radius = 4.0 * scale;
  ring.sweep = 2 * 3.14159265358979323846;
  if (!outlined) view.items.push_back(ring);
  // On a white ground, over the map's own words (例題H A-03: written over 「青葉区」).
  if (picture) {
    draw::Item ground;
    ground.kind = draw::Item::Kind::Image;
    ground.points = {gp_Pnt2d(5.0 * scale, -2.3 * scale), gp_Pnt2d(13.0 * scale, 2.3 * scale)};
    ground.imageWidth = ground.imageHeight = 1;
    ground.rgba = std::make_shared<const std::vector<unsigned char>>(4, static_cast<unsigned char>(255));
    view.items.push_back(std::move(ground));
  }
  draw::Item label;
  label.kind = draw::Item::Kind::Text;
  label.pen = draw::Pen::Text;
  label.points = {gp_Pnt2d(5.5 * scale, 0)};
  label.text = "敷地";
  label.height = 3.5;
  label.vAlign = 1;
  view.items.push_back(label);
  // docs/235: the landmarks given, on the map: a small ring and the name beside it; those off the map
  // are counted in the notes.
  // A6-4 (docs/lanes/intake.md): names put where they touch no other, roads' names along the road (VicinityMap.cpp).
  const VicinityMarksDrawn drawn = drawVicinityMarks(
      view.items, map, x0, x1, y0, y1, scale,
      {{-4.0 * scale, -4.0 * scale, 4.0 * scale, 4.0 * scale},
       {5.5 * scale, -1.75 * scale - 0.3 * scale, (5.5 + 7.0 + 0.3) * scale, 1.75 * scale + 0.3 * scale}});
  const int offMap = drawn.offMap;
  view.minU = x0;
  view.maxU = x1;
  view.minV = y0;
  view.maxV = y1;
  view.objects = 1;
  view.trueNorth = gp_Dir2d(0, 1);  // the map's up is true north (no 「仮」 on the north mark)
  {
    std::vector<std::string> source = vicinityAttribution(map.layer);
    view.calculationNotes.insert(view.calculationNotes.begin(), source.begin(), source.end());
  }
  char where[96];
  std::snprintf(where, sizeof where, "中心：北緯 %.6f 度・東経 %.6f 度（ズーム %d）", map.lat, map.lon, map.zoom);
  view.calculationNotes.push_back(where);
  if (picture && picture->missingTiles > 0)
    view.calculationNotes.push_back("要確認：取れなかった地図タイル " + std::to_string(picture->missingTiles) + " 枚は灰色です");
  if (!siteNote.empty()) view.calculationNotes.push_back(siteNote);
  if (!map.marks.empty())  // docs/235
    view.calculationNotes.push_back("○：目標物（入れた緯度・経度に描いた）" +
                                    (drawn.roads > 0 ? "。道路名は入れた 2 点を結ぶ向きに沿って書いた" : std::string()) +
                                    (drawn.crowded > 0 ? "。重なりを避けられなかった名前 " + std::to_string(drawn.crowded) + " 個"
                                                       : std::string()) +
                                    (offMap > 0 ? "。地図の外の " + std::to_string(offMap) + " 個は描いていない" : std::string()));
  return view;
}

const std::vector<std::string>& planExcludedTags() {
  // docs/353: the joints' and hardware's layers too: seen from above they put a dot on every grid crossing of a
  // plan, over the room names.
  static const std::vector<std::string> tags{"基礎・土台", "1階床組", "2階床組", "小屋組", "継手", "金物"};
  return tags;
}

std::string designerOnDrawings(const Document& document) {
  const auto outline = projectOutline(document);
  const auto value = [&](const char* key) {
    const auto it = outline.find(key);
    return it == outline.end() ? std::string() : it->second;
  };
  const std::string name = value("form_designer_name");
  if (name.empty()) return value("designer");  // lane uxwalk1: as the cover reads it (a title block left empty with 設計者 given)
  const std::string grade = value("form_designer_grade");
  std::string out = grade == "first" ? "一級建築士" : grade == "second" ? "二級建築士" : grade == "wood" ? "木造建築士" : "";
  if (!out.empty()) {
    if (const auto authority = value("form_designer_authority"); !authority.empty()) out += "（" + authority + "登録）";
    if (const auto number = value("form_designer_number"); !number.empty()) out += "第" + number + "号";
    out += "　";
  }
  return out + name;
}

std::map<std::string, gp_Vec2d> labelPlacementsOf(const Document& document) {
  std::map<std::string, gp_Vec2d> out;
  const auto j = nlohmann::json::parse(document.settings().labelPlacements, nullptr, false);
  if (!j.is_object()) return out;
  for (const auto& [key, given] : j.items()) {
    // Lane f6: an object keeps the place under "o" (with the line breaks, the leader: LabelEdits.h).
    const auto& at = given.is_object() && given.contains("o") ? given.at("o") : given;
    if (at.is_array() && at.size() == 2 && at[0].is_number() && at[1].is_number())
      out[key] = gp_Vec2d(at[0].get<double>(), at[1].get<double>());
  }
  return out;
}

// Lane f6: the model a drawing set was made of, to know it again (the same objects, shapes and settings but for the
// hand work on the papers), and its views. Lane perfdrawings: one place per spec (the AI's set and the window's are
// made with different specs: neither throws the other's views away), the app's one cache shared by all who make the set.
struct DrawingSetCache {
  struct Entry {
    std::mutex busy;
    std::shared_ptr<draw::ViewCache> views = draw::newViewCache();
    std::shared_ptr<const Document> model;
    std::optional<PersistentSettings> settings;
    std::uint64_t generation = 0;
    // Lane perfdrawings2: the model and the settings the views read (not the sheets' scales: a view is asked for at its
    // scale, so the views of the sheets whose scale did not change are the ones kept).
    std::uint64_t viewsGeneration = 0;
    // The set as it was last made, given again when nothing at all changed since (the same model, hand work and title
    // block): the AI lists a sheet's words and checks it one call after the other.
    std::shared_ptr<const DrawingSet> last;
    std::string lastKey;
    // Lane perf7: the sets made before it of the same model (the AI looks at submit, then construction, then submit again),
    // the last used at the end; dropped with `last` when the model or a setting changes.
    std::vector<std::pair<std::string, std::shared_ptr<const DrawingSet>>> earlier;
    // The set of that key when it is kept: made the last one again.
    std::shared_ptr<const DrawingSet> take(const std::string& key) {
      if (last && lastKey == key) return last;
      for (auto it = earlier.begin(); it != earlier.end(); ++it) {
        if (it->first != key) continue;
        const auto found = std::move(*it);
        earlier.erase(it);
        keep(found.first, found.second);
        return last;
      }
      return nullptr;
    }
    void keep(const std::string& key, std::shared_ptr<const DrawingSet> set) {
      if (last && lastKey != key) earlier.emplace_back(lastKey, std::move(last));
      if (earlier.size() > 2) earlier.erase(earlier.begin());  // three in all: a set of a house is tens of MB
      last = std::move(set);
      lastKey = key;
    }
    std::uint64_t used = 0;
  };
  std::mutex entries;
  std::map<std::string, std::shared_ptr<Entry>> bySpec;
  std::uint64_t uses = 0;
};
std::shared_ptr<DrawingSetCache> newDrawingSetCache() { return std::make_shared<DrawingSetCache>(); }
std::shared_ptr<DrawingSetCache> sharedDrawingSetCache() {
  static const std::shared_ptr<DrawingSetCache> cache = newDrawingSetCache();
  return cache;
}
namespace {
bool sameModelForDrawings(const Document& a, const Document& b) {
  if (a.modelStamp() != b.modelStamp()) return false;
  const auto& as = a.objects();
  const auto& bs = b.objects();
  if (as.size() != bs.size() || a.definitions().size() != b.definitions().size() || a.materials().size() != b.materials().size())
    return false;
  for (std::size_t i = 0; i < as.size(); ++i) {
    const Object& x = as[i];
    const Object& y = bs[i];
    if (x.id != y.id || x.parent != y.parent || x.name != y.name || x.layer != y.layer || x.visible != y.visible ||
        x.material != y.material || x.attributes != y.attributes || !x.shape.IsEqual(y.shape))
      return false;
    for (int r = 1; r <= 3; ++r)
      for (int c = 1; c <= 4; ++c)
        if (x.transform.Value(r, c) != y.transform.Value(r, c)) return false;
  }
  return true;
}

// Lane perfdrawings: what is given beside the model, by its figures, so a set made with them is kept too (the app's
// height study: its evidence section and tables, road slant and study; the vicinity map's picture).
struct KeyHash {
  std::uint64_t h = 1469598103934665603ULL;
  void bytes(const void* p, std::size_t n) {
    const auto* c = static_cast<const unsigned char*>(p);
    for (std::size_t i = 0; i < n; ++i) h = (h ^ c[i]) * 1099511628211ULL;
  }
  void add(double v) { bytes(&v, sizeof v); }
  void add(std::int64_t v) { bytes(&v, sizeof v); }
  void add(const std::string& s) {
    add(static_cast<std::int64_t>(s.size()));
    bytes(s.data(), s.size());
  }
  void add(const gp_Pnt2d& p) { add(p.X()), add(p.Y()); }
};
void hashItems(KeyHash& k, const std::vector<draw::Item>& items) {
  k.add(static_cast<std::int64_t>(items.size()));
  for (const draw::Item& i : items) {
    k.add(static_cast<std::int64_t>(i.kind));
    k.add(static_cast<std::int64_t>(i.pen));
    k.add(static_cast<std::int64_t>(i.closed));
    k.add(static_cast<std::int64_t>(i.points.size()));
    for (const auto& p : i.points) k.add(p);
    for (const auto& hole : i.holes)
      for (const auto& p : hole) k.add(p);
    k.add(i.centre), k.add(i.radius), k.add(i.start), k.add(i.sweep);
    k.add(i.text), k.add(i.height), k.add(i.angle);
    k.add(static_cast<std::int64_t>(i.hAlign * 4 + i.vAlign));
    k.add(i.labelKey), k.add(static_cast<std::int64_t>(i.rgb)), k.add(i.width), k.add(static_cast<std::int64_t>(i.dash)), k.add(i.legend);
  }
}
void hashTable(KeyHash& k, const draw::Table& t) {
  k.add(t.title);
  for (const auto& s : t.headers) k.add(s);
  for (const auto& row : t.rows) {
    k.add(static_cast<std::int64_t>(row.size()));
    for (const auto& s : row) k.add(s);
  }
  for (const auto& s : t.notes) k.add(s);
}
std::string givenKey(const Document& document, const DrawingSetSpec& given) {
  KeyHash k;
  if (given.heightEvidence) {
    const auto& e = *given.heightEvidence;
    k.add(std::string("evidence"));
    k.add(e.scale);
    k.add(e.section.spec.title);
    hashItems(k, e.section.items);
    for (const auto& l : e.section.levels) k.add(l.name), k.add(l.v), k.add(l.elevation);
    for (const auto& n : e.section.notes) k.add(n);
    k.add(e.section.minU), k.add(e.section.minV), k.add(e.section.maxU), k.add(e.section.maxV);
    k.add(static_cast<std::int64_t>(e.tables.size()));
    for (const auto& t : e.tables) hashTable(k, t);
  }
  if (given.roadSlant) {
    const auto& r = *given.roadSlant;
    k.add(std::string("slant"));
    k.add(r.datumZ), k.add(r.slope), k.add(r.roadWidthMm), k.add(r.setbackMm), k.add(r.applicationMm);
  }
  if (given.heightStudy) k.add(std::string("study")), k.add(heightStudyText(document, *given.heightStudy));
  char out[17];
  std::snprintf(out, sizeof out, "%016llx", static_cast<unsigned long long>(k.h));
  return out;
}
// The vicinity map's picture: drawn on its own sheet (not one of the views kept), so it is part of the set's key only.
std::string vicinityKey(const DrawingSetSpec& given) {
  if (!given.vicinity) return "-";
  KeyHash k;
  {
    const auto& v = *given.vicinity;
    k.add(std::string("map"));
    k.add(static_cast<std::int64_t>(v.width)), k.add(static_cast<std::int64_t>(v.height));
    k.add(v.siteX), k.add(v.siteY), k.add(v.metresPerPixel), k.add(static_cast<std::int64_t>(v.missingTiles));
    if (v.rgba) k.bytes(v.rgba->data(), v.rgba->size());
  }
  char out[17];
  std::snprintf(out, sizeof out, "%016llx", static_cast<unsigned long long>(k.h));
  return out;
}
std::string specKeyOf(const Document& document, const DrawingSetSpec& given) {
  return std::to_string(given.scale) + "|" + given.paper + "|" + given.prefix + "|" + (given.tablesWithPlan ? "t" : "-") +
         (given.sections ? "s" : "-") + (given.combineViews ? "c" : "-") + "|" +
         // Lane report1: the 構造計算書 is a set of its own, kept apart: it asks for the application set while it is made.
         (structureBookPurpose(given.purpose) ? given.purpose + "|" : std::string()) +
         givenKey(document, given);
}
PersistentSettings settingsForDrawings(const Document& document) {
  PersistentSettings now = PersistentSettings::of(document.settings());
  now.labelPlacements = "{}";
  // Lane submitset (F-20): the set's purpose kept with the drawing choices is the spec's (DrawingSetSpec::purpose), not
  // what the views are made of: choosing another set does not make them again.
  if (auto style = nlohmann::json::parse(now.drawingStyle, nullptr, false); style.is_object() && style.contains("drawing_set_purpose")) {
    style.erase("drawing_set_purpose");
    now.drawingStyle = style.dump();
  }
  return now;
}
std::string wholeKeyOf(const DrawingSetCache::Entry& c, const Document& document, const DrawingSetSpec& given) {
  return std::to_string(c.generation) + "|" + document.settings().labelPlacements + "|" + given.title.project + "|" +
         given.title.author + "|" + given.title.date + "|" + given.title.drawing + "|" + given.title.number + "|" +
         vicinityKey(given) + "|" + given.purpose;  // lane submitset
}
std::shared_ptr<DrawingSetCache::Entry> entryOf(DrawingSetCache& cache, const std::string& specKey, bool make) {
  std::lock_guard<std::mutex> lock(cache.entries);
  auto it = cache.bySpec.find(specKey);
  if (it == cache.bySpec.end()) {
    if (!make) return nullptr;
    // A few specs at a time (the window's, the AI's, a scale looked at): the one used longest ago goes.
    constexpr std::size_t kept = 4;
    while (cache.bySpec.size() >= kept) {
      auto oldest = cache.bySpec.begin();
      for (auto e = cache.bySpec.begin(); e != cache.bySpec.end(); ++e)
        if (e->second->used < oldest->second->used) oldest = e;
      cache.bySpec.erase(oldest);
    }
    it = cache.bySpec.emplace(specKey, std::make_shared<DrawingSetCache::Entry>()).first;
  }
  it->second->used = ++cache.uses;
  return it->second;
}
// The place brought up to the document (its model, settings and generations); the key of the whole set made of it.
std::string broughtUpTo(DrawingSetCache::Entry& c, const Document& document, const DrawingSetSpec& given) {
  const PersistentSettings now = settingsForDrawings(document);
  if (!c.model || !c.settings || !(*c.settings == now) || !sameModelForDrawings(*c.model, document)) {
    const auto forViews = [](PersistentSettings s) {
      s.sheetScales = "{}";  // read by the set alone (sheetScalesOf), which asks for each view at its scale
      return s;
    };
    if (!c.model || !c.settings || !(forViews(*c.settings) == forViews(now)) || !sameModelForDrawings(*c.model, document))
      ++c.viewsGeneration;
    ++c.generation;
    c.model = std::make_shared<const Document>(document);
    c.settings = now;
    c.last.reset();
    c.earlier.clear();
  }
  return wholeKeyOf(c, document, given);
}
// What the set's drawings are planned of (drawingSetMade): the model and the settings (with the sheets' scales), the
// spec, the title block, the vicinity map's picture, the day; not the words put by hand.
std::string planKeyOf(const DrawingSetCache::Entry& c, const Document& document, const DrawingSetSpec& given) {
  std::string planKey = specKeyOf(document, given) + "|" + std::to_string(c.viewsGeneration) + "|" + document.settings().sheetScales + "|" +
                        given.title.project + "|" + given.title.author + "|" + given.title.date + "|" + given.title.drawing + "|" +
                        given.title.number + "|" + vicinityKey(given);
  const std::time_t now = std::time(nullptr);
  char day[16] = "";
  std::tm utc{};
#ifdef _WIN32
  gmtime_s(&utc, &now);
#else
  gmtime_r(&now, &utc);
#endif
  std::strftime(day, sizeof day, "%Y-%m-%d", &utc);
  // Lane perf4: the 軽微な変更説明書 is planned for the sets of purpose all and keep only (drawingSetMade): with one to plan,
  // the application set's plan is another one; with none the purposes share the plan.
  if (given.purpose == kConstructionPurpose) planKey += "|construction";  // its 矩計図 and 部位の構成表 are its own
  if (given.purpose == "submit" && !permitChangeTable(document).rows.empty()) planKey += "|submit";
  return planKey + "|" + day;
}
// Lane perfdrawings2: one sheet asked for (drawingSetSheet): its name; `gaveUp`: it can be given only as part of the
// whole set (see drawingSetMade).
struct OnlySheet {
  std::string name;
  bool gaveUp = false;
};
}  // namespace

KeptDrawingSet keptDrawingSet(const std::shared_ptr<DrawingSetCache>& cache, const Document& document,
                              const DrawingSetSpec& given) {
  KeptDrawingSet out;
  if (!cache) return out;
  const auto entry = entryOf(*cache, specKeyOf(document, given), false);
  if (!entry) return out;
  std::unique_lock<std::mutex> lock(entry->busy, std::try_to_lock);
  if (!lock.owns_lock()) return out;  // being made: what it had is about to change
  // Lane trialwalk1: a set of another file (another house opened, or a new one begun) is not this model's 「古い図」.
  if (entry->model && !entry->model->objects().empty() &&
      std::none_of(entry->model->objects().begin(), entry->model->objects().end(),
                   [&](const Object& o) { return document.find(o.id) != nullptr; }))
    return out;
  out.set = entry->last;
  out.current = entry->last && entry->model && entry->settings && *entry->settings == settingsForDrawings(document) &&
                sameModelForDrawings(*entry->model, document) && entry->lastKey == wholeKeyOf(*entry, document, given);
  return out;
}

draw::DrawingsKept drawingSetKept(const std::shared_ptr<DrawingSetCache>& cache, const Document& document,
                                  const DrawingSetSpec& given) {
  if (!cache) return {};
  const auto entry = entryOf(*cache, specKeyOf(document, given), false);
  if (!entry) return {};
  std::lock_guard<std::mutex> lock(entry->busy);
  return draw::drawingsKept(*entry->views);
}

static Result<DrawingSet> drawingSetMade(const Document& document, const DrawingSetSpec& given, const std::string* planKey = nullptr,
                                         OnlySheet* only = nullptr);

Result<DrawingSet> drawingSet(const Document& document, const DrawingSetSpec& given) {
  // Lane f6: made again of the same model (only the papers' hand work changed): the views as they were made.
  if (given.nothingKept) return drawingSetMade(document, given);
  if (!given.cache) {  // lane perf4: a cache of this making alone: what one set needs twice is made once
    DrawingSetSpec once = given;
    once.cache = newDrawingSetCache();
    return drawingSet(document, once);
  }
  const auto entry = entryOf(*given.cache, specKeyOf(document, given), true);
  DrawingSetCache::Entry& c = *entry;
  std::lock_guard<std::mutex> cacheBusy(c.busy);
  const std::string wholeKey = broughtUpTo(c, document, given);
  if (const auto set = c.take(wholeKey)) return *set;
  // Lane perfdrawings2: the views of this model as made before, by their whole spec; of the views made again, the hidden
  // lines, cuts and papers that are made of the same things (draw::ViewReplay, DrawMemo.h).
  draw::ViewReplay replay(c.views, std::to_string(c.viewsGeneration), &document);
  const std::string planKey = planKeyOf(c, document, given);
  Result<DrawingSet> made = drawingSetMade(document, given, &planKey);
  if (made) c.keep(wholeKey, std::make_shared<const DrawingSet>(*made));
  else c.last.reset();
  return made;
}

std::string sheetsThereAre(const DrawingSet& set) {
  if (set.sheets.empty()) return "。図面一式に図がまだありません（壁などのモデルを作ると出ます）";
  std::string said = "。図面一式にある図（番号か名前で選びます）：";
  for (std::size_t i = 0; i < set.names.size(); ++i) said += (i ? "・" : "") + set.numbers[i] + " " + set.names[i];
  return said;
}

// Lane perfdrawings2 (docs/lanes/perfdrawings2.md): one sheet of the set. A sheet's number is its place in the set, and
// its place is known only when every drawing before it has been made once (a drawing with nothing to draw drops out, a
// drawing whose tables do not fit its paper gives sheets more): so the drawings before it are made, the ones after it
// are not, and of the ones before it only the first layout (the one that chooses the paper) is done. Given from the
// whole set instead when the sheet's place cannot be known that way (see `whole`).
Result<DrawingSetSheet> drawingSetSheet(const Document& document, const DrawingSetSpec& given, const std::string& wanted) {
  using R = Result<DrawingSetSheet>;
  const auto fromSet = [&](const DrawingSet& set) -> R {
    for (std::size_t i = 0; i < set.sheets.size(); ++i)
      if (set.asked(i, wanted)) return DrawingSetSheet{set.numbers[i], set.names[i], set.sheets[i], true, set.title(i)};
    return R::failure("no sheet '" + wanted + "' in the set" + sheetsThereAre(set));
  };
  const auto whole = [&]() -> R {
    const auto set = drawingSet(document, given);
    if (!set) return R::failure(set.error());
    return fromSet(*set);
  };
  // By its place in the set (1, 2, ...): the list's pages before it are counted of all the sheets.
  if (wanted.empty() || std::all_of(wanted.begin(), wanted.end(), [](unsigned char ch) { return std::isdigit(ch) != 0; })) return whole();
  const auto alone = [&](const std::string& name, const std::string* planKey) -> std::optional<R> {
    OnlySheet only{name};
    const auto made = drawingSetMade(document, given, planKey, &only);
    if (only.gaveUp) return std::nullopt;
    if (!made) return R::failure(made.error());
    if (made->sheets.size() != 1) return std::nullopt;
    return R(DrawingSetSheet{made->numbers.front(), made->names.front(), made->sheets.front(), false, made->title(0)});
  };
  // By its number: the name the sheet of that number had in the set made last, checked against the number it gets.
  const auto checked = [&](std::optional<R> one, bool byNumber) -> std::optional<R> {
    if (one && *one && byNumber && (*one)->number != wanted) return std::nullopt;
    return one;
  };
  // A number (A-08) with no set made before to tell its name: the whole set.
  // (lane plainset1: of any discipline: S-03, M-01, 申-02)
  const std::size_t dash = wanted.rfind('-');
  const bool numberLike = dash != std::string::npos && dash > 0 && dash < 12 && dash + 1 < wanted.size() && wanted.find(' ') == std::string::npos &&
                          std::all_of(wanted.begin() + static_cast<std::ptrdiff_t>(dash) + 1, wanted.end(), [](unsigned char ch) { return std::isdigit(ch) != 0; });
  if (!given.cache) {
    if (numberLike) return whole();
    if (const auto one = alone(wanted, nullptr)) return *one;
    return whole();
  }
  {
    const auto entry = entryOf(*given.cache, specKeyOf(document, given), true);
    DrawingSetCache::Entry& c = *entry;
    std::lock_guard<std::mutex> cacheBusy(c.busy);
    const std::shared_ptr<const DrawingSet> before = c.last;  // of the model as it was, for the name of a number
    const std::string wholeKey = broughtUpTo(c, document, given);
    if (const auto set = c.take(wholeKey)) return fromSet(*set);
    std::string name = wanted;
    bool byNumber = false;
    if (before)
      for (std::size_t i = 0; i < before->sheets.size() && !byNumber; ++i)
        if (before->numbers[i] == wanted && before->names[i] != wanted) name = before->names[i], byNumber = true;
    if (byNumber || !numberLike) {
      draw::ViewReplay replay(c.views, std::to_string(c.viewsGeneration), &document);
      const std::string planKey = planKeyOf(c, document, given);
      if (const auto one = checked(alone(name, &planKey), byNumber)) return *one;
    }
  }
  return whole();
}

// The kind of sheet a planned drawing's scale is chosen by (SheetScales.h; lane hfinish), "" : none.
static std::string scaleKindOf(const draw::ViewSpec& v) {
  return v.kind == draw::ViewKind::SitePlan    ? "site"
         : v.kind == draw::ViewKind::Elevation ? "elevation"
         : v.kind == draw::ViewKind::Section   ? (v.insulation ? "insulation" : "section")
         : v.columnJoints                      ? "column_joints"  // lane structdraw: before 耐力壁配置図 (it has a floor too)
         : !v.bracingFloor.empty()             ? "bracing"
         : v.insulation                        ? "insulation"
         : v.framingPreset == kCeilingPlanPreset ? "ceiling"  // lane ceiling1
         : v.framingPreset == kRoofPlanPreset ? "plan"
         : v.kind == draw::ViewKind::Plan && v.framingPreset.empty() ? "plan"
                                                                     : "";
}

// A planned drawing as laid out at a paper scale: the words placed and the hatching drawn for that scale (docs/219).
static draw::ViewSpec viewAtScale(const draw::ViewSpec& view, double scale) {
  draw::ViewSpec hatched = view;
  hatched.hatchScale = hatched.insulation ? 0.0 : scale;  // docs/173 (docs/216: not under the insulation marks)
  hatched.paperScale = scale;  // docs/219
  return hatched;
}

// Lane symscale: a drawing made here before it is laid out (the 伏図, the 杭位置図, the 軸組図: made at once to cut them into
// parts and to take their member marks into a table) has its marks and words sized for the scale of the sheet it goes on,
// chosen or the kind's default alike (sheetScaleFor): before, only a chosen scale was given to it, and a 伏図 laid out at its
// default 1:50 had its marks (柱・通し柱・小屋束・床束・アンカーボルト...) and words drawn for 1:100, twice the legend's
// samples. Its hatching stays as the drawing has it (the framing plans none).
static draw::ViewSpec markedAtScale(const draw::ViewSpec& view, double scale) {
  draw::ViewSpec at = view;
  at.paperScale = scale;
  return at;
}

static Result<DrawingSet> drawingSetMade(const Document& document, const DrawingSetSpec& given, const std::string* planKey, OnlySheet* only) {
  if (structureBookPurpose(given.purpose)) {  // lane report1: not drawings; a page is given from the whole book
    if (only) {
      only->gaveUp = true;
      return Result<DrawingSet>::failure("the page is given from the whole book");
    }
    return structuralReportSet(document, given);
  }
  auto placements = labelPlacementsOf(document);  // docs/365
  auto labelEdits = labelEditsOf(document);  // lane f6
  // Lane basestd1: words moved or changed by hand on a sheet that was named with the frame's name before (「木造架構 1 1FL 展開図 1|...」).
  if (const FrameNameOff nameOff = frameNameOff(document); !nameOff.prefix.empty()) {
    const auto alsoNamed = [&](auto& kept) {
      const auto before = kept;
      for (const auto& [key, value] : before)
        if (const auto end = key.find('|'); end != std::string::npos && key.find(nameOff.prefix) < end) kept.emplace(nameOff(key.substr(0, end)) + key.substr(end), value);
    };
    alsoNamed(placements);
    alsoNamed(labelEdits);
  }
  // docs/214: the project's name from its outline when the title block has none.
  DrawingSetSpec spec = given;
  if (spec.title.project.empty()) {
    const auto outline = projectOutline(document);
    if (const auto it = outline.find("project_name"); it != outline.end()) spec.title.project = it->second;
  }
  // docs/363: the designer from the outline (the case's own, which the permit drawings must name) before the
  // one the title block was given (a setting of the computer).
  if (const auto designer = designerOnDrawings(document); !designer.empty()) spec.title.author = designer;
  using R = Result<DrawingSet>;
  probe::Laps laps("drawing set");  // lane perf5 (SBR_PROBE): where the set's time goes
  // Lane perfdrawings2 (one sheet asked for): given only as part of the whole set when sheets are put together (the
  // tables beside the plan, the shared sheets) or a sheet at the set's end is named on the plans (the height evidence).
  const auto giveUp = [&]() -> R {
    only->gaveUp = true;
    return R::failure("the sheet is given from the whole set");
  };
  if (only && (spec.tablesWithPlan || spec.combineViews || spec.heightEvidence)) return giveUp();
  // Lane sitefix3 (C-2): on a 伏図 or a 軸組図 of an L-shaped house, the grid lines past what the drawing frames were dimensioned
  // too (the sum read as the building's length): the drawing within its own members, when a grid line is past them.
  const auto ownGridWindow = [](const draw::View& v) -> std::optional<std::array<double, 4>> {
    constexpr double kPast = 300.0;
    double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300;
    const auto add = [&](const gp_Pnt2d& p) { u0 = std::min(u0, p.X()), v0 = std::min(v0, p.Y()), u1 = std::max(u1, p.X()), v1 = std::max(v1, p.Y()); };
    for (const auto& m : v.members)
      for (const gp_Pnt2d& p : m.body) add(p);
    const bool plan = v.spec.kind == draw::ViewKind::Plan;
    for (const draw::Item& i : v.items)
      if (i.kind != draw::Item::Kind::Text && (i.pen == draw::Pen::Cut || (plan && i.pen == draw::Pen::Visible)))
        for (const gp_Pnt2d& p : i.points) add(p);
    if (u0 > u1) return std::nullopt;
    std::array<double, 4> w{u0 - kPast, plan ? v0 - kPast : -1e7, u1 + kPast, plan ? v1 + kPast : 1e7};
    if (v.spec.window)
      w = {std::max(w[0], (*v.spec.window)[0]), std::max(w[1], (*v.spec.window)[1]), std::min(w[2], (*v.spec.window)[2]), std::min(w[3], (*v.spec.window)[3])};
    const bool past = std::any_of(v.grids.begin(), v.grids.end(), [&](const draw::GridMark& g) {
      const bool upright = std::abs(g.direction.Y()) > std::abs(g.direction.X());
      return upright ? g.point.X() < w[0] || g.point.X() > w[2] : g.point.Y() < w[1] || g.point.Y() > w[3];
    });
    if (!past) return std::nullopt;
    return w;
  };
  const bool construction = spec.purpose == kConstructionPurpose;  // lane ceiling1 (ConstructionSet.h): its order is its own
  if (only && construction) return giveUp();
  struct Planned {
    std::string name;
    std::optional<draw::ViewSpec> view;
    std::optional<draw::Table> table;
    std::vector<draw::Table> beside;  // tables on the same sheet (docs/131)
    std::optional<draw::View> made;   // docs/233: a drawing made here (the vicinity map), at its own scale
    double scale = 0.0;
    bool groundTableApart = false;    // docs/378: the site ground table (地盤面算出表) on a sheet of its own
    // Lane hfinish (docs/406 その 11 の 1): the kind of sheet its scale is chosen by (SheetScales.h), the scale chosen
    // (or the kind's default) and whether the person chose it.
    std::string scaleKind;
    double chosenScale = 0.0;
    bool scaleGiven = false;
    // Lane nobori6 (例題N C7): the sheets of one plan read over one another (the split 小屋伏図): laid out at one scale,
    // the smallest any of them needs.
    std::string scaleGroup;
    // Lane drawmarks (§11): the paper of this sheet when not the set's (a framing plan that does not fit at its scale).
    std::string paper;
    // Lane draftfix (製図レビュー A-1): an elevation whose road slant (道路斜線) is drawn on a sheet of its own, that sheet's
    // name (the elevation keeps its scale); empty: none.
    std::string slantSheet;
    // Lane submitset: a sheet that goes only into the kept set (not attached to the 確認申請), and why.
    bool keepOnly = false;
    std::string keepBasis;
    // Lane forms2: a drawing put on the same sheet before this one, at its own scale (the 概要書 第三面's 付近見取図 with
    // its 配置図).
    std::optional<draw::View> companion;
    double companionScale = 0.0;
  };
  // Lane forms2: the companion drawing and this sheet's drawing, each laid out as a picture (its north mark beside it), put
  // side by side (or one above the other) on the sheet; the companion's lines brought to this sheet's scale (its words keep
  // their size on paper, its caption its own scale). When the two do not fit the paper: this drawing alone (`fitted` false:
  // the set puts the companion on the next sheet).
  const auto withCompanion = [&](const draw::View& view, const std::vector<draw::Table>& beside, const std::optional<draw::View>& companion,
                                 double companionScale, const draw::SheetSpec& at, Result<draw::Sheet> alone,
                                 bool* fitted = nullptr) -> Result<draw::Sheet> {
    if (fitted) *fitted = true;
    if (!companion || !(companionScale > 0) || !alone) return alone;
    draw::SheetSpec bare = at;
    bare.frame = false;
    bare.paper = "auto";
    bare.north = true;
    bare.compactDiagram = true;
    // The drawing as the face asks (第三号様式 注意 2②: 縮尺・方位・敷地境界線・建築物の位置・道路の位置及び幅員): its notes and
    // tables are the full drawing's sheet (例題H: the 配置図's 30 lines of notes took the sheet's right side).
    draw::View plain = view;
    plain.calculationNotes = {"線の種類と注記は図面一式の配置図のとおり"};
    plain.siteGroundTable.reset();
    const auto drawing = draw::layoutSheetWithTables(plain, {}, bare);
    if (!drawing) return alone;
    draw::SheetSpec both = at;
    both.north = false;
    // The map at its own scale, else at the next usual ones (two steps at most: the 付近見取図's scale is written with it),
    // as long as the two do not fit the paper (例題H: 1:2500 and its 配置図 at 1:100 ran off the A3).
    std::vector<double> scales{companionScale};
    for (const double s : {1500.0, 2000.0, 2500.0, 3000.0, 5000.0, 7500.0, 10000.0, 15000.0, 20000.0, 25000.0})
      if (s > companionScale + 0.5 && scales.size() < 3) scales.push_back(s);
    // The map's own notes but the 出典 and the words that it was added to (地理院タイルの利用規約: the two kept on every map;
    // where to move it, its centre and the 測量成果 note are on the 付近見取図's sheet).
    draw::View mapView = *companion;
    if (mapView.calculationNotes.size() > 2) mapView.calculationNotes.resize(2);
    for (const double mapScale : scales) {
      draw::SheetSpec mapSpec = bare;
      mapSpec.scale = mapScale;
      const auto mapLaid = draw::layoutSheetWithTables(mapView, {}, mapSpec);
      if (!mapLaid) return alone;
      draw::Sheet map = *mapLaid;
      const double k = at.scale / mapScale;
      for (draw::Item& i : map.items) {
        for (gp_Pnt2d& q : i.points) q.SetCoord(q.X() * k, q.Y() * k);
        for (auto& hole : i.holes)
          for (gp_Pnt2d& q : hole) q.SetCoord(q.X() * k, q.Y() * k);
        i.centre.SetCoord(i.centre.X() * k, i.centre.Y() * k);
        i.radius *= k;
        i.labelAnchor.SetCoord(i.labelAnchor.X() * k, i.labelAnchor.Y() * k);
      }
      auto laid = draw::combineSheets({map, *drawing}, both, std::nullopt);
      if (laid && !laid->overflows) {
        char words[160];
        std::snprintf(words, sizeof words, "%s は 1:%.0f、配置図は 1:%.0f", companion->spec.title.c_str(), mapScale, at.scale);
        draw::Sheet sheet = *laid;
        sheet.notes.push_back(words);
        return sheet;
      }
    }
    if (fitted) *fitted = false;
    return alone;
  };
  // Lane draftfix (A-1): the sheets of the road slant put apart from their elevations start with this.
  static const std::string kSlantSheet = "道路斜線の検討図";
  const auto chosenScales = sheetScalesOf(document);  // lane hfinish
  std::vector<Planned> planned;  // lane draftfix: before finishView, which reads it
  // docs/lanes/sheetnotes.md: the stairs' figures and the rooms with fire under a storey's plan; the finishes under the
  // elevations. Lane hdraw: one place for both layouts (the first, and the second with the sheet numbers: the notes were
  // added to the first only, so the sheets of the set had none of them).
  const auto addSheetNotes = [&](const std::string& name, const draw::ViewSpec& view, draw::View& v) {
    if (view.kind == draw::ViewKind::Plan && view.bracingFloor.empty() && view.framingPreset.empty() && !view.insulation &&
        !view.columnJoints && name.find("平面図") != std::string::npos)
      for (std::string& note : planSheetNotes(document, view.frame.Location().Z() - 1100.0)) v.calculationNotes.push_back(std::move(note));
    if (view.kind == draw::ViewKind::Elevation && name.size() >= 9 && name.compare(name.size() - 9, 9, "立面図") == 0) {
      if (std::string note = elevationFinishNote(document); !note.empty()) v.calculationNotes.push_back(std::move(note));
      if (std::string note = elevationBearingNote(document, view.frame.Direction()); !note.empty())  // lane houses3
        v.calculationNotes.push_back(std::move(note));
    }
  };
  // Lane hdraw: what is put on a made view before it is laid out, in one place: the set lays each drawing out twice (to choose
  // its scale and paper, then again with the sheet numbers and the cut marks), and a step put in one of the two only (the
  // sheet notes, before) was not on the sheets of the set. Both layouts call this.
  // Lane submitset (模擬審査 S-4・S-6): the words of a sheet of the application set: no pointer to a framing plan left out (a
  // 特定木造建築物), the calculation notes as the designer's (SubmissionSet.h). Other sets: as they are.
  const SubmissionRules submission(document);
  const bool submitting = given.purpose == "submit";
  std::vector<std::string> sentencesOut;  // lane oneanswer1: what the last asSubmitted took out (kept with the view or the table)
  const auto submitted = [&](const std::string& t) {
    return withoutLeftOutDetails(asSubmittedCalculation(submission.timber().applies() ? withoutFramingSheets(t) : t, sentencesOut), submission);
  };
  // Lane drawreview5: the notes and the cells also say when a sheet they name is only in the kept set (not a drawing's own
  // words: a longer one would not keep its place).
  const auto submittedList = [&](std::vector<std::string>& list) {
    for (auto& n : list) n = submission.withKeptSheets(submitted(n));
    list.erase(std::remove_if(list.begin(), list.end(), [](const std::string& n) { return n.empty(); }), list.end());
  };
  const auto asSubmitted = [&](auto& thing) {
    if (!submitting) return;
    sentencesOut = thing.leftOutWords;
    if constexpr (std::is_same_v<std::decay_t<decltype(thing)>, draw::Table>) {
      // Lane sheets3 (製図レビュー3 N-13): the application set lists what is used: a type registered and not used yet (種類の
      // 表, count 0) is not a row of it (it stays on the kept set and the screen).
      thing.rows.erase(std::remove_if(thing.rows.begin(), thing.rows.end(),
                                      [](const std::vector<std::string>& row) {
                                        return std::find(row.begin(), row.end(), "登録だけ（まだ使っていない）") != row.end();
                                      }),
                       thing.rows.end());
      for (auto& row : thing.rows)
        for (std::size_t c = 0; c < row.size(); ++c) {
          row[c] = submitted(row[c]);
          // A source (出典・資料) names the papers it was read from, not this set's.
          const std::string head = c < thing.headers.size() ? thing.headers[c] : std::string();
          if (head.find("出典") == std::string::npos && head.find("資料") == std::string::npos && row.front() != "出典")
            row[c] = submission.withKeptSheets(row[c]);
        }
      submittedList(thing.notes);
      // Lane reviewfix1 (review10 §2 の 9・excheck1 §4 の 5): a table's 詳しくは names no sheet left out of this set.
      const auto where = static_cast<std::size_t>(std::find(thing.headers.begin(), thing.headers.end(), "詳しくは") - thing.headers.begin());
      if (where < thing.headers.size())
        for (auto& row : thing.rows)
          if (where < row.size()) row[where] = withoutLeftOutSheets(row[where], submission);
    } else {
      submittedList(thing.calculationNotes);
      submittedList(thing.notes);
      for (auto& i : thing.items)
        if (i.kind == draw::Item::Kind::Text) i.text = submitted(i.text);
      for (auto& m : thing.bracingMarks) m.text = submitted(m.text);
    }
    thing.leftOutWords = std::move(sentencesOut);
    sentencesOut.clear();
  };
  // Lane sheets3 (製図レビュー3 S-4): in the whole and the kept sets (purpose all・keep) of a 特定木造建築物, a sheet marked 提出
  // does not point at the framing plans marked 保存のみ either (it goes to the application without them): the same sentences
  // as the application set's (withoutFramingSheets). The 保存のみ sheets keep theirs. The asides (S-6) stay: not the
  // application set.
  const bool attachedPointOnly = given.purpose != "submit" && given.purpose != kConstructionPurpose && submission.timber().applies();
  const auto pointsOnlyAttached = [&](auto& thing) {
    const auto each = [](std::vector<std::string>& list) {
      for (auto& n : list) n = withoutFramingSheets(n);
    };
    if constexpr (std::is_same_v<std::decay_t<decltype(thing)>, draw::Table>) {
      for (auto& row : thing.rows)
        for (auto& cell : row) cell = withoutFramingSheets(cell);
      each(thing.notes);
    } else {
      each(thing.calculationNotes);
      each(thing.notes);
      for (auto& i : thing.items)
        if (i.kind == draw::Item::Kind::Text) i.text = withoutFramingSheets(i.text);
      for (auto& m : thing.bracingMarks) m.text = withoutFramingSheets(m.text);
    }
  };
  std::vector<std::string> workNames;  // lane sitefix3: the construction set's sheets and the tables on them
  const bool sheetsOfOneSize = spec.paper != "auto";  // (fixedPaper below)
  const auto finishView = [&](const std::string& name, const draw::ViewSpec& spec, bool groundTableApart, draw::View& v) {
    v.spec.title = spec.title;  // the drawing's own name in its caption; the sheet's (with its tables) in the title block
    markDetailDrawings(document, v);  // A6-6 (docs/lanes/kanabakari.md): the 展開記号 and 矩計図 cuts on the plans
    addSheetNotes(name, spec, v);
    if (groundTableApart) v.siteGroundTable.reset();  // docs/378
    // Lane draftfix (A-1): an elevation tells where its road slant is drawn, and that the four are at one scale.
    for (const Planned& q : planned) {
      if (q.name != name || spec.kind != draw::ViewKind::Elevation) continue;
      if (!q.slantSheet.empty())
        v.calculationNotes.push_back("道路斜線は、4 面の立面図の縮尺をそろえるため、この図には描かず「" + q.slantSheet + "」に描いています。");
      if (q.view && q.view->withoutSite && spec.withoutSite)  // lane refbuild1
        v.calculationNotes.push_back("敷地境界線・道路は配置図に描いています（この図は縮尺を保つため、建物のまわりだけ）。");
      const double chosen = q.chosenScale > 0 ? q.chosenScale : 0.0;
      if (q.scaleGroup == "立面図" && chosen > 0 && q.scale > chosen + 0.5) {
        char words[200];
        std::snprintf(words, sizeof words, "1:%.0f では紙に入らない面があるため、4 面の立面図をそろえて 1:%.0f で描いています。", chosen, q.scale);
        v.calculationNotes.push_back(words);
      }
    }
    asSubmitted(v);  // lane submitset
    if (!construction && sheetsOfOneSize && spec.insulation) plainNotes(v.calculationNotes, v.leftOutWords);  // lane plainset1
    if (construction) withinWorkSet(v, workNames);  // lane sitefix3 (B-1)
    if (construction && spec.kind == draw::ViewKind::SitePlan && name.find("（検討用）") != std::string::npos) {  // lane sitefix3 (B-2): why
      std::string left;
      for (std::string item : sitePlanTitle(document).blocking) {
        if (const std::size_t at = item.find(' ', item.find(' ') + 1); item.rfind("工程 ", 0) == 0 && at != std::string::npos) item.erase(0, at + 1);
        left += (left.empty() ? "" : "・") + item;
      }
      if (!left.empty()) v.calculationNotes.push_back("（検討用）の理由＝" + left + "。");
    }
    if (attachedPointOnly && !submission.use(name).keepOnly) pointsOnlyAttached(v);  // lane sheets3 (S-4)
    noteStandardValues(document, v);  // lane stdspec1
  };
  std::set<std::string> preparedEarly;  // lane perfdrawings3: the drawings whose hidden lines were worked out while planning
  // Sections (docs/132).
  struct Cut {
    std::string label, name;
    gp_Pnt point;
    gp_Dir toward;
  };
  std::vector<Cut> cuts;
  // Lane perfdrawings2 (docs/lanes/perfdrawings2.md): the drawings planned (all that follows down to the scales chosen:
  // every drawing and table of the set, before any paper is laid out) are the ones planned before when the model, its
  // settings and the spec are the same (planKey: only the words put by hand changed since): the tables are not worked
  // out again and the drawings made on the way are not asked for again.
  struct PlanKept {
    std::vector<Planned> planned;
    std::vector<Cut> cuts;
    std::vector<DrawingSet::WindArea> windAreas;  // lane draw6
  };
  std::vector<DrawingSet::WindArea> windAreas;  // lane draw6: the 見付面積算定図's storeys, for check_drawing_set
  draw::memo::Store* const memoStore = draw::memo::current();
  draw::memo::Store* const planStore = planKey && memoStore && memoStore->document == &document ? memoStore : nullptr;
  const draw::keys::Key planMemoKey = planStore ? draw::keys::keyOf("plan", *planKey) : draw::keys::Key();
  std::shared_ptr<const PlanKept> planKept;
  if (planStore)
    if (const std::any* before = planStore->others.find(planMemoKey, planStore->run))
      planKept = std::any_cast<std::shared_ptr<const PlanKept>>(*before);
  // Lane plainset1: the sheets are put in their order after the planning (PlainSet.h), so which of them come before the one
  // asked for is known only when all are planned: nothing is left out of the plan for one sheet (the papers after it are
  // still not laid out).
  const auto enough = [] { return false; };
  if (planKept) {
    planned = planKept->planned;
    cuts = planKept->cuts;
    windAreas = planKept->windAreas;  // lane draw6
  } else {
  // Plans: one per storey (levels at one height are one storey: the "...FL" one).
  std::vector<FloorLevel> levels = document.settings().levels;
  std::stable_sort(levels.begin(), levels.end(), [](const FloorLevel& a, const FloorLevel& b) { return a.elevation < b.elevation; });
  auto isFloor = [](const FloorLevel& l) { return isFloorLevelName(l.name); };  // lane bugfix5
  for (std::size_t i = 0; i < levels.size(); ++i) {
    bool shadowed = false;
    for (std::size_t j = 0; j < levels.size(); ++j)
      if (j != i && std::abs(levels[j].elevation - levels[i].elevation) < 1e-6 && (isFloor(levels[j]) && !isFloor(levels[i]) || (isFloor(levels[j]) == isFloor(levels[i]) && j < i)))
        shadowed = true;
    if (shadowed || !levelIsStorey(levels, levels[i])) continue;  // docs/295
    draw::ViewSpec view = draw::planView(levels[i].elevation + 1100.0);
    view.depth = 1100.0 + 400.0;  // down to 400 under its floor: the storeys below are left out
    // docs/295: the timber frame's floor and roof framing are the framing plans' (伏図); the columns stay.
    view.excludeTags = planExcludedTags();
    view.wallsBelow = levels[i].elevation;  // docs/298: the storey below's walls
    view.title = levelLabel(document, levels[i].name) + " 平面図";  // lane persona1a (U-16)
    planned.push_back({view.title, view, std::nullopt, {}});
  }
  if (levels.empty()) {
    draw::ViewSpec view = draw::planView(1100.0);
    view.title = "平面図";
    planned.push_back({view.title, view, std::nullopt, {}});
  }
  if (spec.sections) {
    // Lane hdraw: the planes marked for the drawing set when any is (as many as marked), else the active one.
    const auto vertical = [](const SectionPlane& sp) {
      const gp_Vec n(sp.normal[0], sp.normal[1], 0);
      return n.Magnitude() >= 0.5 * std::hypot(n.Magnitude(), sp.normal[2]);
    };
    const auto& planes = document.settings().sections;
    const bool marked = std::any_of(planes.begin(), planes.end(), [&](const SectionPlane& sp) { return sp.drawing && vertical(sp); });
    for (const SectionPlane& sp : planes) {
      const gp_Vec n(sp.normal[0], sp.normal[1], 0);
      if (!(marked ? sp.drawing : sp.active) || !vertical(sp)) continue;  // vertical planes only
      const std::string label(1, static_cast<char>('A' + std::min<std::size_t>(cuts.size(), 25)));
      cuts.push_back({label, label + "-" + label + " 断面図", gp_Pnt(sp.origin[0], sp.origin[1], sp.origin[2]), gp_Dir(n)});
    }
    if (cuts.empty()) {
      // docs/255: through the middle of the building (walls, floors, roofs), not of everything shown:
      // the site's outline and a grid moved the cuts onto the outer walls' lines. A cut that would run
      // along a wall's line (within 300) goes to 3/8, 5/8, 1/4 or 3/4 of the building instead.
      Bnd_Box building, all;
      struct Line { double at; bool alongX; };
      std::vector<Line> wallLines;
      for (const Object& o : document.objects()) {
        if (o.shape.IsNull() || !document.isVisible(o.id)) continue;
        const Bnd_Box b = document.worldBounds(o);
        all.Add(b);
        const auto kind = o.attributes.find("kind");
        if (kind == o.attributes.end()) continue;
        if (kind->second == "wall" || kind->second == "slab" || kind->second == "roof") building.Add(b);
        if (kind->second == "wall" && !b.IsVoid()) {
          double a0, b0, c0, a1, b1, c1;
          b.Get(a0, b0, c0, a1, b1, c1);
          if (b1 - b0 < 0.5 * (a1 - a0)) wallLines.push_back({(b0 + b1) / 2, true});   // runs east-west
          if (a1 - a0 < 0.5 * (b1 - b0)) wallLines.push_back({(a0 + a1) / 2, false});  // runs north-south
        }
      }
      const Bnd_Box& box = building.IsVoid() ? all : building;
      if (!box.IsVoid()) {
        double x0, y0, z0, x1, y1, z1;
        box.Get(x0, y0, z0, x1, y1, z1);
        const auto clearOfWalls = [&](double lo, double hi, bool alongX) {
          for (const double f : {0.5, 0.375, 0.625, 0.25, 0.75}) {
            const double at = lo + (hi - lo) * f;
            if (std::none_of(wallLines.begin(), wallLines.end(),
                             [&](const Line& l) { return l.alongX == alongX && std::abs(l.at - at) < 300.0; }))
              return at;
          }
          return (lo + hi) / 2;
        };
        double cy = clearOfWalls(y0, y1, true), cx = clearOfWalls(x0, x1, false);
        // Lane drawfix (handson-pre 10, 例題N の主寝室): a room with a sloped ceiling (勾配天井) is cut across its slope by
        // one of the two (the cut running down the slope, square to the ridge), so its shape is on the drawing: through
        // the middle both ran past it, or along the ridge, and showed only its average height. The room with the largest
        // sloped part; its cut moved to that part's middle (off the walls' lines as above, within the part).
        {
          double bestArea = 0.0;
          std::optional<std::pair<bool, double>> across;  // {cut runs along x, where across}
          for (const RoomInfo& r : Modeler::roomsIn(document)) {
            const Object* marker = document.find(r.id);
            if (!marker) continue;
            const RoomFinish finish = roomFinishOf(*marker);
            if (!finish.slopedCeiling) continue;
            const auto ceiling = slopedCeiling(document, r, finish);
            if (!ceiling) continue;
            for (const SlopedCeilingPiece& piece : ceiling->pieces) {
              if (piece.flat || piece.area <= bestArea || piece.outline.size() < 3) continue;
              if (std::hypot(piece.a, piece.b) < 1e-3) continue;  // level
              double px0 = 1e300, py0 = 1e300, px1 = -1e300, py1 = -1e300;
              for (const gp_Pnt& p : piece.outline)
                px0 = std::min(px0, p.X()), py0 = std::min(py0, p.Y()), px1 = std::max(px1, p.X()), py1 = std::max(py1, p.Y());
              const bool alongX = std::abs(piece.a) >= std::abs(piece.b);  // the slope runs along x: the cut along x (A-A)
              bestArea = piece.area;
              across = std::make_pair(alongX, alongX ? clearOfWalls(py0, py1, true) : clearOfWalls(px0, px1, false));
            }
          }
          if (across) (across->first ? cy : cx) = across->second;
        }
        cuts.push_back({"A", "A-A 断面図", gp_Pnt(cx, cy, 0), gp_Dir(0, -1, 0)});
        cuts.push_back({"B", "B-B 断面図", gp_Pnt(cx, cy, 0), gp_Dir(1, 0, 0)});
      }
    }
  }
  // docs/317/318: the road slant of the app's live study, else of the one stored with the model for this site.
  std::optional<draw::ViewSpec::RoadSlant> roadSlant = spec.roadSlant;
  const auto study = spec.heightStudy ? spec.heightStudy : savedHeightStudy(document);
  if (!roadSlant && study) roadSlant = roadSlantOf(*study);
  // docs/319: the study's combined limits, cut by each section.
  std::optional<HeightLimitPreview> limits;
  if (study)
    if (auto made = heightLimitPreview(document, *study)) limits = std::move(made.value());
  for (const Cut& c : cuts) {
    draw::ViewSpec view = draw::sectionView(c.point, c.toward);
    view.title = c.name;
    view.heightDims = true;  // docs/296
    view.roadSlant = roadSlant;  // docs/317
    if (limits) {
      gp_Trsf toSection;
      toSection.SetTransformation(view.frame);
      static const char* const names[] = {"道路斜線", "隣地斜線", "北側斜線", "高度地区"};
      for (const auto& span : heightEnvelope(*limits, toSection, study->groundZMm))
        if (span.source) view.heightEnvelope.push_back({span.a, span.b, names[static_cast<int>(*span.source)]});
      if (!view.heightEnvelope.empty()) {
        // Lane sheeteyes2 (例題F・N の B-B 断面図: the road drawn, its slant neither drawn nor spoken of)
        if (view.roadSlant && std::none_of(view.heightEnvelope.begin(), view.heightEnvelope.end(), [](const auto& s) { return s.source == "道路斜線"; }))
          view.heightEnvelopeAbove = "道路斜線";
        view.roadSlant.reset();  // the envelope has the road slant in it
      }
    }
    appendDistrictHeightEnvelope(document, view);  // lane district2: 地区計画の高さの最高限度 (DistrictPlanSheets.cpp)
    appendLowRiseHeightEnvelope(document, view);   // lane review10: 法第55条 (the same file)
    planned.push_back({view.title, view, std::nullopt, {}});
  }
  const char* sides[4] = {"南立面図", "東立面図", "北立面図", "西立面図"};
  for (int side = 0; side < 4 && !enough(); ++side) {
    draw::ViewSpec view = draw::elevationView(document, side);
    view.title = sides[side];
    view.heightDims = true;  // docs/296
    view.roadSlant = roadSlant;  // docs/317
    planned.push_back({view.title, view, std::nullopt, {}});
    planned.back().scaleGroup = "立面図";  // lane draftfix (A-1): the four at one scale (製図の慣行)
  }
  // Lane perfdrawings3: the hidden lines of the plans, sections and elevations (and of the site plan), the heaviest of the
  // set, worked out at once now: the drawings made on the way below look the same way at the same bodies (the 見付面積算定図
  // as the elevations, the 地盤面算出表 as the site plan) and are given them.
  std::optional<decltype(kanabakariDrawings(document, spec.paper, construction))> kanabakariAhead;  // lane drawspeed1
  std::optional<decltype(eaveDetail(document))> eaveAhead;
  if (!only) {
    // Each at the scale it will be laid out at (chosen below the same way), so the views made now are the ones given.
    const auto atItsScale = [&](const draw::ViewSpec& v, const std::string& name) {
      const std::string kind = scaleKindOf(v);
      return viewAtScale(v, kind.empty() ? spec.scale : sheetScaleFor(chosenScales, kind, name, spec.scale, nullptr));
    };
    laps("planned as far as the elevations");
    std::vector<draw::ViewSpec> early;
    for (const Planned& p : planned)
      if (p.view) early.push_back(atItsScale(*p.view, p.name)), preparedEarly.insert(p.view->title);
    if (document.settings().siteBoundary) {
      auto site = draw::sitePlanView();
      site.title = sitePlanTitle(document).title;
      early.push_back(atItsScale(site, site.title));
    }
    // Lane perf5: and of the 見付面積算定図's two elevations (windAreaDrawings, made with the 壁量計算表 below): their own,
    // not the elevation sheets' (those have height dimensions, and with them the flat ground's bodies left out).
    for (draw::ViewSpec& view : windAreaViews(document)) early.push_back(std::move(view));
    // Lane drawspeed1: with them, in turns, the 矩計図 and the 外壁・軒先の断面 asked for below (of the model alone).
    if (!only)
      (void)draw::detail::together({[&] { draw::prepareHiddenLines(document, early); },
                                    [&] { kanabakariAhead = kanabakariDrawings(document, spec.paper, construction); },
                                    [&] { eaveAhead = eaveDetail(document); }});
    draw::prepareHiddenLines(document, early);  // (none left when made above)
    laps("the plans, sections and elevations");
  }
  if (spec.purpose == kConstructionPurpose && !enough())
    if (draw::Table parts = buildUpTable(document); !parts.rows.empty()) planned.push_back({parts.title, std::nullopt, std::move(parts), {}});
  if (spec.purpose == kConstructionPurpose && !enough()) {  // lane finishspec1
    for (BuildUpPicture& p : buildUpPictures(document)) planned.push_back({p.name, std::nullopt, std::nullopt, {}, std::move(p.view), p.scale});
    if (draw::Table made = finishMaterialTable(document); !made.rows.empty()) planned.push_back({made.title, std::nullopt, std::move(made), {}});
  }
  // A6-6 (docs/lanes/kanabakari.md): the 矩計図 after the elevations, at 1:30 or 1:50, its build-ups beside it.
  if (!enough())
  for (auto& k : kanabakariAhead ? std::move(*kanabakariAhead) : kanabakariDrawings(document, spec.paper, spec.purpose == kConstructionPurpose)) {
    if (k.table.rows.empty()) {  // the construction set's: its build-ups are the 部位の構成表's
      Planned alone{k.name, std::nullopt, std::nullopt, {}, std::move(k.view), k.scale};
      alone.paper = k.paper;
      planned.push_back(std::move(alone));
      continue;
    }
    if (!k.tableApart) {
      planned.push_back({k.name, std::nullopt, std::nullopt, {k.table}, std::move(k.view), k.scale});
      continue;
    }
    // lane ownerans1: the drawing at 1:30 on its sheet (on a larger paper when it does not fit the set's), its table on the
    // next
    const std::string tableName = k.table.title.find(k.name) != std::string::npos ? k.table.title : k.name + "（" + k.table.title + "）";
    Planned drawingSheet{k.name, std::nullopt, std::nullopt, {}, std::move(k.view), k.scale};
    drawingSheet.paper = k.paper;
    planned.push_back(std::move(drawingSheet));
    planned.push_back({tableName, std::nullopt, std::move(k.table), {}});
  }
  if (!enough() && !construction)  // lane interior1: the construction set's are its own (below)
  for (auto& e : interiorElevationDrawings(document, spec.paper))  // the 展開図 of the rooms asked for
    planned.push_back({e.name, std::nullopt, std::nullopt, {e.table}, std::move(e.view), e.scale});
  // The first planned is the lowest storey's plan.
  if (!enough())
  for (int which : {0, 1, 2, 3, 4, 6, 14, 16, 7, 12, 13, 15, 20, 8, 9, 11, 17, 18, 19}) {  // lane beams3: 20 after the 柱頭柱脚金物算定表  // docs/lanes/energy1.md: 17・18 after 省エネ仕様  // A2-6: 16 換気能力の計算書 after the ventilation paths  // docs/358: 柱頭柱脚金物算定表 after 存在壁量の算定  // docs/338: the ventilation paths after daylight / ventilation  // docs/332: 耐力壁仕様一覧 and 存在壁量の算定 after the wall quantity  // docs/210: and the energy specification when given  // docs/208: and the wall quantity forms when there is a calculation  // docs/207: and daylight / ventilation when rooms have a kind
    // docs/lanes/energy1.md: the envelope's input tables go in the set when the route is 性能基準 (the web programs' inputs).
    if ((which == 17 || which == 18 || which == 19) && envelopeRoute(document) != "performance") continue;  // 19: energy2b
    draw::Table table = scheduleTable(document, which);
    if (which == 20 && tableHasContent(table, which)) {  // lane readfix: its missing inputs first, its rows of one reason as one
      draw::Table missing;
      table = beamReviewTable(document, &missing);
      structureTableAsReference(table, structureRoute(document));
      if (!missing.rows.empty() && !spec.tablesWithPlan) planned.push_back({missing.title, std::nullopt, std::move(missing), {}});
    }
    // docs/lanes/sheetnotes.md: 外部仕上表 after the 仕上げ表, 必要換気量の計算（全体）after the ventilation paths, the 仕様基準
    // checklist after the 省エネ仕様の表, the 見付面積算定図 after the 壁量計算表 (each when the model has what it needs).
    const auto sheetNotesAfter = [&] {
      draw::Table extra = which == 3 ? exteriorFinishTable(document) : which == 14 ? ventilationVolumeTable(document)
                                     : which == 11 ? energySpecChecklist(document) : draw::Table{};
      if (!extra.rows.empty()) planned.push_back({extra.title, std::nullopt, extra, {}});
      // Lane energydoc: the 設計内容説明書 (仕様基準) after the checklist; a 提出用 sheet (規則 表二（八十五の二）).
      if (which == 11)
        if (draw::Table statement = energyDesignStatement(document, spec.title.date); !statement.rows.empty())  // lane energyext: 記入日
          planned.push_back({statement.title, std::nullopt, std::move(statement), {}});
      if (which == 7)
        for (auto& w : windAreaDrawings(document, spec.scale)) {
          for (const auto& s : windAreaShortfalls(document))  // lane auditfix1 (審査 A-1; kept: worked out once)
            if (s.direction == w.direction) w.view.calculationNotes.push_back("要確認：" + s.text);
          for (const auto& s : w.storeys) windAreas.push_back({w.name, w.direction, s.name, s.partsM2, s.usedM2});  // lane draw6
          planned.push_back({w.name, std::nullopt, std::nullopt, std::move(w.tables), std::move(w.view), spec.scale});
        }
    };
    if (!tableHasContent(table, which)) {
      sheetNotesAfter();
      continue;
    }
    if (spec.tablesWithPlan) {
      planned.front().name += "・" + table.title;
      planned.front().beside.push_back(std::move(table));
    } else {
      planned.push_back({table.title, std::nullopt, table, {}});
    }
    sheetNotesAfter();
    // docs/382 (A1-2): the 使用金物一覧 right after the 柱頭柱脚金物算定表, as the manual's sample sets them.
    if (which == 15)
      if (auto used = usedHardwareTable(document); !used.rows.empty()) {
        if (spec.tablesWithPlan) {
          planned.front().name += "・" + used.title;
          planned.front().beside.push_back(std::move(used));
        } else {
          planned.push_back({used.title, std::nullopt, used, {}});
        }
      }
  }
  const auto compartments = enough() ? decltype(fireCompartmentReview(document)){} : fireCompartmentReview(document);
  if (!compartments.empty()) {
    const Region* region = regionOf(document);  // docs/391
    auto table = fireCompartmentTable(compartments, region ? region->buildingOrdinance.title : std::string());
    planned.push_back({table.title, std::nullopt, std::move(table), {}});
  }
  const auto fire = fireSpreadStudy(document, false, true);
  if (fire.configured && !enough()) {
    auto table = fireSpreadSheetTable(document, fire);  // docs/lanes/smallfix4.md (A8-7): walls, eaves and openings
    planned.push_back({table.title, std::nullopt, std::move(table), {}});
  }
  if (!enough())
  if (auto table = districtCheckTable(document); !table.rows.empty())  // lane district2: 地区計画の照合表
    planned.push_back({table.title, std::nullopt, std::move(table), {}});
  // Lane change1 (docs/lanes/change1.md): the 軽微な変更説明書 while the permitted set is frozen and it has rows (not in the
  // application set: it goes with the 完了検査).
  if (!enough() && spec.purpose != "submit")
    if (auto table = permitChangeTable(document); !table.rows.empty()) planned.push_back({table.title, std::nullopt, std::move(table), {}});
  // docs/208: a plan of the bracing walls for each storey of the wall calculation (its n-th storey
  // on the model's n-th floor level, or the ground when there are fewer levels).
  if (!enough() && document.settings().wallCalculation != "{}") {
    // Lane codereview3: the storey by its number (levelNameOfFloor), else the n-th storey over the ground: a frame's own 1FL a little
    // over the model's was taken for the 2nd storey, and a basement for the 1st.
    std::vector<double> floors;
    for (const FloorLevel& l : buildingStoreys(document))
      if (!levelIsBasement(document, l)) floors.push_back(l.elevation);
    const auto floorOf = [&](const std::string& id, std::size_t n) {
      for (const FloorLevel& l : levels)
        if (isFloor(l) && levelNameOfFloor(l.name, id)) return l.elevation;
      return n < floors.size() ? floors[n] : 0.0;
    };
    const auto made = construction::checkWallQuantity(document);
    const nlohmann::json report = made ? nlohmann::json::parse(*made, nullptr, false) : nlohmann::json();
    const nlohmann::json inputs = report.is_object() ? report.value("inputs", nlohmann::json::object()) : nlohmann::json::object();
    std::size_t n = 0;
    for (const auto& f : inputs.value("floors", nlohmann::json::array())) {
      if (!f.is_object() || !f.contains("id")) continue;
      const std::string id = f.at("id").is_string() ? f.at("id").get<std::string>() : f.at("id").dump();
      draw::ViewSpec view = draw::planView(floorOf(id, n) + 1100.0);
      view.depth = 1100.0 + 400.0;
      view.bracingFloor = id;
      view.title = "耐力壁配置図（" + f.value("name", id) + "）";
      planned.push_back({view.title, view, std::nullopt, {}});
      planned.back().scaleGroup = "耐力壁配置図";  // lane drawreview6: the storeys side by side at one scale, as the elevations
      ++n;
    }
    // docs/360: and, when the N value calculation has columns, the 柱頭柱脚金物算定平面図 of each storey (the bracing
    // plan with each numbered column's joint).
    const auto nv = construction::columnNValues(document);
    const nlohmann::json nj = nv ? nlohmann::json::parse(*nv, nullptr, false) : nlohmann::json();
    if (nj.is_object() && !nj.value("columns", nlohmann::json::array()).empty()) {
      std::vector<Planned> joints;
      for (const Planned& p : planned)
        if (p.view && !p.view->bracingFloor.empty() && !p.view->columnJoints) {
          Planned q = p;
          q.view->columnJoints = true;
          const std::string name = q.view->title.substr(q.view->title.find("（"));
          q.view->title = "柱頭柱脚金物算定平面図" + name;
          q.name = q.view->title;
          q.scaleGroup = "柱頭柱脚金物算定平面図";
          joints.push_back(std::move(q));
        }
      for (auto& q : joints) planned.push_back(std::move(q));
    }
  }
  // docs/216: a plan of the insulation for each storey whose walls have some given; docs/217: a
  // section of it for each cut.
  if (!enough()) {
    std::vector<Planned> insulated;
    for (const Planned& p : planned) {
      if (!p.view || p.view->kind != draw::ViewKind::Plan || !p.view->bracingFloor.empty() ||
          p.name.find("平面図") == std::string::npos)
        continue;
      if (Modeler::insulationRuns(document, p.view->frame.Location().Z()).empty() &&
          Modeler::insulationAreas(document, p.view->frame.Location().Z()).empty())  // docs/221
        continue;
      draw::ViewSpec view = *p.view;
      view.insulation = true;
      view.fill = false;  // the walls' outlines, the marks inside
      const std::string level = p.name.substr(0, p.name.find(" 平面図"));
      view.title = "断熱範囲図" + (level.empty() || level == "平面図" ? std::string() : "（" + level + "）");
      insulated.push_back({view.title, view, std::nullopt, {}});
    }
    for (auto& p : insulated) planned.push_back(std::move(p));
    // docs/217: and of each section that cuts a wall, floor or roof with insulation given.
    for (const Cut& c : cuts) {
      bool crosses = false;
      for (const Object& o : document.objects()) {
        if (crosses || o.shape.IsNull() || !document.isVisible(o.id)) continue;
        if (!Modeler::insulationBand(document, o)) continue;
        const Bnd_Box b = document.worldBounds(o);
        if (b.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        b.Get(x0, y0, z0, x1, y1, z1);
        bool below = false, above = false;
        for (const double x : {x0, x1})
          for (const double y : {y0, y1}) {
            const double d = gp_Vec(c.point, gp_Pnt(x, y, c.point.Z())).Dot(gp_Vec(c.toward));
            below = below || d < -1e-3;
            above = above || d > 1e-3;
          }
        crosses = below && above;
      }
      if (!crosses) continue;
      draw::ViewSpec view = draw::sectionView(c.point, c.toward);
      view.insulation = true;
      view.fill = false;
      view.title = "断熱範囲図（" + c.label + "-" + c.label + " 断面）";
      view.withoutSite = true;  // lane refbuild1: the building alone (its level lines ran out to the site's ends, the building small)
      planned.push_back({view.title, view, std::nullopt, {}});
    }
    // docs/223: the insulation specification table on each insulation sheet.
    const draw::Table specTable = insulationSpecTable(document);
    const draw::Table equipment = equipmentTable(document);  // docs/224
    const draw::Table openingSpec = openingSpecTable(document);  // docs/225
    std::vector<draw::Table> tables;
    if (insulationGiven(specTable)) tables.push_back(specTable);
    if (openingRated(openingSpec)) tables.push_back(openingSpec);
    if (!equipment.rows.empty()) tables.push_back(equipment);
    bool onSheet = false;
    for (Planned& p : planned)
      if (p.view && p.view->insulation) {
        p.beside = tables;
        onSheet = true;
      }
    if (!onSheet && !equipment.rows.empty()) planned.push_back({equipment.title, std::nullopt, equipment, {}});  // docs/224
  }
  // Lane mep1 (docs/lanes/mep1.md): the building services drawings (規則第1条の3 第4項 表一), when the model has any of
  // them: a 給排水衛生・電気設備図 per storey (the storey's plan, cut and seen as it is), the 配管設備の系統図, the 電気設備の
  // 構造詳細図 and the two tables. Lane submitset: each is of the 提出用 set (isMepSheet / mepSheetPurpose).
  if (!enough())
  if (hasMepInput(document)) {
    std::vector<Planned> services;
    const std::string planWords = " 平面図";
    for (const Planned& p : planned) {
      if (!p.view || p.view->kind != draw::ViewKind::Plan || !p.view->framingPreset.empty() || !p.view->bracingFloor.empty() ||
          p.view->insulation || p.view->columnJoints || p.view->pilePlan)
        continue;
      std::string storey;
      if (p.name.size() > planWords.size() && p.name.compare(p.name.size() - planWords.size(), planWords.size(), planWords) == 0)
        storey = p.name.substr(0, p.name.size() - planWords.size());
      else if (p.name != "平面図")
        continue;
      Planned q{mepPlanTitle(storey), p.view, std::nullopt, {}};
      q.view->mep = true;
      if (construction) {  // lane sitefix2 (A-9): as large as the 電灯・コンセント図 (1:100 held no pipe's size by its pipe)
        q.view->workInFull = true;
        q.scaleKind = "ceiling";
        q.chosenScale = sheetScaleFor(chosenScales, q.scaleKind, q.name, spec.scale, &q.scaleGiven);
        q.scale = q.chosenScale;
        q.scaleGroup = "給排水衛生・電気設備図";
      }
      q.view->title = q.name;
      services.push_back(std::move(q));
    }
    for (Planned& q : services) planned.push_back(std::move(q));
    planned.push_back({kPlumbingSystemTitle, std::nullopt, std::nullopt, {}, plumbingSystemView(document, spec.scale), spec.scale});
    planned.push_back({kElectricalDetailTitle, std::nullopt, std::nullopt, {}, electricalDetailView(document, spec.scale), spec.scale});
    const draw::Table materials = pipeMaterialTable(document);
    planned.push_back({materials.title, std::nullopt, materials, {}});
    const draw::Table specification = plumbingSpecTable(document);
    planned.push_back({specification.title, std::nullopt, specification, {}});
    const draw::Table drainCalc = drainCalculationTable(document);  // lane mep1 段 2
    planned.push_back({drainCalc.title, std::nullopt, drainCalc, {}});
    if (sewageDisposalOf(document) == "septic") {  // lane septic: 表一（四）「浄化槽の仕様書」
      const draw::Table septic = septicSpecTable(document);
      planned.push_back({septic.title, std::nullopt, septic, {}});
    }
  }
  if (document.settings().siteBoundary) {
    auto site = draw::sitePlanView();
    site.title = sitePlanTitle(document).title;  // docs/406 4A (A8-8)
    planned.insert(planned.begin(), {site.title, site, std::nullopt, {}});
    // docs/288: the ground level (令 2 条 2 項) right after the site plan, on the contact perimeter's drawing.
    const GroundLevelStudy ground = groundLevelStudy(document);
    if (ground.report) {
      // Lane plainset1: a drawing of its own (GroundLevelView.h), not the 配置図 again.
      draw::View made = detail::groundLevelView(document, ground, spec.scale);
      made.siteGroundTable = groundLevelTable(ground);
      Planned p{made.spec.title, std::nullopt, std::nullopt, {}, std::move(made), spec.scale};
      planned.insert(planned.begin() + 1, std::move(p));
    }
  }
  {
    // docs/209: the outline of the project first, after the sheet list (its name from the title block).
    draw::Table summary = scheduleTable(document, 10);
    if (!spec.title.project.empty())
      for (std::size_t k = 0; k < summary.rows.size(); ++k)
        if (auto& row = summary.rows[k]; row[0] == "工事名") {
          row[1] = spec.title.project;
          // Lane sectab: the row after it said 「同上」 to the basis replaced here: it gets that basis back.
          if (k + 1 < summary.rows.size() && summary.rows[k + 1].size() > 2 && summary.rows[k + 1][2] == "同上") summary.rows[k + 1][2] = row[2];
          row[2] = "図面一式の工事名（表題欄）";
        }
    planned.insert(planned.begin(), {summary.title, std::nullopt, summary, {}});
  }
  // docs/233: the vicinity map after the outline, when its position is given.
  if (const auto map = vicinityMapOf(document)) {
    double scale = 0.0;
    draw::View view = vicinityView(document, *map, spec.vicinity, scale);
    Planned p{view.spec.title, std::nullopt, std::nullopt, {}, std::move(view), scale};
    planned.insert(planned.begin() + 1, std::move(p));
  }
  // docs/289: the timber framing plans (伏図) when the frame has members under their tags.
  if (!enough()) {  // lane perf7: their hidden lines at once, as the other drawings' (asked for below, each by the same spec)
    std::vector<draw::ViewSpec> framingViews;
    for (const char* preset : {"foundation", "first_floor", "second_floor", "roof"})
      if (const auto whole = draw::framingView(document, preset, "", false, {}))
        for (const draw::ViewSpec& sheet : draw::detail::roofFramingSheets(document, *whole)) {
          draw::ViewSpec at = markedAtScale(sheet, sheetScaleFor(chosenScales, "framing", sheet.title, spec.scale));
          at.forWork = spec.purpose == kConstructionPurpose;
          at.workInFull = construction;
          at.besideTitle = true;  // lane workset4: as asked for below, or each is made twice
          framingViews.push_back(std::move(at));
        }
    draw::prepareHiddenLines(document, framingViews);
  }
  // Lane refbuild1 (docs/406 その 31, the owner's answer 2026-12-25「1:60 で 1 枚」): a one-storey house's framing plan that
  // does not fit the paper whole at 1:50 is drawn whole at 1:60, when it fits so; else cut into parts at 1:50 as before.
  // A scale the person chose, and a house of more storeys, as before.
  const bool oneStorey = !enough() && storeysAboveGround(document).size() <= 1 && !draw::framingView(document, "second_floor", "", false, {});
  if (!enough())
  for (const char* preset : {"foundation", "first_floor", "second_floor", "roof"}) {
    const auto whole = draw::framingView(document, preset, "", false, {});
    if (!whole) continue;
    // lane nobori3: the 小屋伏図 of a frame with 登り梁 split in two when chosen (drawing choice roof_framing_sheets)
    const auto presetSheets = draw::detail::roofFramingSheets(document, *whole);
    const std::size_t presetFirst = planned.size();
    std::vector<FramingPart> atSixty;  // each sheet of the preset whole at 1:60; empty: at its own scale
    if (oneStorey && spec.paper != "auto") {
      const std::string note = "1:50 では " + spec.paper + " に入らないため、1:60 で描いています。";
      const auto wholeAt = [&](const draw::ViewSpec& sheet, double scale, const std::string& words) -> std::optional<FramingPart> {
        draw::ViewSpec at = markedAtScale(sheet, scale);
        at.forWork = construction;
        at.workInFull = construction;
        at.besideTitle = true;  // lane workset4: at 1:50 too (it was the 1:60 one's only)
        const auto made = draw::makeView(document, at);
        return made ? framingWhole(document, at, *made, scale, spec.paper, words) : std::nullopt;
      };
      bool wanted = false;  // one of them does not fit at 1:50
      for (const draw::ViewSpec& sheet : presetSheets) {
        bool given = false;
        const double own = sheetScaleFor(chosenScales, "framing", sheet.title, spec.scale, &given);
        if (given || std::abs(own - 50.0) > 0.5) {
          wanted = false;
          break;
        }
        wanted = wanted || !wholeAt(sheet, own, "");
      }
      for (std::size_t k = 0; wanted && k < presetSheets.size(); ++k) {
        auto one = wholeAt(presetSheets[k], 60.0, note);
        if (!one) {
          atSixty.clear();
          break;
        }
        atSixty.push_back(std::move(*one));
      }
    }
    for (const draw::ViewSpec& sheet : presetSheets) {
    const std::optional<draw::ViewSpec> framing = sheet;
    // docs/295: at 1:50 (the member marks crowd at 1:100); not a plan the sections are marked on.
    // Lane hfinish: or at the scale the person chose (its words placed for that scale).
    bool given = false;
    const double chosen = atSixty.empty() ? sheetScaleFor(chosenScales, "framing", framing->title, spec.scale, &given) : 60.0;
    draw::ViewSpec at = markedAtScale(*framing, chosen);  // lane symscale: chosen or not
    at.forWork = spec.purpose == kConstructionPurpose;  // lane sitefix1: what does not fit, marked and told on it
    at.workInFull = construction;  // lane sitefix2
    at.besideTitle = true;  // lane workset4: the notes in a column over the title block before the plan is cut into parts
    if (const auto first = draw::makeView(document, at)) {
      // Lane drawmarks (§11, the owner's answer「1:50 にそろえて」): at its scale always; cut into parts at grid lines (or
      // on a larger paper) when it does not fit the set's paper, never made smaller.
      const std::vector<FramingPart> parts =
          atSixty.empty() ? framingParts(document, at, *first, chosen, spec.paper)
                          : std::vector<FramingPart>{atSixty[static_cast<std::size_t>(&sheet - presetSheets.data())]};
      for (std::size_t k = 0; k < parts.size(); ++k) {
        const FramingPart& part = parts[k];
        std::optional<draw::View> made;
        if (parts.size() == 1 && !part.spec.window) {  // lane drawlabels (D-25): one part within its own extent is made
          made = *first;
        } else if (const auto cut = draw::makeView(document, part.spec)) {
          made = *cut;
        } else {
          continue;
        }
        if (construction)  // lane sitefix3 (C-2)
          if (const auto own = ownGridWindow(*made)) {
            draw::ViewSpec tight = made->spec;
            tight.window = own;
            if (auto again = draw::makeView(document, tight)) made = std::move(*again);
          }
        if (!part.note.empty()) made->calculationNotes.push_back(part.note);
        made->keyPlan = part.keyPlan;  // lane drawmarks §12: the key plan, in the sheet's corner
        Planned p{framing->title + part.suffix, std::nullopt, std::nullopt, {}, made, chosen};
        p.scaleKind = "framing";
        p.chosenScale = chosen;
        p.scaleGiven = given;
        p.paper = part.paper;
        // Lane hfinish (docs/438): the member marks that crowd the grid's marks and dimensions, as symbols with a table.
        memberMarksAsTable(document, p.made, p.beside, chosen, part.paper.empty() ? spec.paper : part.paper);
        if (k + 1 == parts.size())
          if (auto table = draw::detail::slopedBeamTable(document, at); !table.rows.empty()) p.beside.push_back(std::move(table));  // lane nobori3
        if (construction && k + 1 == parts.size() && std::string(preset) == "foundation")  // lane elevparts1
          if (auto table = pipeSleeveTable(document); !table.rows.empty()) p.beside.push_back(std::move(table));
        planned.push_back(std::move(p));
      }
    }
    // Lane pile2 (docs/lanes/pile2.md): the 杭位置図 right after the 基礎・土台伏図, only when a foundation plan has piles:
    // the foundation's concrete, the piles' marks with their numbers and distances from the grid lines, with the 杭の仕様表
    // and the piles' places beside it. At the framing plans' scale (or the one chosen for it by its name).
    if (std::string(preset) == "foundation" && hasPiles(document)) {
      draw::ViewSpec piles = *framing;
      piles.pilePlan = true;
      piles.memberLabels = false;
      piles.title = "杭位置図";
      bool pileGiven = false;
      const double pileScale = sheetScaleFor(chosenScales, "framing", piles.title, spec.scale, &pileGiven);
      piles = markedAtScale(piles, pileScale);  // lane symscale: the same as the 伏図
      if (const auto made = draw::makeView(document, piles)) {
        Planned p{piles.title, std::nullopt, std::nullopt, {}, *made, pileScale};
        p.scaleKind = "framing";
        p.chosenScale = pileScale;
        p.scaleGiven = pileGiven;
        if (auto table = pileSpecTable(document); !table.rows.empty()) p.beside.push_back(std::move(table));
        if (auto table = pilePlaceTable(document); !table.rows.empty()) p.beside.push_back(std::move(table));
        planned.push_back(std::move(p));
      }
    }
    }  // lane nobori3: each sheet of the preset
    // Lane nobori6 (例題N C7): the split 小屋伏図's two sheets at one scale and framed alike (the extent of both), so the
    // 桁の高さ's and the 登り梁's read over one another as 西ノ島町 S-17・S-18.
    if (presetSheets.size() > 1) {
      std::optional<std::array<double, 4>> both;
      std::vector<Planned*> group;
      for (std::size_t k = presetFirst; k < planned.size(); ++k)
        if (planned[k].made && planned[k].scaleKind == "framing" && planned[k].name.rfind(whole->title, 0) == 0) {
          const draw::View& v = *planned[k].made;
          if (!both) both = std::array<double, 4>{v.minU, v.minV, v.maxU, v.maxV};
          else *both = {std::min((*both)[0], v.minU), std::min((*both)[1], v.minV), std::max((*both)[2], v.maxU), std::max((*both)[3], v.maxV)};
          group.push_back(&planned[k]);
        }
      for (Planned* q : group) {
        q->made->frameExtent = both;
        q->scaleGroup = whole->title;
      }
    }
  }
  // docs/290: frame elevations (軸組図) along the outer grid lines of the frame's grid, each seeing only
  // the members within 300 mm of its line (1:50), when the frame has wall-frame members.
  if (!enough() && draw::framingView(document, "foundation", "", false, {"1階軸組"})) {
    const doc::Object* gridObject = nullptr;
    for (const doc::Object& o : document.objects()) {
      const auto* node = std::get_if<GroupNode>(&o.recipe.base);
      if (node && node->grid && document.isVisible(o.id) && (node->grid->x.size() >= 2 || node->grid->y.size() >= 2)) {
        gridObject = &o;
        break;
      }
    }
    if (gridObject) {
      const auto& grid = *std::get<GroupNode>(gridObject->recipe.base).grid;
      const gp_Trsf w = document.worldTransform(*gridObject);
      constexpr double kHalf = 150.0;
      // Lane perf5: the lines' views first, in the sheets' order; made below, their hidden lines worked out at once.
      struct FrameLine {
        draw::ViewSpec view;
        double chosen;
        bool given;
      };
      std::vector<FrameLine> frameLines;
      const auto add = [&](const GridAxis& axis, int family, int outward) {
        // family 0: an X line (along Y), seen from -X (first) or +X (last); family 1: a Y line.
        const gp_Pnt on = (family == 0 ? gp_Pnt(axis.offset, 0, 0) : gp_Pnt(0, axis.offset, 0)).Transformed(w);
        const gp_Dir viewer = (family == 0 ? gp_Dir(outward, 0, 0) : gp_Dir(0, outward, 0)).Transformed(w);
        draw::ViewSpec s = draw::sectionView(on.Translated(gp_Vec(viewer) * kHalf), viewer);
        s.sectionDepth = 2 * kHalf;
        s.tags = {"基礎・土台", "1階床組", "1階軸組", "2階床組", "2階軸組", "小屋組"};
        s.memberLabels = true;
        s.fill = false;
        s.title = axis.name + "通り軸組図";
        // Made here at 1:50 (the member marks crowd at 1:100), outside the sections' cut marks.
        // Lane hfinish: or at the scale the person chose.
        bool given = false;
        const double chosen = sheetScaleFor(chosenScales, "frame_elevation", s.title, spec.scale, &given);
        s = markedAtScale(s, chosen);  // lane symscale: chosen or not
        s.workInFull = construction;  // lane sitefix2
        frameLines.push_back({std::move(s), chosen, given});
      };
      if (grid.x.size() >= 2) {
        add(grid.x.front(), 0, -1);
        add(grid.x.back(), 0, 1);
      }
      if (grid.y.size() >= 2) {
        add(grid.y.front(), 1, -1);
        add(grid.y.back(), 1, 1);
      }
      // docs/370 (A1-10): an interior grid line with bearing walls along it (the wall calculation's walls, or brace
      // members) has its own 軸組図 too, seen from -X / -Y as the first lines are. Example F's X5, X9 and Y5.
      std::vector<std::pair<gp_Pnt, gp_Pnt>> bearing;
      if (document.settings().wallCalculation != "{}")
        if (const auto made = construction::checkWallQuantity(document)) {
          const nlohmann::json report = nlohmann::json::parse(*made, nullptr, false);
          if (report.is_object())
            for (const auto& wl : report.value("walls", nlohmann::json::array())) {
              if (!wl.is_object() || !wl.contains("start") || !wl.contains("end")) continue;
              const auto& a = wl.at("start");
              const auto& b = wl.at("end");
              if (!a.is_array() || !b.is_array() || a.size() < 2 || b.size() < 2) continue;
              bearing.push_back({gp_Pnt(a.at(0).get<double>(), a.at(1).get<double>(), 0),
                                 gp_Pnt(b.at(0).get<double>(), b.at(1).get<double>(), 0)});
            }
        }
      for (const doc::Object& o : document.objects()) {
        const auto kind = o.attributes.find("kind");
        // lane sway1: and the 小屋組's 振れ止め (小屋貫・桁行筋かい along a 母屋・棟木): its line gets its 軸組図, so they are shown
        if (kind == o.attributes.end() ||
            (kind->second != "brace" && kind->second != "roof_nuki" && kind->second != "roof_sway_brace") || o.shape.IsNull() ||
            !document.isVisible(o.id))
          continue;
        const Bnd_Box box = document.worldBounds(o);
        if (box.IsVoid()) continue;
        double x0, y0, z0, x1, y1, z1;
        box.Get(x0, y0, z0, x1, y1, z1);
        bearing.push_back({gp_Pnt(x0, y0, 0), gp_Pnt(x1, y1, 0)});
      }
      // Lane lshape (C2-5): an L's outer walls on interior grid lines (its notch's two sides) have their 軸組図 as the
      // box's do: the sides of the frame's first_floor_outline (world mm, on its group).
      for (const doc::Object& o : document.objects()) {
        const auto it = o.attributes.find("first_floor_outline");
        if (it == o.attributes.end()) continue;
        const nlohmann::json points = nlohmann::json::parse(it->second, nullptr, false);
        if (!points.is_array()) continue;
        for (std::size_t n = 0; n < points.size(); ++n) {
          const auto& a = points[n];
          const auto& b = points[(n + 1) % points.size()];
          if (!a.is_array() || !b.is_array() || a.size() < 2 || b.size() < 2) continue;
          bearing.push_back({gp_Pnt(a[0].get<double>(), a[1].get<double>(), 0), gp_Pnt(b[0].get<double>(), b[1].get<double>(), 0)});
        }
      }
      const auto along = [&](const GridAxis& axis, int family) {
        const gp_Pnt on = (family == 0 ? gp_Pnt(axis.offset, 0, 0) : gp_Pnt(0, axis.offset, 0)).Transformed(w);
        const gp_Dir across = (family == 0 ? gp_Dir(1, 0, 0) : gp_Dir(0, 1, 0)).Transformed(w);
        const gp_Dir run = (family == 0 ? gp_Dir(0, 1, 0) : gp_Dir(1, 0, 0)).Transformed(w);
        return std::any_of(bearing.begin(), bearing.end(), [&](const auto& e) {
          const gp_Vec a(gp_Pnt(on.X(), on.Y(), 0), e.first), b(gp_Pnt(on.X(), on.Y(), 0), e.second);
          const gp_Vec n(across.X(), across.Y(), 0), r(run.X(), run.Y(), 0);
          return std::abs(a.Dot(n)) <= kHalf && std::abs(b.Dot(n)) <= kHalf && std::abs((b - a).Dot(r)) >= 300.0;
        });
      };
      std::set<std::pair<int, std::size_t>> shown;
      for (const int family : {0, 1}) {
        const auto& axes = family == 0 ? grid.x : grid.y;
        for (std::size_t i = 0; i < axes.size(); ++i)
          if (axes.size() >= 2 && (i == 0 || i + 1 == axes.size() || along(axes[i], family))) shown.insert({family, i});
      }
      // Lane precut1: on the construction set every column, lintel, window sill and brace is on a 軸組図 (a wall without
      // bearing walls has its lintels, a lone column its height): the lines that takes.
      if (construction) {
        std::vector<double> x, y;
        for (const GridAxis& axis : grid.x) x.push_back(axis.offset);
        for (const GridAxis& axis : grid.y) y.push_back(axis.offset);
        const auto more = linesNotShown(document, x, y, w, kHalf, shown);
        shown.insert(more.begin(), more.end());
      }
      for (const auto& [family, i] : shown) {
        const auto& axes = family == 0 ? grid.x : grid.y;
        if (i > 0 && i + 1 < axes.size()) add(axes[i], family, -1);
      }
      std::vector<draw::ViewSpec> frameViews;
      for (const FrameLine& line : frameLines) frameViews.push_back(line.view);
      draw::prepareHiddenLines(document, frameViews);
      for (const auto& [s, chosen, given] : frameLines)
        if (auto made = draw::makeView(document, s)) {
          if (construction)  // lane sitefix3 (C-2)
            if (const auto own = ownGridWindow(*made)) {
              draw::ViewSpec tight = s;
              tight.window = own;
              if (auto again = draw::makeView(document, tight)) made = std::move(again);
            }
          Planned p{s.title, std::nullopt, std::nullopt, {}, *made, chosen};
          p.scaleKind = "frame_elevation";
          p.chosenScale = chosen;
          p.scaleGiven = given;
          memberMarksAsTable(document, p.made, p.beside, chosen, spec.paper);  // lane hfinish (docs/438)
          planned.push_back(std::move(p));
        }
    }
  }
  // docs/292: the interior materials (使用建築材料表) when rooms have finishes.
  if (!enough())
  if (const auto interior = interiorMaterialTable(document); !interior.rows.empty())
    planned.push_back({interior.title, std::nullopt, interior, {}});
  // docs/314: the 第二種・第三種 materials' areas against the rooms' floor areas.
  if (!enough())
  if (const auto areas = interiorAreaTable(document); !areas.rows.empty())
    planned.push_back({areas.title, std::nullopt, areas, {}});
  // docs/291: the structural materials of the timber frame.
  if (!enough())
  if (const auto materials = structuralMaterialTable(document); !materials.rows.empty())
    planned.push_back({materials.title, std::nullopt, materials, {}});
  // docs/308: the 基礎・地盤説明書 when the model has a foundation plan or the survey's results are given.
  if (!enough())
  if (auto study = foundationGroundStudy(document); study.hasFoundation || !study.ground.empty()) {
    addFoundationLoadRows(document, study);  // lane permitread2
    const auto table = foundationGroundTable(study);
    planned.push_back({table.title, std::nullopt, table, {}});
  }
  // docs/309: the foundation's section detail from the plan's figures (docs/lanes/rebardraw1.md: at 1:10 where it goes on A3).
  if (!enough())
  if (auto detail = foundationDetailView(document, construction)) {
    const std::string name = detail->spec.title;
    const double scale = detail->spec.paperScale;
    // docs/lanes/rebarloft.md: the rebar table beside it when the plan has rebar.
    std::vector<draw::Table> beside;
    if (auto rebar = foundationRebarTable(document); !rebar.rows.empty()) beside.push_back(std::move(rebar));
    planned.push_back({name, std::nullopt, std::nullopt, std::move(beside), std::move(*detail), scale});
  }
  // docs/lanes/refbuild6.md: the step of a foundation dug down under a floor let down (at 1:10 where it goes on A3).
  if (!enough())
  if (auto step = foundationStepDetailView(document, construction)) {
    const std::string name = step->spec.title;
    const double scale = step->spec.paperScale;
    planned.push_back({name, std::nullopt, std::nullopt, deepWorkTables(document, construction), std::move(*step), scale});
  }
  // docs/lanes/stepcrawl1.md: the 人通口 in the wall of the step.
  if (!enough())
  if (auto passage = stepPassageDetailView(document)) {
    const std::string name = passage->spec.title;
    const double scale = passage->spec.paperScale;
    planned.push_back({name, std::nullopt, std::nullopt, {}, std::move(*passage), scale});
  }
  // docs/lanes/rebarloft.md: the 人通口 with its reinforcement.
  if (!enough())
  if (auto passage = foundationPassageDetailView(document)) {
    const std::string name = passage->spec.title;
    const double scale = passage->spec.paperScale;
    planned.push_back({name, std::nullopt, std::nullopt, {}, std::move(*passage), scale});
  }
  // docs/lanes/rebarcorner1.md: the bars at the joints, the corners, the openings and the 土間, with the list of them (実施図 only).
  if (!enough())
  if (construction) {
    std::vector<draw::Table> beside;
    if (auto list = rebarListTable(document); !list.rows.empty()) beside.push_back(std::move(list));
    for (auto& sheet : rebarDetailSheets(document)) {
      const std::string name = sheet.view.spec.title;
      const double scale = sheet.view.spec.paperScale;
      planned.push_back({name, std::nullopt, std::nullopt, std::exchange(beside, {}), std::move(sheet.view), scale});
    }
  }
  // Lane sheetfix1 (A-6): the 人通口 against the guide's example (保存用 only: SubmissionRules).
  if (!enough())
  if (auto table = foundationPassageTable(document); !table.rows.empty()) {
    const std::string name = table.title;
    planned.push_back({name, std::nullopt, std::move(table), {}});
  }
  // docs/lanes/porch2.md: the porches' post footings and terrace foundations.
  if (!enough())
  if (auto outdoor = outdoorFoundationDetailView(document)) {
    const std::string name = outdoor->spec.title;
    const double scale = outdoor->spec.paperScale;
    planned.push_back({name, std::nullopt, std::nullopt, {}, std::move(*outdoor), scale});
  }
  // docs/375 (A1-6 第2段), lane jointdraw1: the connections' figures at 1:10 when the frame has hardware.
  if (!enough())
  for (auto& joints : jointDetailViews(document)) {
    const std::string name = joints.spec.title;
    const double scale = joints.spec.paperScale;  // lane jointsheet1: 10; smaller only where one figure is larger than a sheet
    planned.push_back({name, std::nullopt, std::nullopt, {}, std::move(joints), scale});
  }
  // docs/383 (A8-6 第1段): the outer wall and the eave in section at 1:20, with the build-ups beside it.
  if (!enough())
  if (auto eave = eaveAhead ? std::move(*eaveAhead) : eaveDetail(document)) {
    const std::string name = eave->view.spec.title;
    planned.push_back({name, std::nullopt, std::nullopt, {eave->table}, std::move(eave->view), 20.0});
  }
  // docs/310: the columns' sizes and slenderness (構造詳細図) when the model has timber columns.
  // docs/311: the 構造詳細図's specifications when the model has timber columns or any are given.
  if (!enough())
  if (!columnRows(document).empty() || !structuralSpecsOf(document).empty()) {
    auto table = structuralSpecTable(document);
    addWoodJointRows(document, table);  // lane stdspec3
    if (construction) addBeamHoleRows(document, table);  // lane finishspec1
    planned.push_back({table.title, std::nullopt, table, {}});
  }
  // docs/373 (A1-6): the frame's joints and hardware.
  if (!enough())
  if (auto table = jointHardwareTable(document); !table.rows.empty()) {
    // Lane precut1. Lane drawreview5: every set's (the 提出用 had no M16, and sent the reader to marks no 伏図 has).
    hardwareForWork(document, table, construction);
    planned.push_back({table.title, std::nullopt, table, {}});
  }
  // docs/372 (A8-5): the 仕様表 of a 特定木造建築物, when there is a timber frame or a foundation plan.
  if (!enough())
  if (const auto table = specificationTable(document); !table.rows.empty()) {
    planned.push_back({table.title, std::nullopt, table, {}});
    // docs/lanes/sheetnotes.md: 仕様表（建築基準法関係）, 熊本県 作成例 0-3 仕様表２ の形 (令22・39・129条の2の3・2の4・法40).
    if (const auto law = specificationLawTable(document); !law.rows.empty()) planned.push_back({law.title, std::nullopt, law, {}});
  }
  if (!enough())
  if (const auto columns = columnRows(document); !columns.empty()) {
    auto table = columnTable(columns, columnSizeRouteOf(document));  // lane colsize
    structureTableAsReference(table, structureRoute(document));  // lane otherlaw2: 参考 only off the 壁量の道
    planned.push_back({table.title, std::nullopt, table, {}});
  }
  if (!enough()) {
    detail::AreaGeometry areaGeometry;
    const auto areas = measureAreas(document, &areaGeometry);
    for (auto& page : detail::areaEvidencePages(document, areas, areaGeometry, spec.scale)) {
      const auto name = page.view.spec.title;
      planned.push_back({name, std::nullopt, std::nullopt, std::move(page.tables), std::move(page.view), spec.scale});
      for (auto& table : page.continuation) planned.push_back({table.title, std::nullopt, std::move(table), {}});
    }
  }
  // docs/lanes/rebarloft.md: the 小屋裏物置 (階・床面積・壁量の扱い) after the floor areas.
  if (!enough())
  if (const auto attic = atticStorageTable(document); !attic.rows.empty()) planned.push_back({attic.title, std::nullopt, attic, {}});
  if (!enough())
  if (spec.heightEvidence) {
    const auto& evidence = *spec.heightEvidence;
    planned.push_back({evidence.section.spec.title, std::nullopt, std::nullopt, {},
                       evidence.section, std::max(spec.scale, evidence.scale)});
    for (const auto& table : evidence.tables)
      planned.push_back({table.title, std::nullopt, table, {}});
  }
  // Lane hfinish (docs/406 その 11 の 1): each drawing at the scale chosen for it (by its name or its kind), else its
  // kind's default (the site plan 1:200); the words stay their size on the paper (paperScale, docs/219).
  for (Planned& p : planned) {
    if (!p.view) continue;
    p.scaleKind = scaleKindOf(*p.view);
    if (p.scaleKind.empty()) continue;
    p.chosenScale = sheetScaleFor(chosenScales, p.scaleKind, p.name, spec.scale, &p.scaleGiven);
    if (std::abs(p.chosenScale - spec.scale) > 1e-9) p.scale = p.chosenScale;
    if (!p.view->bracingFloor.empty() && chosenScales.count(p.name)) p.scaleGroup.clear();  // chosen for this storey's sheet: kept
  }
  if (planStore) planStore->others.put(planMemoKey, std::any(std::make_shared<const PlanKept>(PlanKept{planned, cuts, windAreas})), planStore->run);
  if (memoStore && !only) memoStore->full = true;  // everything kept was asked for: what was not ages
  }  // lane perfdrawings2: planned
  // Lane submitset (SubmissionSet.h): the sheets not attached to the 確認申請 marked, and left out of the application set.
  if (!validDrawingSetPurpose(spec.purpose)) return R::failure("出す範囲（purpose）は all・submit・keep・construction・structure のどれかです");
  std::vector<std::string> leftOut;
  std::vector<DrawingSet::LeftOutSheet> leftOutSheets;  // lane oneanswer1
  std::vector<std::string> framingSheets;  // lane drawreview5: by name, for the list's note
  for (Planned& p : planned) {
    const SheetUse use = submission.use(p.name);
    p.keepOnly = use.keepOnly;
    p.keepBasis = use.basis;
    if (framingSheetName(p.name)) framingSheets.push_back(p.name);
    if (attachedPointOnly && !p.keepOnly) {  // lane sheets3 (S-4)
      if (p.table) pointsOnlyAttached(*p.table);
      for (draw::Table& t : p.beside) pointsOnlyAttached(t);
      if (p.made) pointsOnlyAttached(*p.made);
    }
  }
  // A table beside a drawing left out (登り梁の表: the members' sizes) stays, on a sheet of its own in the drawing's
  // place; the drawing's 部材符号表 (its marks, read only on the drawing) goes with it.
  const auto marksOnly = [](const draw::Table& t) { return t.title.rfind("部材符号表", 0) == 0; };
  if (spec.purpose == "submit") {
    std::vector<Planned> kept;
    for (Planned& p : planned) {
      if (!p.keepOnly) {
        kept.push_back(std::move(p));
        continue;
      }
      leftOut.push_back(p.name);
      {  // lane oneanswer1: for the control sheet: what the rows of a table of checks left out came to
        DrawingSet::LeftOutSheet one{p.name, p.keepBasis, {}};
        if (p.table)
          for (const char* state : {"不足", "規定外", "超える", "要確認", "未評価", "未判定", "未入力"}) {
            int rows = 0;
            for (const auto& row : p.table->rows)
              rows += std::any_of(row.begin(), row.end(), [&](const std::string& cell) { return cell.rfind(state, 0) == 0; });
            if (rows > 0) one.found += (one.found.empty() ? "" : "・") + std::string(state) + " " + std::to_string(rows) + " 行";
          }
        if (p.table && one.found.empty()) one.found = std::to_string(p.table->rows.size()) + " 行（要確認・未評価の行は無い）";
        leftOutSheets.push_back(std::move(one));
      }
      for (draw::Table& t : p.beside)
        if (!marksOnly(t) && std::none_of(kept.begin(), kept.end(), [&](const Planned& q) { return q.name == t.title; }))
          kept.push_back(Planned{t.title, std::nullopt, std::move(t), {}});
    }
    planned = std::move(kept);
    // Lane submitset (模擬審査 S-4・S-6): the sheets kept do not point at the framing plans left out, and their calculation
    // notes are the designer's (SubmissionSet.h); the views made below are written so in finishView.
    for (Planned& p : planned) {
      if (p.table) asSubmitted(*p.table);
      for (draw::Table& t : p.beside) asSubmitted(t);
      if (p.made) asSubmitted(*p.made);
    }
    // A 特定木造建築物's plans in its application set: the beams over each storey, up to the next storey's cut
    // (表二（一）の各階平面図: 構造耐力上主要な部分である部材の位置及び寸法; DrawingPlanBeams.cpp). With the framing plans
    // in the set (全部・保存用), the plans stay as they were: the beams are the 伏図's.
    if (submission.timber().applies()) {
      std::vector<Planned*> plans;
      for (Planned& p : planned)
        if (p.view && p.view->kind == draw::ViewKind::Plan && p.view->framingPreset.empty() && p.view->bracingFloor.empty() &&
            !p.view->insulation && !p.view->pilePlan && !p.view->mep && !p.view->electrical && p.view->excludeTags == planExcludedTags())
          plans.push_back(&p);  // lane permitread3: not the 設備図, cut where the 平面図 is: "up to the next plan's cut" was nothing on the 平面図
      std::stable_sort(plans.begin(), plans.end(), [](const Planned* a, const Planned* b) {
        return a->view->frame.Location().Z() < b->view->frame.Location().Z();
      });
      for (std::size_t k = 0; k < plans.size(); ++k)
        plans[k]->view->beamsAboveTo = k + 1 < plans.size() ? plans[k + 1]->view->frame.Location().Z() : 1e9;
    }
  }
  // Lane forms1 (docs/lanes/forms1.md): the 確認申請書 (第二号様式 第一面〜第六面) and the 建築計画概要書 (第三号様式) first in the
  // application and the kept sets, as tables of the 様式's items filled from the outline and the model (PermitApplication.h);
  // the 概要書's 第三面 is the 配置図. The whole set (all) stays as it was.
  if (spec.purpose == "submit" || spec.purpose == "keep") {
    std::vector<Planned> forms;
    // Lane forms2: the sheets' names for the 設計図書 of 第二面 3ト・5ト (their 案).
    std::vector<std::string> sheetNames;
    for (const Planned& q : planned) sheetNames.push_back(q.name);
    for (PermitFormFace& face : permitApplicationFaces(document, sheetNames, spec.purpose))
      forms.push_back(Planned{face.title, std::nullopt, std::move(face.table), {}});
    if (document.settings().siteBoundary) {
      auto site = draw::sitePlanView();
      site.title = kPermitSummaryThirdFace;
      Planned third{site.title, site, std::nullopt, {}};
      // Lane forms2 (第三号様式 第三面: 付近見取図 above, 配置図 below): the vicinity map with it, when its place is given.
      if (const auto map = vicinityMapOf(document)) {
        double scale = 0.0;
        third.companion = vicinityView(document, *map, spec.vicinity, scale);
        third.companionScale = scale;
      }
      forms.push_back(std::move(third));
    }
    planned.insert(planned.begin(), std::make_move_iterator(forms.begin()), std::make_move_iterator(forms.end()));
    // Lane otherlaw1: the applications and notices outside the permit, a short table right after the 計画概要 (that one
    // fills its A3: a row more would put it on a sheet more, and wider 根拠 split it by its columns). The 建築基準関係規定
    // not answered say 未入力: the set stays 未完.
    const auto summary = std::find_if(planned.begin(), planned.end(), [](const Planned& q) { return q.name == "計画概要"; });
    draw::Table laws = otherLawsTable(document);
    const std::string lawsName = laws.title;
    planned.insert(summary == planned.end() ? planned.end() : summary + 1, Planned{lawsName, std::nullopt, std::move(laws), {}});
  }
  // Lane light1 (docs/lanes/light1.md §5): the 電灯・コンセント図 of the construction set (実施図), after every other sheet of
  // the whole set and only when the project chose them (electrical_plans): never in 提出用・保存用. In the construction set
  // (lane ceiling1) when the house has any of them: it puts them in their place below.
  if ((construction && !lightDevicesIn(document).empty()) || (spec.purpose == "all" && drawingChoices(document).electricalPlans == "on")) {
    std::vector<Planned> sheets;
    const std::string planWords = " 平面図";
    for (const Planned& p : planned) {
      if (!p.view || p.view->kind != draw::ViewKind::Plan || p.view->mep) continue;
      const bool named = p.name.size() > planWords.size() && p.name.compare(p.name.size() - planWords.size(), planWords.size(), planWords) == 0;
      if (!named && p.name != "平面図") continue;
      Planned q = p;
      q.name = electricalPlanTitle(named ? p.name.substr(0, p.name.size() - planWords.size()) : std::string());
      q.beside.clear();
      q.view->electrical = true;
      if (construction) {  // lane ceiling2: the construction set's own (the distances need the 天井伏図's scale)
        q.view->electricalInFull = true;
        q.scaleKind = "ceiling";
        q.chosenScale = sheetScaleFor(chosenScales, q.scaleKind, q.name, spec.scale, &q.scaleGiven);
        q.scale = q.chosenScale;
        q.scaleGroup = "電灯・コンセント図";
      }
      q.view->title = q.name;
      sheets.push_back(std::move(q));
    }
    if (draw::Table table = lightDeviceTable(document, construction); !sheets.empty() && !table.rows.empty())
      sheets.push_back({table.title, std::nullopt, table, {}});
    if (draw::Table table = switchboardTable(document); construction && !sheets.empty() && !table.rows.empty())  // lane refcompare5
      sheets.push_back({table.title, std::nullopt, table, {}});
    for (Planned& q : sheets) planned.push_back(std::move(q));
  }
  if (construction)  // lane refcompare5: the fixtures to order and where their pipes come up
    for (draw::Table table : {fixtureTable(document), pipeClashTable(document)})  // the second: lane detailrest3
      if (!table.rows.empty()) planned.push_back({table.title, std::nullopt, table, {}});
  // Lane ceiling1 (ConstructionSet.h): the construction set: a 天井伏図 after each storey's floor plan, the sheets made for the
  // application left out, the rest in the order of its disciplines, without the application's height limits.
  std::vector<LeftOutSheet> notConstruction;
  if (construction) {
    std::vector<Planned> kept, tablesApart;
    std::vector<draw::ViewSpec> storeyPlans;  // lane workdraw1
    const auto isFloorPlan = [](const Planned& p) {
      return p.view && p.view->kind == draw::ViewKind::Plan && p.view->framingPreset.empty() && p.view->bracingFloor.empty() &&
             !p.view->insulation && !p.view->pilePlan && !p.view->mep && !p.view->electrical && !p.view->columnJoints;
    };
    const auto storeyOfPlan = [](const Planned& p) {
      const std::string suffix = "平面図";
      std::string storey = p.view->title;
      if (const auto at = storey.rfind(suffix); at != std::string::npos) storey.erase(at);
      while (!storey.empty() && storey.back() == ' ') storey.pop_back();
      return storey;
    };
    const auto withCuts = [&](draw::ViewSpec plan) {  // lane refcompare4: with where the sections are cut (their numbers put in below)
      plan.cutMarks.clear();
      for (const Cut& c : cuts) plan.cutMarks.push_back({c.point, c.toward, c.label, ""});
      return plan;
    };
    const double airScale = sheetScaleFor(chosenScales, "ceiling", "換気・空調図", spec.scale);
    // Lane drawspeed1: the set's detail drawings, each a step on the way with the others (DrawTogether.h): the same calls as
    // below, of the document and of what is planned so far; below they are given what was made here, or make it.
    std::optional<std::vector<PartialDetail>> detailsAhead;
    std::map<std::string, SectionDetailDrawing> sectionsAhead;       // the planned sheet's name -> its 断面詳細図
    std::map<std::string, std::vector<PlanDetailSheet>> plansAhead;  // the storey's plan's title -> its 平面詳細図
    std::optional<std::vector<JoineryKeyPlan>> keyPlansAhead;
    std::optional<std::vector<AirPlanSheet>> airAhead;
    std::optional<std::vector<InteriorDetailSheet>> interiorsAhead;
    std::optional<std::vector<JoineryElevationSheet>> joineryAhead;
    std::optional<std::vector<ExteriorSectionSheet>> exteriorAhead;
    {
      std::vector<draw::ViewSpec> plans;
      for (const Planned& p : planned)
        if (isFloorPlan(p)) plans.push_back(*p.view);
      std::vector<std::function<void()>> steps;
      steps.push_back([&] { interiorsAhead = interiorDetailSheets(document, spec.paper); });
      steps.push_back([&] { detailsAhead = partialDetails(document); });
      for (const Planned& p : planned) {
        if (p.view && p.view->kind == draw::ViewKind::Section)
          for (const Cut& c : cuts)
            if (c.name == p.name) {
              steps.push_back([&] {
                draw::ViewSpec at = *p.view;
                at.roadSlant.reset(), at.heightEnvelope.clear();
                auto made = sectionDetailDrawing(document, at, c.label, p.paper.empty() ? spec.paper : p.paper);
                sectionsAhead.emplace(p.name, std::move(made));
              });
              break;
            }
        if (isFloorPlan(p))
          steps.push_back([&] {
            const std::string name = planDetailTitle(storeyOfPlan(p));
            auto made = planDetailSheets(document, withCuts(*p.view), name, sheetScaleFor(chosenScales, "plan_detail", name, spec.scale), spec.paper);
            plansAhead.emplace(p.view->title, std::move(made));
          });
      }
      steps.push_back([&] { keyPlansAhead = joineryKeyPlans(document, plans, spec.paper); });
      steps.push_back([&] { airAhead = airPlans(document, plans, spec.paper, airScale); });
      steps.push_back([&] { joineryAhead = joineryElevationSheets(document, spec.paper); });
      if (hasExteriorPlan(document)) steps.push_back([&] { exteriorAhead = exteriorSectionSheets(document); });
      (void)draw::detail::together(steps);
    }
    laps("the detail drawings");
    std::vector<PartialDetail> details = detailsAhead ? std::move(*detailsAhead) : partialDetails(document);  // lane exterior1
    const std::string eaveDetailName = std::string(kPartialDetailTitle) + "（軒先）";
    const bool eaveLarge = std::any_of(details.begin(), details.end(), [&](const PartialDetail& d) { return d.name == eaveDetailName; });
    for (Planned& p : planned) {
      p.keepOnly = false;
      if (eaveLarge && p.name == "構造詳細図（外壁・軒先の断面）") {  // the same eave at 1:10: its table alone stays
        for (draw::Table& t : p.beside) tablesApart.push_back(Planned{t.title, std::nullopt, std::move(t), {}});
        notConstruction.push_back({p.name, eaveDetailName + "に 1:10 で描くため"});
        continue;
      }
      // Lane workdraw1: the 断面図 as the 断面詳細図 (1:50 or 1:60, the parts by their symbols), the same cut; the plans' marks
      // give its sheet.
      if (p.view && p.view->kind == draw::ViewKind::Section)
        for (Cut& c : cuts) {
          if (c.name != p.name) continue;
          p.view->roadSlant.reset(), p.view->heightEnvelope.clear();
          const auto ahead = sectionsAhead.find(p.name);  // lane drawspeed1
          SectionDetailDrawing detail = ahead != sectionsAhead.end() ? std::move(ahead->second)
                                                                     : sectionDetailDrawing(document, *p.view, c.label, p.paper.empty() ? spec.paper : p.paper);
          if (ahead != sectionsAhead.end()) sectionsAhead.erase(ahead);
          if (!detail.problem.empty()) break;
          c.name = p.name = detail.name;
          p.view.reset();
          p.made = std::move(detail.view);
          p.scale = detail.scale;
          p.paper = detail.paper;
          p.scaleKind.clear(), p.scaleGiven = false;
          break;
        }
      const ConstructionSheet sheet = constructionSheet(p.name);
      if (isFloorPlan(p)) {
        storeyPlans.push_back(*p.view);
        const std::string storey = storeyOfPlan(p);
        // Lane plandetail: the storey's 平面詳細図, on a paper of its own when the set's does not hold it (PlanDetails.h).
        const std::string detailName = planDetailTitle(storey);
        bool detailGiven = false;
        const double detailScale = sheetScaleFor(chosenScales, "plan_detail", detailName, spec.scale, &detailGiven);
        const auto ahead = plansAhead.find(p.view->title);  // lane drawspeed1
        std::vector<PlanDetailSheet> detailSheets =
            ahead != plansAhead.end() ? std::move(ahead->second) : planDetailSheets(document, withCuts(*p.view), detailName, detailScale, spec.paper);
        if (ahead != plansAhead.end()) plansAhead.erase(ahead);
        for (PlanDetailSheet& d : detailSheets) {
          Planned q{d.name, std::nullopt, std::nullopt, {}, std::move(d.view), detailScale};
          q.scaleKind = "plan_detail";
          q.chosenScale = detailScale;
          q.scaleGiven = detailGiven;
          q.paper = d.paper;
          kept.push_back(std::move(q));
        }
        const std::string name = ceilingPlanTitle(storey);
        Planned c{name, ceilingPlanSpec(document, *p.view, name), std::nullopt, {}};
        c.view->workInFull = true;  // lane sitefix2
        c.beside = ceilingPlanTables(document, *c.view);
        c.scaleKind = scaleKindOf(*c.view);
        c.chosenScale = sheetScaleFor(chosenScales, c.scaleKind, name, spec.scale, &c.scaleGiven);
        c.scale = c.chosenScale;
        c.scaleGroup = "天井伏図";
        kept.push_back(std::move(c));
      }
      if (!sheet.in) {
        notConstruction.push_back({p.name, sheet.reason});
        continue;
      }
      if (p.view) p.view->roadSlant.reset(), p.view->heightEnvelope.clear();
      if (p.view && p.view->columnJoints) p.view->workInFull = true;  // lane sitefix3 (C-4)
      if (p.view && p.view->kind == draw::ViewKind::Elevation) p.view->outerParts = true;  // lane elevparts1
      // A table beside a drawing of another discipline (the 機器表 by the 断熱範囲図) goes to its own discipline's sheets.
      for (auto t = p.beside.begin(); t != p.beside.end();) {
        const ConstructionSheet its = constructionSheet(t->title);
        if (its.order / 1000 == sheet.order / 1000 && its.in) {
          ++t;
          continue;
        }
        if (its.in) tablesApart.push_back(Planned{t->title, std::nullopt, std::move(*t), {}});
        else notConstruction.push_back({t->title, its.reason});
        t = p.beside.erase(t);
      }
      kept.push_back(std::move(p));
    }
    for (JoineryKeyPlan& plan : keyPlansAhead ? std::move(*keyPlansAhead) : joineryKeyPlans(document, storeyPlans, spec.paper)) {  // lane workdraw1
      Planned key{plan.name, std::nullopt, std::nullopt, {}, std::move(plan.view), plan.scale};
      key.scaleGroup = "建具キープラン";
      kept.push_back(std::move(key));
    }
    std::vector<AirPlanSheet> airSheets = airAhead ? std::move(*airAhead) : airPlans(document, storeyPlans, spec.paper, airScale);  // lane refcompare5
    const bool airTable = !airSheets.empty();
    for (AirPlanSheet& a : airSheets) {
      Planned air{a.name, std::nullopt, std::nullopt, {}, std::move(a.view), a.scale};
      air.scaleGroup = "換気・空調図";
      kept.push_back(std::move(air));
    }
    if (airTable)
      if (draw::Table table = airDeviceTable(document); !table.rows.empty()) kept.push_back(Planned{table.title, std::nullopt, std::move(table), {}});
    for (InteriorDetailSheet& e : interiorsAhead ? std::move(*interiorsAhead) : interiorDetailSheets(document, spec.paper)) {  // lane interior1
      Planned walls{e.name, std::nullopt, std::nullopt, {}, std::move(e.view), e.scale};
      walls.paper = e.paper;
      kept.push_back(std::move(walls));
    }
    for (JoineryElevationSheet& j : joineryAhead ? std::move(*joineryAhead) : joineryElevationSheets(document, spec.paper))  // lane refcompare4
      kept.push_back(Planned{j.name, std::nullopt, std::nullopt, {}, std::move(j.view), j.scale});
    std::vector<std::string> undrawnFurnishings;
    for (FurnishingSheet& f : furnishingSheets(document, spec.paper, &undrawnFurnishings)) kept.push_back(Planned{f.name, std::nullopt, std::nullopt, {}, std::move(f.view), f.scale});  // lane furniture1
    // Lane codereview3: with no 造作 that could be drawn there is no sheet to say so on: on the 造作表 as well.
    if (draw::Table table = furnishingTable(document); !table.rows.empty()) {
      std::string undrawn;
      for (const auto& u : undrawnFurnishings) undrawn += (undrawn.empty() ? "" : "・") + u;
      if (!undrawn.empty()) table.notes.push_back("要確認：図に描けなかった造作：" + undrawn + "。");
      kept.push_back(Planned{table.title, std::nullopt, std::move(table), {}});
    }
    if (!details.empty()) {  // lane exterior1
      draw::Table table = partialDetailTable(details);
      for (PartialDetail& d : details) kept.push_back(Planned{d.name, std::nullopt, std::nullopt, {}, std::move(d.view), d.scale});
      kept.push_back(Planned{table.title, std::nullopt, std::move(table), {}});
    }
    for (draw::Table table : {heightTable(document), floorChangeTable(document)})  // lane detailrest1
      if (!table.rows.empty()) kept.push_back(Planned{table.title, std::nullopt, table, {}});
    for (Planned& t : tablesApart)
      if (std::none_of(kept.begin(), kept.end(), [&](const Planned& q) { return q.name == t.name; })) kept.push_back(std::move(t));
    if (airTable)  // lane refcompare5: the openings to the outside once, in the 換気・空調 機器表
      for (Planned& q : kept) {
        if (q.table && q.table->title == "機器表") withoutAirRows(*q.table);
        for (draw::Table& t : q.beside)
          if (t.title == "機器表") withoutAirRows(t);
      }
    if (hasRoofs(document)) {  // docs/lanes/roofspec.md
      Planned roof{kRoofPlanTitle, roofPlanSpec(document), std::nullopt, {}};
      roof.scaleKind = scaleKindOf(*roof.view);
      roof.chosenScale = sheetScaleFor(chosenScales, roof.scaleKind, roof.name, spec.scale, &roof.scaleGiven);
      roof.scale = roof.chosenScale;
      kept.push_back(std::move(roof));
    }
    if (hasExteriorPlan(document)) {  // lane exterior1
      Planned plan{kExteriorPlanTitle, exteriorPlanSpec(), std::nullopt, {}};
      if (draw::Table table = exteriorTable(document); !table.rows.empty()) plan.beside.push_back(std::move(table));
      for (draw::Table& table : exteriorDrainageTables(document)) plan.beside.push_back(std::move(table));  // lane refcompare5
      for (draw::Table table : {exteriorDeviceTable(document), exteriorGroundTable(document)})  // lane exterior3
        if (!table.rows.empty()) plan.beside.push_back(std::move(table));
      plan.scaleKind = scaleKindOf(*plan.view);
      plan.chosenScale = sheetScaleFor(chosenScales, plan.scaleKind, plan.name, spec.scale, &plan.scaleGiven);
      plan.scale = plan.chosenScale;
      kept.push_back(std::move(plan));
      for (ExteriorSectionSheet& s : exteriorAhead ? std::move(*exteriorAhead) : exteriorSectionSheets(document))  // lane detailrest2
        kept.push_back(Planned{s.name, std::nullopt, std::nullopt, {}, std::move(s.view), s.scale});
      for (ExteriorSectionSheet& s : exteriorPavingSheets(document))  // lane exterior3
        kept.push_back(Planned{s.name, std::nullopt, std::nullopt, {}, std::move(s.view), s.scale});
    }
    {
      std::vector<std::string> names;  // what the 特記仕様書 may point to: the set's sheets and the tables on them
      for (const Planned& p : kept) {
        names.push_back(p.name);
        if (p.table) names.push_back(p.table->title);
        for (const draw::Table& t : p.beside) names.push_back(t.title);
      }
      if (draw::Table words = specSheetTable(document, names); !words.rows.empty()) {
        // Lane drawpolish3 (例題E〜N 特記仕様書「ガス … 詳しくは 計画概要」 where the 計画概要 has no such row): a pointer to one of
        // these two only where the table says something of the item.
        const std::string dot = "・";
        for (auto& row : words.rows) {
          if (row.size() < 4 || row[3].empty()) continue;
          std::string left;
          for (std::size_t at = 0; at <= row[3].size();) {
            const std::size_t next = std::min(row[3].find(dot, at), row[3].size());
            const std::string name = row[3].substr(at, next - at);
            at = next + dot.size();
            if (name == "計画概要" || name == "仕様表") {
              const auto tells = [&](const draw::Table& t) {
                if (t.title.rfind(name, 0) != 0) return false;
                return std::any_of(t.rows.begin(), t.rows.end(), [&](const auto& r) {
                  return std::any_of(r.begin(), r.end(), [&](const std::string& cell) {
                    return cell.find(row[1]) != std::string::npos || (!row[2].empty() && row[2] != "未入力" && cell.find(row[2]) != std::string::npos);
                  });
                });
              };
              if (std::none_of(kept.begin(), kept.end(), [&](const Planned& p) {
                    return (p.table && tells(*p.table)) || std::any_of(p.beside.begin(), p.beside.end(), tells);
                  }))
                continue;
            }
            left += (left.empty() ? "" : dot) + name;
          }
          row[3] = left;
        }
        kept.push_back(Planned{kSpecSheetTitle, std::nullopt, std::move(words), {}});
      }
    }
    {  // Lane sitefix1: what does not fit when built as drawn, on the sheets it is read on (the views' own: Drawing.cpp).
      const std::vector<SiteFit> fits = siteFits(document);
      for (Planned& p : kept) {
        if (p.made && !p.table && p.name.find("基礎の断面") != std::string::npos)  // lane drawpolish4
          for (std::string& note : siteFitNotes(fits, p.name))
            if (auto& all = p.made->calculationNotes; std::find(all.begin(), all.end(), note) == all.end()) all.push_back(std::move(note));
        if (!p.table) continue;
        // Lane drawpolish3: its section is not in this set (the 部分詳細図 has the parts): no note about how it is drawn.
        if (p.table->title.rfind("外壁・屋根の構成", 0) == 0 && !p.view && !p.made) {
          const std::string cut = "断面は構造詳細図（外壁・軒先の断面）（1:20）。";  // lane drawpolish4: nor to that section
          for (std::string& n : p.table->notes)
            if (const auto at = n.find(cut); at != std::string::npos) n.replace(at, cut.size(), "断面は部分詳細図（軒先）。");
          p.table->notes.erase(std::remove_if(p.table->notes.begin(), p.table->notes.end(),
                                              [](const std::string& n) { return n.rfind("断面はモデルの外壁と屋根を", 0) == 0; }),
                               p.table->notes.end());
        }
        for (std::string& note : siteFitNotes(fits, p.table->title)) p.table->notes.push_back(std::move(note));
        // Lane drawpolish4 (大工の目, 例題E 「910×28 数 77」): the boards counted are the frame's cells, not sheets to order.
        if (p.table->title == "使用構造材料一覧表" &&
            std::any_of(p.table->rows.begin(), p.table->rows.end(), [](const auto& r) { return !r.empty() && r[0].find("床下地合板") != std::string::npos; }))
          p.table->notes.push_back("床下地合板の数は、架構の割りの区画ごとに数えた数です。3×6 判などの板の枚数ではありません（発注の枚数は、割付を決めてから拾います）。");
        if (p.table->title == "使用構造材料一覧表")  // lane drawreview5: it counts the 間柱 too
          if (std::string note = innerStudsNote(document); !note.empty()) p.table->notes.push_back(std::move(note));
        if (p.table->title == kBuildUpTableTitle)
          if (std::string note = waterproofSheetNote(document); !note.empty()) p.table->notes.push_back(std::move(note));
      }
    }
    std::stable_sort(kept.begin(), kept.end(),
                     [](const Planned& a, const Planned& b) { return constructionSheet(a.name).order < constructionSheet(b.name).order; });
    planned = std::move(kept);
  }
  if (construction) {  // Lane sitefix3: no pointer to a sheet left out (B-1), the 品番 always (B-10), the stamp says where the rest is (B-2)
    for (const Planned& p : planned) {
      workNames.push_back(p.name);
      if (p.table) workNames.push_back(p.table->title);
      for (const draw::Table& t : p.beside) workNames.push_back(t.title);
    }
    for (Planned& p : planned) {
      if (p.table && p.table->title == "建具表") joineryForWork(document, *p.table);
      if (p.table && p.table->title == "外部仕上表") exteriorFinishForWork(document, *p.table);  // lane refcompare4
      if (p.table && p.table->title == "仕上げ表") roomFinishForWork(document, *p.table);  // lane refcompare5
      for (draw::Table& t : p.beside)
        if (t.title == "外部仕上表") exteriorFinishForWork(document, t);
      if (p.table) withinWorkSet(*p.table, workNames);
      for (draw::Table& t : p.beside) withinWorkSet(t, workNames);
      if (p.made) withinWorkSet(*p.made, workNames);
    }
  }
  const bool fixedPaper = spec.paper != "auto";
  std::map<std::string, std::vector<std::string>> joined;  // lane plainset1: a sheet of several tables, and each one's own name
  const auto joinName = [&](std::size_t pi) {
    std::vector<std::string> on = joined.count(planned[pi].name) ? joined[planned[pi].name] : std::vector<std::string>{planned[pi].name};
    on.push_back(planned[pi + 1].name);
    planned[pi].name += "・" + planned[pi + 1].name;
    joined[planned[pi].name] = std::move(on);
  };
  const auto partsNamed = [&](const std::string& name) {
    const auto at = joined.find(name);
    return at == joined.end() ? std::vector<std::string>{name} : at->second;
  };
  std::vector<std::pair<std::string, std::string>> repeated;  // lane plainset1: a sheet not said twice, and where it is said
  // Lane plainset1: the tables with what the drawings do not print of them (what is open, its state): the office's paper is made of these.
  std::map<std::string, draw::Table> wholeTables;
  // Lane plainset1 (PlainSet.h; the owner's 2027-01「普通の図面に」): the application's sets in the order an ordinary set has, and
  // nothing said on two sheets of the 提出用 (施行規則 第1条の3 第6項).
  if (!construction && !spec.tablesWithPlan) {
    const auto planOf = [&](const std::string& words) {
      return std::find_if(planned.begin(), planned.end(), [&](const Planned& q) { return q.name.find(words) != std::string::npos; });
    };
    // The tables beside the 断熱範囲図 (the same three on each) among the tables of their kind.
    if (fixedPaper) {
      std::vector<Planned> apart;
      for (Planned& p : planned) {
        if (!p.view || !p.view->insulation) continue;
        for (draw::Table& t : p.beside)
          if (std::none_of(apart.begin(), apart.end(), [&](const Planned& q) { return q.name == t.title; }) && planOf(t.title) == planned.end())
            apart.push_back(Planned{t.title, std::nullopt, t, {}});
        p.beside.clear();
      }
      for (Planned& p : apart) planned.push_back(std::move(p));
    }
    // The 地盤面算定表 is the place of the ground's heights: not again beside the 配置図.
    if (planOf("地盤面算出表") != planned.end())
      for (Planned& p : planned)
        if (p.view && p.view->kind == draw::ViewKind::SitePlan) p.groundTableApart = true;
    if (submitting) {
      const auto drop = [&](std::vector<Planned>::iterator at, const std::string& where) {
        leftOutSheets.push_back({at->name, "同じ内容が「" + where + "」にある（施行規則 第1条の3 第6項）", {}});
        repeated.push_back({at->name, where});
        planned.erase(at);
      };
      for (const RepeatedSheet& r : repeatedSheets()) {
        std::string where;
        bool all = true;
        for (const std::string& other : r.saidIn) {
          if (planOf(other) == planned.end() && std::none_of(planned.begin(), planned.end(), [&](const Planned& q) {
                return std::any_of(q.beside.begin(), q.beside.end(), [&](const draw::Table& t) { return t.title.rfind(other, 0) == 0; });
              }))
            all = false;
          where += (where.empty() ? "" : "・") + other;
        }
        if (!all) continue;
        for (auto at = planned.begin(); at != planned.end();) {
          if (at->name.rfind(r.name, 0) != 0 || at->view || at->made) {
            ++at;
            continue;
          }
          const auto index = at - planned.begin();
          drop(at, where);
          at = planned.begin() + index;
        }
        for (Planned& p : planned)  // (beside a drawing: the 矩計図's)
          for (auto t = p.beside.begin(); t != p.beside.end();) {
            if (t->title.rfind(r.name, 0) != 0) {
              ++t;
              continue;
            }
            leftOutSheets.push_back({t->title, "同じ内容が「" + where + "」にある（施行規則 第1条の3 第6項）", {}});
            repeated.push_back({t->title, where});
            t = p.beside.erase(t);
          }
      }
      // The foundation's bars beside its section, when the 基礎・地盤説明書 has each of them.
      if (const auto ground = planOf("基礎・地盤説明書"); ground != planned.end() && ground->table) {
        const draw::Table said = *ground->table;
        for (Planned& p : planned)
          for (auto t = p.beside.begin(); t != p.beside.end();) {
            if (t->title.rfind("基礎の配筋表", 0) != 0 || !saidBy(*t, said)) {
              ++t;
              continue;
            }
            leftOutSheets.push_back({t->title, "同じ内容が「基礎・地盤説明書」にある（施行規則 第1条の3 第6項）", {}});
            repeated.push_back({t->title, "基礎・地盤説明書"});
            t = p.beside.erase(t);
          }
      }
      std::map<std::string, const draw::Table*> tables;
      for (const Planned& p : planned) {
        if (p.table) tables[p.table->title] = &*p.table;
        for (const draw::Table& t : p.beside) tables[t.title] = &t;
      }
      for (Planned& p : planned)
        if (p.table && p.table->title == "仕様表") {
          draw::Table whole = *p.table;
          withoutRepeatedRows(whole, tables);
          p.table = std::move(whole);
        }
      for (Planned& p : planned) {
        if (plainSheet(p.name).discipline == 'F') continue;
        if (p.table) wholeTables[p.table->title] = *p.table;
        for (const draw::Table& t : p.beside) wholeTables[t.title] = t;
        if (p.table) asPlainTable(*p.table);
        for (draw::Table& t : p.beside) asPlainTable(t);
        if (p.made && p.made->siteGroundTable) asPlainTable(*p.made->siteGroundTable);
        // What named a sheet not said twice names the one that says it.
        const auto there = [&](std::string& text) {
          for (const auto& [name, where] : repeated)
            for (std::size_t at = text.find(name); at != std::string::npos; at = text.find(name, at + where.size())) text.replace(at, name.size(), where);
        };
        const auto inTable = [&](draw::Table& t) {
          for (auto& row : t.rows)
            for (std::string& cell : row) there(cell);
          for (std::string& n : t.notes) there(n);
        };
        if (p.table) inTable(*p.table);
        for (draw::Table& t : p.beside) inTable(t);
      }
    }
    std::stable_sort(planned.begin(), planned.end(), [](const Planned& a, const Planned& b) { return plainSheet(a.name).order < plainSheet(b.name).order; });
    for (Planned& p : planned)
      if (p.made && (p.name.find("見付面積算定図") != std::string::npos || p.name.find("求積図") != std::string::npos)) plainNotes(p.made->calculationNotes, p.made->leftOutWords);
  }
  std::optional<draw::Table> clashTable;  // lane plainset1: a check of the office's (「配管と構造の当たり」), not a drawing
  if (construction && fixedPaper) {
    for (auto p = planned.begin(); p != planned.end();) {
      if (p->table && !p->view && !p->made && p->beside.empty() && p->table->title == kPipeClashTitle) {
        clashTable = std::move(*p->table);
        p = planned.erase(p);
      } else {
        ++p;
      }
    }
    for (Planned& p : planned) {
      const auto plain = [&](draw::Table& t) {
        if (t.title.rfind(kSpecSheetTitle, 0) == 0) return;
        wholeTables[t.title] = t;
        asPlainTable(t);
      };
      if (p.table) plain(*p.table);
      for (draw::Table& t : p.beside) plain(t);
    }
  }
  if (fixedPaper && !spec.tablesWithPlan)  // lane plainset1: the schedules as small as an ordinary set's (the forms keep theirs)
    for (Planned& p : planned) {
      if (plainSheet(p.name).discipline == 'F') continue;
      if (p.table) p.table->closeRows = true;
      for (draw::Table& t : p.beside) t.closeRows = true;
      if (p.made && p.made->siteGroundTable) p.made->siteGroundTable->closeRows = true;
    }
  if (only && std::none_of(planned.begin(), planned.end(), [&](const Planned& p) { return p.name == only->name; }))  // lane plainset1: asked for as the sheet writes its name
    for (const Planned& p : planned)
      if (shownSheetWords(p.name) == only->name) {
        only->name = p.name;
        break;
      }
  if (only && std::none_of(planned.begin(), planned.end(), [&](const Planned& p) { return p.name == only->name; })) return giveUp();
  laps("the rest planned (tables, 伏図, 軸組図, details)");
  {  // Lane perfdrawings3: the hidden lines of the drawings laid out below (as viewAt asks for them), on several cores.
    std::vector<draw::ViewSpec> toLay;
    for (const Planned& p : planned)
      if (p.view && !preparedEarly.count(p.view->title)) toLay.push_back(viewAtScale(*p.view, p.scale > 0 ? p.scale : spec.scale));
    draw::prepareHiddenLines(document, toLay);
  }
  laps("the rest of the views");
  DrawingSet out;
  out.purpose = spec.purpose;  // lane ceiling1
  out.leftOutSheets = leftOutSheets;  // lane oneanswer1
  out.windAreas = windAreas;  // lane draw6
  std::vector<draw::Sheet> sheets;
  std::vector<std::string> names;
  std::vector<bool> tableOnly;
  // docs/378 (A8-9): on a fixed paper (the permit set's A3), what does not fit is made to: a table in pages, the
  // tables beside a drawing on sheets of their own after it, a drawing alone at the next smaller scale (1.5, 2, 3
  // times; the scale is written on the sheet as ever). "auto" keeps each sheet on the smallest paper that holds it.
  // docs/378: the tables already put on sheets of their own (the same table beside several drawings goes once).
  std::set<std::string> apartTables;
  std::set<std::string> onlyApartNames;  // lane perfdrawings2
  std::set<std::string> movedNames;      // lane drawpolish2: the tables' own sheets made below
  const std::string kCeilingWord = "天井伏図";
  const auto contains = [](const std::string& name, const std::string& words) { return name.find(words) != std::string::npos; };
  const auto signature = [](const draw::Table& t) {
    std::string s = t.title + '';
    for (const auto& h : t.headers) s += h + '';
    for (const auto& row : t.rows) {
      s += '';
      for (const auto& c : row) s += c + '';
    }
    for (const auto& n : t.notes) s += '' + n;
    return s;
  };
  // Lane drawlabels (docs/453 D-19「数行の表を別の紙に」): the marks are the whole model's (a member has one mark on every
  // drawing, lane drawmarks MK-3), so the 部材符号表 that do not fit beside their drawings go into one table of the
  // whole set, after the last drawing that has one, not each on a sheet of its own (例題G: 16 sheets of a few rows).
  const std::string kAllMarks = "部材符号表";
  // Lane readfix (見直し 2): a sheet pointed at by its name is given with its 図番: the room for it kept in this first
  // layout, the number put in the second (sheetNumbersIn), when the sheets are numbered.
  const std::string kSheetNumberRoom = "（図番0000）";
  {
    std::vector<std::string> sheetNames;
    for (const Planned& q : planned)
      if (!q.name.empty()) sheetNames.push_back(q.name);
    for (const Planned& q : planned)  // lane permitread2: beside its section, moved to a sheet of its own on the fixed paper
      for (const draw::Table& t : q.beside)
        if (!construction && fixedPaper && t.title == "外壁・屋根の構成") sheetNames.push_back(t.title);
    if (construction)  // lane drawpolish3: a table on a drawing's sheet (断熱仕様表), a drawing of each storey (耐力壁配置図)
      for (const Planned& q : planned) {
        if (q.table) sheetNames.push_back(q.table->title);
        for (const draw::Table& t : q.beside)
          if (t.title.rfind("部材符号表", 0) != 0) sheetNames.push_back(t.title);
        if (const auto open = q.name.rfind("（"); open != std::string::npos && open > 0) sheetNames.push_back(q.name.substr(0, open));
      }
    std::sort(sheetNames.begin(), sheetNames.end(), [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
    const std::string dot = "・";
    const auto pointed = [&](const std::string& cell) {
      std::string out;
      for (std::size_t at = 0; at < cell.size();) {
        const auto name = std::find_if(sheetNames.begin(), sheetNames.end(), [&](const std::string& n) {
          return cell.compare(at, n.size(), n) == 0 && (at + n.size() == cell.size() || cell.compare(at + n.size(), dot.size(), dot) == 0);
        });
        if (name != sheetNames.end()) {
          out += *name + kSheetNumberRoom;
          at += name->size();
        } else {
          const std::size_t next = cell.find(dot, at);
          if (next == std::string::npos) return out + cell.substr(at);
          out += cell.substr(at, next - at);
          at = next;
        }
        if (at < cell.size()) out += dot, at += dot.size();
      }
      return out;
    };
    const auto pointAll = [&](draw::Table& t) {
      const auto column = static_cast<std::size_t>(std::find(t.headers.begin(), t.headers.end(), "詳しくは") - t.headers.begin());
      if (column == t.headers.size()) return;
      for (auto& row : t.rows)
        if (column < row.size()) row[column] = pointed(row[column]);
    };
    for (Planned& q : planned) {
      if (q.table) pointAll(*q.table);
      for (draw::Table& t : q.beside) pointAll(t);
    }
  }
  {
    std::size_t last = planned.size();
    for (std::size_t k = 0; k < planned.size(); ++k)
      for (const draw::Table& t : planned[k].beside)
        if (t.title.rfind(kAllMarks + "（", 0) == 0) last = k;
    if (fixedPaper && last < planned.size() &&
        std::none_of(planned.begin(), planned.end(), [&](const Planned& q) { return q.name == kAllMarks; })) {
      draw::Table all;
      all.title = kAllMarks;
      all.notes.push_back("伏図・軸組図に符号を書いた材だけの表（図に描かない面材・材は入らない）。本数は建物全体の同じ符号の材の数。全部の数は使用構造材料一覧表。");
      Planned marks{kAllMarks, std::nullopt, all, {}};
      // Lane submitset: kept only when every drawing whose marks it holds is.
      marks.keepOnly = true;
      for (const Planned& q : planned)
        for (const draw::Table& t : q.beside)
          if (t.title.rfind(kAllMarks + "（", 0) == 0 && !q.keepOnly) marks.keepOnly = false;
      if (marks.keepOnly) marks.keepBasis = "伏図・軸組図の部材符号表";
      planned.insert(planned.begin() + static_cast<std::ptrdiff_t>(last) + 1, std::move(marks));
    }
  }
  // docs/406 その 30: what does not fit when built as drawn, on the other sets' tables too (the construction set's: above; the
  // drawings' own: Drawing.cpp). What no sheet of the set is the place of is said on the 仕様表.
  if (!construction) {
    std::vector<SiteFit> fits = siteFits(document);
    fits.erase(std::remove_if(fits.begin(), fits.end(), [](const SiteFit& f) { return f.workOnly; }), fits.end());  // lane examplefix2
    std::vector<std::string> names;
    draw::Table* rest = nullptr;
    const auto told = [&](std::vector<std::string>& list, std::vector<std::string> notes) {
      if (submitting) submittedList(notes);
      for (std::string& note : notes)
        if (std::find(list.begin(), list.end(), note) == list.end()) list.push_back(std::move(note));
    };
    for (Planned& p : planned) {
      names.push_back(p.name);
      // Lane plainset1: what does not fit is for the office's paper, not printed on the 提出用.
      const bool aside = submitting && fixedPaper;
      if (p.made && p.name.find("基礎の断面") != std::string::npos) told(aside ? p.made->leftOutWords : p.made->calculationNotes, siteFitNotes(fits, p.name));
      const auto table = [&](draw::Table& t) {
        if (t.title.rfind(kAllMarks, 0) == 0) return;  // the whole one's: below, with its rows
        if (t.title.rfind("矩計図", 0) == 0) return;  // the drawing beside it says them
        names.push_back(t.title);
        told(aside ? t.leftOutWords : t.notes, siteFitNotes(fits, t.title));
      };
      if (p.table) table(*p.table);
      for (draw::Table& t : p.beside) table(t);
      if (p.table && (p.table->title == "仕様表" || (!rest && p.table->title == "計画概要"))) rest = &*p.table;
    }
    if (rest) told(submitting && fixedPaper ? rest->leftOutWords : rest->notes, siteFitNotesLeft(fits, names));
  }
  for (Planned& p : planned) {  // lane stdspec1: the drawings' own: finishView
    if (p.table) noteStandardValues(document, *p.table);
    for (draw::Table& t : p.beside) noteStandardValues(document, t);
    if (p.made) noteStandardValues(document, *p.made);
  }
  const auto allMarksTable = [&]() -> draw::Table* {
    for (Planned& q : planned)
      if (q.name == kAllMarks && q.table && !q.view && !q.made) return &*q.table;
    return nullptr;
  };
  for (std::size_t pi = 0; pi < planned.size(); ++pi) {
    // Lane drawlabels (D-19): the whole set's 部材符号表, its rows by symbol; none: no sheet.
    if (planned[pi].name == kAllMarks && planned[pi].table && !planned[pi].view && !planned[pi].made) {
      draw::Table& all = *planned[pi].table;
      if (all.rows.empty()) {
        planned.erase(planned.begin() + static_cast<std::ptrdiff_t>(pi));
        --pi;
        continue;
      }
      // Lane drawpolish4: the timbers that do not fit at the length the table gives.
      for (std::string& note : siteFitNotes(siteFits(document), kAllMarks))
        if (std::find(all.notes.begin(), all.notes.end(), note) == all.notes.end()) all.notes.push_back(std::move(note));
      if (construction)  // lane drawreview5: the 間柱 counted are not the inner walls'
        if (std::string note = innerStudsNote(document); !note.empty()) all.notes.push_back(std::move(note));
      const auto split = [](const std::string& s) {
        std::size_t i = 0;
        while (i < s.size() && std::isalpha(static_cast<unsigned char>(s[i]))) ++i;
        std::size_t j = i;
        while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j]))) ++j;
        return std::make_tuple(s.substr(0, i), j > i ? std::stoi(s.substr(i, j - i)) : 0, s.substr(j));
      };
      completeMemberMarks(document, all);  // lane precut1; lanes housefix1, drawreview5: every set, not the 実施図 only
      std::stable_sort(all.rows.begin(), all.rows.end(), [&](const auto& a, const auto& b) { return split(a[0]) < split(b[0]); });
    }
    if (fixedPaper && planned[pi].table && !planned[pi].view && !planned[pi].made) {
      draw::SheetSpec pageSpec;
      pageSpec.paper = spec.paper;
      auto pages = draw::fitTable(*planned[pi].table, pageSpec);
      if (pages.size() > 1) {
        std::vector<Planned> split;
        // Lane refbuild1: a narrow table in columns side by side, where that takes fewer sheets (部材符号表: a third of the A3's width).
        if (auto sheets = draw::fitTableColumns(*planned[pi].table, pageSpec, pages.size()); !sheets.empty() && planned[pi].beside.empty()) {
          for (auto& columns : sheets) {
            split.push_back({columns.front().title, std::nullopt, columns.front(), {columns.begin() + 1, columns.end()}});
            split.back().keepOnly = planned[pi].keepOnly;
            split.back().keepBasis = planned[pi].keepBasis;
          }
        } else
        for (auto& page : pages) {
          split.push_back({page.title, std::nullopt, page, {}});
          split.back().keepOnly = planned[pi].keepOnly;  // lane submitset
          split.back().keepBasis = planned[pi].keepBasis;
        }
        planned.erase(planned.begin() + static_cast<std::ptrdiff_t>(pi));
        planned.insert(planned.begin() + static_cast<std::ptrdiff_t>(pi), split.begin(), split.end());
      } else if (pages.size() == 1) {
        planned[pi].table = std::move(pages.front());  // lane readfix: on one sheet with its long cells in lines
        // Lane drawpolish3: the construction set's small tables next to each other, of one discipline, on one sheet as far as
        // they fit it (天井仕上表 and 天井の器具表, 種類の表 and 造作表: a sheet each of a few rows): the names under 26 letters,
        // as the title block writes them.
        const auto small = [&](const Planned& q) { return q.table && !q.view && !q.made && q.name != kAllMarks && q.beside.empty(); };
        const auto letters = [](const std::string& s) {
          return std::count_if(s.begin(), s.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; });
        };
        // Lane plainset1: the application's sets too: the short tables of one kind (PlainSet.h: group) and a long one's last page
        // with the next, as far as they fit the paper.
        if (!construction && !spec.tablesWithPlan && small(planned[pi]) && !plainSheet(planned[pi].name).group.empty()) {
          const std::string group = plainSheet(planned[pi].name).group;
          std::vector<draw::Table> together{*planned[pi].table};
          while (pi + 1 < planned.size() && small(planned[pi + 1]) && together.size() < 5 && plainSheet(planned[pi + 1].name).group == group &&
                 planned[pi + 1].keepOnly == planned[pi].keepOnly) {
            auto next = draw::fitTable(*planned[pi + 1].table, pageSpec);
            if (next.empty()) break;
            if (next.size() > 1) break;  // a long one begins on a sheet of its own
            together.push_back(next.front());
            const auto both = draw::tablesSheet(together, pageSpec);
            if (!both || both->overflows) break;
            joinName(pi);
            planned[pi].beside.push_back(std::move(next.front()));
            planned.erase(planned.begin() + static_cast<std::ptrdiff_t>(pi) + 1);
          }
        }
        if (construction && small(planned[pi]) && planned[pi].name.rfind(kSpecSheetTitle, 0) != 0) {
          const char discipline = constructionSheet(planned[pi].name).discipline;
          std::vector<draw::Table> together{*planned[pi].table};
          while (pi + 1 < planned.size() && small(planned[pi + 1]) && together.size() < 4 &&
                 planned[pi + 1].name.rfind(kSpecSheetTitle, 0) != 0 && constructionSheet(planned[pi + 1].name).discipline == discipline &&
                 letters(planned[pi].name + planned[pi + 1].name) < 40) {
            auto next = draw::fitTable(*planned[pi + 1].table, pageSpec);
            if (next.size() != 1) break;
            together.push_back(next.front());
            const auto both = draw::tablesSheet(together, pageSpec);
            if (!both || both->overflows) break;
            joinName(pi);
            planned[pi].beside.push_back(std::move(next.front()));
            planned.erase(planned.begin() + static_cast<std::ptrdiff_t>(pi) + 1);
          }
        }
      }
    }
    Planned p = planned[pi];  // lane draftfix: its road slant may be put apart below
    draw::SheetSpec sheetSpec;
    sheetSpec.scale = p.scale > 0 ? p.scale : spec.scale;
    sheetSpec.paper = p.paper.empty() ? spec.paper : p.paper;  // lane drawmarks (§11)
    sheetSpec.title = spec.title;
    sheetSpec.forSubmission = spec.purpose == "submit";  // lane submitset
    sheetSpec.labelPlacements = placements;  // docs/365
    sheetSpec.labelEdits = labelEdits;  // lane f6
    sheetSpec.title.drawing = p.name;
    Result<draw::Sheet> laid = Result<draw::Sheet>::failure("");
    std::optional<draw::View> named;
    if (p.made) {  // docs/233
      if (!fixedPaper) sheetSpec.paper = "auto";
      named = *p.made;
    }
    // A view made for its scale: the words placed and the hatching drawn for that paper scale (docs/219).
    const auto viewAt = [&](double scale) -> std::optional<draw::View> {
      draw::ViewSpec at = viewAtScale(*p.view, scale);
      // Lane drawreview6 (例題F: 1 階 1:150, 2 階 1:100): a storey's sheet that fits without its cut marks and not with them was
      // put smaller only when laid out again below, after the storeys' scales were made one. (Their numbers are not known yet.)
      if (!p.view->bracingFloor.empty())
        for (const Cut& c : cuts) at.cutMarks.push_back({c.point, c.toward, c.label, spec.prefix + "00"});
      const auto view = draw::makeView(document, at);
      if (!view) {
        out.notes.push_back(p.name + ": " + view.error());
        return std::nullopt;
      }
      // The drawing's own name in its caption; the sheet's (with its tables) in the title block.
      draw::View v = *view;
      finishView(p.name, *p.view, planned[pi].groundTableApart, v);
      return v;
    };
    if (p.view) {
      named = viewAt(sheetSpec.scale);  // lane hfinish: the scale chosen for it
      if (!named) continue;
    }
    if (named) {
      laid = draw::layoutSheetWithTables(*named, p.beside, sheetSpec);
      // docs/378: the tables beside it (and the site ground table drawn with it) to sheets of their own, right after it.
      if (fixedPaper && laid && laid->overflows && (!p.beside.empty() || named->siteGroundTable)) {
        std::vector<Planned> moved;
        // A sheet of its own (once for a table that is beside several drawings), under a name no other sheet has
        // (the drawing may be named after its table).
        const auto apart = [&](const draw::Table& t) {
          // Lane drawlabels (D-19): a 部材符号表 into the set's one, its rows once by symbol (the pitches joined).
          if (t.title.rfind(kAllMarks + "（", 0) == 0)
            if (draw::Table* all = allMarksTable()) {
              if (all->headers.empty()) all->headers = t.headers;
              for (const auto& row : t.rows) {
                auto same = std::find_if(all->rows.begin(), all->rows.end(), [&](const auto& r) { return r[0] == row[0]; });
                if (same == all->rows.end()) {
                  all->rows.push_back(row);
                } else if (row.size() == same->size() && !row.back().empty()) {  // lane housefix1: each pitch once, the closest first
                  std::map<std::pair<double, std::string>, bool> pitches;
                  for (const std::string& cell : {same->back(), row.back()})
                    for (std::size_t at = cell.find('@'); at != std::string::npos;) {
                      const std::size_t next = cell.find('@', at + 1);
                      std::string one = cell.substr(at, next == std::string::npos ? next : next - at);
                      if (const std::size_t dot = one.find("・"); dot != std::string::npos) one = one.substr(0, dot);
                      pitches[{std::strtod(one.c_str() + 1, nullptr), one}] = true;
                      at = next;
                    }
                  std::string words;
                  for (const auto& pitch : pitches) words += (words.empty() ? "" : "・") + pitch.first.second;
                  if (!words.empty()) same->back() = words;
                }
              }
              for (const std::string& n : t.notes)
                if (std::find(all->notes.begin(), all->notes.end(), n) == all->notes.end()) all->notes.push_back(n);
              // Lane readfix (見直し 2): the drawing kept for the second layout too (only this one's was changed: the
              // sheets of the set named 「部材符号表（基礎・土台伏図）」, which is not in it).
              for (draw::View* v : {&*named, planned[pi].made ? &*planned[pi].made : nullptr})
                for (std::size_t k = 0; v && k < v->calculationNotes.size(); ++k)
                  if (std::string& n = v->calculationNotes[k]; true)
                    if (const auto at = n.find("「" + t.title + "」"); at != std::string::npos)
                      n.replace(at, t.title.size() + std::string("「」").size(), "「" + kAllMarks + kSheetNumberRoom + "」");
              return;
            }
          if (!apartTables.insert(signature(t)).second) return;
          // Lane drawpolish2: the construction set's ceiling tables of two storeys or more, one table each with the storey
          // in front (「天井仕上表（1FL）」「天井仕上表（2FL）」 were a sheet each of a few rows).
          if (construction && contains(planned[pi].name, kCeilingWord) &&
              std::count_if(planned.begin(), planned.end(), [&](const Planned& q) { return q.view && contains(q.name, kCeilingWord); }) > 1) {
            const std::string open = "（", close = "）";
            const auto from = t.title.rfind(open);
            if (from != std::string::npos && from > 0 && t.title.size() > from + open.size() + close.size()) {
              const std::string base = t.title.substr(0, from);
              const std::string storey = t.title.substr(from + open.size(), t.title.size() - from - open.size() - close.size());
              draw::Table* all = nullptr;
              for (Planned& q : planned)
                if (q.table && !q.view && !q.made && q.name == base) all = &*q.table;
              if (all && all->headers.size() != t.headers.size() + 1) all = nullptr;
              const bool made = !all;
              draw::Table whole = t;
              if (made) {
                whole.title = base;
                whole.rows.clear();
                whole.headers.insert(whole.headers.begin(), "階");
                if (whole.keyColumns > 0) ++whole.keyColumns;
                all = &whole;
              }
              for (std::vector<std::string> row : t.rows) {
                row.insert(row.begin(), storey);
                all->rows.push_back(std::move(row));
              }
              if (made) {
                moved.push_back(Planned{base, std::nullopt, std::move(whole), {}});
              } else {
                for (const std::string& n : t.notes)
                  if (std::find(all->notes.begin(), all->notes.end(), n) == all->notes.end()) all->notes.push_back(n);
              }
              return;
            }
          }
          // A drawing named after its table (地盤面算出表) is named as the drawing; the table keeps the name.
          if (t.title == planned[pi].name) {
            planned[pi].name += "（図）";
            // Lane readfix (見直し 8): and says so under the drawing (two sheets were both titled 地盤面算出表)
            if (planned[pi].made && planned[pi].made->spec.title == t.title) named->spec.title = planned[pi].made->spec.title = planned[pi].name;
          }
          const auto taken = [&](const std::string& n) {
            return std::any_of(planned.begin(), planned.end(), [&](const Planned& q) { return q.name == n; }) ||
                   std::any_of(moved.begin(), moved.end(), [&](const Planned& q) { return q.name == n; });
          };
          std::string name = t.title;
          for (int k = 2; taken(name); ++k) name = t.title + "（" + std::to_string(k) + "）";
          draw::Table renamed = t;
          renamed.title = name;
          // Lane perfdrawings2 (one sheet asked for): the name a table put apart gets is checked against every sheet's
          // name, the later ones too, which are not planned here: the sheets' count (so every later sheet's number) is
          // the same whatever the name, but a sheet asked for by such a name is given from the whole set.
          if (only && !planKept) onlyApartNames.insert(name);
          moved.push_back(Planned{name, std::nullopt, renamed, {}});
          moved.back().keepOnly = planned[pi].keepOnly && marksOnly(t);  // lane submitset: the marks with their drawing
          if (moved.back().keepOnly) moved.back().keepBasis = planned[pi].keepBasis;
        };
        if (named->siteGroundTable) {
          apart(*named->siteGroundTable);
          named->siteGroundTable.reset();
          planned[pi].groundTableApart = true;
        }
        // Lane refcompare2: the 敷地面積求積図's formulas stay beside its drawing when they fit without the boundary's table.
        std::vector<draw::Table> stay;
        if (p.beside.size() > 1 && p.beside.back().title == detail::kBoundaryTable) {
          stay.assign(p.beside.begin(), p.beside.end() - 1);
          const auto fits = draw::layoutSheetWithTables(*named, stay, sheetSpec);
          if (!fits || fits->overflows) stay.clear();
        }
        for (std::size_t t = stay.size(); t < p.beside.size(); ++t) apart(p.beside[t]);
        planned[pi].beside = stay;
        // Lane drawpolish2: after the last of the drawings read together (the storeys' 天井伏図, the 断熱範囲図 of the storeys and
        // the sections), not between two of them.
        std::size_t after = pi + 1;
        if (construction)
          for (const std::string& words : {kCeilingWord, std::string("断熱範囲図")})
            while (contains(planned[pi].name, words) && after < planned.size() &&
                   (((planned[after].view || planned[after].made) && contains(planned[after].name, words)) || movedNames.count(planned[after].name)))
              ++after;
        for (const Planned& q : moved) movedNames.insert(q.name);
        if (!construction && !spec.tablesWithPlan && plainSheet(planned[pi].name).discipline != 'F') {  // lane plainset1: each in its own place, not before this sheet
          for (Planned& q : moved) {
            std::size_t at = pi + 1;
            const int order = plainSheet(q.name).order;
            while (at < planned.size() && plainSheet(planned[at].name).order <= order) ++at;
            planned.insert(planned.begin() + static_cast<std::ptrdiff_t>(at), std::move(q));
          }
        } else {
          planned.insert(planned.begin() + static_cast<std::ptrdiff_t>(after), moved.begin(), moved.end());
        }
        laid = draw::layoutSheetWithTables(*named, stay, sheetSpec);
      }
      // Lane draftfix (製図レビュー A-1): an elevation that runs off its paper with its road slant keeps its scale (the four
      // elevations read side by side at one scale): the slant goes to a sheet of its own right after it, the same
      // elevation with the slant (道路斜線の検討図, put smaller to fit where it must: it is a study of the heights, not the
      // elevation), and the elevation is drawn without it, saying where it is.
      if (fixedPaper && laid && laid->overflows && p.view && p.view->kind == draw::ViewKind::Elevation && p.view->roadSlant &&
          p.name.rfind(kSlantSheet, 0) != 0) {
        Planned study;
        study.name = kSlantSheet + "（" + p.name.substr(0, p.name.rfind("立面図")) + "から見る）";  // base502: 「（東）」 read as the road's name
        study.view = *p.view;
        study.view->title = study.name;
        study.scaleKind = p.scaleKind;
        study.chosenScale = p.chosenScale;
        study.scale = p.scale;
        planned[pi].view->roadSlant.reset();
        planned[pi].slantSheet = study.name;
        p = planned[pi];
        if (auto without = viewAt(sheetSpec.scale)) {
          named = std::move(without);
          laid = draw::layoutSheetWithTables(*named, planned[pi].beside, sheetSpec);
          planned.insert(planned.begin() + static_cast<std::ptrdiff_t>(pi) + 1, std::move(study));
          if (only && !planKept) onlyApartNames.insert(planned[pi + 1].name);
        }
      }
      // docs/378: a drawing that still runs off, at the next smaller scale: made again for it, so its words are
      // placed where they are clear at that scale.
      // Lane refbuild1: an elevation of the construction set that runs off for the site's far lines (boundary, road) is drawn
      // of the building alone, at its scale; the site's lines are the 配置図's (the application's elevations keep them).
      if (construction && fixedPaper && laid && laid->overflows && p.view && p.view->kind == draw::ViewKind::Elevation && !p.view->withoutSite &&
          p.scaleGroup == "立面図" && document.settings().siteBoundary) {
        planned[pi].view->withoutSite = p.view->withoutSite = true;
        if (auto alone = viewAt(sheetSpec.scale)) {
          auto again = draw::layoutSheetWithTables(*alone, planned[pi].beside, sheetSpec);
          if (again && !again->overflows) {
            named = std::move(alone);
            laid = std::move(again);
          } else {
            planned[pi].view->withoutSite = p.view->withoutSite = false;
          }
        }
      }
      const double base = sheetSpec.scale;
      for (double step : {1.5, 2.0, 2.5, 3.0}) {
        if (!fixedPaper || !laid || !laid->overflows) break;
        // Lane look3: 1:250 (one of sheetScaleChoices) for the site plan, drawn at the largest scale it fits at; the
        // others' steps as before.
        if (step == 2.5 && !(p.view && p.view->kind == draw::ViewKind::SitePlan && std::abs(base * step - 250.0) < 1e-6)) continue;
        sheetSpec.scale = base * step;
        planned[pi].scale = sheetSpec.scale;
        if (p.view) {
          named = viewAt(sheetSpec.scale);
          if (!named) break;
        }
        laid = draw::layoutSheetWithTables(*named, planned[pi].beside, sheetSpec);
      }
      if (!named) continue;
      // Lane drawlabels (docs/453 D-25): a note that says the scale was kept says what was done when it was not (made
      // smaller here, or laid at the scale of the sheets read with it).
      {
        bool told = false;
        for (std::string& note : named->calculationNotes)
          if (const auto at = note.find("縮尺を下げずに "); at != std::string::npos &&
              std::abs(std::atof(note.substr(note.rfind("1:", at) == std::string::npos ? 0 : note.rfind("1:", at) + 2).c_str()) -
                       sheetSpec.scale) > 0.5) {
            char now[96];
            std::snprintf(now, sizeof now, "が、この紙は 1:%.0f に下げて描いています", sheetSpec.scale);
            note.erase(at, std::string("縮尺を下げずに ").size());
            if (const auto end = note.find("つの区画に分けました"); end != std::string::npos)
              note.insert(end + std::string("つの区画に分けました").size(), now);
            told = true;
          }
        if (told) laid = draw::layoutSheetWithTables(*named, planned[pi].beside, sheetSpec);
      }
      // Lane forms2: the 付近見取図 beside it, else (例題H: the 配置図's words take most of the A3) on a sheet of its own after it.
      bool fitted = true;
      laid = withCompanion(*named, planned[pi].beside, p.companion, p.companionScale, sheetSpec, std::move(laid), &fitted);
      if (!fitted && p.companion) {
        Planned map{planned[pi].name.substr(0, planned[pi].name.rfind("）")) + "・" + p.companion->spec.title + "）", std::nullopt,
                    std::nullopt, {}, *p.companion, p.companionScale};
        map.made->spec.title = map.name;
        planned[pi].companion.reset();
        planned[pi].companionScale = 0.0;
        planned.insert(planned.begin() + static_cast<std::ptrdiff_t>(pi) + 1, std::move(map));
        if (only && !planKept) onlyApartNames.insert(planned[pi + 1].name);
      }
    } else if (p.table) {
      if (!fixedPaper) sheetSpec.paper = "auto";
      std::vector<draw::Table> tables{*p.table};
      tables.insert(tables.end(), p.beside.begin(), p.beside.end());  // lane drawpolish3
      laid = draw::tablesSheet(tables, sheetSpec);
    }
    if (!laid) {
      out.notes.push_back(p.name + ": " + laid.error());
      continue;
    }
    sheets.push_back(std::move(*laid));
    for (const std::string& n : sheets.back().notes) out.notes.push_back(planned[pi].name + ": " + n);
    names.push_back(planned[pi].name);
    tableOnly.push_back(!p.view && !p.made);
    if (only) {
      // Lane perfdrawings2: laid out as far as the sheet asked for, the sections a plan marks (their sheet numbers on
      // its cut marks) and the sheets it shares its scale with; the drawings after them are not made.
      if (only->gaveUp) return giveUp();
      if (std::find(names.begin(), names.end(), only->name) == names.end()) continue;
      const Planned* asked = nullptr;
      for (const Planned& q : planned)
        if (q.name == only->name) {
          asked = &q;
          break;
        }
      bool more = false;
      for (std::size_t k = pi + 1; asked && k < planned.size() && !more; ++k) {
        const Planned& q = planned[k];
        if (asked->view && asked->view->kind == draw::ViewKind::Plan &&
            std::any_of(cuts.begin(), cuts.end(), [&](const Cut& c) { return c.name == q.name; }))
          more = true;
        if (!asked->scaleGroup.empty() && q.scaleGroup == asked->scaleGroup) more = true;
        // Lane plainset1: the sheets that may be on one with it, right after it.
        if (k == pi + 1 && fixedPaper && (asked->view || asked->made) && (q.view || q.made) && plainSheet(q.name).order / 10 == plainSheet(asked->name).order / 10) more = true;
      }
      if (!more) break;
    }
  }
  if (only && (only->gaveUp || onlyApartNames.count(only->name) || std::find(names.begin(), names.end(), only->name) == names.end()))
    return giveUp();
  if (sheets.empty()) return R::failure("Nothing to draw: the model is empty");
  laps("first layout");
  // Lane nobori6 (例題N C7): the sheets of one plan at the smallest scale any of them was put at to fit (1:75 for both,
  // not 1:50 and 1:75), laid out so below.
  {
    std::map<std::string, double> groupScale;
    for (const Planned& q : planned)
      if (!q.scaleGroup.empty()) groupScale[q.scaleGroup] = std::max(groupScale[q.scaleGroup], q.scale > 0 ? q.scale : spec.scale);
    for (Planned& q : planned)
      if (!q.scaleGroup.empty()) q.scale = groupScale.at(q.scaleGroup);
    // Lane drawlabels (docs/453 D-25): a framing plan drawn smaller than its scale (1:50, or the one chosen) says so and
    // why, unless a note of its own already gives its scale (例題N's 小屋伏図 at 1:75 with no word).
    for (Planned& q : planned) {
      if (q.scaleKind != "framing" || !q.made || q.chosenScale <= 0 || q.scale <= q.chosenScale + 0.5) continue;
      char now[32];
      std::snprintf(now, sizeof now, "1:%.0f", q.scale);
      if (std::any_of(q.made->calculationNotes.begin(), q.made->calculationNotes.end(),
                      [&](const std::string& n) { return n.find(now) != std::string::npos; }))
        continue;
      char words[256];
      std::snprintf(words, sizeof words, "1:%.0f では %s に入らないため、%s で描いています", q.chosenScale,
                    (q.paper.empty() ? spec.paper : q.paper).c_str(), now);
      q.made->calculationNotes.push_back(std::string(words) + (q.scaleGroup.empty() ? "。" : "（同じ伏図の紙と縮尺をそろえています）。"));
    }
  }
  // Numbers: the list is 01, the drawings 02, 03, ...
  std::vector<std::string> ownNumbers;  // lane ceiling1: the construction set's sheets by discipline (from the third: 02)
  auto number = [&](std::size_t k) {
    if (k >= 2 && k - 2 < ownNumbers.size()) return ownNumbers[k - 2];
    char text[16];
    std::snprintf(text, sizeof text, "%02zu", k);
    return spec.prefix + text;
  };
  // docs/306: with combineViews, the storeys' plans on one sheet and the elevations and sections on
  // another (when they are next to each other in the set and have no tables beside them): which sheet
  // each drawing is on, numbered in order.
  const auto plannedOf = [&](std::size_t i) -> const Planned* {
    for (const Planned& q : planned)
      if (q.name == names[i]) return &q;
    return nullptr;
  };
  const auto groupOf = [&](std::size_t i) {
    const Planned* p = plannedOf(i);
    if (!spec.combineViews || !p || !p->view || p->made || !p->beside.empty()) return 0;
    if (p->view->kind == draw::ViewKind::Plan && p->view->framingPreset.empty()) return 1;
    if (p->view->kind == draw::ViewKind::Elevation || p->view->kind == draw::ViewKind::Section) return 2;
    return 0;
  };
  // Lane look3 (docs/lanes/look3.md): two elevations next to each other in the set on one sheet when both fit it at their
  // scale (the four are at one), with nothing beside them: 南・東, then 北・西. One whose road slant is on a sheet of its own
  // right after it keeps its sheet. The notes of the two are written once, above them.
  std::vector<int> pairOf(names.size(), 0);  // the pair's number, 0: on a sheet of its own
  std::vector<std::vector<std::string>> pairNotes(1);
  const auto elevationView = [&](std::size_t i) -> std::optional<draw::View> {
    const Planned* p = plannedOf(i);
    if (p->made) {  // lane plainset1
      draw::View made = *p->made;
      if (p->groundTableApart) made.siteGroundTable.reset();
      return made;
    }
    draw::ViewSpec v = viewAtScale(*p->view, p->scale > 0 ? p->scale : spec.scale);
    if (v.kind == draw::ViewKind::Plan && v.framingPreset != kCeilingPlanPreset && v.framingPreset != kRoofPlanPreset)
      for (const Cut& c : cuts)  // lane plainset1: as wide as with them (their sheets' numbers are not known yet)
        if (std::find(names.begin(), names.end(), c.name) != names.end()) v.cutMarks.push_back({c.point, c.toward, c.label, "A-00"});
    const auto view = draw::makeView(document, v);
    if (!view) return std::nullopt;
    draw::View named = *view;
    finishView(names[i], *p->view, p->groundTableApart, named);
    return named;
  };
  const auto pairSpec = [&](std::size_t i) {
    const Planned* p = plannedOf(i);
    draw::SheetSpec at;
    at.scale = p->scale > 0 ? p->scale : spec.scale;
    at.paper = "auto";
    at.frame = false;
    at.north = false;
    at.title = spec.title;
    at.title.drawing = names[i];
    at.forSubmission = spec.purpose == "submit";
    at.labelPlacements = placements;
    at.labelEdits = labelEdits;
    return at;
  };
  // Lane plainset1: which drawings next to each other may be on one sheet (「」: on its own): the four elevations, the sections, the
  // 断熱範囲図's plans and its sections, the 見付面積算定図, the storeys' 耐力壁配置図, the 求積図 of the floors and of the building,
  // the details at one scale. How many of them: as many as fit the paper at their scale; none is made smaller for it.
  const auto shareOf = [&](std::size_t i) -> std::string {
    const Planned* p = plannedOf(i);
    if (!p || (!p->view && !p->made) || !p->slantSheet.empty() || !p->paper.empty() || p->companion || p->keepOnly) return {};
    const auto named = [&](const char* words) { return p->name.find(words) != std::string::npos; };
    if (p->made) {
      if (named("見付面積算定図")) return "wind";
      if (named("床面積求積図") || named("建築面積求積図")) return "areas";
      if (named("配管設備の系統図") || named("電気設備の構造詳細図")) return "systems";
      if (!construction && p->name.rfind("構造詳細図（", 0) == 0 && p->beside.empty()) return "details";
      return {};
    }
    if (!p->beside.empty()) return {};
    if (p->view->kind == draw::ViewKind::Elevation) return p->scaleGroup == "立面図" ? "elevations" : "";
    if (p->view->kind == draw::ViewKind::Section) return p->view->insulation ? "insulation sections" : "sections";
    if (p->view->kind == draw::ViewKind::Plan && p->view->insulation) return "insulation plans";
    if (p->view->kind == draw::ViewKind::Plan && !p->view->bracingFloor.empty()) return p->scaleGroup;
    return {};
  };
  const auto mostOnOne = [](const std::string& share) { return share == "details" ? 3 : 4; };
  // Lane plainset1: a drawing as it goes on a sheet with others: the room it has there and the first number of its keys, and its
  // tables (a 求積図's formulas: without their 範囲, whose words are in the notes) under it.
  std::map<std::size_t, std::pair<double, int>> sharedRoom;
  const auto layShared = [&](std::size_t k, draw::View view, draw::SheetSpec at) -> Result<draw::Sheet> {
    view.calculationNotes.clear();  // written once for them together
    if (const auto room = sharedRoom.find(k); room != sharedRoom.end()) at.roomW = room->second.first, at.firstKey = room->second.second;
    at.frame = false;
    at.north = false;
    at.paper = "auto";
    std::vector<draw::Table> tables = plannedOf(k)->beside;
    auto laid = draw::layoutSheetWithTables(view, {}, at);
    if (!laid || tables.empty()) return laid;
    for (draw::Table& t : tables) {
      t.notes.clear();
      if (t.headers.size() == 4 && t.headers[0] == "符号" && t.headers[1] == "範囲") {
        for (auto& row : t.rows) {
          if (row[0].empty()) row[0] = row[1];
          row.erase(row.begin() + 1);
        }
        t.headers.erase(t.headers.begin() + 1);
      }
      const auto under = draw::tablesSheet({t}, at);
      if (!under) return under;
      laid = draw::stackSheets(*laid, *under);
    }
    return laid;
  };
  if (fixedPaper && !spec.combineViews) {
    std::vector<std::optional<draw::View>> views(names.size());
    const auto viewOf = [&](std::size_t k) -> const draw::View* {
      if (!views[k]) {
        auto view = elevationView(k);
        if (!view) return nullptr;
        views[k].emplace(std::move(*view));
      }
      return &*views[k];
    };
    const double paperW = spec.paper == "A4" ? 297.0 : spec.paper == "A2" ? 594.0 : spec.paper == "A1" ? 841.0 : 420.0;
    constexpr double between = 10.0;                 // combineSheets
    const double across = paperW - 30.0 - 16.0 - 2.0;  // inside the frame
    // `run` drawings from `i` on one sheet: the notes above them, or none when they do not fit. Side by side with their margins' long
    // words as keys where they need it; four in two rows; two one over the other.
    const auto together = [&](std::size_t i, std::size_t run) -> std::optional<std::vector<std::string>> {
      std::vector<std::string> notes;
      for (std::size_t k = i; k < i + run; ++k) {
        const draw::View* v = viewOf(k);
        if (!v) return std::nullopt;
        std::vector<std::string> own = v->calculationNotes;
        for (const draw::Table& t : plannedOf(k)->beside) own.insert(own.end(), t.notes.begin(), t.notes.end());
        for (const std::string& n : own)
          if (std::find(notes.begin(), notes.end(), n) == notes.end()) notes.push_back(n);
      }
      const auto lay = [&](std::size_t k, double roomW, int firstKey) {
        sharedRoom[k] = {roomW, firstKey};
        return layShared(k, *viewOf(k), pairSpec(k));
      };
      const auto wide = [](const draw::Sheet& sheet) {
        double x0 = 1e300, x1 = -1e300;
        for (const draw::Item& item : sheet.items)
          for (const gp_Pnt2d& p : draw::itemCorners(item, sheet.scale)) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X());
        return x0 > x1 ? 0.0 : (x1 - x0) / sheet.scale;
      };
      std::vector<double> least;
      for (std::size_t k = i; k < i + run; ++k) {
        const auto one = lay(k, 1.0, 0);
        if (!one) return std::nullopt;
        least.push_back(wide(*one));
      }
      for (std::size_t inRow = run; inRow >= 1; --inRow) {
        if ((run + inRow - 1) / inRow > 2) break;  // two rows at most
        std::vector<double> room;
        for (std::size_t from = 0; from < run && room.size() == from; from += inRow) {
          const std::size_t to = std::min(run, from + inRow);
          double needed = between * static_cast<double>(to - from - 1);
          for (std::size_t k = from; k < to; ++k) needed += least[k];
          if (needed > across) break;
          for (std::size_t k = from; k < to; ++k) room.push_back(least[k] + (across - needed) / static_cast<double>(to - from));
        }
        if (room.size() != run) continue;
        std::vector<std::string> all = notes;
        std::vector<draw::Sheet> some;
        for (std::size_t k = i; k < i + run; ++k) {
          auto one = lay(k, room[k - i], static_cast<int>(all.size()));
          if (!one) return std::nullopt;
          all.insert(all.end(), one->keyNotes.begin(), one->keyNotes.end());
          some.push_back(std::move(*one));
        }
        draw::SheetSpec at = pairSpec(i);
        at.frame = true;
        at.paper = spec.paper;
        const auto both = draw::combineSheets(some, at, std::nullopt, all);
        if (both && !both->overflows) return all;
      }
      return std::nullopt;
    };
    for (std::size_t i = 0; i + 1 < names.size(); ++i) {
      const std::string share = shareOf(i);
      if (share.empty()) continue;
      std::size_t run = 1;
      while (i + run < names.size() && static_cast<int>(run) < mostOnOne(share) && shareOf(i + run) == share &&
             std::abs(pairSpec(i).scale - pairSpec(i + run).scale) < 1e-9)
        ++run;
      for (; run > 1; --run) {
        auto notes = together(i, run);
        if (!notes) continue;
        for (std::size_t k = i; k < i + run; ++k) pairOf[k] = static_cast<int>(pairNotes.size());
        pairNotes.push_back(std::move(*notes));
        i += run - 1;
        break;
      }
    }
  }
  const bool paired = pairNotes.size() > 1;
  if (only && paired) {
    // The sheet asked for by itself: one of the two is on a sheet of another name.
    for (std::size_t i = 0; i < names.size(); ++i)
      if (pairOf[i] != 0 && names[i] == only->name) return giveUp();
  }
  // Lane readfix: the 図番 in the room kept for it: of the sheet named before it (the first of its pages, 「A-122〜」); no
  // sheet of that name: no number (check_drawing_set says so: sheet_reference_missing).
  std::vector<std::size_t> sheetOf(names.size());
  const auto sheetNumbersIn = [&](std::string s) {
    for (std::size_t at = s.find(kSheetNumberRoom); at != std::string::npos; at = s.find(kSheetNumberRoom, at)) {
      std::string number_, before = s.substr(0, at);
      before.erase(std::remove(before.begin(), before.end(), '\n'), before.end());  // a cell broken into lines
      std::size_t longest = 0;
      for (std::size_t k = 0; k < names.size(); ++k) {
        std::vector<std::string> called{names[k]};
        if (const Planned* q = construction ? plannedOf(k) : nullptr) {  // lane drawpolish3
          if (q->table) called.push_back(q->table->title);
          for (const draw::Table& t : q->beside) called.push_back(t.title);
        }
        if (const Planned* q = plannedOf(k); q && q->table && !q->view && !q->made && !q->beside.empty()) {  // lane drawpolish3: tables together
          called.push_back(q->table->title);
          for (const draw::Table& t : q->beside) called.push_back(t.title);
        }
        for (const std::string& name : called) {
          std::string base = sheetBaseName(name);
          if (construction && (before.size() < base.size() || before.compare(before.size() - base.size(), base.size(), base) != 0))
            if (const auto open = name.rfind("（"); open != std::string::npos && open > 0) base = name.substr(0, open);  // lane drawpolish3
          if (base.size() <= longest || before.size() < base.size() || before.compare(before.size() - base.size(), base.size(), base) != 0) continue;
          longest = base.size();
          number_ = "（" + number(sheetOf[k] + 2) + (base != name ? "〜" : "") + "）";
        }
      }
      s.replace(at, kSheetNumberRoom.size(), number_);
      at += number_.size();
    }
    return s;
  };
  const auto numbersInTable = [&](draw::Table& t) {
    for (auto& row : t.rows)
      for (auto& cell : row)
        if (cell.find('0') != std::string::npos) cell = sheetNumbersIn(std::move(cell));
  };
  for (std::size_t i = 0, n = 0; i < names.size(); ++i) {
    if (i > 0 && ((groupOf(i) != 0 && groupOf(i) == groupOf(i - 1)) || (pairOf[i] != 0 && pairOf[i] == pairOf[i - 1]))) {
      sheetOf[i] = sheetOf[i - 1];
    } else {
      sheetOf[i] = n++;
    }
  }
  if (construction) {
    std::vector<std::string> firsts;
    for (std::size_t i = 0; i < names.size(); ++i)
      if (i == 0 || sheetOf[i] != sheetOf[i - 1]) {
        const Planned* q = plannedOf(i);  // lane drawpolish3: tables together by the first of them
        firsts.push_back(q && q->table && !q->view && !q->made && !q->beside.empty() ? q->table->title : names[i]);
      }
    ownNumbers = constructionNumbers(firsts, spec.prefix);
  } else if (!spec.tablesWithPlan && !spec.combineViews) {  // lane plainset1: by discipline too
    std::vector<std::string> firsts;
    for (std::size_t i = 0; i < names.size(); ++i)
      if (i == 0 || sheetOf[i] != sheetOf[i - 1]) {
        const Planned* q = plannedOf(i);
        firsts.push_back(q && q->table && !q->view && !q->made && !q->beside.empty() ? q->table->title : names[i]);
      }
    ownNumbers = plainNumbers(firsts, spec.prefix);
  }
  if (only)  // a sheet that gives other sheets' numbers: of the whole set (those after it are not planned here)
    for (const Planned& q : planned) {
      if (q.name != only->name) continue;
      if (q.made && planDetail(q.made->spec)) return giveUp();  // lane refcompare4: the 展開図's and the sections' numbers
      const auto points = [&](const draw::Table& t) { return std::find(t.headers.begin(), t.headers.end(), "詳しくは") != t.headers.end(); };
      if ((q.table && points(*q.table)) || std::any_of(q.beside.begin(), q.beside.end(), points) ||
          (q.made && std::any_of(q.made->calculationNotes.begin(), q.made->calculationNotes.end(),
                                 [&](const std::string& n) { return n.find(kSheetNumberRoom) != std::string::npos; })))
        return giveUp();
    }
  for (Planned& q : planned) {
    if (q.table) numbersInTable(*q.table);
    for (draw::Table& t : q.beside) numbersInTable(t);
    if (q.made)
      for (std::string& n : q.made->calculationNotes) n = sheetNumbersIn(std::move(n));
  }
  if (construction) {  // lane refcompare4: the plan details' marks
    std::map<ObjectId, std::string> elevationOf;
    const auto numberOf = [&](const std::string& name) {
      const auto at = std::find(names.begin(), names.end(), name);
      return at == names.end() ? std::string() : number(sheetOf[static_cast<std::size_t>(at - names.begin())] + 2);
    };
    bool any = false;
    for (const Planned& q : planned) any = any || (q.made && planDetail(q.made->spec));
    if (any)
      for (const InteriorDetailSheet& e : interiorDetailSheets(document, spec.paper))
        for (const ObjectId& room : e.rooms) elevationOf.emplace(room, numberOf(e.name));  // a room on two sheets: the first
    for (Planned& q : planned) {
      if (!q.made || !planDetail(q.made->spec)) continue;
      numberDetailMarks(document, *q.made, [&](const ObjectId& room) {
        const auto it = elevationOf.find(room);
        return it == elevationOf.end() ? std::string() : it->second;
      }, [&](const std::string& label) {
        for (const Cut& c : cuts)
          if (c.label == label) return numberOf(c.name);
        return numberOf(label);  // a 矩計図 by its own name
      });
    }
  }
  laps("pairs and numbers");
  std::vector<std::optional<draw::Sheet>> bare(names.size());
  std::vector<std::optional<gp_Dir2d>> northOf(names.size());
  // Lane perfdrawings2: the last steps of every sheet in one place (they were two loops at the end), so a sheet can be
  // given as it will be in the set as soon as it is laid out (DrawingSetSpec::onSheet):
  //  - lane sectab (例題H の 2 回目の比べ 見3): with one frame in the model its name is left off the paper everywhere a
  //    storey is named after it (the drawings' names, the tables' storeys, the walls' names: 「木造架構 1 1FL 平面図」→
  //    「1FL 平面図」), as the levels already are (lane hdraw); with two or more it stays (which frame's 1FL). The sheets'
  //    names the AI and the placements use are kept.
  //  - lane f6: the sheets made item by item (the cover, the pictures' sheets) carry keys for their words too, so every
  //    word of the set can be moved by hand.
  const FrameNameOff nameOff = frameNameOff(document);
  draw::SheetSpec byHand;
  byHand.labelPlacements = placements;
  byHand.labelEdits = labelEdits;
  // Lane plainset1: the names, and the words that name sheets, as an ordinary set writes them (PlainSet.h); on the tables a storey is
  // 「1階」, and what the 提出用 has not decided is 「未定」 (counted as 未入力・要確認 before: what is open is on the office's paper).
  const auto titleOf = [&](const std::string& name) {  // the 地盤面算定表 with its drawing beside it
    if (name == "地盤面算出表")
      for (const Planned& p : planned)
        if (p.name == name && p.made) return std::string("地盤面算定図・算定表");
    return shownSheetWords(name);
  };
  const auto finishSheet = [&](draw::Sheet& sheet, const std::string& name, const std::string& title, bool tablesOnly) {
    if (!nameOff.prefix.empty()) {
      for (draw::Item& i : sheet.items)
        if (i.kind == draw::Item::Kind::Text) i.text = nameOff(std::move(i.text));
      sheet.title = nameOff(std::move(sheet.title));
    }
    draw::finishSheetByHand(sheet, name, byHand);
    // Lane wording2: the app's own English names of an older file said in Japanese on every sheet (「Slab 1」 → 「床 1」).
    for (draw::Item& i : sheet.items)
      if (i.kind == draw::Item::Kind::Text) i.text = shownNames(i.text);
    if (construction && name.rfind(drawingListTitle(spec.purpose), 0) != 0) withinWorkSet(sheet, workNames);  // lane sitefix3 (B-1): the legends
    const bool storeys = tablesOnly && name.find("高さ") == std::string::npos;
    const bool undecided = (submitting || (construction && fixedPaper)) && tablesOnly && plainSheet(name).discipline != 'F';
    for (draw::Item& i : sheet.items) {
      if (i.kind != draw::Item::Kind::Text || i.text.empty() || i.pen == draw::Pen::TitleBlock) continue;
      i.text = shownSheetWords(i.text);
      if (storeys && i.text.size() <= 4 && i.text.size() >= 3 && i.text.compare(i.text.size() - 2, 2, "FL") == 0 &&
          std::all_of(i.text.begin(), i.text.end() - 2, [](char c) { return c >= '0' && c <= '9'; }))
        i.text.replace(i.text.size() - 2, 2, "階");
      if (undecided) i.text = undecidedWords(i.text);
    }
    if (title != sheet.title) {
      draw::detail::writeDrawingName(sheet, sheet.title, title);
      sheet.title = title;
    }
  };
  // The drawings again with their numbers in the title block and with the cut marks.
  for (std::size_t i = 0; i < sheets.size(); ++i) {
    if (only && (names[i] != only->name || !out.sheets.empty())) continue;  // lane perfdrawings2: the sheet asked for alone
    // Lay out again with the number (the title block is drawn in the layout).
    const Planned* p = plannedOf(i);
    draw::SheetSpec sheetSpec;
    sheetSpec.scale = spec.scale;
    sheetSpec.paper = p && p->table && !fixedPaper ? "auto" : p && !p->paper.empty() ? p->paper : spec.paper;  // lane drawmarks (§11)
    sheetSpec.title = spec.title;
    sheetSpec.forSubmission = spec.purpose == "submit";  // lane submitset
    sheetSpec.labelPlacements = placements;  // docs/365
    sheetSpec.labelEdits = labelEdits;  // lane f6
    sheetSpec.title.drawing = names[i];
    sheetSpec.title.number = number(sheetOf[i] + 2);
    if (groupOf(i) != 0 || pairOf[i] != 0) {  // laid out without its frame here, put on the shared sheet below
      sheetSpec.frame = false;
      sheetSpec.north = false;
      sheetSpec.paper = "auto";
    }
    Result<draw::Sheet> laid = Result<draw::Sheet>::failure("");
    if (p && p->scale > 0) sheetSpec.scale = p->scale;  // docs/378: a drawing put at a smaller scale to fit
    if (p && p->made) {  // docs/233
      if (!fixedPaper) sheetSpec.paper = "auto";
      draw::View made = *p->made;
      if (p->groundTableApart) made.siteGroundTable.reset();  // docs/378
      if (made.spec.kind == draw::ViewKind::Plan) northOf[i] = made.trueNorth;
      laid = pairOf[i] != 0 ? layShared(i, made, sheetSpec) : draw::layoutSheetWithTables(made, p->beside, sheetSpec);  // lane plainset1
    } else if (p && p->view) {
      draw::ViewSpec viewSpec = *p->view;
      viewSpec.hatchScale = viewSpec.insulation ? 0.0 : spec.scale;  // docs/173 (docs/216: not under the insulation marks)
      viewSpec.paperScale = spec.scale;  // docs/219
      if (p->scale > 0) {  // docs/378: a drawing put at a smaller scale to fit
        viewSpec.paperScale = p->scale;
        if (!viewSpec.insulation) viewSpec.hatchScale = p->scale;
      }
      // Plans: where the sections are cut, with their sheet numbers.
      if (viewSpec.kind == draw::ViewKind::Plan && viewSpec.framingPreset != kCeilingPlanPreset && viewSpec.framingPreset != kRoofPlanPreset &&
          !(viewSpec.mep && viewSpec.workInFull)) {  // lane ceiling1: the floor plans' marks; lane sitefix2 (A-9): nor the services plan's
        for (const Cut& c : cuts)
          for (std::size_t k = 0; k < names.size(); ++k)
            if (names[k] == c.name) viewSpec.cutMarks.push_back({c.point, c.toward, c.label, number(sheetOf[k] + 2)});
        if (spec.heightEvidence) {
          const auto& section = spec.heightEvidence->section.spec;
          for (std::size_t k = 0; k < names.size(); ++k)
            if (names[k] == section.title)
              viewSpec.cutMarks.push_back({section.frame.Location(), section.frame.Direction(), "H", number(sheetOf[k] + 2)});
        }
      }
      // docs/lanes/gfix.md (例題G 6): laid out again at the next smaller scale when, with the cut marks added, it no
      // longer fits its paper (the 柱頭柱脚金物算定平面図 of an 11.8 m house at 1:100 on A3, its joints round it).
      const auto layAt = [&](draw::ViewSpec viewSpec) -> Result<draw::Sheet> {
      const auto view = draw::makeView(document, viewSpec);
      Result<draw::Sheet> laid = Result<draw::Sheet>::failure("");
      if (view) {
        draw::View named = *view;
        finishView(names[i], *p->view, p->groundTableApart, named);  // lane hdraw: the same as the first time
        if (viewSpec.kind == draw::ViewKind::Plan) northOf[i] = view->trueNorth;
        // docs/145: a section names the plan sheets it is marked on (where it is cut). docs/355: the floor plans
        // (平面図) only: with the bracing and insulation plans too, six sheets ran the title off the frame.
        if (viewSpec.kind == draw::ViewKind::Section) {
          std::string plans;
          const std::string floorPlan = "平面図";
          const auto isFloorPlan = [&](const std::string& name) {
            return name.size() >= floorPlan.size() && name.compare(name.size() - floorPlan.size(), floorPlan.size(), floorPlan) == 0;
          };
          for (std::size_t k = 0; k < names.size(); ++k)
            for (const Planned& q : planned)
              if (q.name == names[k] && q.view && q.view->kind == draw::ViewKind::Plan && isFloorPlan(q.name)) {
                const std::string n = number(sheetOf[k] + 2);
                if (plans.find(n) == std::string::npos) plans += (plans.empty() ? "" : "・") + n;
              }
          if (!plans.empty()) named.spec.title += "（切る位置：" + plans + "）";
        }
        if (pairOf[i] != 0) return layShared(i, named, sheetSpec);  // lane look3: the notes written once for the two; lane plainset1
        laid = draw::layoutSheetWithTables(named, p->beside, sheetSpec);
        laid = withCompanion(named, p->beside, p->companion, p->companionScale, sheetSpec, std::move(laid));  // lane forms2
      } else {
        laid = Result<draw::Sheet>::failure(view.error());
      }
      return laid;
      };
      laid = layAt(viewSpec);
      // As far as the first layout goes (3 times the scale asked for), not again from where that left it.
      const double asked = p->chosenScale > 0 ? p->chosenScale : spec.scale;  // lane hfinish
      for (double step : {1.5, 2.0, 3.0}) {
        if (!fixedPaper || groupOf(i) != 0 || pairOf[i] != 0 || !laid || !laid->overflows) break;
        if (asked * step <= sheetSpec.scale + 1e-9) continue;
        sheetSpec.scale = asked * step;
        draw::ViewSpec smaller = viewSpec;
        smaller.paperScale = sheetSpec.scale;
        if (!smaller.insulation) smaller.hatchScale = sheetSpec.scale;
        laid = layAt(smaller);
      }
    } else if (p) {
      std::vector<draw::Table> tables{*p->table};
      tables.insert(tables.end(), p->beside.begin(), p->beside.end());  // lane drawpolish3
      laid = draw::tablesSheet(tables, sheetSpec);
    }
    if (groupOf(i) != 0 || pairOf[i] != 0) {
      if (laid) bare[i] = std::move(*laid);
      else out.notes.push_back(names[i] + ": " + laid.error());
      continue;
    }
    out.sheets.push_back(laid ? *laid : sheets[i]);
    // Lane hfinish: a sheet put at a smaller scale than the one chosen for it says so (the site plan's 1:200 too).
    // Lane draftfix2 (A-8): the site plan's own scale is the largest that fits (sheetScaleKinds), said only when chosen.
    if (p && !p->scaleKind.empty() && p->scaleGiven)
      if (std::string note = sheetScaleNote(p->scaleKind, p->chosenScale, out.sheets.back().scale, out.sheets.back().paper); !note.empty())
        out.sheets.back().notes.push_back(std::move(note));
    out.numbers.push_back(number(sheetOf[i] + 2));
    out.names.push_back(names[i]);
    // lane perfdrawings2: the sheet as it will be in the set (the elevations put together come with the whole set: only they,
    // the sheets on their own keep their number and name)
    if (given.onSheet && !spec.combineViews && !only) {
      draw::Sheet done = out.sheets.back();
      finishSheet(done, names[i], titleOf(names[i]), tableOnly[i]);
      given.onSheet(out.numbers.back(), names[i], done);
    }
  }
  if (only) {  // lane perfdrawings2: the sheet asked for, as it is in the set (the list and the cover are of all the sheets)
    if (out.sheets.size() != 1) return giveUp();
    out.titles.assign(1, titleOf(out.names.front()));
    const auto at = static_cast<std::size_t>(std::find(names.begin(), names.end(), out.names.front()) - names.begin());
    finishSheet(out.sheets.front(), out.names.front(), out.titles.front(), at < tableOnly.size() && tableOnly[at]);
    return out;
  }
  // docs/306: the shared sheets, in their place in the set.
  if (spec.combineViews || paired) {
    DrawingSet merged;
    merged.notes = out.notes;
    merged.purpose = out.purpose;  // lane ceiling1
    merged.leftOutSheets = out.leftOutSheets;  // lane oneanswer1
    merged.windAreas = out.windAreas;  // lane draw6
    std::size_t single = 0;
    std::vector<bool> singleTable;
    for (std::size_t i = 0; i < names.size();) {
      if (groupOf(i) == 0 && pairOf[i] == 0) {
        merged.sheets.push_back(out.sheets[single]);
        merged.numbers.push_back(out.numbers[single]);
        merged.names.push_back(out.names[single]);
        merged.titles.push_back(titleOf(out.names[single]));
        merged.parts.push_back(partsNamed(out.names[single]));
        singleTable.push_back(tableOnly[i]);
        ++single;
        ++i;
        continue;
      }
      std::size_t j = i;
      std::vector<draw::Sheet> drawings;
      std::string name;
      std::vector<std::string> together;  // lane plainset1
      for (; j < names.size() && sheetOf[j] == sheetOf[i]; ++j) {
        if (bare[j]) drawings.push_back(*bare[j]);
        name += (name.empty() ? "" : "・") + names[j];
        for (std::string& one : partsNamed(names[j])) together.push_back(std::move(one));
      }
      // The elevations and sections under one short name (each drawing keeps its own caption).
      if (groupOf(i) == 2) name = "立面図・断面図";
      draw::SheetSpec sheetSpec;
      sheetSpec.scale = pairOf[i] != 0 && plannedOf(i)->scale > 0 ? plannedOf(i)->scale : spec.scale;  // lane look3
      sheetSpec.paper = spec.paper;
      sheetSpec.title = spec.title;
      sheetSpec.forSubmission = spec.purpose == "submit";  // lane submitset
    sheetSpec.forSubmission = spec.purpose == "submit";  // lane submitset
      sheetSpec.labelPlacements = placements;  // docs/365
      sheetSpec.labelEdits = labelEdits;  // lane f6
      sheetSpec.title.drawing = name;
      sheetSpec.title.number = number(sheetOf[i] + 2);
      sheetSpec.north = groupOf(i) == 1;
      if (const Planned* q = plannedOf(i); pairOf[i] != 0 && q)  // lane plainset1: plans together
        sheetSpec.north = (q->view && q->view->kind == draw::ViewKind::Plan) || (q->made && !q->made->notToScale && q->made->spec.kind == draw::ViewKind::Plan && q->made->trueNorth);
      auto laid = drawings.empty() ? Result<draw::Sheet>::failure("No drawing")
                                   : draw::combineSheets(drawings, sheetSpec, northOf[i], pairNotes[static_cast<std::size_t>(pairOf[i])]);
      if (laid) {
        for (const std::string& n : laid->notes) merged.notes.push_back(name + ": " + n);
        merged.sheets.push_back(std::move(*laid));
        merged.numbers.push_back(number(sheetOf[i] + 2));
        merged.names.push_back(name);
        merged.titles.push_back(groupOf(i) == 2 ? name : sharedSheetTitle(together));
        merged.parts.push_back(together);
        singleTable.push_back(false);
      } else {
        merged.notes.push_back(name + ": " + laid.error());
      }
      i = j;
    }
    out = std::move(merged);
    tableOnly = std::move(singleTable);
  }
  if (out.titles.empty())
    for (const std::string& n : out.names) {  // lane plainset1
      out.titles.push_back(titleOf(n));
      out.parts.push_back(partsNamed(n));
    }
  // Cut marks and their sheet numbers can change which paper a plan needs.
  // Build the index from the final layouts.
  // Lane submitset (模擬審査 S-1): the application set says what is left to decide (未入力・要確認), on its list and cover.
  std::vector<std::string> unfinishedShort;
  std::set<std::string> said;  // lane twozones1: the same words on two sheets are one thing left: counted where they come first
  if (spec.purpose == "submit")
    for (std::size_t i = 0; i < out.sheets.size(); ++i) {
      const auto [missing, check] = unfinishedWords(out.sheets[i], &said);
      const int outside = outsideRows(out.sheets[i]);  // lane drawreview5
      if (missing + check + outside == 0) continue;
      out.unfinished += missing + check + outside;
      out.outside += outside;
      out.unfinishedSheets.push_back(out.numbers[i] + " " + out.title(i) + "：" +
                                     (missing ? "未入力 " + std::to_string(missing) : std::string()) +
                                     (missing && check ? "・" : "") + (check ? "要確認 " + std::to_string(check) : std::string()) +
                                     (outside && missing + check ? "・" : "") + (outside ? "規定外 " + std::to_string(outside) : std::string()));
      unfinishedShort.push_back(out.numbers[i] + "（" + std::to_string(missing + check + outside) + "）");
    }
  // Lane sitefix3 (B-2, B-9): 「着工前に確かめる事」, made of the sheets as they are laid out, right after the list.
  draw::SheetSpec listSpec;
  listSpec.title = spec.title;
  listSpec.paper = spec.paper;
  listSpec.labelPlacements = placements;  // docs/392: the list (a table) may be moved by hand too
  listSpec.labelEdits = labelEdits;  // lane f6
  if (construction || spec.purpose == "submit") {  // lane stdspec1: the application set's 未入力 too (openInputs; no sheet of it)
    if (construction)
      for (draw::Sheet& sheet : out.sheets) withinWorkSet(sheet, workNames);
    std::vector<WorkPaper> papers;
    std::set<std::string> read;
    for (std::size_t i = 0; i < out.sheets.size(); ++i) {
      WorkPaper paper{out.numbers[i], out.names[i], {}, &out.sheets[i]};
      for (const Planned& q : planned)
        if (q.name == out.names[i]) {
          const auto add = [&](const draw::Table& t) {  // lane plainset1: as it was before the drawing's was made plain, once for its pages
            std::string title = t.title;
            if (const std::size_t page = title.rfind("（"); page != std::string::npos && (title.find('/', page) != std::string::npos || title.compare(page, std::string::npos, "（つづき）") == 0)) title.erase(page);
            const auto whole = wholeTables.find(title);
            if (whole == wholeTables.end()) paper.tables.push_back(&t);
            else if (read.insert(title).second) paper.tables.push_back(&whole->second);
          };
          if (q.table) add(*q.table);
          for (const draw::Table& t : q.beside) add(t);
          break;
        }
      papers.push_back(std::move(paper));
    }
    if (clashTable) papers.push_back({"控え", clashTable->title, {&*clashTable}, nullptr});
    // Lane plainset1 (the owner's 2027-01: what is left to check is not a drawing): a paper of the office's, in a file beside the set
    // (SubmissionControl.h), for the application too.
    if (draw::Table before = beforeWorkTable(papers, siteFits(document), &out.openInputs); !before.rows.empty()) {
      if (!construction) before.title = kBeforeApplicationTitle;
      out.officeTables.push_back(std::move(before));
    }
    if (clashTable) out.officeTables.push_back(*clashTable);
  }
  draw::Table list;
  list.title = drawingListTitle(spec.purpose);  // lane plainset1: 「未完」 once, on the cover
  list.headers = {"図番", "図面名", "縮尺", "用紙"};
  // Lane submitset: which of the sheets go to the application (a column when some do not, or for the kept set).
  std::vector<std::string> keptOnly;
  for (std::size_t i = 0; i < out.sheets.size(); ++i)
    for (const Planned& q : planned)
      if (q.name == out.names[i] && q.keepOnly) keptOnly.push_back(out.numbers[i] + " " + out.names[i]);
  const bool useColumn = spec.purpose == "keep" || (spec.purpose == "all" && !keptOnly.empty());
  if (useColumn) list.headers.push_back("区分");
  const auto listRow = [&](std::vector<std::string> row, bool keep) {
    if (useColumn) row.push_back(keep ? "保存のみ" : "提出");
    list.rows.push_back(std::move(row));
  };
  listRow({number(0), "表紙", "", ""}, false);  // lane hfinish (docs/406 その 11 の 2)
  listRow({number(1), list.title, "", ""}, false);
  for (std::size_t i = 0; i < out.sheets.size(); ++i) {
    char scale[32];
    std::snprintf(scale, sizeof scale, out.sheets[i].notToScale ? "縮尺なし" : "1:%g", out.sheets[i].scale);  // lane sheets3 (N-8)
    if (out.sheets[i].secondScale > 0) std::snprintf(scale, sizeof scale, "1:%g・1:%g", out.sheets[i].scale, out.sheets[i].secondScale);  // lane partshape1
    const bool keep = std::find(keptOnly.begin(), keptOnly.end(), out.numbers[i] + " " + out.names[i]) != keptOnly.end();
    listRow({out.numbers[i], out.titles[i], tableOnly[i] ? "" : scale, out.sheets[i].paper}, keep);
  }
  // Lane hfinish (docs/406 その 11 の 2): the purpose and the legend are on the cover now.
  list.notes = {"モデルから作った図面です。図面を変えた時は、もう一度書き出します。表紙（" + number(0) + "）に目的・凡例があります。"};
  // Lane smallfix7: 新3号・建築士の設計 (given): the documents not to attach (AttachmentExemption.cpp).
  if (construction)  // lane ceiling1: what the set is and what was left out, instead of the application's words
    for (auto& n : constructionListNotes(notConstruction, !furnishingsIn(document).empty(), sheetsNotMade(document, workNames))) list.notes.push_back(std::move(n));
  else if (auto exempt = attachmentExemptionListNote(document, out.numbers, out.names); !exempt.empty()) list.notes.push_back(exempt);
  if (out.unfinished > 0) list.notes.push_back(unfinishedListNote(out.unfinished, unfinishedShort, out.outside > 0));  // lane submitset (S-1)
  if (!construction)
    for (auto& n : submission.listNotes(spec.purpose, spec.purpose == "submit" ? leftOut : keptOnly, framingSheets))
      list.notes.push_back(std::move(n));  // lane submitset
  // Lane plainset1: what the list said of how the set was made (what was left out and why, what is still open) is the office's, not
  // the drawings': on the paper beside the set.
  if (construction || submitting) {
    draw::Table about;
    about.title = "図面一式の控え（外した図面と理由）";
    about.headers = {"番号", "内容"};
    for (const std::string& n : list.notes) about.rows.push_back({std::to_string(about.rows.size() + 1), n});
    list.notes.clear();
    for (draw::Table& page : std::vector<draw::Table>{about})
      if (!page.rows.empty()) out.officeTables.push_back(std::move(page));
  }
  // docs/378: the list in pages on a fixed paper, each numbered as the list (01).
  // Lane draftfix2 (製図レビュー A-14, 製図の慣行): the entries in two columns side by side (they took the left quarter of an
  // A3, on 4 pages), when that keeps the table within the paper's width; each page its own number (A-01-1, A-01-2: the
  // sheets after the list keep theirs, which the plans' cut marks and the cover name).
  auto listPages = fixedPaper ? draw::fitTable(list, listSpec) : std::vector<draw::Table>{list};
  // Lane sheets3 (製図レビュー3 S-15): three columns too, when two still take three pages (例題H: the third page held 7
  // rows), if the paper's width holds them; the fewest pages, two columns when they are as few.
  for (std::size_t columns = 2; fixedPaper && listPages.size() > 1 && columns <= 3; ++columns) {
    draw::Table side = list;
    const std::size_t per = (list.rows.size() + columns - 1) / columns;
    side.headers.clear();
    for (std::size_t c = 0; c < columns; ++c) side.headers.insert(side.headers.end(), list.headers.begin(), list.headers.end());
    side.rows.clear();
    for (std::size_t i = 0; i < per; ++i) {
      std::vector<std::string> row;
      for (std::size_t c = 0; c < columns; ++c) {
        std::vector<std::string> cells = i + c * per < list.rows.size() ? list.rows[i + c * per] : std::vector<std::string>();
        cells.resize(list.headers.size());
        row.insert(row.end(), cells.begin(), cells.end());
      }
      side.rows.push_back(std::move(row));
    }
    auto sidePages = draw::fitTable(side, listSpec);
    if (!sidePages.empty() && sidePages.front().headers.size() == side.headers.size() && sidePages.size() < listPages.size())
      listPages = std::move(sidePages);
  }
  for (std::size_t k = listPages.size(); k-- > 0;) {
    const std::string pageNumber = listPages.size() > 1 ? number(1) + "-" + std::to_string(k + 1) : number(1);  // lane draftfix2
    listSpec.title.drawing = listPages[k].title;
    listSpec.title.number = pageNumber;
    auto listSheet = draw::tableSheet(listPages[k], listSpec);
    if (!listSheet) return R::failure(listSheet.error());
    out.sheets.insert(out.sheets.begin(), std::move(*listSheet));
    out.numbers.insert(out.numbers.begin(), pageNumber);
    out.names.insert(out.names.begin(), listPages[k].title);
    out.titles.insert(out.titles.begin(), listPages[k].title);
    out.parts.insert(out.parts.begin(), {listPages[k].title});
  }
  // Lane hfinish (docs/406 その 11 の 2): the cover first (熊本県's example 0-0), numbered 00.
  {
    draw::SheetSpec coverSpec;
    coverSpec.title = spec.title;
    coverSpec.paper = spec.paper;
    coverSpec.labelPlacements = placements;
    coverSpec.labelEdits = labelEdits;  // lane f6
    coverSpec.title.drawing = "表紙";
    coverSpec.title.number = number(0);
    coverSpec.forSubmission = spec.purpose == "submit";  // lane sheets3 (S-6): its legend as the sheets say it
    auto cover = coverSheet(document, coverSpec, out.sheets.size() + 1, number(1),
                            out.unfinished > 0 ? unfinishedCoverWords(out.unfinished, out.outside > 0) : coverPurposeWords(spec.purpose));
    if (!cover) return R::failure(cover.error());
    out.sheets.insert(out.sheets.begin(), std::move(*cover));
    out.numbers.insert(out.numbers.begin(), number(0));
    out.names.insert(out.names.begin(), "表紙");
    out.titles.insert(out.titles.begin(), "表紙");
    out.parts.insert(out.parts.begin(), {"表紙"});
  }
  // The last steps of every sheet (the frame's name left off, the words by hand: finishSheet above).
  const std::size_t front = out.sheets.size() - tableOnly.size();  // the cover and the list
  for (std::size_t i = 0; i < out.sheets.size(); ++i)
    finishSheet(out.sheets[i], out.names[i], out.titles[i], i >= front && tableOnly[i - front]);
  laps("second layout");
  return out;
}

// Lane auditfix1 (審査 A-12; 令第47条第1項): the 登り梁's ends by what they rest on, the 仕口's form and the fastening given.
std::vector<SlopedBeamJoint> slopedBeamJoints(const Document& document) {
  std::map<std::tuple<int, std::string, std::string, std::string>, int> ends;
  for (const Object& o : document.objects()) {
    if (attribute(o, "kind") == "eave_arm") {  // lane refbuild5
      ++ends[{2, "軒の腕木", "桁に載せ、登り梁の側面に添える", attribute(o, "arm_hardware")}];
      continue;
    }
    if (attribute(o, "kind") == "verge_arm") {  // lane roofparts1
      ++ends[{2, "けらばの腕木", "妻の登り梁に載せ、内側の登り梁に突き付け", attribute(o, "arm_hardware")}];
      continue;
    }
    if (attribute(o, "kind") != "sloped_beam") continue;
    const auto add = [&](bool low) {
      const std::string end = attribute(o, low ? "low_end" : "high_end");
      const bool eave = low && end == "eave";
      const std::string place = eave ? "桁" : end == "ridge" ? "棟木" : end == "hip" ? "隅木" : end == "valley" ? "谷木" : end == "purlin" ? "母屋"
                                : end == "wall" ? "上の階の壁" : low ? "下端" : "上端";
      const std::string joint = attribute(o, eave ? "eave_joint" : "ridge_joint");
      const std::string form = eave ? (joint == "watariago" ? "渡り腮" : joint == "ookire" ? "大入れ蟻掛け" : joint == "arms" ? "桁の内側で止め、軒は腕木" : joint == "nosekake" ? "乗せ掛け" : "仕口の形 未入力")
                               : end == "ridge" ? (joint == "butt" ? "棟木に突き付け" : joint == "on_ridge" ? "棟木に乗せる" : "仕口の形 未入力")
                                                : place + "に取り付く";
      ++ends[{eave ? 0 : 1, place, form, attribute(o, eave ? "eave_hardware" : "ridge_hardware")}];
    };
    add(true);
    add(false);
  }
  std::vector<SlopedBeamJoint> out;
  for (const auto& [key, n] : ends) out.push_back({std::get<1>(key), std::get<2>(key), std::get<3>(key), n});
  return out;
}


draw::Table structuralMaterialTable(const Document& document) { return materialTableOf(document); }

draw::Table jointHardwareTable(const Document& document) {
  draw::Table t;
  t.title = "接合金物の一覧";
  t.headers = {"部位", "接合・金物", "数", "仕様・製品", "根拠・備考"};
  static const std::set<std::string> kinds{"anchor_bolt", "beam_end_plate", "brace_plate", "column_connection", "floor_post", "joint"};
  // The members' frame keys and roles, and the roles' names (from the take-off).
  std::map<std::string, std::string> memberRole;  // frame_key -> role
  std::map<std::string, int> counts;              // hardware kind -> count
  std::map<std::string, int> joints;              // member role -> joints
  std::vector<std::string> jointKeys;
  for (const Object& o : document.objects()) {
    const auto kind = o.attributes.find("kind");
    const auto key = o.attributes.find("frame_key");
    if (kind == o.attributes.end() || key == o.attributes.end()) continue;
    if (!kinds.count(kind->second)) {
      memberRole[key->second] = kind->second;
      continue;
    }
    ++counts[kind->second];
    if (kind->second == "joint") jointKeys.push_back(key->second);
  }
  if (counts.empty()) return t;
  std::map<std::string, std::string> roleNames;
  if (const auto made = construction::takeOff(document)) {
    const auto report = nlohmann::json::parse(*made, nullptr, false);
    if (report.is_object())
      for (const auto& row : report.value("rows", nlohmann::json::array()))
        roleNames[row.value("role", std::string())] = row.value("role_name", std::string());
  }
  const auto nameOf = [&](const std::string& role) {
    const auto it = roleNames.find(role);
    return it != roleNames.end() && !it->second.empty() ? it->second : role;
  };
  for (const std::string& key : jointKeys) {
    // The member the joint is in: its key before "/joint/", exactly or as the start of the member's own key.
    const std::string member = key.substr(0, key.find("/joint/"));
    std::string role;
    if (const auto it = memberRole.find(member); it != memberRole.end()) role = it->second;
    for (auto it = memberRole.lower_bound(member + "/"); role.empty() && it != memberRole.end() && it->first.rfind(member + "/", 0) == 0; ++it)
      role = it->second;
    if (role.empty() && key.rfind("sill/", 0) == 0) role = "sill";
    ++joints[role.empty() ? std::string("?") : role];
  }
  const auto count = [&](const char* kind) { return counts.count(kind) ? counts.at(kind) : 0; };
  const std::string unselected = "製品未選定";
  if (const int n = count("anchor_bolt"))
    t.rows.push_back({"土台と基礎", "アンカーボルト", std::to_string(n), unselected + "。M12・" + anchorSpecOf(document).sillWords(),
                      "配置は国交省の確認申請・審査マニュアル 図3-41 による（継手の上木側・耐力壁の両端の柱の芯から 200 mm、間隔 2,700 mm 以下）。"
                      "位置は基礎・土台伏図の印（凡例のアンカーボルト）"});
  const std::vector<std::vector<std::string>> holdDowns = holdDownBoltRows(document);
  for (const auto& row : holdDowns) t.rows.push_back(row);  // lane housefix2
  const StructuralSpecs specs = structuralSpecsOf(document);
  for (const auto& [role, n] : joints)
    t.rows.push_back({role == "?" ? "横架材" : nameOf(role), "継手", std::to_string(n),
                      specs.joints.empty() ? "仕様未選定（構造の仕様の継手・仕口が未入力）" : specs.joints,
                      // Lane sheeteyes2: the plans mark the joints of the members in DrawingFloorFraming.cpp's jointRoles only.
                      role == "joist" || role == "rafter" || role == "hip_rafter" || role == "valley_rafter" || role == "sloped_beam"
                          ? "定尺を超える所。伏図に印は描いていない"
                          : "定尺を超える所。位置は伏図の継手の印"});
  // The column heads and feet per joint mark of the N-value calculation.
  // docs/382: the marks' methods as the 使用金物一覧, and the products given (optional).
  std::map<std::string, std::string> marks, products;
  for (const auto& m : construction::jointMethods()) marks[m.mark] = m.name + "（" + m.abbreviation + "）";
  for (const auto& p : Modeler::jointProductsOf(document)) products[p.mark] = p.product;
  std::map<std::string, int> heads, feet;
  int open = 0;
  if (const auto made = construction::columnNValues(document)) {
    const nlohmann::json n = nlohmann::json::parse(*made, nullptr, false);
    if (n.is_object())
      for (const auto& c : n.value("columns", nlohmann::json::array())) {
        if (c.value("status", std::string()) != "evaluated") {
          ++open;
          continue;
        }
        for (auto [at, into] : {std::pair{"head", &heads}, std::pair{"foot", &feet}}) {
          const std::string mark = c.value(at, std::string());
          if (marks.count(mark)) ++(*into)[mark];
        }
      }
  }
  for (auto [part, from] : {std::pair{"柱頭", &heads}, std::pair{"柱脚", &feet}})
    for (const auto& [mark, n] : *from)
      t.rows.push_back({part, mark + " " + marks.at(mark) + "、又はこれらと同等以上の接合方法", std::to_string(n),
                        products.count(mark) ? products.at(mark) : unselected,
                        "N値計算による（柱頭柱脚金物算定表・使用金物一覧、告示1460号 表三）"});
  if (open > 0)
    t.rows.push_back({"柱頭・柱脚", "未評価", std::to_string(open), "", "N値を求められない柱（柱頭柱脚金物算定表の理由）"});
  else if (heads.empty() && feet.empty() && count("column_connection") > 0)
    t.rows.push_back({"柱頭・柱脚", "金物の目印（N値未評価）", std::to_string(count("column_connection")), unselected,
                      "壁量の計算が無いので、N値を求めていません"});
  for (auto& row : otherColumnRows(document)) t.rows.push_back(std::move(row));  // lane housefix2
  if (const int n = count("beam_end_plate"))
    t.rows.push_back({"横架材の端", "梁端金物", std::to_string(n), unselected, "胴差・床梁（床小梁も）・桁・小屋梁・火打梁の両端"});
  for (const SlopedBeamJoint& j : slopedBeamJoints(document))  // lane auditfix1 (審査 A-12)
    t.rows.push_back({"登り梁の端（" + j.place + "）", j.form + "。緊結の方法 " + (j.hardware.empty() ? std::string("未入力") : j.hardware), std::to_string(j.count),
                      j.hardware.empty() ? unselected : j.hardware, "令第47条第1項・平成12年建設省告示第1460号 第三号（ボルト締等で緊結する）"});
  if (const int n = count("brace_plate"))
    t.rows.push_back({"筋かいの端", "筋かい端金物", std::to_string(n), unselected, "筋かいの両端（告示1460号 第一号の仕口）"});
  if (const int n = count("floor_post")) {
    // docs/lanes/permit-gaps.md: the products chosen for the 鋼製束, a line each; the rest still unselected.
    std::map<std::string, int> chosen;
    int rest = 0;
    for (const Object& o : document.objects()) {
      if (!Modeler::isSteelFloorPost(document, o)) continue;
      if (const auto p = Modeler::floorPostProductFor(document, o)) ++chosen[p->name];
      else ++rest;
    }
    if (chosen.empty()) rest = n;
    for (const auto& [name, k] : chosen) t.rows.push_back({"床束", "鋼製束", std::to_string(k), name, "大引の下"});
    if (rest > 0) t.rows.push_back({"床束", "鋼製束", std::to_string(rest), unselected, "大引の下"});
  }
  for (auto& row : rafterTieRows(document)) t.rows.push_back(std::move(row));  // docs/lanes/sheetnotes.md
  t.notes = {"数は架構の部品（表示用の簡略形）から数えています。柱頭・柱脚は N値計算の柱ごと（階ごと）の接合方法の数です。",
             std::string("アンカーボルトの") + kAnchorExample + "。構造の仕様に入れた値を先に使います。",
             "製品の選定と、製品の耐力が接合方法以上かの照合は、まだしていません。"};
  // Lane jointdraw1: what the sheets draw by the example is open here, once.
  const AnchorSpec anchors = anchorSpecOf(document);
  std::string undecided;
  const auto left = [&](bool there, bool given, const char* what) {
    if (there && !given) undecided += (undecided.empty() ? "" : "・") + std::string(what);
  };
  left(count("anchor_bolt") > 0, anchors.sillEmbedGiven, "土台用の埋込み"), left(count("anchor_bolt") > 0, anchors.washerGiven, "土台用の座金");
  left(!holdDowns.empty(), anchors.holdEmbedGiven, "引き寄せ金物用の埋込み"), left(!holdDowns.empty(), anchors.holdOffsetGiven, "引き寄せ金物用の柱の芯からの離れ");
  if (!undecided.empty()) t.notes.push_back("未入力：アンカーボルトの" + undecided + "（構造の仕様に入れる。図は標準の例）。");
  return t;
}

draw::Table usedHardwareTable(const Document& document) {
  draw::Table t;
  t.title = "使用金物一覧";
  t.headers = {"N値", "告示表三", "金物名（同等以上）", "略称", "柱頭", "柱脚", "製品（任意）"};
  std::map<std::string, int> heads, feet;
  int columns = 0, over = 0, unknown = 0;
  if (const auto made = construction::columnNValues(document)) {
    const nlohmann::json n = nlohmann::json::parse(*made, nullptr, false);
    if (n.is_object())
      for (const auto& c : n.value("columns", nlohmann::json::array())) {
        ++columns;
        if (c.value("status", std::string()) != "evaluated") {
          // Lane codereview3: over the table, or not worked out: neither was on the sheet.
          const bool beyond = c.contains("N") && c.at("N").is_number() && c.at("N").get<double>() > construction::jointMethods().back().upTo;
          ++(beyond ? over : unknown);
          continue;
        }
        ++heads[c.value("head", std::string())];
        ++feet[c.value("foot", std::string())];
      }
  }
  if (columns == 0) return t;
  std::map<std::string, Modeler::JointProduct> products;
  for (const auto& p : Modeler::jointProductsOf(document)) products[p.mark] = p;
  const auto count = [](const std::map<std::string, int>& m, const std::string& mark) {
    const auto it = m.find(mark);
    return it == m.end() ? std::string() : std::to_string(it->second);
  };
  double previous = -1;
  for (const auto& m : construction::jointMethods()) {
    const std::string n = previous < 0 ? number(m.upTo, 0) : "～" + number(m.upTo, std::abs(m.upTo * 10 - std::round(m.upTo * 10)) < 1e-9 ? 1 : 2);
    previous = m.upTo;
    const auto product = products.find(m.mark);
    t.rows.push_back({n, m.mark, m.name + "、又はこれらと同等以上の接合方法としたもの", m.abbreviation, count(heads, m.mark),
                      count(feet, m.mark), product == products.end() ? "" : product->second.product});
  }
  t.rows.push_back({number(construction::jointMethods().back().upTo, 1) + "超", "(—)", "", "N>" + number(construction::jointMethods().back().upTo, 1),
                    over > 0 ? std::to_string(over) : "", over > 0 ? std::to_string(over) : "", ""});
  t.notes = {"国土交通省「改正建築基準法 ２階建ての木造一戸建て住宅（軸組構法）等の確認申請・審査マニュアル」作成例 (10) "
             "柱頭柱脚金物算定の使用金物一覧（10-11）の書き方。柱頭・柱脚の数は柱頭柱脚金物算定表の柱（階ごと）の数。",
             "製品（任意）は入力した物。入力の無い記号は、金物名の「又はこれらと同等以上の接合方法」とする。"};
  if (over > 0) t.notes.push_back("要確認：N値が " + number(construction::jointMethods().back().upTo, 1) + " を超える柱が " + std::to_string(over) +
                                  " 本あります（告示1460号 表三の範囲外。構造計算等で確かめます）。");
  if (unknown > 0) t.notes.push_back("未評価：N値を求められない柱が " + std::to_string(unknown) + " 本あり、上の数に入っていません（柱頭柱脚金物算定表の理由）。");
  std::string sources;
  for (const auto& [mark, p] : products) sources += (sources.empty() ? "" : "、") + mark + " " + p.source;
  if (!sources.empty()) t.notes.push_back("製品の資料：" + sources);
  if (const std::string others = otherColumnNote(document); !others.empty()) t.notes.push_back(others);  // lane housefix2
  return t;
}

draw::Table specificationTable(const Document& document) {
  draw::Table t;
  t.title = "仕様表";
  t.headers = {"区分", "事項", "内容", "状態", "詳しくは"};
  t.keyColumns = 2;  // lane sectab: 区分 and 事項 name the row
  const auto materials = materialTableOf(document);
  const auto study = foundationGroundStudy(document);
  bool foundation = false;
  for (const FoundationRow& r : study.rows)
    foundation |= r.part != "地盤";
  const auto fenceRows = fenceSpecificationRows(document);  // docs/lanes/fence.md
  if (materials.rows.empty() && !foundation && fenceRows.empty()) return t;
  // 1. The foundation: its rows of the 基礎・地盤説明書 (the ground's own rows stay there).
  const std::string base = "基礎の構造方法・寸法・材料";
  const std::string detail = foundationDetailTitle(document);  // lane readfix: the sheet's own name
  const std::string ground = "基礎・地盤説明書" + (detail.empty() ? std::string() : "・" + detail);
  if (!foundation)
    t.rows.push_back({base, "種類", "モデルに基礎の計画がありません（ツール › 基礎 › 布基礎計画・べた基礎計画で作ります）", "未入力", "基礎・地盤説明書"});
  for (const FoundationRow& r : study.rows) {
    if (r.part == "地盤") continue;
    // Lane permitread2 (例題J): the 人通口's bars are on their own drawing, not on the section through the foundation.
    const bool passage = r.item == "人通口" && r.value.find("横筋") != std::string::npos;
    t.rows.push_back({base, r.part + "　" + r.item, r.value, r.result, passage ? std::string("基礎・地盤説明書・構造詳細図（人通口まわりの補強）") : ground});
  }
  // 2. The members: role, section, count, material and grade.
  const std::string members = "部材の寸法・構造方法・材料";
  if (materials.rows.empty())
    t.rows.push_back({members, "木造の部材", "モデルに木造架構の部材がありません", "未入力", "使用構造材料一覧表"});
  for (const auto& r : materials.rows) {
    if (r.size() < 5 || r[0] == "野地板") continue;  // (below, in the drawings' words)
    std::string text = r[1] + " mm　" + r[2] + (r[0].find("合板") != std::string::npos ? " 枚　" : " 本　") + r[3];
    if (r[4] != "未入力") text += "　" + r[4];
    const bool differs = r[0] == "床下地合板" && namedThicknessDiffers(r[1], r[3] + " " + r[4]);  // lane drawsmall3
    if (differs) text += "（名前の厚さと部材の厚さが違う）";
    t.rows.push_back({members, r[0], text, r[3] == "未入力" ? "未入力" : differs ? "要確認" : "入力済み", "使用構造材料一覧表"});
  }
  for (const auto& line : construction::roofPartLines(document))  // lane roofux1fix: one sentence, as on the 小屋伏図・矩計図
    if (construction::materialWithPart(line.role))
      t.rows.push_back({members, line.name, line.words, line.words.find("未入力") == std::string::npos ? "入力済み" : "未入力", "小屋伏図・矩計図"});
  const StructuralSpecs specs = structuralSpecsOf(document);
  t.rows.push_back({members, "軸組等の構造方法（令第46条）", specs.frameMethod.empty() ? "未入力" : specs.frameMethod,
                    specs.frameMethod.empty() ? "未入力" : "入力済み", "構造詳細図（仕様）・耐力壁仕様一覧"});
  // 3. The joints: as given, and the column hardware from the N-value calculation.
  const std::string joints = "接合部の構造方法";
  t.rows.push_back({joints, "継手・仕口の構造方法（令第47条）", jointFormWords(document).content, jointFormWords(document).state, "構造詳細図（仕様）"});
  if (!materials.rows.empty()) {
    std::map<std::string, int> heads, feet;
    int evaluated = 0, open = 0;
    if (const auto made = construction::columnNValues(document)) {
      const nlohmann::json n = nlohmann::json::parse(*made, nullptr, false);
      if (n.is_object())
        for (const auto& c : n.value("columns", nlohmann::json::array())) {
          if (c.value("status", std::string()) != "evaluated") {
            ++open;
            continue;
          }
          ++evaluated;
          ++heads[c.value("head", std::string("?"))];
          ++feet[c.value("foot", std::string("?"))];
        }
    }
    const auto list = [](const std::map<std::string, int>& counts) {
      std::string s;
      for (const auto& [mark, n] : counts) s += (s.empty() ? "" : "、") + mark + " " + std::to_string(n);
      return s.empty() ? std::string("なし") : s;
    };
    // Lane submitset: the heads and the feet on rows of their own (one row ran off an A3 paper's table: 例題F・H).
    const std::string state = open > 0 || evaluated == 0 ? "要確認" : "計算値";
    if (evaluated == 0) {
      t.rows.push_back({joints, "柱頭・柱脚の接合方法（N値計算）", "求めた柱がありません", state, "柱頭柱脚金物算定表"});
    } else {
      const std::string more = open > 0 ? "。求められない柱 " + std::to_string(open) + " 本" : std::string();
      t.rows.push_back({joints, "柱頭の接合方法（N値計算）", list(heads) + "（柱 " + std::to_string(evaluated) + " 本）" + more, state,
                        "柱頭柱脚金物算定表"});
      t.rows.push_back({joints, "柱脚の接合方法（N値計算）", list(feet), state, "柱頭柱脚金物算定表"});
    }
    if (const OtherColumnJoints others = otherColumnJoints(document); !others.columns.empty())  // lane housefix2
      t.rows.push_back({joints, "耐力壁の付かない柱の柱頭・柱脚（令第47条）", otherColumnNote(document), others.known() ? "入力済み" : "未入力", "接合金物の一覧"});
  }
  // Lane submitset: the framing plans' and the 軸組図's matters (審査マニュアル 1-8, 令第44条〜第47条), so the 仕様表 can stand
  // for them when they are not attached (特定木造建築物).
  for (auto& row : framingSpecificationRows(document)) t.rows.push_back(std::move(row));
  if (const auto attic = atticVentOf(document))  // lane housefix2
    t.rows.push_back({"小屋裏（天井断熱）", "小屋裏換気", attic->words, attic->given ? "入力済み" : "未入力", ""});
  // 4. The openings: one row per mark of the 建具表.
  const std::string openings = "開口部の形状・寸法";
  const OpeningSchedule schedule = openingSchedule(document);
  if (schedule.types.empty()) t.rows.push_back({openings, "開口", "モデルに開口がありません", "", "建具表"});
  for (const OpeningTypeRow& r : schedule.types) {
    std::string text = kindName(r.kind) + (r.fitting.empty() ? std::string() : "　" + r.fitting) + "　幅 " + number(r.width, 0) +
                       " × 高さ " + r.shape().heightWords() + " mm　" + std::to_string(r.count) + " か所";
    t.rows.push_back({openings, r.mark, text, r.mixed ? "要確認" : "", "建具表"});
  }
  t.notes = {
      "建築基準法施行規則 第1条の3 表二（一）の「仕様表」（特定木造建築物）に明示すべき事項（基礎の構造方法・寸法・材料の種別、"
      "部材（接合部を含む）の寸法・構造方法・材料の種別、開口部の形状・寸法）を、同じモデルから集めた表です"
      "（https://laws.e-gov.go.jp/law/325M50004000040 、2026-11-30 確認）。",
      "「詳しくは」の図書に、同じ値とその根拠があります。材料・構造方法は入力した値で、品質や製品の確認はしていません。",
  };
  // docs/lanes/fence.md: the fences (熊本県 作成例 0-3 の形; the lane's decision 5: in place of a 構造詳細図).
  t.rows.insert(t.rows.end(), fenceRows.begin(), fenceRows.end());
  if (const auto note = fenceSpecificationNote(document); !note.empty()) t.notes.push_back(note);
  return t;
}

bool isFloorLevelName(const std::string& name) {
  return floorLevelStorey(name) != 0 || (name.size() >= 2 && name.compare(name.size() - 2, 2, "FL") == 0);
}
bool levelNameOfFloor(const std::string& name, const std::string& floor) {
  if (const int want = floorLevelStorey(floor + "FL")) return floorLevelStorey(name) == want;
  const auto space = name.rfind(' ');
  return (space == std::string::npos ? name : name.substr(space + 1)) == floor + "FL";
}
int floorLevelStorey(const std::string& name) {
  const auto space = name.rfind(' ');
  std::string word = space == std::string::npos ? name : name.substr(space + 1);
  // full-width figures (「１階」) as ASCII
  static const char* const wide[] = {"０", "１", "２", "３", "４", "５", "６", "７", "８", "９"};
  for (int d = 0; d < 10; ++d)
    for (std::size_t at = word.find(wide[d]); at != std::string::npos; at = word.find(wide[d], at))
      word.replace(at, std::string(wide[d]).size(), 1, char('0' + d));
  bool basement = false;
  if (!word.empty() && (word[0] == 'B' || word[0] == 'b')) {
    basement = true;
    word.erase(0, 1);
  } else if (word.rfind("地下", 0) == 0) {
    basement = true;
    word.erase(0, std::string("地下").size());
  }
  std::size_t digits = 0;
  while (digits < word.size() && word[digits] >= '0' && word[digits] <= '9') ++digits;
  if (digits == 0 || digits > 2 || word[0] == '0') return 0;
  const std::string rest = word.substr(digits);
  if (rest != "FL" && rest != "F" && rest != "階") return 0;
  const int n = std::stoi(word.substr(0, digits));
  return basement ? -n : n;
}

std::string levelLabel(const Document& document, const std::string& name) {
  const auto space = name.rfind(' ');
  if (space == std::string::npos || space == 0 || space + 1 >= name.size()) return name;
  const std::string prefix = name.substr(0, space), bare = name.substr(space + 1);
  const auto own = std::find_if(document.settings().levels.begin(), document.settings().levels.end(), [&](const FloorLevel& l) { return l.name == name; });
  // Lane permitread3: the model's own level of that label at the same height is the same level (「GL・木造架構 1 GL」): not kept apart.
  const auto same = [&](const FloorLevel& l) { return own != document.settings().levels.end() && std::abs(l.elevation - own->elevation) < 0.5; };
  for (const FloorLevel& l : document.settings().levels)
    if ((l.name == bare && !same(l)) || (l.name != name && l.name.size() > bare.size() && l.name.compare(l.name.size() - bare.size() - 1, std::string::npos, " " + bare) == 0))
      return name;  // the label is another level's too (its name, or in another frame): kept apart
  for (const Object& o : document.objects())
    if (o.name == prefix)
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) return bare;
  return name;
}

FrameNameOff frameNameOff(const Document& document) {
  std::set<std::string> frames;
  for (const FloorLevel& l : document.settings().levels)
    for (const Object& o : document.objects())
      if (o.isContainer() && !o.name.empty() && l.name.size() > o.name.size() + 1 && l.name.compare(0, o.name.size() + 1, o.name + " ") == 0) frames.insert(o.name + " ");
  FrameNameOff out;
  if (frames.size() != 1) return out;
  out.prefix = *frames.begin();
  for (const FloorLevel& l : document.settings().levels)
    if (l.name.rfind(out.prefix, 0) == 0 && std::any_of(document.settings().levels.begin(), document.settings().levels.end(), [&](const FloorLevel& o) { return o.name == l.name.substr(out.prefix.size()) && std::abs(o.elevation - l.elevation) >= 0.5; }))
      out.kept.push_back(l.name);
  return out;
}
std::string FrameNameOff::operator()(std::string text) const {
  if (prefix.empty()) return text;
  for (std::size_t at = text.find(prefix); at != std::string::npos; at = text.find(prefix, at)) {
    if (std::any_of(kept.begin(), kept.end(), [&](const std::string& name) { return text.compare(at, name.size(), name) == 0; })) at += prefix.size();
    else text.erase(at, prefix.size());
  }
  return text;
}

std::string permitArea(double mm2, bool unit) {
  const double cut = std::floor(mm2 / 1e6 * 100.0 + 1e-7) / 100.0;
  return number(cut, 2) + (unit ? " m²" : "");
}

double permitAreaValue(const Document& document, double mm2) {
  if (drawingChoices(document).areaRounding == "round") return std::round(mm2 / 1e6 * 100.0) / 100.0;
  return std::floor(mm2 / 1e6 * 100.0 + 1e-7) / 100.0;
}

std::string permitArea(const Document& document, double mm2, bool unit) {
  return number(permitAreaValue(document, mm2), 2) + (unit ? " m²" : "");
}

double permitRatioPercent(const Document& document, double areaMm2, double siteMm2) {
  const double site = permitAreaValue(document, siteMm2);
  if (!(site > 0)) return 0.0;
  return std::ceil(permitAreaValue(document, areaMm2) / site * 100.0 * 100.0 - 1e-6) / 100.0;
}

OtherSiteBuildings otherSiteBuildings(const Document& document) {
  OtherSiteBuildings out;
  const auto given = projectOutline(document);
  const auto figure = [&](const char* key) -> std::optional<double> {
    const auto it = given.find(key);
    if (it == given.end()) return std::nullopt;
    char* end = nullptr;
    const double v = std::strtod(it->second.c_str(), &end);
    return end != it->second.c_str() && *end == '\0' && v >= 0 ? std::optional<double>(v) : std::nullopt;
  };
  const auto count = figure("form_building_other"), building = figure("form_building_other_area"), floor = figure("form_building_other_floor");
  if (count) out.count = static_cast<int>(*count);
  out.buildingMm2 = building.value_or(0.0) * 1e6;
  out.floorMm2 = floor.value_or(0.0) * 1e6;
  // Lane codereview2: a number that cannot be read (「1棟」) is not none; and an area given with the number 0 (a shed of 10 m² or
  // less) is in the rates, so in the 合計 too.
  const auto entry = given.find("form_building_other");
  const bool unread = entry != given.end() && !entry->second.empty() && !count;
  if (out.count <= 0 && (unread || out.buildingMm2 > 0 || out.floorMm2 > 0)) out.count = 1;
  out.known = out.count <= 0 || (building && floor);
  return out;
}

const SiteRoad* widestSiteRoad(const Document& document) {
  const SiteRoad* widest = nullptr;
  for (const SiteRoad* r : frontRoads(document))
    if (!widest || r->widthMm > widest->widthMm) widest = r;
  return widest;
}

std::vector<const SiteRoad*> frontRoads(const Document& document, std::vector<const SiteRoad*>* left) {
  std::vector<const SiteRoad*> all, touching, short_;
  const auto& site = document.settings().siteBoundary;
  if (site && site->road) all.push_back(&*site->road);
  if (site)
    for (const SiteRoad& r : site->otherRoads) all.push_back(&r);
  for (const SiteRoad* r : all) (r->frontageMm > 0 && r->frontageMm < 2000.0 ? short_ : touching).push_back(r);
  if (touching.empty()) return all;
  if (left) *left = short_;
  return touching;
}

std::string permitRatioText(double percent) {
  char b[32];
  std::snprintf(b, sizeof b, "%.2f %%", percent);
  return b;
}

bool legalFloorKnown(const AreaTable& areas) {
  bool any = false;
  for (const AreaRow& r : areas.rows) {
    if (!r.enclosedKnown) continue;  // rooms at no level's height: no storey
    if (!r.legalKnown) return false;
    any = true;
  }
  return any;
}

double permitTotalFloorArea(const Document& document, const AreaTable& areas) {
  double written = 0;
  for (const AreaRow& r : areas.rows)
    if (r.legalKnown && r.regions > 0) written += permitAreaValue(document, r.legalFloor);
  return written;
}

double permitRatioFloorArea(const Document& document, const AreaTable& areas) {
  const double written = permitTotalFloorArea(document, areas);
  return std::abs(areas.ratioTotal - areas.legalTotal) < 1.0 && written > 0 ? written : permitAreaValue(document, areas.ratioTotal);
}

std::string permitAreaRule(const Document& document) {
  return drawingChoices(document).areaRounding == "round" ? "小数第3位を四捨五入" : "小数第3位以下を切り捨て";
}

double permitTotalFloorArea(const AreaTable& areas) {
  double written = 0;
  for (const AreaRow& r : areas.rows)
    if (r.legalKnown && r.regions > 0) written += std::floor(r.legalFloor / 1e6 * 100.0 + 1e-7) / 100.0;
  return written;
}

namespace {
// Lane wording2: the app's own kinds, the English of older files and the Japanese of Modeler::uniqueName (lane wording).
const std::vector<std::pair<std::string, std::string>>& appNameKinds() {
  static const std::vector<std::pair<std::string, std::string>> kinds{
      {"Wall", "壁"},      {"Roof", "屋根"}, {"Stair", "階段"},   {"Slab", "床"},   {"Column", "柱"},
      {"Beam", "梁"},      {"Balcony", "バルコニー"}, {"Porch", "ポーチ"}, {"Canopy", "庇"}, {"Room", "室"},
      {"Ceiling", "天井"}, {"Opening", "開口"}, {"Flashing", "雨押さえ"}};
  return kinds;
}
// "Kind N" (the whole name) → the kind and the number, or nothing.
std::optional<std::pair<std::string, std::string>> splitAppName(const std::string& name) {
  const std::size_t space = name.rfind(' ');
  if (space == std::string::npos || space == 0 || space + 1 >= name.size()) return std::nullopt;
  if (name.find_first_not_of("0123456789", space + 1) != std::string::npos) return std::nullopt;
  return std::make_pair(name.substr(0, space), name.substr(space + 1));
}
}  // namespace

std::string shownName(const std::string& name) {
  const auto split = splitAppName(name);
  if (!split) return name;
  for (const auto& [english, japanese] : appNameKinds())
    if (split->first == english) return japanese + " " + split->second;
  return name;
}

std::string shownNames(const std::string& text) {
  if (text.empty()) return text;
  // Quick: most texts have none (the AI's answers are read whole, docs/lanes/wording2.md).
  if (std::none_of(appNameKinds().begin(), appNameKinds().end(),
                   [&](const auto& k) { return text.find(k.first + ' ') != std::string::npos; }))
    return text;
  static const std::regex own(
      R"(\b(Wall|Roof|Stair|Slab|Column|Beam|Balcony|Porch|Canopy|Room|Ceiling|Opening|Flashing) ([0-9]+)\b)");
  std::string out;
  std::size_t last = 0;
  for (auto it = std::sregex_iterator(text.begin(), text.end(), own); it != std::sregex_iterator(); ++it) {
    out += text.substr(last, static_cast<std::size_t>(it->position()) - last);
    out += shownName((*it)[1].str() + " " + (*it)[2].str());
    last = static_cast<std::size_t>(it->position() + it->length());
  }
  if (last == 0) return text;
  out += text.substr(last);
  return out;
}

bool nameHas(const std::string& name, const std::string& part) {
  if (name.find(part) != std::string::npos) return true;
  const std::string shown = shownName(name);
  if (shown != name && shown.find(part) != std::string::npos) return true;
  // A name the app gives now (壁 3) found by the English of older files (Wall).
  if (const auto split = splitAppName(name))
    for (const auto& [english, japanese] : appNameKinds())
      if (split->first == japanese && (english + " " + split->second).find(part) != std::string::npos) return true;
  return false;
}

bool isAppDefaultName(const std::string& name) {
  const std::size_t space = name.rfind(' ');
  if (space == std::string::npos || space == 0 || space + 1 >= name.size()) return false;
  if (name.find_first_not_of("0123456789", space + 1) != std::string::npos) return false;
  // Lane wording (U-06): the app's own names are in Japanese now (壁 3, 屋根 1); the English ones of older files too.
  static const std::set<std::string> own{"壁", "屋根", "床", "室", "階段", "雨押さえ", "庇", "バルコニー", "天井", "開口"};
  if (own.count(name.substr(0, space))) return true;
  return std::all_of(name.begin(), name.begin() + static_cast<std::ptrdiff_t>(space),
                     [](char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ' '; });
}

bool isGroundLevelName(const std::string& name) {
  std::string n = name;
  n.erase(std::remove(n.begin(), n.end(), ' '), n.end());
  std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  if (n == "GL") return true;
  // a frame's own ground level ("木造架構 1 GL")
  return name.size() > 3 && name.compare(name.size() - 3, 3, " GL") == 0;
}

bool levelIsStorey(const std::vector<FloorLevel>& levels, const FloorLevel& level) {
  const bool anyFloor = std::any_of(levels.begin(), levels.end(), [](const FloorLevel& l) { return isFloorLevelName(l.name); });
  return !anyFloor || isFloorLevelName(level.name);
}

bool levelIsBasement(const FloorLevel& level) { return level.basement == "yes" || (floorLevelStorey(level.name) < 0 && level.basement != "no"); }

bool levelIsBasement(const Document& document, const FloorLevel& level) {
  if (level.basement == "yes" || level.basement == "no") return level.basement == "yes";
  const auto grounds = basementGrounds(document).grounds;
  if (std::any_of(grounds.begin(), grounds.end(), [&](const BasementGround& g) { return level.elevation < g.z - 1.0; }))
    for (const AreaRow& r : areaTable(document).rows)
      if (r.enclosedKnown && std::abs(r.elevation - level.elevation) < 1.0 && (r.judgement.state == "地階" || r.judgement.state == "地階でない")) return r.basement;
  return levelIsBasement(level);
}

std::vector<FloorLevel> buildingStoreys(const Document& document) {
  std::vector<FloorLevel> all, out;
  for (const FloorLevel& l : document.settings().levels)
    if (isFloorLevelName(l.name)) all.push_back(l);
  std::stable_sort(all.begin(), all.end(), [](const FloorLevel& a, const FloorLevel& b) { return a.elevation < b.elevation; });
  const bool numbered = std::any_of(all.begin(), all.end(), [](const FloorLevel& l) { return floorLevelStorey(l.name) != 0; });
  std::set<std::string> seen;
  for (const FloorLevel& l : all) {
    const int storey = floorLevelStorey(l.name);
    if (numbered && storey == 0) continue;  // RFL beside 1FL, 2FL
    if (atticFloorLevel(document, l)) continue;
    const auto space = l.name.rfind(' ');
    const std::string key = storey != 0 ? std::to_string(storey) : space == std::string::npos ? l.name : l.name.substr(space + 1);
    if (seen.insert(key).second) out.push_back(l);
  }
  return out;
}

std::vector<FloorLevel> storeysAboveGround(const Document& document) {
  std::vector<FloorLevel> out;
  for (const FloorLevel& l : buildingStoreys(document))
    if (!levelIsBasement(document, l)) out.push_back(l);  // lane codereview4: by its figures too
  return out;
}

draw::Table interiorMaterialTable(const Document& document) {
  draw::Table t;
  t.title = "使用建築材料表";
  t.headers = {"室名", "階", "部位", "仕上げ", "ホルムアルデヒドの区分", "表示", "令20条の7", "資料"};
  const auto given = Modeler::interiorMaterialsOf(document);
  int missing = 0, forbidden = 0, limited = 0;
  // docs/467 §5: a hall or a toilet on a 居室's way to the exhaust is read as 居室 in the whole of this 節 (令第20条の7
  // 第1項第一号's 括弧書き), so its interior too, as the volume ventilated counts it.
  const std::map<ObjectId, VentilationRoute> routes = ventilationRoutes(document);
  std::string bare;
  for (const RoomRow& r : roomSchedule(document).rows) {
    const bool route = routes.count(r.id) > 0;
    if (r.daylightKind == "none" && !route) continue;
    if (r.floor.empty() && r.wall.empty() && r.ceiling.empty()) bare += (bare.empty() ? "" : "・") + r.name;
    // Lane hlast (例題H の 3 回目の比べ 申7): the fittings' inner side too (令第20条の7 counts it in the interior).
    const std::pair<const char*, const std::string*> parts[] = {{"床", &r.floor}, {"壁", &r.wall}, {"天井", &r.ceiling}, {"建具", &r.fittings}};
    for (const auto& [part, finish] : parts) {
      if (finish->empty()) continue;
      const Modeler::InteriorMaterial* m = nullptr;
      for (const auto& g : given)
        if (g.name == *finish) m = &g;
      std::string cls = "未入力", rule = "区分を入れて照合";
      if (!m || m->cls.empty()) {  // docs/lanes/fire.md: a material given only its fire class
        ++missing;
      } else if (m->cls == "first") {
        cls = "第一種";
        rule = "使用できない（第1項第1号）";
        ++forbidden;
      } else if (m->cls == "second" || m->cls == "third") {
        cls = m->cls == "second" ? "第二種" : "第三種";
        rule = "使用面積の制限（第1項第2号）。使用面積の表で照合";
        ++limited;
      } else {
        cls = "規制対象外";
        rule = "制限なし";
      }
      t.rows.push_back({r.name + (route ? routes.at(r.id).mark() : ""), r.level, part, *finish, cls, m ? m->mark : "", rule, m ? m->source : ""});
    }
  }
  if (t.rows.empty()) return t;
  t.notes = {"居室（居室でないと入れた室を除く）の床・壁・天井の仕上げと、材料ごとに入れたホルムアルデヒドの区分です。",
             "根拠：建築基準法施行令 第20条の7（e-Gov で 2026-11-26 に確認）。建具の室内側も内装に含まれる（行「建具」）。"};
  if (!routes.empty())
    t.notes.push_back("（経路）：居室ではないが、居室から排気までの換気経路に入り、令第20条の7 第1項第一号の括弧書き（常時開放された開口部を"
                      "通じて居室と相互に通気が確保される廊下その他の部分）により居室に含める室。必要換気量の計算の（経路）と同じ室です。");
  if (std::any_of(routes.begin(), routes.end(), [](const auto& r) { return r.second.chosen; }))
    t.notes.push_back("（換気対象）：採光では居室に数えていないが、室の入力で全般換気の対象に入れた室。必要換気量の計算の（換気対象）と同じ室で、"
                      "内装の材料も同じ条で照合します。");
  if (!bare.empty()) t.notes.push_back("仕上げが未入力の室：" + bare + "。");
  {
    // Lane hlast: the rooms whose fittings' material is not given (室のプロパティの「建具」、AI は set_room_finish の fittings).
    std::string without;
    for (const RoomRow& r : roomSchedule(document).rows)
      if ((r.daylightKind != "none" || routes.count(r.id)) && r.fittings.empty() && (!r.floor.empty() || !r.wall.empty() || !r.ceiling.empty()))
        without += (without.empty() ? "" : "・") + r.name;
    if (!without.empty()) t.notes.push_back("建具の室内側の材料が未入力の室：" + without + "。");
  }
  if (missing > 0) t.notes.push_back("区分が未入力の行が " + std::to_string(missing) + " 行あります。");
  if (forbidden > 0) t.notes.push_back("第一種の材料を使う行が " + std::to_string(forbidden) + " 行あります。居室の内装には使えません。");
  if (limited > 0)
    t.notes.push_back("第二種・第三種の材料の面積は「ホルムアルデヒド発散建築材料の使用面積」の表で照合します。");
  return t;
}

// docs/314: 令第20条の7第1項第2号 per living room: the areas finished with 第二種 / 第三種 materials times the
// table's figures (by 住宅等の居室 or not and the air changes n = V / (A h)) against the room's floor area.
// Floor and ceiling: the inner floor area; walls: the inner perimeter times the ceiling height, openings not
// taken off (on the safe side). Read on e-Gov 2026-11-27.
draw::Table interiorAreaTable(const Document& document) {
  draw::Table t;
  t.title = "ホルムアルデヒド発散建築材料の使用面積";
  t.headers = {"室名", "階", "居室の区分", "床面積 (m²)", "換気回数 (回/h)", "第二種の面積 (m²)", "第三種の面積 (m²)",
               "N2·S2＋N3·S3 (m²)", "令20条の7第1項第2号"};
  const auto given = Modeler::interiorMaterialsOf(document);
  const auto classOf = [&](const std::string& finish) {
    for (const auto& g : given)
      if (g.name == finish) return g.cls;
    return std::string();
  };
  const auto rooms = roomSchedule(document).rows;
  // A shared ventilation unit: its airflow over the rooms it serves (Σ A h).
  // Lane auditfix2: with the rooms on their way to the exhaust, 居室 too for this 節 (VentilationUnits.h).
  std::map<std::string, double> unitVolume;
  // Lane lawsafe1: A is the 床面積 (壁芯, 令第2条第1項第3号), as Vr has it: over the inner area the rate came out too high.
  std::map<ObjectId, double> roomVolume, routeVolume;
  for (const RoomRow& r : rooms)
    if (r.counted && r.ceilingHeight > 0) roomVolume[r.id] = roomAirVolume(r);  // with the 吹抜け over it (lane housefix2)
  for (const RoomRow& r : rooms)
    if (!r.fanUnit.empty() && roomVolume.count(r.id)) unitVolume[r.fanUnit] += roomVolume.at(r.id);
  const std::vector<VentilationUnitNeed> units = ventilationUnits(document);
  for (const VentilationUnitNeed& u : units) {
    double v = 0;
    for (const ObjectId& id : u.others) {
      const auto row = std::find_if(rooms.begin(), rooms.end(), [&](const RoomRow& r) { return r.id == id; });
      if (row != rooms.end() && roomVolume.count(id) && (u.name.empty() || row->fanUnit != u.name)) v += roomVolume.at(id);
    }
    if (!u.name.empty()) unitVolume[u.name] += v;
    else if (!u.rooms.empty()) routeVolume[u.rooms.front()] = v;
  }
  const std::map<ObjectId, VentilationRoute> routes = ventilationRoutes(document);  // docs/467 §5, as in the 使用建築材料表
  int over = 0, open = 0, notTold = 0;
  for (const RoomRow& r : rooms) {
    const auto route = routes.find(r.id);
    if (r.daylightKind == "none" && route == routes.end()) continue;
    const std::string f = classOf(r.floor), w = classOf(r.wall), c = classOf(r.ceiling);
    const auto limited = [](const std::string& k) { return k == "second" || k == "third"; };
    const std::string b = classOf(r.fittings);
    if (!limited(f) && !limited(w) && !limited(c) && !limited(b)) continue;
    const bool dwelling = r.daylightKind == "dwelling" || (route != routes.end() && route->second.dwelling);
    const bool kindOpen = r.daylightKind.empty() && route == routes.end();  // lane lawsafe1: the larger of both kinds' figures
    const std::string kindText = kindOpen ? "未入力" : dwelling ? "住宅等の居室" : "住宅等の居室以外";
    char a[32], nText[32], s2Text[32], s3Text[32], sum[32];
    if (!r.innerKnown || !(r.ceilingHeight > 0) || !openVoidOf(r).empty()) {
      ++open;
      t.rows.push_back({r.name, r.level, kindText, "", "", "", "", "",
                        "未評価（内法の面積・天井高が要る）"});
      continue;
    }
    const double area = r.innerArea / 1e6, h = r.ceilingHeight / 1000.0;
    double wallArea = r.innerPerimeter / 1000.0 * h;  // lane housefix2: with the 吹抜け's
    for (const RoomVoid& above : r.voids) wallArea += above.wallM2;
    double s2 = 0, s3 = 0;
    for (const auto& [k, s] : {std::pair<std::string, double>{f, area}, {w, wallArea}, {c, area}}) {
      if (k == "second") s2 += s;
      if (k == "third") s3 += s;
    }
    std::optional<double> n;
    // Lane codereview3: a unit whose rooms or sum are not known, or that shares a way with another, gives no rate: the room that is
    // missing was left out of the volume, and the rate came out too high. Without one, the largest figures (その他の居室) are used.
    const VentilationUnitNeed* unit = ventilationUnitOf(units, r.id);
    const bool rateOpen = r.fanM3h > 0 && unit && (!unit->problem.empty() || !unit->sharedNames.empty() || unit->airflow < 0 ||
                                                     std::find(unit->cutOff.begin(), unit->cutOff.end(), r.id) != unit->cutOff.end());
    if (r.fanM3h > 0 && !rateOpen) {
      const double volume = !r.fanUnit.empty() && unitVolume.count(r.fanUnit) ? unitVolume.at(r.fanUnit)
                                                                                           : roomAirVolume(r) + (routeVolume.count(r.id) ? routeVolume.at(r.id) : 0.0);
      if (volume > 0) n = r.fanM3h / volume;
    }
    // docs/lanes/vent2.md: 告示273号 第1 (天井高 2.7m 以上, Vr = nAh met) counts as 0.7 回以上; 第2 as 0.5〜0.7 (住宅等以外).
    // Its own fan: the airflow against Vr (壁芯の床面積); a shared unit: the unit's rate against the route's n.
    const auto vr = requiredAirflow(r);
    const auto routeN = notice273N(r.hchoRoute, r.ceilingHeight);
    const bool airflowOk = r.fanM3h > 0 && !rateOpen && (!unit || unit->enough()) && vr && routeN &&
                           (r.fanUnit.empty() ? r.fanM3h + 1e-9 >= *vr : n && *n + 1e-9 >= *routeN);
    const auto band = notice273Band(r, airflowOk);
    double n2, n3;
    if (dwelling) {
      const bool high = (n && *n >= 0.7) || (band && *band >= 0.7);
      n2 = high ? 1.2 : 2.8;
      n3 = high ? 0.20 : 0.50;
    } else {
      const bool high = (n && *n >= 0.7) || (band && *band >= 0.7);
      const bool mid = !high && !kindOpen && ((n && *n >= 0.5) || band);
      n2 = high ? (kindOpen ? 1.2 : 0.88) : mid ? 1.4 : 3.0;
      n3 = high ? (kindOpen ? 0.20 : 0.15) : mid ? 0.25 : 0.50;
    }
    const double total = n2 * s2 + n3 * s3;
    std::snprintf(a, sizeof a, "%.2f", area);
    if (n) std::snprintf(nText, sizeof nText, "%.2f", *n);
    else std::snprintf(nText, sizeof nText, "%s", rateOpen ? "未評価（その他）" : "未入力（その他）");
    std::snprintf(s2Text, sizeof s2Text, "%.2f", s2);
    std::snprintf(s3Text, sizeof s3Text, "%.2f", s3);
    std::snprintf(sum, sizeof sum, "%.2f×%.2f＋%.2f×%.2f＝%.2f", n2, s2, n3, s3, total);
    const bool within = total <= area + 1e-9;
    // Lane codereview3: within, but not every material is in the sum: not told. (The fittings' area is not in the model.)
    std::string lacking;
    const auto lacks = [&](const std::string& what) { lacking += (lacking.empty() ? "" : "・") + what; };
    for (const auto& [part, name, k] : {std::tuple{"床", r.floor, f}, {"壁", r.wall, w}, {"天井", r.ceiling, c}})
      if (k.empty()) lacks(std::string(part) + (name.empty() ? "の仕上げ" : "の区分"));
    if (!r.fittings.empty() && b.empty()) lacks("建具の区分");
    if (limited(b)) lacks("建具の面積");
    if (r.ceilingSloped && limited(c)) lacks("勾配天井の実面積");  // lane lawsafe1: larger than its plan, which is what is counted
    const bool overRate = !within && !rateOpen;  // with the rate open the largest figures were used: over them is not yet over
    const bool ok = within && lacking.empty();
    over += overRate;
    notTold += !ok && !overRate;
    std::string nCell = nText;
    if (band) nCell += *band >= 0.7 ? "（告示273号 第1 で 0.7 以上相当）" : "（告示273号 第2 で 0.5〜0.7 相当）";
    t.rows.push_back({r.name, r.level, kindText, a, nCell, s2Text, s3Text, sum,
                      ok ? std::string("規定内") : overRate ? std::string("規定外")
                         : "未評価（" + (within ? lacking + "が未入力" : std::string("換気設備の受け持つ室が決まらない")) + "）"});
  }
  if (t.rows.empty()) return t;
  t.notes = {
      "第二種・第三種の材料を使う居室ごとに、その面積に令第20条の7第1項第2号の表の数値を掛けた合計と床面積を比べました。",
      "床・天井は内法の床面積、壁は内法の周長×天井高（開口部は差し引いていないので、大きめの値）。建具の室内側は面積の入力が無いので合計に含みません（第二種・第三種の建具のある室は未評価）。",
      "換気回数は 機械換気の有効換気量 ÷（壁芯の床面積×天井高）。同じ換気設備の室はまとめて計算。換気量が無い室は「その他の居室」の数値を使います。",
      "根拠：建築基準法施行令 第20条の7（e-Gov で 2026-11-27 に確認）。",
  };
  if (over > 0) t.notes.push_back("床面積を超える居室が " + std::to_string(over) + " 室あります。");
  if (notTold > 0) t.notes.push_back("未評価の居室が " + std::to_string(notTold) + " 室あります（材料の区分・建具の面積・換気設備の受け持つ室）。");
  if (open > 0) t.notes.push_back("内法の面積・天井高が無いため照合できない居室が " + std::to_string(open) + " 室あります。");
  return t;
}

std::string tableCsv(const draw::Table& table) {
  Csv csv;
  csv.line(table.headers);
  for (const auto& row : table.rows) csv.line(row);
  if (!table.notes.empty()) {
    csv.line({});
    for (const std::string& n : table.notes) csv.line({"注", n});
  }
  return csv.out.str();
}

std::string openingScheduleCsv(const OpeningSchedule& schedule) {
  Csv csv;
  csv.line({"符号", "種類", "建具", "幅(mm)", "高さ(mm)", "数", "腰高(mm)", "品番", "防火設備", "注"});  // docs/336
  int total = 0;
  for (const OpeningTypeRow& t : schedule.types) {
    std::string sills;
    for (double s : t.sills) sills += (sills.empty() ? "" : " / ") + number(s, 0);
    const std::string fire = t.fireSpec.empty() ? std::string()
                                                : t.fireSpec + (t.fireCertification.empty() ? std::string() : "（" + t.fireCertification + "）");
    csv.line({t.mark, kindName(t.kind), t.fitting, number(t.width, 0), t.shape().heightWords(), std::to_string(t.count), sills, t.product, fire,
              t.mixed ? "同じ符号に、種類・建具・大きさ・品番・防火設備の違う開口があります" : t.ownMark ? "手で決めた符号" : ""});
    total += t.count;
  }
  csv.line({"合計", "", "", "", "", std::to_string(total), "", "", "", ""});
  csv.line({});
  csv.line({"符号", "種類", "建具", "幅(mm)", "高さ(mm)", "腰高(mm)", "階", "壁", "壁の中の番号", "品番"});
  for (const OpeningRow& r : schedule.rows)
    if (!r.forStair)
      csv.line({r.mark, kindName(r.kind), r.fitting, number(r.width, 0), r.shape().heightWords(), number(r.sill, 0), r.level, r.hostName,
              std::to_string(r.index), r.product});
  csv.line({});
  csv.line({"注", "符号は、手で決めたものはそのまま、ほかは種類・建具・幅・高さ・防火設備が同じ開口に同じものを付けています（モデルから毎回読み直します）。"});
  return csv.out.str();
}

std::string roomScheduleCsv(const RoomSchedule& schedule) {
  Csv csv;
  csv.line({"室名", "階", "壁芯(m2)", "内法(m2)", "内法の周長(m)", "状態", "用途", "床", "壁", "天井", "天井高(mm)"});
  for (const RoomRow& r : schedule.rows) {
    csv.line({r.name, r.level, r.closed ? number(r.centreArea / 1e6, 2) : "",
              r.closed ? (r.innerKnown ? number(r.innerArea / 1e6, 2) : "未評価") : "",
              r.closed && r.innerKnown ? number(r.innerPerimeter / 1e3, 2) : "",
              r.counted ? "閉じている" : !r.closed ? "閉じていない" : "ほかの室と同じ場所", r.use, r.floor, r.wall, r.ceiling,
              r.ceilingHeight > 0 ? number(r.ceilingHeight, 0) : r.noCeiling ? "天井なし" : ""});
  }
  csv.line({"合計（閉じている室だけ）", "", number(schedule.centreTotal / 1e6, 2),
            schedule.innerMissing == 0 ? number(schedule.innerTotal / 1e6, 2) : "未評価（内法が出ない室があります）", "", ""});
  csv.line({});
  csv.line({"注", "壁芯＝壁を描いた線の内側、内法＝壁の面の内側。法の床面積（算入・不算入の決まり）ではありません。"});
  return csv.out.str();
}

std::string areaTableCsv(const AreaTable& table) {
  Csv csv;
  csv.line({"階", "高さ(mm)", "壁で囲まれた面積・壁芯(m2)", "閉じた所の数", "室の数", "室のない閉じた所", "室の合計・壁芯(m2)",
            "室の合計・内法(m2)", "床スラブの面積(m2)", "床スラブの数", "読めない壁", "法の床面積", "建築面積"});
  for (const AreaRow& r : table.rows) {
    csv.line({r.level.empty() ? "（レベルなし）" : r.level, r.level.empty() ? "" : number(r.elevation, 0),
              r.enclosedKnown ? number(r.enclosedArea / 1e6, 2) : "", r.enclosedKnown ? std::to_string(r.regions) : "",
              std::to_string(r.rooms), r.enclosedKnown ? std::to_string(r.regionsWithoutRoom) : "", number(r.roomCentre / 1e6, 2),
              r.innerMissing == 0 ? number(r.roomInner / 1e6, 2) : "未評価", number(r.slabArea / 1e6, 2), std::to_string(r.slabs),
              std::to_string(r.unreadableWalls), !r.enclosedKnown ? "" : r.legalKnown ? number(r.legalFloor / 1e6, 2) : "未評価", ""});
  }
  const bool allKnown = legalFloorKnown(table);
  csv.line({"合計", "", number(table.enclosedTotal / 1e6, 2), "", "", "", number(table.roomCentreTotal / 1e6, 2), "",
            number(table.slabTotal / 1e6, 2), "", "", allKnown ? number(table.legalTotal / 1e6, 2) : "未評価",
            table.buildingKnown ? number(table.buildingArea / 1e6, 2) : "未評価"});
  csv.line({"容積率の算定の延べ面積", "", "", "", "", "", "", "", "", "", "", table.ratioKnown ? number(table.ratioTotal / 1e6, 2) : "未評価", ""});
  for (const AreaTable::RatioPart& part : table.ratioParts)
    csv.line({"  入れない部分：" + part.label, "", "", "", std::to_string(part.rooms), "", number(part.area / 1e6, 2), "", "", "", "",
              "-" + number(part.excluded / 1e6, 2), ""});
  csv.line({});
  csv.line({"注", "モデルから測った面積です。法の床面積・延べ面積・建築面積は、下の決まりで出しました（確認申請に使う時は、特定行政庁・確認検査機関の取扱いを確かめます）。"});
  for (const std::string& n : table.legalNotes) csv.line({"", n});
  return csv.out.str();
}

}  // namespace sbr::doc

namespace sbr::doc {
std::optional<double> lowestFloorHeight(const Document& document) { return lowestFloorHeightOf(document); }
// Lane permitspeed (docs/lanes/permitspeed.md): read from the document alone and asked for again and again by the permit
// workflow's stages (each stage several times): kept with the document while it is the same (Document::kept).
OpeningSchedule openingSchedule(const Document& document) {
  return document.keptButDevices<OpeningSchedule>("opening_schedule", [&] { return openingScheduleMade(document); });
}
RoomOpeningInputs roomOpeningInputs(const Document& document) {
  return document.keptButDevices<RoomOpeningInputs>("room_opening_inputs", [&] { return roomOpeningInputsMade(document); });
}
RoomOpeningInputs roomOpeningsAlone(const Document& document) {
  return document.keptButDevices<RoomOpeningInputs>("room_openings_alone", [&] { return roomOpeningsAloneMade(document); });
}
std::vector<DaylightFactorEstimate> daylightFactorEstimates(const Document& document) {
  return document.keptButDevices<std::vector<DaylightFactorEstimate>>("daylight_factor_estimates",
                                                            [&] { return daylightFactorEstimatesMade(document); });
}
}  // namespace sbr::doc

// Lane perf5: a part's job worked out (heightJob above), in this process or a worker. Reads nothing but the job.
namespace sbr::draw::detail {
std::string heightJobWorkedOut(const std::string& job) {
  using namespace sbr::doc;
  Unpacker in(job);
  std::uint32_t magic = 0;
  std::string partBytes, siteBytes;
  std::uint64_t count = 0;
  if (!in.raw(magic) || magic != kHeightJob || !in.text(partBytes) || !in.text(siteBytes) || !in.raw(count)) return {};
  std::optional<double> maximum;
  std::uint64_t controlling = 0;
  bool unknown = false, inSite = false;
  const auto answer = [&](const std::string& failure) {
    Packer o;
    o.raw(kHeightAnswer);
    o.text(failure);
    o.raw(static_cast<std::uint8_t>(maximum.has_value())), o.raw(maximum.value_or(0.0)), o.raw(controlling);
    o.raw(static_cast<std::uint8_t>(unknown)), o.raw(static_cast<std::uint8_t>(inSite));
    return o.take();
  };
  const TopoDS_Shape part = shapeOf(partBytes);
  if (part.IsNull()) return {};
  const auto bounds = geom::exactBounds(part);
  if (bounds.IsVoid() || bounds.IsOpen()) return answer("部材の範囲を測れません");
  const auto lo = bounds.CornerMin(), hi = bounds.CornerMax();
  for (std::uint64_t k = 0; k < count; ++k) {
    std::uint64_t patch = 0;
    double upper = 0, z = 0;
    std::uint8_t convex = 0, limited = 0;
    gp_Pln plane;
    std::string footprintBytes;
    if (!in.raw(patch) || !in.raw(upper) || !in.raw(z) || !in.raw(convex) || !in.raw(limited) || !in.raw(plane) || !in.text(footprintBytes)) return {};
    if (!limited && unknown) continue;
    if (maximum && upper < *maximum - tolerance::kLinear) break;  // nor can the ones after it
    const TopoDS_Shape read = shapeOf(footprintBytes);
    if (read.IsNull() || read.ShapeType() != TopAbs_FACE) return {};
    const TopoDS_Face footprint = TopoDS::Face(read);
    const std::array<gp_Pnt, 4> corners{gp_Pnt(lo.X(), lo.Y(), z), gp_Pnt(hi.X(), lo.Y(), z),
                                        gp_Pnt(hi.X(), hi.Y(), z), gp_Pnt(lo.X(), hi.Y(), z)};
    const bool whollyInside = convex && std::all_of(corners.begin(), corners.end(), [&](const auto& p) {
      const auto state = BRepClass_FaceClassifier(footprint, p, tolerance::kLinear).State();
      return state == TopAbs_IN || state == TopAbs_ON;
    });
    TopoDS_Shape relevant = part;
    if (!whollyInside) {
      const auto clipped = clipPartToHeightPatch(part, bounds, footprint, z);
      if (!clipped) return answer(clipped.error());
      relevant = *clipped;
      if (geom::exactBounds(relevant).IsVoid()) continue;
    }
    if (!limited) {
      unknown = true;
      continue;
    }
    auto normal = plane.Axis().Direction();
    if (normal.Z() < 0) normal.Reverse();
    gp_Trsf frame;
    frame.SetTransformation(gp_Ax3(plane.Location(), normal));
    const auto measured = geom::exactBounds(relevant.Moved(TopLoc_Location(frame)));
    if (measured.IsVoid() || measured.IsOpenZmax() || normal.Z() <= 0) return answer("部材の鉛直差を測れません");
    const double excess = measured.CornerMax().Z() / normal.Z();
    if (!maximum || excess > *maximum || (excess == *maximum && patch < controlling)) {
      maximum = excess;
      controlling = patch;
    }
  }
  if (!maximum && !unknown && !siteBytes.empty()) {
    const TopoDS_Shape site = shapeOf(siteBytes);
    if (site.IsNull() || site.ShapeType() != TopAbs_FACE) return {};
    const auto clipped = clipPartToHeightPatch(part, bounds, TopoDS::Face(site), geom::exactBounds(site).CornerMin().Z());
    if (!clipped) return answer(clipped.error());
    inSite = !geom::exactBounds(*clipped).IsVoid();
  }
  return answer({});
}
}  // namespace sbr::draw::detail
