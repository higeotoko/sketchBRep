#pragma once
// The document: object hierarchy, component definitions and settings.

#include <atomic>
#include <any>
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include <Bnd_Box.hxx>

#include "sbr/doc/Object.h"
#include "sbr/geom/Sun.h"

namespace sbr::doc {

struct CameraState {
  std::array<double, 3> eye{6000, -9000, 6000};
  std::array<double, 3> target{0, 0, 0};
  std::array<double, 3> up{0, 0, 1};
  bool perspective = true;
  double scale = 0.0;  // view scale; 0 = fit on load

  bool operator==(const CameraState& o) const {
    return eye == o.eye && target == o.target && up == o.up && perspective == o.perspective && scale == o.scale;
  }
};

// A saved view (SketchUp "scene"): named camera.
struct Scene {
  std::string name;
  CameraState camera;
  // The realistic display on or off when the scene is shown (docs/84);
  // none (scenes from before): the display stays as it is.
  std::optional<bool> realistic;

  bool operator==(const Scene& o) const { return name == o.name && camera == o.camera && realistic == o.realistic; }
};

// Section plane: hides the half-space the normal points to, so the model is
// seen cut open (plans and sections).
struct SectionPlane {
  std::string name;
  std::array<double, 3> origin{0, 0, 0};
  std::array<double, 3> normal{0, 0, -1};
  bool active = true;
  bool visible = true;  // plane marker; independent of clipping
  // Lane hdraw (例題H の最後の比べ #9, docs/lanes/hexample.md): a section of the drawing set (断面図), independent of `active`
  // (the one the view is cut by). When any vertical plane has it, the set draws every such plane (規則 第1条の3 表一 断面図
  // 「二面以上」); when none has it, as before: the active vertical one, else A-A and B-B through the building's middle.
  bool drawing = false;

  bool operator==(const SectionPlane& o) const {
    return name == o.name && origin == o.origin && normal == o.normal && active == o.active && visible == o.visible &&
           drawing == o.drawing;
  }
};

// A level (GL, 1FL, 2FL..., docs/45): a named height, world z. Shown as a
// line in fixed elevations, offered as a plan's work plane; members placed
// on a grid with levels keep their ends on them. `id` stays when renamed.
struct FloorLevel {
  std::string id;
  std::string name;
  double elevation = 0.0;
  // A4-4 (docs/lanes/basement.md): the designer's word on the storey on this level as a basement (令 1 条 2 号):
  // "" worked out from the numbers, "yes" said to be one (checked against the numbers), "no" not one.
  std::string basement;
  // A4-4: the part of the ground (SiteGround::zones, A4-1) the storey is judged against; "" every part.
  std::string groundZone;
  bool operator==(const FloorLevel& o) const {
    return id == o.id && name == o.name && elevation == o.elevation && basement == o.basement && groundZone == o.groundZone;
  }
};

// Independent view switches, matching section planes / cuts / fill.
struct SectionDisplay {
  bool planes = true;
  bool cuts = true;
  bool fill = true;
  bool operator==(const SectionDisplay& o) const { return planes == o.planes && cuts == o.cuts && fill == o.fill; }
  bool operator!=(const SectionDisplay& o) const { return !(*this == o); }
};

struct SiteNorth {
  double angle;  // clockwise degrees from model +Y
  std::string source;
  std::string checkedOn;
  bool operator==(const SiteNorth& other) const {
    return angle == other.angle && source == other.source && checkedOn == other.checkedOn;
  }
};

struct SiteRoad {
  std::array<std::array<double, 3>, 2> localEdge{};
  std::string kind;
  std::string source;
  double widthMm = 0;     // zero = unknown
  double frontageMm = 0;  // zero = unknown; user-confirmed, independent of the outline
  // Lane auditfix1 (規則1条の3 表二(二十八)「前面道路の路面の中心の高さ」): the road surface's height at its centre, model Z.
  std::optional<double> surfaceZ;
  bool operator==(const SiteRoad& other) const {
    return localEdge == other.localEdge && kind == other.kind && source == other.source &&
           widthMm == other.widthMm && frontageMm == other.frontageMm && surfaceZ == other.surfaceZ;
  }
};

struct SiteGroundPlacement {
  ObjectId building;
  std::array<double, 12> worldTransform{};
  bool operator==(const SiteGroundPlacement& other) const {
    return building == other.building && worldTransform == other.worldTransform;
  }
};

// A4-1 (docs/lanes/ground-zones.md): a part of the building for the ground level where the contact positions
// differ by more than 3 m (令 2 条 2 項). The division is the designer's: the part's spans of the contact perimeter,
// each [from X, from Y, to X, to Y] (world mm, on the perimeter), running in the measured points' order.
struct SiteGroundZone {
  std::string name;
  std::vector<std::array<double, 4>> spans;
  bool operator==(const SiteGroundZone& other) const { return name == other.name && spans == other.spans; }
};

struct SiteGround {
  ObjectId outline;
  std::string datum;
  std::string source;
  // Perimeter order, no repeated closing point. Each row is world X, world Y, and height from datum (mm).
  std::vector<std::array<double, 3>> samples;
  std::optional<SiteGroundPlacement> placement = std::nullopt;
  // docs/293: the datum's height in the model (Z, mm), when the person gives it: the ground level then has a
  // model height to compare with the level named GL and the height studies.
  std::optional<double> datumZ = std::nullopt;
  std::vector<SiteGroundZone> zones = {};  // A4-1: the designer's parts (empty: none)
  bool operator==(const SiteGround& other) const {
    return outline == other.outline && datum == other.datum && source == other.source &&
           samples == other.samples && placement == other.placement && datumZ == other.datumZ && zones == other.zones;
  }
};

struct SiteGroundReport {
  std::vector<gp_Pnt> vertices;
  std::vector<double> heightsMm;
  std::vector<double> lengthsMm;
  double lengthMm = 0;
  double weightedSumMm2 = 0;
  double averageMm() const { return weightedSumMm2 / lengthMm; }
};

struct SiteBoundary {
  ObjectId outline;
  std::string source;
  std::optional<SiteRoad> road = std::nullopt;  // the first road (前面道路)
  std::optional<SiteGround> ground = std::nullopt;
  // docs/369: the other roads of a site that touches more than one (角地), each on an edge of its own.
  std::vector<SiteRoad> otherRoads;
  bool operator==(const SiteBoundary& other) const {
    return outline == other.outline && source == other.source && road == other.road && ground == other.ground &&
           otherRoads == other.otherRoads;
  }
};

// docs/369: a road of the site with the boundary edge it is on (world points, in the outline's order).
struct SiteRoadEdge {
  std::array<gp_Pnt, 2> edge;
  const SiteRoad* road = nullptr;
  bool first = false;  // the first road (SiteBoundary::road)
};

// Lane lawsafe1: whether a road's kind (words of one's own are possible) says 法第42条第2項: 「2項」「２項」「二項」「みなし道路」.
bool secondParagraphRoad(const std::string& kind);
// 法第43条第1項: every road's 接する長さ given and none 2 m: the words (要確認: 第2項's 認定・許可); empty when not so.
std::string roadContactIssue(const std::vector<SiteRoadEdge>& roads);
// A 法42条2項 road without its width: its setback part is still in the 敷地面積 (令第2条第1項第1号 ただし書).
bool setbackNotTaken(const SiteBoundary& site);

// Lane draw5 (法第42条第2項): the setback is taken as 2 m from the centre line; the 3 m of a district 特定行政庁 designated
// under 同条第1項 (幅員 6 m) and the one-sided setback (a cliff, river or railway opposite) are not known from the input:
// said wherever a setback was taken off (the 敷地面積求積図, the 計画概要).
inline constexpr const char* kSecondRoadSetbackNote =
    "後退距離は 2 m で計算。幅員 6 m の区域の指定や、片側後退に当たらないかは特定行政庁に確かめる（法第42条第2項）";

struct SiteBoundaryGeometry {
  std::vector<gp_Pnt> vertices;  // world coordinates; the first point is not repeated
  // The site's area (敷地面積). Lane draw5 (令第2条第1項第1号 ただし書「法第四十二条第二項…の規定によつて道路の境界線とみなされる
  // 線と道との間の部分の敷地は、算入しない」): the registered site's outline less the part of it beyond each 法42条2項 road's
  // setback line (2 m from the road's centre line, on a road entered under 4 m wide: as it is now). A road entered 4 m
  // or wider is taken as set back already (the outline's edge is the setback line): nothing is taken off, never twice.
  double areaMm2 = 0;
  double outlineAreaMm2 = 0;                     // the outline's own area (as drawn)
  double setbackMm2 = 0;                         // the parts not counted (outline − site)
  std::vector<std::vector<gp_Pnt>> setbackParts;  // each road's part beyond its setback line (for the drawings)
  std::vector<gp_Pnt> counted;                   // the outline cut back to the setback lines (= vertices when none)
  std::optional<std::array<gp_Pnt, 2>> matchEdge(const gp_Pnt& a, const gp_Pnt& b) const;
};

struct DocumentSettings {
  std::string units = "mm";
  double linearTolerance = tolerance::kLinear;
  CameraState camera;
  std::vector<Scene> scenes;
  std::vector<SectionPlane> sections;
  SectionDisplay sectionDisplay;
  std::set<std::string> hiddenTags;  // objects with these tags are hidden
  std::vector<FloorLevel> levels;    // by elevation
  std::map<std::string, std::string> constructionOverrides;  // system -> JSON merge patch
  std::string wallCalculation = "{}";  // designations, loads and pinned coefficient table
  geom::SunSettings sun;               // date, time, place, north (docs/82)
  // Registered floor / roof types (docs/149): {"F1": {"part": "floor", "thickness": 200}, ...}.
  std::string elementTypes = "{}";
  std::optional<SiteNorth> siteNorth;
  std::optional<SiteBoundary> siteBoundary;
  // docs/212: stages of the permit workflow a person marked as looked at, with the fingerprint of
  // the rows they saw: {"3": {"fingerprint": "...", "on": "2026-11-21", "by": "...", "note": "..."}}.
  std::string permitConfirmations = "{}";
  // docs/214: the project's items that are not in the model (client, address, main use, kind of
  // work ...), as given: {"client": "...", "work_kind": "new", ...}.
  std::string projectOutline = "{}";
  // docs/224: the building's equipment for the energy documents (heating / cooling, ventilation,
  // hot water, lighting ...), as given: [{"kind": "ventilation", "name": "...", ...}, ...].
  std::string equipment = "[]";
  // docs/291: the structural timber's material and grade per member role, as given:
  // [{"role": "column", "material": "すぎ", "grade": "E70 機械等級区分", "source": "..."}, ...].
  std::string structuralMaterials = "[]";
  // docs/292: the interior finish materials' formaldehyde class (令 20 条の 7), per material name as written
  // on the rooms: [{"name": "フローリング", "class": "exempt", "mark": "F☆☆☆☆", "source": "..."}, ...].
  std::string interiorMaterials = "[]";
  // docs/308: the ground survey's results for the 基礎・地盤説明書, as given (FoundationGround.h):
  // {"survey_method": "...", "allowable_kn_m2": 30, "frost_depth_mm": 0, "source": "...", ...}.
  std::string foundationGround = "{}";
  // docs/311: the structural specifications for the 構造詳細図 (ColumnCheck.h StructuralSpecs), as given.
  std::string structuralSpecs = "{}";
  // docs/318: the height study's figures as the person typed them (HeightLimitStudy) with the site they were
  // typed for (its outline's points, zone and district): used only while the site is the same.
  std::string heightStudy = "{}";
  // docs/233: where the vicinity map is centred and how: {"lat": .., "lon": .., "zoom": 16, "layer": "std"}.
  std::string vicinityMap = "{}";
  // docs/365: the drawings' words the person moved by hand (U4): label key (draw::labelKey) -> where it is from the
  // point it names, in paper mm: {"基礎・土台伏図|member|B01 120×120|9100,0": [12.5, -8.0], ...}.
  std::string labelPlacements = "{}";
  // docs/369 (A8-4): the site plan's drainage (basins, pipes, the public sewer) and retaining walls, as given
  // (SiteDrainage.h): {"points": [...], "routes": [...], "sewers": [...], "retaining_walls": [...], "source": ...}.
  std::string siteDrainage = "{}";
  // docs/382 (A1-2): the products the person chose per joint mark of 告示1460号 表三 (optional; without one the mark's
  // method 「又はこれらと同等以上」 stands): [{"mark": "(と)", "product": "...", "source": "..."}, ...].
  std::string jointProducts = "[]";
  // docs/lanes/permit-gaps.md: the 鋼製束 products the person listed (each with its source), the one used for every steel
  // floor post and the ones chosen per post (by frame_key): {"products": [...], "use": "...", "posts": {key: name}}.
  std::string floorPostProducts = "{}";
  // A6-2 (docs/lanes/drawsmall.md): the drawings' pens the person set (DrawingStyle.h):
  // {"insulation_line": {"color": "#0000FF", "width": 1.0}}.
  std::string drawingStyle = "{}";
  // C9-1 (docs/lanes/ux4.md): the plan's drawing grid and work axis (WorkGrid.h):
  // {"snap": true, "pitch": 455, "axis_angle": 30, "origin": [x, y]}.
  std::string workGrid = "{}";
  // docs/lanes/loads.md: which row of 令第84条・第85条's tables (or which value of the person's own, with its source)
  // each part takes (Loads.h): {"parts": {"roof:metal_standing_seam": {"row": "roof_thin_steel"}, "ceiling":
  // {"n_m2": 120, "source": "..."}}}.
  std::string loadInputs = "{}";
  // docs/lanes/beamcheck.md: what the beams of each role are made of, for the reference check of the beams that carry
  // an upper storey's column (BeamCheck.h): {"roles": {"default": {"row": "machine/sugi/E70", "e": 6900, "e_source":
  // "..."}, "rim_beam": {"fb": 30.0, "fs": 3.0, "source": "..."}}}.
  std::string beamTimber = "{}";
  // Lane wallasd1 (docs/lanes/structurecalc.md): what the wall-line check (WallLineCheck.h) asks of the person: the values that are in
  // no law (the drift the stiffness is taken at, a single 筋かい's two ways ...), each storey's height, 重心, 地震力 and 風圧力.
  std::string wallLineInputs = "{}";
  // docs/lanes/fence.md: the site's fences (塀), as given (SiteFence.h): {"fences": [...], "none": bool, "source": ...}.
  std::string siteFences = "{}";
  // Lane rebarloft (docs/lanes/rebarloft.md): the 小屋裏物置 (attic storage) the person put (AtticStorage.h):
  // {"items": [{"name", "level", "outline", "floor_z", "h_max", "h_avg", "access", ...}], "eighth_zero": true, "source"}.
  std::string atticStorages = "{}";
  // Lane hfinish (docs/406 その 11 の 1): the drawing set's scales the person chose, per kind of sheet or per sheet name
  // (SheetScales.h): {"site": 200, "2FL 平面図": 50}. Kinds not given keep their defaults (the site plan 1:200).
  std::string sheetScales = "{}";
  // Lane district (docs/406 その 13 の 2): 地区計画 and 建築協定 as given (DistrictPlan.h):
  // {"district": {"status", "name", "subarea", "source", "items", ...}, "agreement": {"status", "name", "consulted", ...}}.
  std::string districtPlan = "{}";
  // Lane frame238 (B): the joints' form and fastening and the cross braces' reinforcement the person chose
  // (FrameJoints.h): {"roles": {role: {"spec", "product"?, "source"?}}, "members": {frame_key: {...}}}.
  std::string frameJoints = "{}";
  // Lane smalltools (docs/lanes/smalltools.md): selections kept under a name (SelectionTools.h):
  // {"selections": [{"name": "...", "ids": [...]}]}.
  std::string savedSelections = "{}";
  // Lane mep1 (docs/lanes/mep1.md): the 配管設備の使用材料表・仕様書 and the electricity's supply as given (Mep.h):
  // {"materials": [...], "spec": {...}, "electrical": {...}}.
  std::string plumbing = "{}";
  // Lane fix2 (docs/lanes/fix2.md): the 接合方法 of the 金物 the person put at each column end (告示1460号 表三's mark), by
  // the frame's column-joint keys (column/i/j/foot, column/i/j/head, column/i/j/2/foot ...): {"column/0/0/foot": "(ほ)"}.
  std::string columnJoints = "{}";
  // Lane seismic1 (docs/lanes/seismic1.md): what 令第88条's 地震力 needs beyond the loads and the region's Z (SeismicLoad.h):
  // {"soil": {"type": 2, "source"}, "soft_ground": false, "height_m": 7.2, "heavy_snow": false, "others": {...}, "storeys": {...}}.
  std::string seismicInputs = "{}";
  // Lane member1 (docs/lanes/member1.md): the member checks' inputs (MemberCheck.h): {"snow": {...}, "column_timber": {...},
  // "forces": {"role:column@1": {"gp": {"n_kn", "m_knm", "q_kn"}, "s", "w", "k", "source"}, "member:<key>": {...}}}.
  std::string memberCheck = "{}";
  // Lane ground2 (docs/lanes/ground2.md): the inputs of the ground's, the rebar's and the concrete's allowable stresses (令90・91・93条)
  // and of the contact pressure (GroundStress.h): {"ground": {...}, "rebar": {...}, "concrete": {...}, "loads": {...}}.
  std::string groundStress = "{}";
  // Lane exterior1 (docs/lanes/exterior1.md): the works outside the building (外構), as given (ExteriorWorks.h):
  // {"works": [...], "heights": [...], "none": [...], "source": ...}.
  std::string exteriorWorks = "{}";
  // Lane sill1 (docs/lanes/structurecalc.md): the 土台・アンカーボルト check's inputs (SillCheck.h sillCheckText): {"sill": {...}, "concrete",
  // "bolts": {"M12": {...}, "M16": {...}}, "cone", "joints", "columns", "lines", "bolt_types", "demand"}.
  std::string sillCheck = "{}";
  // Lane refcompare1 (docs/lanes/refcompare1.md): 敷地内の通路 (令128条) and the main entrance, as given (SitePassage.h):
  // {"entrance": [x, y], "passages": [...], "source": ...}.
  std::string sitePassage = "{}";
  // Lane refcompare2 (docs/lanes/refcompare2.md): the markers (境界標・杭) at the boundary's points, as given (SiteMarkers.h):
  // {"points": [...], "source": ...}.
  std::string siteMarkers = "{}";
};

// The part of the settings that belongs to the model's state (saved, undone
// and rolled back with it). The live camera is view state and stays out.
struct PersistentSettings {
  std::vector<Scene> scenes;
  std::vector<SectionPlane> sections;
  SectionDisplay sectionDisplay;
  std::set<std::string> hiddenTags;
  std::vector<FloorLevel> levels;
  std::map<std::string, std::string> constructionOverrides;
  std::string wallCalculation = "{}";
  geom::SunSettings sun;
  std::string elementTypes = "{}";
  std::optional<SiteNorth> siteNorth;
  std::optional<SiteBoundary> siteBoundary;
  std::string permitConfirmations = "{}";
  std::string projectOutline = "{}";
  std::string equipment = "[]";
  std::string vicinityMap = "{}";
  std::string structuralMaterials = "[]";
  std::string interiorMaterials = "[]";
  std::string foundationGround = "{}";
  std::string structuralSpecs = "{}";
  std::string heightStudy = "{}";
  std::string labelPlacements = "{}";  // docs/365
  std::string siteDrainage = "{}";     // docs/369
  std::string jointProducts = "[]";    // docs/382
  std::string drawingStyle = "{}";     // A6-2 (docs/lanes/drawsmall.md)
  std::string workGrid = "{}";         // C9-1 (docs/lanes/ux4.md)
  std::string floorPostProducts = "{}";  // docs/lanes/permit-gaps.md (the list in of() is by position)
  std::string loadInputs = "{}";         // docs/lanes/loads.md
  std::string beamTimber = "{}";         // docs/lanes/beamcheck.md
  std::string siteFences = "{}";         // docs/lanes/fence.md
  std::string atticStorages = "{}";      // docs/lanes/rebarloft.md
  std::string sheetScales = "{}";        // lane hfinish
  std::string districtPlan = "{}";       // lane district
  std::string frameJoints = "{}";        // lane frame238
  std::string savedSelections = "{}";    // lane smalltools
  std::string plumbing = "{}";           // lane mep1
  std::string columnJoints = "{}";       // lane fix2
  std::string seismicInputs = "{}";      // lane seismic1 (last)
  std::string memberCheck = "{}";        // lane member1 (the list in of() is by position)
  std::string groundStress = "{}";       // lane ground2 (last)
  std::string exteriorWorks = "{}";      // lane exterior1
  std::string wallLineInputs = "{}";     // lane wallasd1
  std::string sillCheck = "{}";          // lane sill1
  std::string sitePassage = "{}";        // lane refcompare1
  std::string siteMarkers = "{}";        // lane refcompare2 (last: the list in of() is by position)

  static PersistentSettings of(const DocumentSettings& s) {
    return {s.scenes,         s.sections, s.sectionDisplay, s.hiddenTags, s.levels, s.constructionOverrides,
            s.wallCalculation, s.sun,     s.elementTypes, s.siteNorth, s.siteBoundary, s.permitConfirmations,
            s.projectOutline, s.equipment, s.vicinityMap, s.structuralMaterials, s.interiorMaterials,
            s.foundationGround, s.structuralSpecs, s.heightStudy, s.labelPlacements, s.siteDrainage, s.jointProducts,
            s.drawingStyle, s.workGrid, s.floorPostProducts, s.loadInputs, s.beamTimber, s.siteFences, s.atticStorages,
            s.sheetScales, s.districtPlan, s.frameJoints, s.savedSelections, s.plumbing, s.columnJoints,
            s.seismicInputs, s.memberCheck, s.groundStress, s.exteriorWorks,
            s.wallLineInputs, s.sillCheck, s.sitePassage, s.siteMarkers};  // the last: the list is by position
  }
  void applyTo(DocumentSettings& s) const {
    s.scenes = scenes;
    s.sections = sections;
    s.sectionDisplay = sectionDisplay;
    s.hiddenTags = hiddenTags;
    s.levels = levels;
    s.constructionOverrides = constructionOverrides;
    s.wallCalculation = wallCalculation;
    s.sun = sun;
    s.elementTypes = elementTypes;
    s.siteNorth = siteNorth;
    s.siteBoundary = siteBoundary;
    s.permitConfirmations = permitConfirmations;
    s.projectOutline = projectOutline;
    s.equipment = equipment;
    s.vicinityMap = vicinityMap;
    s.structuralMaterials = structuralMaterials;
    s.interiorMaterials = interiorMaterials;
    s.foundationGround = foundationGround;
    s.structuralSpecs = structuralSpecs;
    s.heightStudy = heightStudy;
    s.labelPlacements = labelPlacements;
    s.siteDrainage = siteDrainage;
    s.jointProducts = jointProducts;
    s.floorPostProducts = floorPostProducts;
    s.loadInputs = loadInputs;
    s.beamTimber = beamTimber;
    s.siteFences = siteFences;
    s.atticStorages = atticStorages;
    s.sheetScales = sheetScales;
    s.districtPlan = districtPlan;
    s.frameJoints = frameJoints;
    s.savedSelections = savedSelections;
    s.plumbing = plumbing;
    s.columnJoints = columnJoints;
    s.wallLineInputs = wallLineInputs;
    s.seismicInputs = seismicInputs;
    s.memberCheck = memberCheck;  // lane member1
    s.groundStress = groundStress;
    s.exteriorWorks = exteriorWorks;
    s.sillCheck = sillCheck;  // lane sill1
    s.sitePassage = sitePassage;
    s.siteMarkers = siteMarkers;
    s.drawingStyle = drawingStyle;
    s.workGrid = workGrid;
  }
  bool operator==(const PersistentSettings& o) const {
    return scenes == o.scenes && sections == o.sections && sectionDisplay == o.sectionDisplay &&
           hiddenTags == o.hiddenTags && levels == o.levels &&
           constructionOverrides == o.constructionOverrides && wallCalculation == o.wallCalculation &&
           sun == o.sun && elementTypes == o.elementTypes && siteNorth == o.siteNorth &&
           siteBoundary == o.siteBoundary && permitConfirmations == o.permitConfirmations &&
           projectOutline == o.projectOutline && equipment == o.equipment && vicinityMap == o.vicinityMap &&
           structuralMaterials == o.structuralMaterials && interiorMaterials == o.interiorMaterials &&
           foundationGround == o.foundationGround && structuralSpecs == o.structuralSpecs &&
           heightStudy == o.heightStudy && labelPlacements == o.labelPlacements && siteDrainage == o.siteDrainage &&
           jointProducts == o.jointProducts && drawingStyle == o.drawingStyle && workGrid == o.workGrid &&
           floorPostProducts == o.floorPostProducts && loadInputs == o.loadInputs && beamTimber == o.beamTimber &&
           siteFences == o.siteFences &&
           atticStorages == o.atticStorages && sheetScales == o.sheetScales &&
           districtPlan == o.districtPlan && frameJoints == o.frameJoints &&
           savedSelections == o.savedSelections && plumbing == o.plumbing && columnJoints == o.columnJoints &&
           seismicInputs == o.seismicInputs &&
           memberCheck == o.memberCheck &&
           groundStress == o.groundStress &&
           exteriorWorks == o.exteriorWorks &&
           wallLineInputs == o.wallLineInputs &&
           sillCheck == o.sillCheck &&
           sitePassage == o.sitePassage &&
           siteMarkers == o.siteMarkers;
  }
  bool operator!=(const PersistentSettings& o) const { return !(*this == o); }
};

// Shared geometry of a component. Its objects form a small hierarchy of their
// own (parent ids refer to objects inside the definition) expressed in the
// definition's local frame. Instances place the cached compound `shape`.
struct ComponentDefinition {
  std::string id;
  std::string name;
  std::vector<Object> objects;
  TopoDS_Shape shape;
};

// Builds the compound of all leaf geometry of a definition.
Result<TopoDS_Shape> buildDefinitionShape(const ComponentDefinition& definition,
                                          const RegenContext& context = {});
// The definition with a placement's own parameters written into its objects
// (rebuilt). Overrides naming objects or keys that no longer exist are
// skipped; `dropped` receives them.
Result<ComponentDefinition> applyOverrides(const ComponentDefinition& definition,
                                           const std::vector<ParameterOverride>& overrides,
                                           const RegenContext& context = {},
                                           std::vector<ParameterOverride>* dropped = nullptr);
// The mirror of a placement: across the definition's YZ plane.
gp_Trsf componentMirror();
// Geometry of a placement: the definition's shape, or, for a placement with
// its own parameters or mirror, that variant built from the definition.
Result<TopoDS_Shape> buildInstanceShape(const ComponentDefinition& definition, const ComponentInstance& instance,
                                        const RegenContext& context = {});
// What makes a placement's shape differ from the definition's (mirror,
// overrides, its own stretches): placements with the same key share it.
std::string placementKey(const ComponentInstance& instance);

// Lane permitspeed (docs/lanes/permitspeed.md): results worked out from a document alone, kept while it is the same (its
// changes counted, its persistent settings and the day): the permit workflow's rows take seconds on a whole house and its
// screen asks for them on every click. A copy of the document starts without them (it changes on its own).
struct KeptState {
  std::uint64_t sequence = 0;  // the changes counted (Document::keptState)
  std::string day;  // UTC, as the checks that look at a date take it
  PersistentSettings settings;
  bool operator==(const KeptState& o) const { return sequence == o.sequence && day == o.day && settings == o.settings; }
};
// Lane panelfix1: work on another thread told to stop (its window is closing): the next result asked for on this thread
// ends it with KeptStopped instead of being worked out. The copy it read is thrown away with it.
struct KeptStopped {};
class KeptStopScope {
 public:
  explicit KeptStopScope(const std::atomic<bool>* stop);
  ~KeptStopScope();
  KeptStopScope(const KeptStopScope&) = delete;
  KeptStopScope& operator=(const KeptStopScope&) = delete;
  static bool asked();
  static const std::atomic<bool>* current();  // lane drawspeed1: this thread's, for the steps it has done on threads of their own

 private:
  const std::atomic<bool>* before_;
};
class KeptResults {
 public:
  KeptResults() = default;
  KeptResults(const KeptResults&) {}
  KeptResults& operator=(const KeptResults&) {
    const std::lock_guard<std::mutex> lock(mutex_);
    entries_.clear();
    state_.reset();
    return *this;
  }
  // The value kept under `name` for the state `now`; nothing when the state changed since.
  std::optional<std::any> find(const std::string& name, const KeptState& now);
  // Kept for `now`; the values of another state are dropped. `devices`: what made it read the devices, and so does whoever finds it.
  void put(const std::string& name, const KeptState& now, std::any value, bool devices = false);
  // Lane blankwalk2: what `from` keeps for `now`, kept here as well (the ones kept here for `now` stay).
  void take(KeptResults& from, const KeptState& now);

 private:
  std::mutex mutex_;
  std::optional<KeptState> state_;  // the state the entries were worked out of
  struct Entry {
    std::any value;
    bool devices = false;
  };
  std::map<std::string, Entry> entries_;
};

// Lane guidefix1: the point (plan) within the box round a ground perimeter.
bool overSitePerimeter(const std::vector<gp_Pnt>& vertices, double x, double y);

class Document {
 public:
  using Listener = std::function<void()>;

  // Lane permitspeed: `make()` worked out once while the document stays the same (KeptResults). `make` must depend on
  // the document alone (its objects, definitions, materials and persistent settings); it runs without a lock held, so it
  // may ask for other kept results. The drawings' hand work (labelPlacements) and, unless `readsMarks`, the permit
  // workflow's marks (permitConfirmations) are not counted: only the drawings and the marks' own rows read them.
  template <class T>
  T kept(const std::string& name, const std::function<T()>& make, bool readsMarks = false) const {
    const KeptState now = keptState(readsMarks);
    KeptResults& store = readsMarks ? keptWithMarks_ : kept_;
    if (auto found = store.find(name, now))
      if (const T* value = std::any_cast<T>(&*found)) return *value;
    if (KeptStopScope::asked()) throw KeptStopped{};
    const std::uint64_t before = devicesRead();
    T value = make();
    store.put(name, now, value, devicesRead() != before);
    return value;
  }
  // Lane blankwalk2 (docs/lanes/blankwalk2.md): the same for a result that reads nothing of the devices (感知器・換気扇・点検口…: signs
  // without a shape): it stays when only devices were put, moved or taken away, which is one after another with a stage beside.
  // `T` holds values alone, no pointer to an object: the objects may have moved, and a copy takes it over (takeKept).
  // Whether it reads them is seen while it is made (readsDevices), not only trusted: a result that did, itself or through another
  // one, is kept as by kept() above, until anything changes (a room's 換気 stood as it was after a fan was put: base518).
  template <class T>
  T keptButDevices(const std::string& name, const std::function<T()>& make) const {
    const KeptState now = keptState(false, true);
    if (auto found = keptButDevices_.find(name, now))
      if (const T* value = std::any_cast<T>(&*found)) return *value;
    if (KeptStopScope::asked()) throw KeptStopped{};
    if (auto found = kept_.find(name, keptState(false)))
      if (const T* value = std::any_cast<T>(&*found)) return *value;
    const std::uint64_t before = devicesRead();
    T value = make();
    if (devicesRead() == before)
      keptButDevices_.put(name, now, value);
    else
      kept_.put(name, keptState(false), value, true);
    return value;
  }
  // Said by whatever goes through the devices of a document (Modeler::devicesIn and the few that look at the objects themselves).
  static void readsDevices() { ++devicesRead(); }
  static std::uint64_t& devicesRead();  // counted on this thread
  // What `from` keeps by keptButDevices, where it is the same as this document but for the devices (a copy to be read on another
  // thread, made anew for each edit, began without anything).
  void takeKept(const Document& from) const;
  // Lane panelfix1: the result kept under `name` if there is one for the document as it is; nothing is worked out.
  template <class T>
  std::optional<T> keptAlready(const std::string& name, bool readsMarks = false) const {
    if (auto found = (readsMarks ? keptWithMarks_ : kept_).find(name, keptState(readsMarks)))
      if (const T* value = std::any_cast<T>(&*found)) return *value;
    return std::nullopt;
  }
  // The state the kept results are for: the same while nothing they read has changed.
  // `butDevices` (lane blankwalk2): the changes of devices alone not counted.
  KeptState keptState(bool withMarks, bool butDevices = false) const;  // lane permitspeed

  const std::vector<Object>& objects() const { return objects_; }
  const Object* find(const ObjectId& id) const;
  std::optional<std::size_t> indexOf(const ObjectId& id) const;

  // --- hierarchy ----------------------------------------------------------
  std::vector<ObjectId> children(const ObjectId& id) const;
  // The object and all of its descendants, parents before children.
  std::vector<ObjectId> subtree(const ObjectId& id) const;
  // Top-level ancestor (the object itself when it has no parent).
  ObjectId rootOf(const ObjectId& id) const;
  bool isAncestor(const ObjectId& ancestor, const ObjectId& id) const;
  // Effective visibility (hidden parents hide their children).
  bool isVisible(const ObjectId& id) const;
  gp_Trsf parentTransform(const Object& object) const;  // parent world transform
  gp_Trsf worldTransform(const Object& object) const;
  TopoDS_Shape worldShape(const Object& object) const;
  // Box around the world shape, kept while the shape and placement stay
  // (checks against every object of a large model compare boxes first).
  Bnd_Box worldBounds(const Object& object) const;
  TopoDS_Shape worldShape(const ObjectId& id) const;
  Result<SiteBoundaryGeometry> siteBoundaryGeometry(const ObjectId& id) const;
  std::optional<std::array<gp_Pnt, 2>> siteRoadEdge(const SiteBoundaryGeometry& geometry) const;
  // docs/369: every road of the site whose edge is still on the outline, the first road first.
  std::vector<SiteRoadEdge> siteRoadEdges(const SiteBoundaryGeometry& geometry) const;
  // docs/369: true when every road given (the first and the others) is still on an edge of the outline.
  bool siteRoadsOnOutline(const SiteBoundaryGeometry& geometry) const;
  Result<SiteGroundReport> siteGroundReport(const SiteGround& ground) const;
  Result<SiteGroundPlacement> siteGroundBuildingPlacement(const ObjectId& outline, const ObjectId& building) const;
  // Lane guidefix1 (docs/lanes/guide2.md 不具合 18): the timber frame standing on this ground perimeter, where the model has
  // exactly one frame and its middle lies over the perimeter: what the ground is related to when nobody chose. Empty: none.
  ObjectId frameOnSiteGround(const ObjectId& outline) const;
  Status checkSiteGroundPlacement(const SiteGround& ground) const;

  // --- embedded images (by content hash; never edited, only added) ------
  struct Image {
    std::string name;   // original file name, a hint only
    std::string bytes;  // the file as it was (PNG, JPEG, ...)
  };
  // Adds the image if new; returns its sha-256 (the id objects use).
  std::string addImage(const std::string& bytes, const std::string& name);
  const Image* findImage(const std::string& hash) const;
  const std::map<std::string, Image>& images() const { return images_; }

  // --- materials (shared library, stable ids) ------------------------------
  const std::vector<Material>& materials() const { return materials_; }
  const Material* findMaterial(const std::string& id) const;
  // Material a face of `object` without its own material shows: the
  // object's, else the nearest container's; "" when none applies.
  std::string inheritedMaterial(const Object& object) const;
  // Colour of a material id ("" or unknown: `fallback`).
  Color materialColor(const std::string& id, const Color& fallback) const;
  // Colour of the object where no face says otherwise.
  Color displayColor(const Object& object) const;
  // Opacity of a material id (1 for "" or unknown) / of the object's look.
  double materialOpacity(const std::string& id) const;
  double displayOpacity(const Object& object) const;

  // --- component definitions ----------------------------------------------
  const std::vector<ComponentDefinition>& definitions() const { return definitions_; }
  const ComponentDefinition* findDefinition(const std::string& id) const;
  std::size_t instanceCount(const std::string& definitionId) const;
  RegenContext regenContext() const;

  // Low level mutation used by the command stack. Notifies listeners.
  void insert(Object object, std::optional<std::size_t> index = std::nullopt);
  void replace(const Object& object);
  void remove(const ObjectId& id);
  // Many at once (undo / redo of large steps): the same result as one by
  // one in this order, with one index rebuild and one notification.
  void removeMany(const std::vector<ObjectId>& ids);
  void insertMany(std::vector<std::pair<Object, std::optional<std::size_t>>> objects);
  void replaceMany(const std::vector<const Object*>& objects);
  // (index: where a new one goes in the list, as when undo brings it back; none: at the end)
  void putDefinition(const ComponentDefinition& definition, std::optional<std::size_t> index = std::nullopt);
  void removeDefinition(const std::string& id);
  // Material edits change how many objects look: like settings, they ask
  // consumers for a full (appearance) resync.
  void putMaterial(const Material& material, std::optional<std::size_t> index = std::nullopt);
  void removeMaterial(const std::string& id);
  void clear();

  // The newer version of the app that wrote the file this was read from (empty: none; docs/lanes/worksafe1.md).
  const std::string& newerApp() const { return newerApp_; }
  void setNewerApp(const std::string& version) { newerApp_ = version; }

  DocumentSettings& settings() { return settings_; }
  const DocumentSettings& settings() const { return settings_; }

  void addListener(Listener listener) { listeners_.push_back(std::move(listener)); }
  void notify() const;

  // --- change tracking (incremental display / snap updates) ----------------
  // Every insert / replace / remove gets a new sequence number. Consumers
  // remember the sequence they last saw and ask what changed since; nullopt
  // means "everything may have changed" (cleared document, persistent
  // settings such as hidden tags changed, or the log no longer reaches back
  // that far): resynchronise fully.
  std::uint64_t sequence() const { return sequence_; }
  std::optional<std::vector<ObjectId>> changedSince(std::uint64_t sequence) const;
  // Persistent settings (tag visibility, sections, scenes) were changed in
  // place: notifies listeners. Section-only view changes need no object
  // resynchronisation; tag visibility and other global changes still do.
  // Lane f6: `layoutOnly`: only the hand work on the drawings' papers changed (labelPlacements).
  // Lane permitspeed: `marksOnly`: only the permit workflow's marks changed (permitConfirmations).
  void settingsChanged(bool affectsObjects = true, bool layoutOnly = false, bool marksOnly = false);
  // Lane f6: counts up with every change but those that only put the drawings' words by hand: while it is the same,
  // the model the drawings are made of is the same (the drawing set keeps its views by it, Schedules.h DrawingSetCache).
  // Lane perf4: a number of this change alone in the program (a copy has its document's until one of them changes): two
  // copies of one document, each changed once in its own way, were at the same count and could be taken for one model.
  std::uint64_t modelStamp() const { return stamp_; }
  // Lane structfig1: the stamp of the model this one is a copy of (Modeler::copyFrom), while nothing was changed since; else its own.
  // Two documents with the same number hold the same model: what a check says of one it says of the other.
  std::uint64_t contentStamp() const { return copied_.first == stamp_ ? copied_.second : stamp_; }
  void copiedFrom(const Document& other) { copied_ = {stamp_, other.contentStamp()}; }

 private:
  void touch(const ObjectId& id);
  void invalidateIndex() const;
  void ensureIndex() const;

  std::vector<Object> objects_;
  std::vector<ComponentDefinition> definitions_;
  std::vector<Material> materials_;
  std::map<std::string, Image> images_;
  DocumentSettings settings_;
  std::string newerApp_;
  std::vector<Listener> listeners_;

  // Lookup indexes, rebuilt lazily after changes that move objects in the
  // ordered list. Order of objects_ (display / file order) is unchanged.
  mutable std::unordered_map<ObjectId, std::size_t> index_;
  mutable std::unordered_map<ObjectId, std::vector<ObjectId>> children_;
  mutable bool indexValid_ = false;
  mutable bool childrenValid_ = false;  // children_ (positions in index_ may still be valid)
  void ensureChildren() const;
  // Variant shapes of placements with their own parameters / mirror, by
  // definition and settings; an entry is valid while the definition's shape
  // is the one it was built from.
  struct VariantEntry {
    TopoDS_Shape definitionShape;
    TopoDS_Shape shape;
  };
  mutable std::map<std::string, VariantEntry> variants_;

  struct LogEntry {
    std::uint64_t sequence;
    ObjectId id;
  };
  std::vector<LogEntry> log_;
  std::uint64_t sequence_ = 0;
  std::uint64_t layoutOnly_ = 0;  // lane f6
  std::uint64_t marksOnly_ = 0;   // lane permitspeed
  std::uint64_t devicesOnly_ = 0;  // lane blankwalk2: devices put, changed or removed
  std::uint64_t definitionsOnly_ = 0;  // lane perf4: component definitions put or removed (no object display follows them)
  std::uint64_t stamp_ = 0;            // lane perf4: modelStamp()
  std::pair<std::uint64_t, std::uint64_t> copied_{0, 0};  // lane structfig1: contentStamp()
  void changed();                      // lane perf4: the model is another one now: a new stamp_
  std::uint64_t fullChangeSequence_ = 0;  // last change that affects everything

  mutable KeptResults kept_, keptWithMarks_, keptButDevices_;
};

}  // namespace sbr::doc
