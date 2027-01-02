// Tables read from the parts of the model as they are now (docs/90 G-11, docs/97 N-10 / N-11,
// docs/104): doors and windows, rooms, areas by storey. Nothing is stored: the same model
// always gives the same table, and the marks drawn on plans come from the same function.
#pragma once

#include "sbr/doc/VicinityMap.h"
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/Basement.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/OpeningShape.h"  // lane slopewin1
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
struct RoomInfo;  // Modeler.h

// One opening of a wall.
struct OpeningRow {
  // AW1, AD2, WD1, WW1, O1 (docs/176): the same for openings of one kind, fitting, size and side
  // (A: in an outer wall, W: in an inner one); or one's own.
  std::string mark;
  bool ownMark = false; // given by hand (Modeler::setOpeningMarks): it stays whatever is added or changed
  std::string product;  // product number given by hand, if any
  bool fixedMark = false;  // lane persona3a (K-08): its mark fixed by Modeler::fixOpeningMarks (or joined to one)
  std::string kind;     // window | door | opening (no fitting)
  bool inner = false;   // in a wall of an inner build-up (interior_*): WD / WW; else AD / AW
  std::string fitting;  // the fitting's name for people ("引違い"); empty for a plain opening
  double width = 0.0, height = 0.0, sill = 0.0;
  double dropLeft = 0.0, dropRight = 0.0;  // lane slopewin1: as Modeler::OpeningInfo (the top edge not level)
  OpeningShape shape() const { return {width, height, dropLeft, dropRight}; }
  // docs/lanes/codereview18.md: an opening made as large as its sash's frame (set_opening_sash size 'outer'): so much of its width and
  // height is the frame's, and of its foot. What light and air are counted by is inside it, as for an opening of the inner size.
  double frameWide = 0.0, frameHigh = 0.0, frameFoot = 0.0;
  OpeningShape clearShape() const { return {std::max(0.0, width - frameWide), std::max(0.0, height - frameHigh), dropLeft, dropRight}; }
  ObjectId host;
  std::string hostName;
  std::string openingId;
  std::size_t index = 0;  // its number in the host
  std::string level;      // name of the level the wall stands on, if any
  gp_Pnt center;          // world, on the face it was cut from
  double bottom = 0.0;    // world z of its lowest edge
  double storeyZ() const { return sill < 0.0 ? bottom - sill : bottom; }  // as Modeler::OpeningInfo::storeyZ
  gp_Dir normal;          // of that face
  double depth = 0.0;     // through the wall
  // docs/203: given by a person (Modeler::setOpeningDaylight); below 0: not given.
  double daylightFactor = -1.0;  // 採光補正係数 (令 20 条)
  std::string daylightBasis;
  double ventilationM2 = -1.0;   // area open for ventilation (法 28 条 2 項), m2
  // Lane reviewfix1 (review10 §2 の 2): the area of its glass as given (m2; below 0: not given), and what is counted for
  // daylight (mm2): the glass when given, else the whole opening.
  double glassM2 = -1.0;
  // The opening made smaller after its glass was given: never more than the opening (said on the table).
  bool glassOverOpening() const { return glassM2 * 1e6 > clearShape().area() + 1.0; }
  double daylightMm2() const { return glassM2 >= 0.0 && !glassOverOpening() ? glassM2 * 1e6 : clearShape().area(); }
  // A hinged door with no glass area given: its panels and frame would be counted as glass (said so, never cut by a guess).
  bool wholeDoorCounted() const {
    return kind == "door" && glassM2 < 0.0 && noDaylight.empty() && fitting.find("開き") != std::string::npos;
  }
  bool veranda = false;          // docs/211: a veranda 90 cm wide or more outside it (令 20 条 2 項: x 0.7)
  // docs/210: its performance as given (Modeler::setOpeningPerformance); below 0: not given.
  double uValue = -1.0;  // W/(m2 K)
  double solarGain = -1.0;  // docs/227: 日射熱取得率 η
  double glassSolarGain = -1.0;  // docs/396: ガラスの日射熱取得率
  std::string shading;           // docs/396: 付属部材 (shoji / blind / other; empty: none)
  std::string glass, performanceSource;
  bool performanceStale = false;  // lane lawsafe1 E8: the fitting's kind or the product changed after they were given
  // docs/335: given as 防火設備 (Modeler::setOpeningFireEquipment); empty spec: not given.
  std::string fireSpec, fireCertification, fireSource;
  // smallfix5: why it gives no daylight (法 28 条 1 項: 採光のための窓その他の開口部), from its product: a door whose
  // product has no glass (LIXIL 「採光なし」). Empty: a candidate as before (a door without a product stays one).
  std::string noDaylight;
  // Lane smallfix8 (docs/444): decided to have no fitting (建具なし, Modeler::setOpeningNoFitting): not "要確認" at 工程 3.
  bool noFitting = false;
  // Lane detailrest2 (StairWork.h, openingOfStair): cut in an inner wall for a stair's landing or treads to go through, not one a
  // person goes through or looks through: no mark, no line in the schedule, not on the 建具 plans. Still an opening of the wall for
  // the braces, the panels and the fire checks. One given a mark by hand stays an ordinary one.
  bool forStair = false;
  // Lane smoke2 (docs/lanes/smoke2.md): the fitting's kind as kept ("sliding_double", "projected" ...; empty: none), the
  // catalog product's way of opening when it has one (「FIX（開かない）」「上げ下げ」…), and what a person gave for 排煙
  // (令116条の2第1項第二号): the part of the opening's area inside the band that opens (0 to 1; below 0: not given) and
  // its basis (the maker's angle and the reading used).
  std::string fittingType, sashWay;
  std::string cover;  // lane fittings1: shutter (窓シャッター) / amado (雨戸) on its outside; empty: none
  double smokeRatio = -1.0;
  std::string smokeBasis;
  // Lane housefix2 (OpeningSwing.h): a hinged or folding leaf: whether it opens towards `normal` (the face it was cut from), and
  // whether the room it is for is on that side (both: 内開き in `fitting`). Empty: no such leaf.
  std::optional<bool> swingToFace;
  bool roomAtFace = false;
  // Lane refcompare5 (Modeler::setJoinerySpec): for the order, as a person gave them; empty: not given. screen (網戸): yes | no.
  std::string material, finish, hardware, screen, joineryNote;
  std::string edges;  // lane detailrest3: 枠まわり (FittingEdges::line); empty: nothing given
  std::string handleHeight, clearWidth, lock;  // lane fitout1: mm from the floor, mm, words
};
// Of the energy rules' two words, whether an outer opening is a ドア (else a 窓). 告示第266号 1(3) (read again 2026-12-22,
// mlit.go.jp/common/001880628.pdf p.12) has no ドア: its solar rule is for openings 「面積の大部分が透明材料であるもの」. A sliding
// full-height glass opening is such a one whatever its mark (AD…): only a hinged door is ドア here, as on the 外皮の入力表.
bool energyDoor(const OpeningRow& opening);

// One line of the door and window schedule: a mark and how many there are.
struct OpeningTypeRow {
  std::string mark, kind, fitting;
  bool inner = false;
  double width = 0.0, height = 0.0;
  double dropLeft = 0.0, dropRight = 0.0;  // lane slopewin1
  OpeningShape shape() const { return {width, height, dropLeft, dropRight}; }
  int count = 0;
  bool ownMark = false;
  std::string product;
  // Openings given this mark by hand differ in kind, fitting, size or product number: the line
  // shows the first one's, and says so (nothing is made the same silently).
  bool mixed = false;
  // Lane persona3a (K-09): a worked-out mark over openings of different product numbers (one of them empty, too): the
  // products among them as "product (count)", empty when they are the same. Said by the permit checks (stage 11).
  std::vector<std::string> products;
  bool fixedMark = false;  // lane persona3a (K-08): the mark was fixed (Modeler::fixOpeningMarks), new openings join it
  std::vector<double> sills;  // the different sill heights among them, ascending
  std::string fireSpec, fireCertification;  // docs/336: as given on its openings (Modeler::setOpeningFireEquipment)
};

struct OpeningSchedule {
  std::vector<OpeningRow> rows;       // by host, in the order they were cut
  std::vector<OpeningTypeRow> types;  // windows, doors, plain openings; each by width, height, fitting
};
// Openings through the vertical faces of walls (attribute kind = wall). A fitting with its
// sill on the floor is a door, any other fitting a window (as in the IFC export).
OpeningSchedule openingSchedule(const Document& document);

// Lane housefix2 (RoomVolumes.cpp): what a 吹抜け of the storey above adds over a room's own ceiling.
struct RoomVoid {
  std::string name;  // the void room's, with its storey
  bool known = true;  // its ceiling height is given
  double areaM2 = 0.0, heightM = 0.0;  // in common with the room below (壁芯); from the room's ceiling to the void's
  double wallM2 = 0.0;                 // the void's walls over the room's ceiling (内法)
  double volume() const { return known ? areaM2 * heightM : 0.0; }
};

struct RoomRow {
  ObjectId id;
  std::string name, level;  // level: its name, empty when the marker is at no level's height
  bool closed = false;
  bool counted = false;     // closed and not sharing its region: in the totals
  std::string problem;
  double centreArea = 0.0;  // mm2 (壁芯)
  double writtenAreaM2 = -1.0;  // lane tablefix 3: the same as every permit paper writes it (permitAreaValue), below 0: not known
  bool innerKnown = false;
  double innerArea = 0.0, innerPerimeter = 0.0;  // mm2, mm (内法)
  gp_Pnt at;
  std::string use, floor, wall, ceiling;  // docs/115: as given on the room
  std::string floorBase, wallBase, ceilingBase, skirting, cornice;  // lane sheetnotes: 下地・巾木・廻り縁 as given
  std::string fittings;  // lane hlast: the fittings' material on the room's side (RoomFinish::fittings)
  double ceilingHeight = 0.0;              // 0: not given
  bool noCeiling = false;                  // docs/lanes/smallrules.md: no ceiling (the roof's underside is it)
  // Lane nobori4: a sloped ceiling (勾配天井, RoomFinish::slopedCeiling) as worked out from the roofs: ceilingHeight is
  // then its average (令21条2項, volume / area), lowest and highest from the floor (mm), the volume under it (mm3).
  bool ceilingSloped = false;
  double ceilingLowest = 0.0, ceilingHighest = 0.0, ceilingVolume = 0.0;
  double ceilingAverage = 0.0;  // lane lawsafe1: the average not rounded (0: not a sloped one)
  std::string ceilingProblem;  // lane lawsafe1: why a sloped ceiling could not be worked out (ceilingHeight is then 0)
  std::optional<double> floorOffset;       // docs/321: from the storey's FL (mm), empty: not given
  std::string useCode, useName;            // docs/324: the room's 用途の区分 and its name, empty: the main use
  // A3-5 (docs/lanes/energy2.md): its kind (a code of roomKinds()), given or else guessed from its name and use (empty:
  // neither); kindGiven: given by the person.
  std::string kind;
  bool kindGiven = false;
  std::string ratioPart;                   // docs/162: a code of floorRatioParts(), or empty
  std::string daylightKind;  // docs/203: dwelling / other / none / empty (Modeler::setRoomDaylight)
  // A3-5 (docs/lanes/intake.md): given by the person (Modeler::setRoomDaylight); else daylightKind is guessed from the
  // room's kind and the outline's main use (guessDaylightKind), empty when it cannot be.
  bool daylightKindGiven = false;
  std::string ventilation;   // window / equipment / empty
  ObjectId joinedWith;       // docs/211: the room it is one with (法 28 条 4 項), or empty
  double fanM3h = 0.0;       // docs/211: effective airflow of its mechanical ventilation (m3/h), 0: not given
  std::string fanUnit;       // docs/213: the name of the ventilation unit serving it; rooms of one name share it
  // A2-3 (VentilationBasis.h): the kind, how 告示274号 第1 三 is met, how 第1 一 is checked and its basis.
  std::string ventMethod, ventPressure, ventCapacity, ventCapacityBasis;
  // docs/lanes/vent2.md (VentilationBasis.h): 告示273号 route, its open area (m2, below 0: not given), 真壁造 condition;
  // 令第20条の3: kitchen / other / "" (from the name).
  std::string hchoRoute, hchoShinkabe, fireRoom;
  std::string wholeHouse;  // lane hdraw (docs/439): include / exclude in 必要換気量の計算（全体）, "" from the ventilation paths
  double hchoOpenM2 = -1.0;
  // Lane smoke2: what a person decided about the 排煙設備 of this room (Modeler::setRoomSmoke): notice1436_3i (告示1436号
  // 第三号イ, checked by them), equipment (排煙設備を設ける), other (another exemption, named in the source), empty: none;
  // and the source they read.
  std::string smokeExemption, smokeSource;
  std::vector<RoomVoid> voids;      // lane housefix2: the 吹抜け over it
  std::vector<ObjectId> voidOver;   // lane housefix2: of a 吹抜け: the rooms whose air it is part of (not counted by itself)
};
// Lane housefix2: the room's air (m3) for the ventilation: 床面積（壁芯）×天井高, with the 吹抜け over it. 0: not known.
double roomAirVolume(const RoomRow& room);
// The first 吹抜け over it with no ceiling height given (its air is not known then), or "".
std::string openVoidOf(const RoomRow& room);
// 「吹抜け（2FL） 4.97 m²×高さ 2.90 m＝14.41 m³」, or "".
std::string roomVoidWords(const RoomRow& room);

struct RoomSchedule {
  std::vector<RoomRow> rows;
  double centreTotal = 0.0, innerTotal = 0.0;  // of the counted rooms (inner: of those whose inner area is known)
  int innerMissing = 0;  // counted rooms whose inner area is not evaluated: innerTotal is not the whole
  int notCounted = 0;
};
// Fills `voids` and `voidOver` of the rows (each of the room at the same place in `rooms`).
void addRoomVoids(const std::vector<RoomInfo>& rooms, const std::vector<RoomRow*>& rows);
RoomSchedule roomSchedule(const Document& document);
// Lane houses2: a room named as a 吹抜け (「吹き抜け」「ふきぬけ」 too, lane bugfix3): no floor there.
bool namedAsVoid(const std::string& roomName);
// Lane framefix1: a room is a 吹抜け by its name or its use: the frame, the areas and the sheets read it the same.
inline bool isVoidRoom(const std::string& name, const std::string& use) { return namedAsVoid(name) || namedAsVoid(use); }
// A3-5 (docs/lanes/intake.md): the daylight kind (法28条) guessed from a room's kind (roomKinds()) and the building's
// main use: a room that is not a 居室 (浴室・洗面所・便所・玄関・廊下・収納・その他の室) "none"; a 居室 (居間・寝室・台所・その他の
// 居室) of a dwelling (主要用途が住宅・長屋: dwellingUseKind) "dwelling"; else "" (the person chooses).
std::string guessDaylightKind(const std::string& roomKind, const std::string& mainUse);
// The words for the guess on the room's properties: 「室の種類から：住宅の居室」 ("" when there is none).
std::string daylightKindGuessText(const std::string& guess);

struct RoomOpeningInput {
  RoomRow room;
  std::vector<std::size_t> openingIndices;  // in RoomOpeningInputs::openings; provisional geometry match
  // docs/lanes/permit-gaps.md: openings of the room that face no outside air (in an inner wall: a door to the next
  // room or the hall). Not candidates for 法 28 条 (rooms joined by fusuma stay one through joined_with).
  std::vector<std::size_t> innerIndices;
  // smallfix5: candidates that give no daylight (OpeningRow::noDaylight): still counted for ventilation, left out of the
  // daylight area and of the factors missing, and named in the text.
  std::vector<std::size_t> noDaylightIndices;
  // docs/203: from the candidates and what was given for them. Areas in mm2.
  double daylightArea = 0.0;      // Σ width × height × daylight factor
  int factorsMissing = 0;         // candidates with no daylight factor given
  // Lane reviewfix1: of daylightArea, the hinged doors counted whole (no glass area given: OpeningRow::wholeDoorCounted), and how many.
  double wholeDoorDaylight = 0.0, pairedWholeDoorDaylight = 0.0;
  int wholeDoors = 0, pairedWholeDoors = 0;
  // Lane persona1b (F-17): the factors worked out from the model (docs/205) for the candidates with none given: the
  // daylight area with them (given + worked out) and the candidates neither has. For the text only: not a pass.
  double estimatedDaylight = 0.0;
  // Lane oneanswer1: daylightArea with the factors given larger than the model's (inputDiffers) brought down to the model's, and
  // the openings so; of the joined rooms.
  double modelDaylight = 0.0, pairedModelDaylight = 0.0;
  int factorsOverModel = 0, pairedFactorsOverModel = 0;
  int estimatesMissing = 0;
  // Lane persona1b (F-16): the area open for ventilation counted with the 引違い windows given none as one side of two
  // (width x height / 2); the candidates neither has. For the text only: not a pass.
  double estimatedVentilation = 0.0;
  int ventilationEstimatesMissing = 0;
  double ventilationArea = 0.0;   // Σ areas open for ventilation
  int ventilationMissing = 0;     // candidates with no such area given
  // docs/211: the room joined to it (法 28 条 4 項), its floor area and the sums of its candidates;
  // the comparison then takes both rooms as one.
  // Lane refbuild2: with it (and with that room) the rooms no wall parts from them, only a room_line: one room to the law.
  std::string pairedName;
  std::vector<std::string> openNames;           // those over a room_line from this room
  double openFloor = 0.0, openVentilation = 0.0;  // of those only
  int openVentilationMissing = 0;
  double pairedFloor = 0.0, pairedDaylight = 0.0, pairedVentilation = 0.0;
  int pairedFactorsMissing = 0, pairedVentilationMissing = 0;
  bool pairedCounted = true;
  // docs/213: one unit serving this room and others (令 20 条の 8 第 1 項第 1 号イ（2）): the other
  // rooms of its name, the sum of the required airflows of all of them (m3/h), why that sum cannot
  // be worked out, the unit's airflow (0: not given; below 0: the rooms were given different ones).
  std::vector<std::string> fanUnitOthers;
  double fanUnitRequired = 0.0;
  std::string fanUnitProblem;
  double fanUnitAirflow = 0.0;
  // Lane auditfix2 (VentilationUnits.h): `fanUnitRequired` has the rooms on the 居室's way too (令 20 条の 7 第 1 項第 1 号の
  // 括弧書き): their names; and the units that serve such a room together with this one, compared as one.
  std::vector<std::string> fanUnitRoutes, fanUnitShared, fanUnitSharedWith;
  bool fanUnitCutOff = false;  // lane review10: on the plan this room's air does not get to a 24-hour exhaust (VentilationUnits.h)
  double fanUnitGroupAirflow = 0.0, fanUnitGroupRequired = 0.0;
};

struct RoomOpeningInputs {
  std::vector<RoomOpeningInput> rooms;
  std::vector<OpeningRow> openings;
  std::vector<std::size_t> unmatched;
};
// smallfix5: the candidates of a room left out of the daylight (doors without glass), for the text: 「（AD1 は採光に
// 数えない：…）」; empty when none.
std::string noDaylightText(const RoomOpeningInput& input, const std::vector<OpeningRow>& openings);
// Lane reviewfix1: the hinged doors counted whole, for the text; empty when none.
std::string wholeDoorText(const RoomOpeningInput& input, const std::vector<OpeningRow>& openings);
RoomOpeningInputs roomOpeningInputs(const Document& document);
// base518: the same without the ventilation units (fanUnit...), which follow the devices on the plan: for what reads the rooms'
// windows, doors and ceilings alone (the floor areas by a 出窓, 排煙, 採光). It stays when a fan or a light is put; the one above does not.
RoomOpeningInputs roomOpeningsAlone(const Document& document);

// docs/203: a room's daylight and ventilation against 法 28 条 1・2 項 and 令 19 条 3 項 (住宅の居住
// のための居室 1/7; ventilation 1/20), read on e-Gov 2026-11-20, from the factors and areas a person
// gave for its candidate openings. state: 参考値内 / 参考値を外れる / 未評価 / 未入力 / 対象外 /
// 換気設備. A comparison, never a pass; the floor area is the room's within the wall lines (壁芯).
struct RoomDaylightCheck {
  std::string daylightState, daylightText;
  std::string ventilationState, ventilationText;
  // docs/211: the mechanical ventilation against 令 20 条の 8 (Vr = n A h; n 0.5 for a dwelling's
  // room, 0.3 for others), read on e-Gov 2026-11-21. state: 参考値内 / 参考値を外れる / 未評価 /
  // 未入力 / 対象外.
  std::string mechanicalState, mechanicalText;
  double mechanicalRequiredM3h = 0;  // lane base522: this room's own Vr; 0 when it is not worked out
};
RoomDaylightCheck roomDaylightCheck(const RoomOpeningInput& input);
// docs/213: Vr = n A h (m3/h, 令 20 条の 8) of a 居室, or nothing when its kind, extent or ceiling
// height is missing (or it is not a 居室).
std::optional<double> requiredAirflow(const RoomRow& room);
// Lane review10: the room's 天井高 as the 室の表 says it (mm): 「2400」, 「平均 2850」 (sloped), 「天井なし」 or 「未入力」.
std::string roomCeilingWords(const RoomRow& room);

// docs/205: the daylight factor (採光補正係数, 令 20 条 2 項 1-3 号) of each wall opening worked out
// from the model: outwards is the side where a level ray from its centre meets no other wall; the
// horizontal distance runs from each part of the building over the opening to the site boundary it
// faces (across the road to its far side), the parts set back from the opening's plane (a ridge, an
// upper storey) included; the vertical one from that part's top to the opening's
// centre; the smallest ratio is used, and the zone's formula with its floors and cap. Skylights,
// verandas, parks and rivers, and canopies that do not hinder daylight are not looked at. A value
// to check and give (set_opening_daylight), not a pass. factor below 0: see problem.
struct DaylightFactorEstimate {
  ObjectId host;
  std::string openingId, mark;
  std::size_t index = 0;
  double horizontal = 0.0, vertical = 0.0, ratio = 0.0;  // mm, mm
  double factor = -1.0;
  bool facesRoad = false;
  std::string over;   // the part of the building that sets the ratio
  std::string basis;  // how it was worked out, for set_opening_daylight's basis
  std::string problem;
  // Lane sitedraw (例題H の抜け 3): where they were measured, for the site plan's D and the elevations' H: the opening's
  // centre, the top of the part that sets the ratio (its plan point, its z), the boundary's point (a road: its far side),
  // and outwards (plan).
  gp_Pnt centre, top, boundaryPoint;
  gp_Dir outward{1, 0, 0};
};
std::vector<DaylightFactorEstimate> daylightFactorEstimates(const Document& document);

// A3-3 (docs/lanes/energy2.md): ひさし、軒等 of 告示第266号 1(3)ロ (read 2026-12-01: an overhang sun shade whose depth
// out from the outer wall is at least 0.3 times the height from its lower end to the opening's lower end),
// worked out from the model for each opening of an outer wall. Outwards as for the daylight factor (the
// side where a level ray meets no other wall). At points across the opening's width (its ends, quarters
// and middle) a vertical ray just outside the wall face finds the lowest part of the building above the
// opening's top (an eave of a roof, a canopy, a balcony, a floor...); moving out from the face, D is how
// far it goes on being covered and H the height of the covering's underside at that end above the
// opening's bottom. The notice does not say how much of the width must be covered: a width covered only
// in part is "partial" (to be checked).
struct OverhangCheck {
  ObjectId host;
  std::string openingId, mark;
  std::size_t index = 0;
  std::string verdict;      // meets / partial / short / none / unknown (see problem)
  double depth = 0.0;       // D (mm) at the point across the width that does worst (0: none)
  double height = 0.0;      // H (mm) there
  int points = 0, covered = 0, meeting = 0;  // points looked at, covered, covered with D >= 0.3 H
  std::string over;         // the name of the part covering it (at the worst point)
  std::string problem;
};
// docs/lanes/energy1.md: `slidingDoors` also looks over sliding sashes down to the floor (掃き出し窓; a door's fitting
// that is not hinged), which the envelope's input table counts as windows.
std::vector<OverhangCheck> overhangChecks(const Document& document, bool slidingDoors = false);
// A short Japanese phrase for one check, e.g. "ひさし・軒等 D=600≧0.3×H=1500".
std::string overhangText(const OverhangCheck& check);
// docs/lanes/energy1.md: which way is out from a wall at a point, as for the daylight factor and the ひさし: the side
// where level rays from `at` (at each of `heights`, world z) meet no other wall. `normal` or its reverse; nothing
// when both sides or neither are clear. Lane drawreview7b: a wall on a court faces it (OpenAir.h); `undecided`: per query,
// whether that is not told (no roof yet).
struct OutwardQuery {
  ObjectId wall;
  gp_Pnt at;
  gp_Dir normal;
  std::vector<double> heights;
};
std::vector<std::optional<gp_Dir>> outwardDirections(const Document& document, const std::vector<OutwardQuery>& queries,
                                                     std::vector<bool>* undecided = nullptr);
class Modeler;
// Gives the openings (`openings`: opening ids, all that can be worked out when empty) the factors
// worked out, with their basis, in one undo step; their areas for ventilation stay. Returns how
// many were given (0: nothing changed).
Result<int> applyDaylightFactors(Modeler& modeler, const std::vector<std::string>& openings);
// Lane blankwalk5 (from apply_daylight_factors' 'ventilation'): the outer openings with no area for ventilation given. Of a 引違い・片引き
// half, of a hinged leaf the whole (法28条2項; the frame not taken off: an expected value); m2 below 0: its way of opening does not tell
// (すべり出し・FIX・no fitting), the person gives it.
struct VentilationArea {
  ObjectId host;
  std::size_t index = 0;
  std::string name;  // "AW3（引違い・外壁）"
  double m2 = -1.0;
};
std::vector<VentilationArea> ventilationAreasToGive(const Document& document);
// Those that can be told, given in one undo step: how many.
Result<int> applyVentilationAreas(Modeler& modeler);

// docs/194: rows of the permit workflow (申請図の工程) read from the model as it is. A row says what
// was found and what is missing; never a legal judgement. state: 未入力 / 入力済み / 要確認 / 要修正 /
// 階待ち / 通り芯待ち. `targets`: the objects the row is about (to select them).
struct PermitCheck {
  std::string item, state, details;
  std::vector<ObjectId> targets;
  bool attention = false;
  // Lane sitefix1b: a row of several places (「納まらない所」), one by one for the screen: its list shows each on a line of its own.
  struct Part {
    std::string key, title, details;
    std::vector<ObjectId> ids;
    bool fixable = false;  // SiteFitFix.h can be asked for a proposal
  };
  std::vector<Part> parts;
  // Lane comparefix1: a long row in one line, for the screen's first line and the AI (empty: its first lines say it). Not among
  // what a person's mark is kept against (permitStageFingerprint).
  std::string summary;
};
// Lane refcompare1: the 居室 without windows for daylight (令第116条の2第1項第一号: under 1/20 of the floor), and the ones that
// cannot be told (a factor missing), by name joined with 「、」.
struct WindowlessRooms {
  std::string windowless, unknown;
};
WindowlessRooms daylightWindowlessRooms(const Document& document);
// Stage 2 (通り芯): levels, grids, walls on levels and on the grid, columns and beams on the grid.
std::vector<PermitCheck> permitGridChecks(const Document& document);
// Stage 3 (平面): per storey the enclosed regions and rooms, rooms that do not close or share,
// walls reshaped by hand, openings without a fitting.
std::vector<PermitCheck> permitPlanChecks(const Document& document);
// Stage 5 (階段, docs/197): each stair made by the stair tool compared with the sizes for a
// house's own stair (令 23-25, read on e-Gov 2026-11-20: 令和8年11月1日施行版), the basis, and
// what is not compared. A comparison, never a pass.
std::vector<PermitCheck> permitStairChecks(const Document& document);
// Stage 6 (屋根・庇・バルコニー, docs/198): each roof's shape, pitch, eaves and the walls standing up
// to it; canopies and balconies and how they count; the building area as worked out (docs/141),
// and what is not looked at.
std::vector<PermitCheck> permitRoofChecks(const Document& document);
// Stage 7 (耐力壁, docs/199): the timber wall-quantity comparison and quarter-division balance per
// storey and direction as construction::checkWallQuantity works them out (its pinned table and
// date), the walls counted, and what it does not assess. A comparison, never a pass.
std::vector<PermitCheck> permitBraceChecks(const Document& document);
// Stage 8 (基礎, docs/200): the foundation plans made from the sills and whether they are current,
// the sills' and columns' bases found on supports (geometry only), and what is not assessed.
std::vector<PermitCheck> permitFoundationChecks(const Document& document);
// Stage 9 (省エネ・設備, docs/201): what the model has for the envelope (wall build-ups and whether
// one of their layers is insulation, typed floors and roofs, openings) and what it does not have
// yet (the route and region, performance values, equipment): mostly 未入力, never a pass.
std::vector<PermitCheck> permitEnergyChecks(const Document& document);
struct SiteHeightConditions {
  std::string zone, district, source;
};
const std::vector<std::pair<std::string, std::string>>& heightZoneChoices();
const std::vector<std::pair<std::string, std::string>>& heightDistrictChoices();
// Lane auditfix2: the lowest storey's floor over the GL (mm), as the 令第22条 row reads it; none with no 「GL」 or 「1FL」 level.
std::optional<double> lowestFloorHeight(const Document& document);
SiteHeightConditions siteHeightConditions(const Document& document);
// docs/388・docs/lanes/region-layers.md: a height district of the region data (Region.h): its absolute height (0: none),
// its north slant as pieces (empty: none; northRiseMm is the first piece's height at the boundary), where the slant
// starts over a road north, its region and the source.
struct HeightDistrictRule {
  double heightCapMm = 0;
  std::optional<double> northRiseMm;
  std::vector<RegionSlantSegment> slant;
  bool roadOppositeSide = false;  // 世田谷区: from the road's far side; else 横浜市's half width (confirmed)
  std::string name, regionName, label;
  RegionSource source;
};
std::optional<HeightDistrictRule> heightDistrictRule(const std::string& district);
struct RoadHeightDatum {
  double groundDifferenceMm;  // Site ground minus road centre.
  double roadRiseMm;
  double adoptedRoadZMm;
  double edgeHeightMm;  // Site-side road boundary, before building setback.
};
inline constexpr char kRoadHeightDatumSource[] = "https://laws.e-gov.go.jp/law/325CO0000000338";
inline constexpr char kRoadHeightDatumCheckedOn[] = "2026-11-25";
Result<RoadHeightDatum> roadHeightDatum(double roadCenterZMm, double siteGroundZMm, double roadWidthMm, double slope);
struct RoadHeightTableValues {
  int item;
  double slope;
  double applicationDistanceMm;
  bool hasWideRoadRule;
};
inline constexpr char kRoadHeightTableSource[] = "https://laws.e-gov.go.jp/law/325AC0000000201";
inline constexpr char kRoadHeightTableCheckedOn[] = "2026-11-24";
Result<RoadHeightTableValues> roadHeightTableValues(const std::string& zone, double floorAreaLimitPercent);
struct RoadBuildingSetback {
  ObjectId id;
  std::string name;
  double distanceMm;  // Minimum inward distance to the selected B-reps.
};
// Lane examplefix2 (例題G: 3.564 m to the porch's floor on one sheet, 3.575 m to its canopy on another): the part nearest to the road,
// 「（ポーチ 1 まで。道路斜線の後退 3.575 m は入力の値）」; the second half when a saved height study has another distance. Empty: not measured.
// `shown`: the distance as the sheet has it (「3.564 m」): the part is named only when it is that far.
std::string roadClearancePart(const Document& document, const std::string& shown);
Result<RoadBuildingSetback> measureRoadBuildingSetback(
    const Document& document, const std::vector<ObjectId>& ids);
struct RoadHeightPlaneRow {
  ObjectId id;
  std::string name;
  std::optional<double> excessMm;  // Positive is above the plane. Empty means outside the range.
};
struct RoadHeightPlaneRange {
  double roadWidthMm;
  double applicationDistanceMm;  // From the opposite boundary shifted by the setback.
  double buildingSetbackMm = 0;  // Adopted minimum setback, measured from the site-side road boundary.
};
struct RoadHeightPlaneComparison {
  std::vector<RoadHeightPlaneRow> rows;
  TopoDS_Shape plane;
  std::optional<double> siteApplicationEndMm;  // Signed distance inward from the site-side road boundary.
  double edgeHeightRiseMm;
};
Result<RoadHeightPlaneComparison> compareRoadHeightPlane(
    const Document& document, const std::vector<ObjectId>& ids, double edgeHeightMm, double slope,
    std::optional<RoadHeightPlaneRange> range = std::nullopt);
struct NeighborHeightSample {
  std::array<gp_Pnt, 2> boundary;
  gp_Pnt closestBoundaryPoint;
  double distanceMm;
  double limitZMm;
};
Result<std::vector<std::optional<NeighborHeightSample>>> neighborHeightAt(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedEdges,
    const std::vector<gp_Pnt>& points, double groundZMm, double baseHeightMm, double slope);
struct NeighborHeightPartRow {
  ObjectId id;
  std::string name;
  std::string state;
  std::optional<double> lowerExcessMm;
  double upperExcessMm;
  bool exact;
};
Result<std::vector<NeighborHeightPartRow>> compareNeighborHeight(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedEdges,
    const std::vector<ObjectId>& ids, double groundZMm, double baseHeightMm, double slope);
struct NeighborHeightPreview {
  TopoDS_Shape surface;
  TopoDS_Shape boundaryLines;
};
Result<NeighborHeightPreview> neighborHeightPreview(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedEdges,
    double groundZMm, double baseHeightMm, double slope);
struct NorthHeightSample {
  std::string status;
  std::optional<std::array<gp_Pnt, 2>> exitBoundary = std::nullopt;
  std::optional<gp_Pnt> exitPoint = std::nullopt;
  std::optional<gp_Pnt> referencePoint = std::nullopt;
  bool road = false;
  std::optional<double> distanceMm = std::nullopt;
  std::optional<double> limitZMm = std::nullopt;
};
Result<std::vector<NorthHeightSample>> northHeightAt(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    const std::vector<gp_Pnt>& points, double groundZMm, double baseHeightMm);
struct HeightDistrictSample {
  std::string status;
  std::optional<double> slantLimitZMm = std::nullopt;
  std::optional<double> limitZMm = std::nullopt;
};
Result<std::vector<HeightDistrictSample>> heightDistrictAt(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    const std::vector<gp_Pnt>& points, double groundZMm, bool singleNorthRoadConfirmed);
// Lane district2: the same with a rule the caller gives (地区計画の高さの最高限度).
Result<std::vector<HeightDistrictSample>> heightDistrictRuleAt(
    const Document& document, const HeightDistrictRule& rule, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    const std::vector<gp_Pnt>& points, double groundZMm, bool singleNorthRoadConfirmed);
struct NorthHeightPreview {
  TopoDS_Shape surface;
  TopoDS_Shape referenceLines;
  double omittedAreaMm2;
};
Result<NorthHeightPreview> northHeightPreview(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    double groundZMm, double baseHeightMm);
struct NorthHeightPartRow {
  ObjectId id;
  std::string name;
  std::string state;
  std::optional<double> excessMm;  // Maximum over the confirmed portions.
  bool needsReview;
  bool heightCap;  // The highest excess was measured against the horizontal cap.
};
struct HeightDistrictPreview {
  TopoDS_Shape cap, slant, unconfirmedOutline;
  double unconfirmedAreaMm2;
};
Result<HeightDistrictPreview> heightDistrictPreview(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    double groundZMm, bool singleNorthRoadConfirmed);
Result<std::vector<NorthHeightPartRow>> compareHeightDistrict(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    const std::vector<ObjectId>& ids, double groundZMm, bool singleNorthRoadConfirmed);
// Lane district: the same with a rule the caller gives (地区計画の高さの最高限度: its absolute height and north slant) in
// place of the site's height district.
Result<std::vector<NorthHeightPartRow>> compareHeightDistrictRule(
    const Document& document, const HeightDistrictRule& rule, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    const std::vector<ObjectId>& ids, double groundZMm, bool singleNorthRoadConfirmed);
Result<std::vector<NorthHeightPartRow>> compareNorthHeight(
    const Document& document, const std::vector<std::array<gp_Pnt, 2>>& confirmedNeighbors,
    const std::vector<ObjectId>& ids, double groundZMm, double baseHeightMm);
// Stage 10 (立面・断面, docs/201): the level GL, the model's highest point above it (not the legal
// height), where sections are cut, the elevations' orientation, and what is not checked.
// docs/lanes/height2.md (令132条・令134条): the figures of a road of a site on two or more (`road` 0 the first road,
// whose datum and setback are HeightLimitStudy::road's; 1.. SiteBoundary::otherRoads in order). `roadZMm`: the road's
// centre as adopted (令135条の2), model Z (none: the first road's); `parkMm`: a park / water across it (令134条).
struct HeightStudyRoad {
  std::size_t road = 0;
  std::optional<double> roadZMm;
  double setbackMm = 0;
  double parkMm = 0;
  bool operator==(const HeightStudyRoad& o) const {
    return road == o.road && roadZMm == o.roadZMm && setbackMm == o.setbackMm && parkMm == o.parkMm;
  }
};
struct HeightLimitStudy {
  struct Road {
    double edgeHeightMm, slope;
    RoadHeightPlaneRange range;
  };
  struct Neighbor {
    double riseMm, slope;
  };
  double groundZMm = 0;
  std::vector<std::array<gp_Pnt, 2>> boundaries;
  std::optional<Road> road;
  std::optional<Neighbor> neighbor;
  std::optional<double> northRiseMm;
  bool district = false;
  bool singleNorthRoadConfirmed = false;
  std::vector<HeightStudyRoad> roads;  // docs/lanes/height2.md
  bool park134 = false;                // 令134条2項 used (an option of the designer's)
};

// docs/342, lane auditfix1 (審査 A-4): the columns, studs and braces of the model that run through a wall's opening.
struct OpeningMember {
  ObjectId id;
  std::string kind, name;         // column / through_column / stud / brace, and its name
  std::string hostName, opening;  // the wall and the opening's mark (「開口2」 when it has none)
  bool edge = false;              // the opening's edge lies in the post's section: a post beside it, not one through it
};
struct OpeningMembers {
  int looked = 0;  // the members looked at
  std::vector<OpeningMember> members;
};
OpeningMembers membersThroughOpenings(const Document& document);
// Lane auditfix1 (審査 A-12): the 登り梁's ends: what they rest on (桁・棟木 …), the 仕口's form, the fastening given ("" none).
struct SlopedBeamJoint {
  std::string place, form, hardware;
  int count = 0;
};
std::vector<SlopedBeamJoint> slopedBeamJoints(const Document& document);

// Lane blankwalk5: what 法第56条・別表第三 gives for this site as registered (用途地域, 指定容積率, 幅員): the window asked for the slopes
// and the heights as bare numbers. `text` a line per rule with where it is from; `doubts` what the person is to look at. Put in by the
// person's press, never by itself. `groundZ` the ground's height in the model.
struct ProposedHeightStudy {
  HeightLimitStudy study;
  std::vector<std::string> text, doubts;
};
Result<ProposedHeightStudy> proposedHeightStudy(const Document& document, double groundZ);

enum class HeightLimitSource { Road, Neighbor, North, District, Count };
struct HeightLimitPreview {
  std::array<TopoDS_Shape, static_cast<std::size_t>(HeightLimitSource::Count)> surfaces;
  TopoDS_Shape unconfirmed;
  double unconfirmedAreaMm2 = 0;
  double noLimitAreaMm2 = 0;
  // docs/lanes/height2.md: on a site with two or more roads, the zones of 令132条 (faces on the site, one per zone).
  std::vector<TopoDS_Shape> roadZones;
  std::vector<std::string> roadZoneNames;
};
Result<HeightLimitPreview> heightLimitPreview(const Document& document, const HeightLimitStudy& study);
// docs/317: the study's road slant as the drawings take it (empty when the study has no road).
std::optional<draw::ViewSpec::RoadSlant> roadSlantOf(const HeightLimitStudy& study);
// docs/318: the study as stored in the model, with the site it is for (the outline's points, zone, district).
std::string heightStudyText(const Document& document, const HeightLimitStudy& study);
// The stored study while the site is still the one it was typed for; empty otherwise (or none stored).
std::optional<HeightLimitStudy> savedHeightStudy(const Document& document);
// docs/lanes/heightstale.md: whether the stored study is still for this site and its roads. A study saved since this
// lane keeps the roads it was typed for (each road's edge, width and kind); an older one (no such record) is held
// against the first road's width only (its road slant's width was that road's). Stale: savedHeightStudy is empty and
// the rows, road_zones and the site plan say so (issue) instead of using the old figures.
enum class HeightStudyState { None, Current, SiteChanged, RoadChanged };
struct HeightStudyStatus {
  HeightStudyState state = HeightStudyState::None;
  std::string issue;                 // the sentence to show (empty while current or none)
  std::vector<std::string> changes;  // what differs, e.g. "道路1 の幅員 6.00 m → 8.00 m"
  bool stale() const { return state == HeightStudyState::SiteChanged || state == HeightStudyState::RoadChanged; }
};
HeightStudyStatus heightStudyStatus(const Document& document);
const char* heightStudyStateName(HeightStudyState state);  // none / current / site_changed / road_changed
// The study to open again: the stored one while current, else (the roads changed, the site did not) the stored
// figures with the first road's width taken from the road now; empty otherwise.
std::optional<HeightLimitStudy> heightStudyToReopen(const Document& document);

struct CombinedHeightPartRow {
  ObjectId id;
  std::string name;
  std::string state;
  std::optional<double> excessMm;
  std::optional<HeightLimitSource> controllingSource;
  bool needsReview;
};
struct CombinedHeightComparison {
  HeightLimitPreview preview;
  std::vector<CombinedHeightPartRow> rows;
  bool approximate;
  std::string zones{};  // lane twozones1: a site in two 用途地域: how each part was looked at, or why it was not; "" in one
};
Result<CombinedHeightComparison> compareCombinedHeight(
    const Document& document, const HeightLimitStudy& study, const std::vector<ObjectId>& ids);
std::string combinedHeightCsv(const Document& document, const HeightLimitStudy& study,
                              const CombinedHeightComparison& comparison);

struct HeightLimitEvidence {
  draw::View section;
  std::vector<draw::Table> tables;
  double scale = 100.0;
};
Result<HeightLimitEvidence> heightLimitEvidence(
    const Document& document, const HeightLimitStudy& study, const CombinedHeightComparison& comparison,
    const ObjectId& selected, bool useActiveSection, std::optional<double> roadSurfaceZ = std::nullopt);
// Lane mcpgap1 (HeightEvidence.cpp): the parts the limits are compared with when none are named, and the evidence of the
// height study kept with the model (`part` empty: the worst of them), or what to give for it.
std::vector<ObjectId> combinedHeightParts(const Document& document);
// docs/lanes/codereview18.md: those of the same kinds that are hidden and not among `compared` (not compared, so to be said), and
// the sentence with their number and names; empty when there are none.
std::vector<ObjectId> hiddenHeightParts(const Document& document, const std::vector<ObjectId>& compared = {});
std::string hiddenHeightNote(const Document& document, const std::vector<ObjectId>& compared = {});
Result<HeightLimitEvidence> savedHeightEvidence(const Document& document, const ObjectId& part, bool useActiveSection,
                                                std::optional<double> roadSurfaceZ);
std::vector<PermitCheck> permitElevationChecks(const Document& document);
// Stage 11 (一式の突合せ, docs/202): per stage read from the model (2, 3, 5-10) how many rows are
// left to look at, marks given by hand to unlike openings, rooms of a storey with one name.
std::vector<PermitCheck> permitSetChecks(const Document& document);
// Stage 12 (申請用出力, docs/202): the permit output stays on hold (with the stages left); study
// drawings can always be made.
std::vector<PermitCheck> permitOutputChecks(const Document& document);
// docs/406 4A (A8-8, owner 2026-12-02): the site plan's title. "配置図" when the rows of stage 1 (敷地) and stage 10
// (高さ・延焼) have none left 未入力 (入力不足 counted as one) or 規定外; else "配置図（検討用）". `reason` says which it
// is and why (the rows that keep it a study, at most a few); stage 12 shows it as a row. Not a judgement that the
// site plan is complete: its other contents stay the person's to look at.
struct SitePlanTitle {
  std::string title;
  bool study = true;
  std::string reason;
  std::vector<std::string> blocking;  // "工程 1 敷地境界（未入力）" ...
};
SitePlanTitle sitePlanTitle(const Document& document);
// The same from the rows of stage 1 and stage 10 as given.
SitePlanTitle sitePlanTitle(const std::vector<PermitCheck>& stage1, const std::vector<PermitCheck>& stage10);
// docs/212: stage 1 (敷地・配置図: boundary, north, road, ground, zone) and stage 4 (居室: per room
// the daylight, ventilation and mechanical comparison, openings matched to no room) in short
// form, and every stage 1-12 through one door.
std::vector<PermitCheck> permitSiteChecks(const Document& document);
// docs/390 (A10-2): stage 1's 地域のデータ row: the site's region, how it was found and what its data holds; with no
// region, the regional rules are 未確認 (never a pass).
PermitCheck regionCheck(const Document& document);
std::vector<PermitCheck> permitRoomChecks(const Document& document);
// docs/368 (A7): the rooms' rows of the Order read on e-Gov 2026-11-30: the 居室's ceiling height (令21条), the
// interior finish of a room using fire below the top floor of a house (令128条の4第4項・第128条の5第6項), and
// whether the evacuation section (第5章第2節: 令126条 the handrails...) applies at all (令117条). Stage 4.
std::vector<PermitCheck> permitRoomLawChecks(const Document& document);
// docs/368 (A7-2): the lowest 居室's wooden floor: its height over the ground and the vents under it (令22条). Stage 8.
PermitCheck permitFloorHeightCheck(const Document& document);
std::vector<PermitCheck> permitChecks(const Document& document, int stage);
// Lane permitspeed (docs/lanes/permitspeed.md): stage 1-12's rows as the permit*Checks above make them (before
// permitChecks' reader's words: what the permit workflow's screen shows for stages 2, 3 and 5-12), kept with the document
// while it is the same (Document::kept). permitChecks is kept the same way.
std::vector<PermitCheck> permitStageRows(const Document& document, int stage);
// docs/212: what a person's mark on a stage means now. The mark keeps a fingerprint of the rows
// they saw (item, state, details, targets); when the rows read from the model differ, the stage
// goes back to 要再確認 with the rows that changed. state: 未確認 / 確認済み / 要再確認. A record
// that a person looked, never a pass.
struct PermitConfirmation {
  int stage = 0;
  std::string state;
  std::string on, by, note;          // as recorded
  std::vector<std::string> changed;  // 要再確認: items whose rows changed, came or went
};
std::string permitStageFingerprint(const std::vector<PermitCheck>& rows);
// item -> fingerprint of that row (repeated items get "#2", "#3" ...), to tell what changed.
std::map<std::string, std::string> permitRowFingerprints(const std::vector<PermitCheck>& rows);
PermitConfirmation permitConfirmation(const Document& document, int stage);

// docs/214: the items of the project outline that are not in the model, after the application
// form (施行規則 第二号様式 第二面・第三面; the form itself is to be checked with the authority).
// choices: value -> label for a fixed list (empty: free text).
struct ProjectOutlineField {
  std::string key, label, hint;
  std::vector<std::pair<std::string, std::string>> choices;
  bool optional = false;  // docs/231: not every project has one (代理者, 許可・認定等 ...): not counted missing
};
const std::vector<ProjectOutlineField>& projectOutlineFields();
// Lane blankwalk5: when a field is wanted. Now: the checks of 工程 1〜11 read it (用途地域, 指定建蔽率...). Known: nothing waits for
// it, but the person knows it already (工事種別, 設備概要...). Later: for the application itself (工程 12).
enum class OutlineWhen { Now, Known, Later };
OutlineWhen projectOutlineWhen(const std::string& key);
// Of Now: whether an empty one is counted as left, with the other values as given (高さの限度 only in the low-rise zones,
// 「もう一つの用途地域」 only when the site is in two).
bool projectOutlineAsked(const std::string& key, const std::map<std::string, std::string>& values);
// key -> value as given (only keys of projectOutlineFields()).
std::map<std::string, std::string> projectOutline(const Document& document);
// docs/363: the designer as the drawings name them (規則1条の3 第1項第1号：正本に添える図書は設計者の氏名を
// 記載した物), from the outline's 代表設計者: "一級建築士（大臣登録）第123456号　氏名". Empty when no name is given.
std::string designerOnDrawings(const Document& document);
// docs/365 (U4): the words the person moved by hand on the drawings (labelKey -> offset in paper mm), for SheetSpec.
std::map<std::string, gp_Vec2d> labelPlacementsOf(const Document& document);
// The label of a value of a field with choices (the value itself otherwise).
std::string projectOutlineText(const std::string& key, const std::string& value);

// One storey.
struct AreaRow {
  std::string level;  // name; empty: rooms whose marker is at no level's height
  double elevation = 0.0;
  bool enclosedKnown = false;   // false: no level to cut at (the row of rooms at no level)
  double enclosedArea = 0.0;    // mm2 within wall lines (壁芯), every closed region, with or without a room
  int regions = 0;              // closed regions
  int rooms = 0;                // counted rooms
  int regionsWithoutRoom = 0;
  double roomCentre = 0.0, roomInner = 0.0;
  int innerMissing = 0;
  int unreadableWalls = 0;      // walls reshaped by hand at this storey: not read as walls
  double slabArea = 0.0;        // mm2 in plan of the slabs whose top lies on this level (openings taken out)
  int slabs = 0;
  // 床面積 (令 2 条 1 項 3 号, docs/141): within the wall lines, where there is a floor (the slabs of
  // this storey and the stairs arriving at it); every enclosed part when the storey has no slab.
  bool legalKnown = false;
  double legalFloor = 0.0;  // mm2
  // Lane lawsafe1: why the floor area is not known though something stands there (walls that do not close, a room at no
  // storey's height, a balcony reshaped by hand), each with what to do.
  std::vector<std::string> unread;
  bool wallsOpen = false;  // walls stand on it and close nothing (lanes codereview4, lawsafe1): its floor area is not known
  // Lane persona3a (K-02): rooms standing where the storey (which has floors elsewhere) has no floor at all: counted as
  // floor, as a storey without any floor is (the same rule on every storey), and said to be looked at; their names and
  // the area so counted (mm2). voidArea: the rest within the wall lines without floor (吹抜け), not counted (mm2).
  std::vector<std::string> roomsWithoutFloor;
  double roomsWithoutFloorArea = 0.0;
  double voidArea = 0.0;
  // docs/166: a basement (令 1 条 2 号: its floor below the ground, the ground 1/3 or more of its
  // ceiling height above the floor), the ground being the level named GL. `ceiling`: the rooms'
  // ceiling heights averaged by area when all have one, else the height up to the next level.
  bool basement = false;
  double ceiling = 0.0;           // mm, 0: not known
  bool ceilingFromRooms = false;
  double top = 0.0;               // z of the next level (the top of the storey), when there is one
  bool hasTop = false;
  BasementJudgement judgement;    // A4-4: against the ground or its parts, with the numbers
};

struct AreaTable {
  std::vector<AreaRow> rows;  // bottom to top
  double enclosedTotal = 0.0, roomCentreTotal = 0.0, slabTotal = 0.0;
  // 延べ面積 (令 2 条 1 項 4 号): the floor areas added (the exclusions for the floor area ratio not
  // looked at). 建築面積 (同 2 号): the plan of every storey within the wall lines, and the eaves
  // and the like beyond 1 m from them (back 1 m from their ends). docs/141.
  double legalTotal = 0.0;
  bool buildingKnown = false;
  double buildingArea = 0.0;
  std::vector<std::string> legalNotes;  // what was assumed and what is not evaluated, with the basis
  // docs/162: the total the floor area ratio (容積率) is worked out from: legalTotal less the rooms
  // marked as parts that are left out, each kind up to its share of legalTotal.
  struct RatioPart {
    std::string code, label, basis;
    int rooms = 0;
    double area = 0.0;      // mm2 of the rooms marked so (within the wall lines)
    double limit = -1.0;    // mm2 at most left out; below 0: no limit
    double excluded = 0.0;  // mm2 left out
  };
  // docs/163: balconies (kind = balcony). Counted as floor area only where the person said so.
  int balconies = 0, balconiesCounted = 0, balconiesExcluded = 0;
  int balconiesByNotice = 0;      // docs/175: worked out by the notice (floor area left to it)
  double balconyFloorArea = 0.0;  // mm2 of balconies counted as floor area
  double balconyArea = 0.0;  // mm2 in plan of all of them (width x depth)
  // docs/166: the ground (the level named GL), when there is one; lane tablefix 6: the calculated 地盤面 before it.
  bool groundKnown = false;
  double ground = 0.0;
  BasementGrounds grounds;  // A4-4: the ground(s) the storeys are judged against
  DwellingShare dwelling;   // A4-4: 法52条3項's 住宅等 floor area and limit
  std::vector<RatioPart> ratioParts;  // the kinds that have rooms
  bool ratioKnown = false;            // false: a floor area or a marked room cannot be read
  double ratioTotal = 0.0;            // mm2
  // Lane porch (Porch.h): each porch / outside steps, how it counts (the floor part added to the lowest storey, the
  // building part joined to the building area) with its rule and source.
  struct PorchArea {
    std::string id, name, type, level;  // level: the storey its floor part is added to ("" none)
    double floorMm2 = 0.0, buildingMm2 = 0.0, behind = 0.0;  // behind: from the wall's face to the line counted from (lane sheeteyes2)
    std::string floorText, buildingText;
    std::vector<std::string> lookAt;
    double buildingOverlapMm2 = 0.0;  // lane ifix: of buildingMm2, the part within the storeys' wall-core plan (counted there)
  };
  std::vector<PorchArea> porchAreas;
  double porchFloorArea = 0.0;  // mm2 added to the floor areas
  // Lane baywindow (BayWindow.h): each bay window (出窓), how it counts (住指発第115号 1(10), 神奈川県取扱基準 1-2-10・
  // 2-2-6): what counts is added to its storey's floor area and joined to the building area.
  struct BayWindowArea {
    std::string id, name, storey, level, state;  // storey: the one it is on; level: the one its floor part is added to ("" none)
    double floorMm2 = 0.0;
    std::string text, note;              // the judgement; the short line for the 求積図
    std::vector<std::string> lookAt;
  };
  std::vector<BayWindowArea> bayWindowAreas;
  double bayWindowFloorArea = 0.0;  // mm2 added to the floor areas
};
// Areas measured from the model, and the floor and building areas by the Building Standards Act
// Enforcement Order art. 2 (1) ii-iv as read on e-Gov (version in force 2026-11-01) — docs/141 for
// what is and is not looked at.
AreaTable areaTable(const Document& document);
// Lane blankwalk4: what the walls standing at `elevation` enclose, all rooms but the 吹抜け in one (several where they are
// apart): the outline a storey's floor has, on the wall lines. Counter-clockwise, at that height.
std::vector<std::vector<gp_Pnt>> storeyFloorOutlines(const Document& document, double elevation);
// Lane blankwalk4: how much of a storey's rooms has neither a roof, nor an upper storey, nor a balcony or floor over it.
struct RooflessPart {
  std::string level;
  double elevation = 0.0;
  double area = 0.0;               // mm2, to the 150 mm of the points looked at
  std::vector<std::string> rooms;  // those whose marker is there
};
std::vector<RooflessPart> rooflessParts(const Document& document);
Result<std::vector<draw::Sheet>> areaEvidenceSheets(const Document& document, double scale = 100.0);

// What a room's tag says on screen and on drawings: its name and its area within the wall
// lines (壁芯) as the walls are now; a room no longer enclosed says so. The unit is written
// "m²": the view's font has no glyph for the one-character square metre sign.
std::string roomTagText(const RoomRow& room);
// Lane tablefix 3: the room's 壁芯 area (m²) as written on every permit paper (writtenAreaM2, else cut the same way).
double writtenRoomArea(const RoomRow& room);
// Lane ifix (例題I 誤-2): the drawings' tag, the area as the permit's papers write it (permitArea).
std::string roomTagText(const Document& document, const RoomRow& room);

// The tables for a sheet of their own (docs/113): 0 the door and window schedule (one line per
// mark), 1 the room schedule, 2 the area table, 3 the finish schedule (docs/115), 4 the types of
// floors and roofs (docs/136: one line per type name and part, its count and sizes), 5 the
// quantities of the layers (docs/172), 6 daylight and ventilation of the rooms given a kind
// (docs/207), 7 the wall quantity table, 8 the list of bracing walls, 9 the quarter-division side
// parts (docs/208, from check_wall_quantity), 10 the outline of the project (docs/209: site, zone,
// road, areas and ratios for reference, storeys, highest point, structure), 11 the energy
// specification as given (docs/210); the same values and
// notes as the CSV. 16: 換気能力の計算書 (A2-6, VentilationCalc.h). 17: 外皮の入力表, 18: 床面積の区分
// (docs/lanes/energy1.md, EnvelopeInputs.h).
draw::Table scheduleTable(const Document& document, int which);
// docs/338: the air's way through the rooms, from the devices placed (docs/334): the supply vents and exhausts
// (fans, range hoods) in each closed room (its wall-line outline, from its floor up to the next floor level), and
// the undercuts as ways from the room on one side of a door to the room on the other (along their airflow). A
// 居室 (a room given a daylight kind of dwelling / other) reaches an exhaust when it has one or a chain of
// undercuts leads to a room that has. A record and a consistency check: the airflow itself is not worked out.
struct VentilationPathRow {
  ObjectId room;
  std::string level, name;
  bool habitable = false;
  bool cooking = false;   // a cooking appliance in it (令第20条の3)
  bool cookingElectric = false;  // lane housefix2: every one of them electric (no fire)
  int supply = 0, exhaust = 0;
  std::vector<std::string> path;  // the rooms the air goes through to an exhaust (this one first); empty: none
  std::vector<ObjectId> pathRooms;  // lane auditfix2: the same rooms by id (two トイレ of a storey have one name)
  double exhaustM3h = 0.0;          // the 換気扇 placed in this room together (m3/h; range hoods left out)
  bool attention = false;
  std::string note;
  bool reaches = true;  // lane review10: of a 居室: false when its way ends at no exhaust, or at a range hood alone
  // A2-2 (docs/lanes/drawsmall.md): the same way across each room of `path`, for the plan's arrows: from where the air
  // comes in (this room's supply vent, else the middle of its floor; then the undercut it came through) to where it
  // goes out (the undercut to the next room, the exhaust nearest in the last). World points; `floor` the room's floor.
  struct Step {
    std::string room;
    gp_Pnt from, to;
    double floor = 0.0;
    std::vector<gp_Pnt> outline;  // the room's (壁芯): the arrow is kept inside it
  };
  std::vector<Step> steps;
};
std::vector<VentilationPathRow> ventilationPaths(const Document& document);

// Values a person gave that the model's own dimensions do not bear out (例題H, the sheets read again 2026-12-23): the value
// given stays the one used; said on the sheet and by check_drawing_set. Kinds: daylight_factor_differs (a 採光補正係数 over
// the one the model gives: the light side), height_ground_differs (the height
// study's ground against the 平均地盤面 worked out), road_setback_differs (the road slant's 建物の後退 over the building's distance to
// the road), clear_height_differs (a 準耐力壁等's 横架材間内法寸法 other than the frame's columns).
struct InputDiffer {
  std::string kind, text;
};
std::vector<InputDiffer> inputDiffers(const Document& document);
// The words of road_setback_differs for a height study's first road; empty: not over (lane ruleedge1: 「高さ制限との照合」 reads it too).
std::string roadSetbackOver(const Document& document, const HeightLimitStudy& study);

// docs/395 (A2-1): each room with a cooking appliance (火を使用する室, 令第20条の3): the appliances' fuels and heats, the
// hood's form, the airflow it needs (昭和45年建設省告示第1826号 第三: V = N·K·Q; N 40 a fan without a hood, 30 a hood イ形,
// 20 ロ形; K 0.93 m3/kWh city gas and LPG, 12.1 m3/kg kerosene) against the effective airflow of its fans and hoods.
struct FireRoomRow {
  std::string level, name;
  std::string state;    // 足りる / 不足 / 入力不足 / 対象外
  std::string details;  // one line per thing looked at
  std::vector<ObjectId> devices;  // the room's appliances, hoods and fans (to select them)
  double requiredM3h = 0, effectiveM3h = 0;
  bool attention = false;
};
std::vector<FireRoomRow> fireRoomVentilation(const Document& document);

// The quantities of the layers of walls, floors and roofs (docs/172): per part and layer name,
// how many elements have it, its area (a wall's layer in its own middle plane, a floor's volume over its thickness, a
// roof's along its slope; openings out) and its volume (that area times the layer's thickness).
struct LayerQuantityRow {
  std::string part;   // 壁 / 床 / 屋根
  std::string name;   // the layer's name
  double thickness = 0.0;  // mm (the same name may come with several: one row each)
  int elements = 0;
  double area = 0.0;    // mm2
  double volume = 0.0;  // mm3
};
// Lane modeler-c (C1-1): the sheet metal of the roofs (flash_roof): 雨押さえ along the walls and
// 谷板金 in the valleys, by their sizes: how many roofs have it and how long it is.
struct SheetMetalRow {
  std::string name;   // 雨押さえ / 谷板金
  std::string sizes;  // e.g. 立上り 120・幅 150
  int roofs = 0;
  double length = 0.0;  // mm, along the roof (sloping stretches at their true length)
};
struct LayerQuantities {
  std::vector<SheetMetalRow> sheetMetal;
  std::vector<LayerQuantityRow> rows;
  int withoutLayers = 0;  // walls / floors / roofs with no layers, or layers that no longer add up
  std::vector<std::string> notes;
};
LayerQuantities layerQuantities(const Document& document);
// Whether a table made by scheduleTable(document, which) has anything in it: openings beyond the
// total line, rooms, areas, finishes given by hand (docs/125, docs/130).
bool tableHasContent(const draw::Table& table, int which);

// The tables as CSV for a spreadsheet: UTF-8 with a byte order mark, CRLF, Japanese headings,
// lengths in mm, areas in m2.
std::string openingScheduleCsv(const OpeningSchedule& schedule);
std::string roomScheduleCsv(const RoomSchedule& schedule);
std::string areaTableCsv(const AreaTable& table);
// A set of drawings with sheet numbers (docs/97 N-12, docs/125): a sheet list first, then a
// plan per storey (cut 1100 above its floor, the storeys below left out), the four elevations
// and the tables (doors and windows, rooms, areas, finishes when given). Each sheet's title
// block carries its number (prefix + 01, 02, ...) and name; the list names them all. Views with
// nothing to draw are left out (said in `notes`).
// Lane f6: what a drawing set keeps between two makings for the one who asks (a window, the AI's commands): the views
// of the model as it was. When the set is made again of the same model (only the hand work on the papers changed: words
// moved, broken, leaders; DrawingSetSpec as before), the views are not computed again, only laid out. Any change to the
// model makes them anew. Lane perfdrawings (docs/lanes/perfdrawings.md): each spec has its own place (a few at a time),
// and the app's live height study (heightEvidence, roadSlant, heightStudy) and the vicinity map's picture are part of the
// spec by their figures, so a set made with them is kept too.
struct DrawingSetCache;
std::shared_ptr<DrawingSetCache> newDrawingSetCache();
// Lane perfdrawings: the app's one cache: F6 (図面一式), the set written from it, the app's render_drawing_set and the AI's
// commands (export_drawing_set too) make the set through it, so a set made once is not made again while the model is
// the same.
std::shared_ptr<DrawingSetCache> sharedDrawingSetCache();
struct DrawingSetSpec;
struct DrawingSet;
// The set last made through `cache` with this spec (of whatever model it was then), to show at once while it is made
// again; `current`: it is the set of `document` as it is now (nothing to make). Empty while it is being made, and when it
// was made of another file's model (no object in common).
struct KeptDrawingSet {
  std::shared_ptr<const DrawingSet> set;
  bool current = false;
};
KeptDrawingSet keptDrawingSet(const std::shared_ptr<DrawingSetCache>& cache, const Document& document,
                              const DrawingSetSpec& spec);
// Lane perfdrawings2 (docs/lanes/perfdrawings2.md): how much of the sets made through `cache` with this spec was made
// and how much was given again (views, hidden lines, cuts, papers), since the cache was made.
draw::DrawingsKept drawingSetKept(const std::shared_ptr<DrawingSetCache>& cache, const Document& document,
                                  const DrawingSetSpec& spec);

struct DrawingSetSpec {
  double scale = 100.0;
  // docs/378 (A8-9): A3 for every sheet, as permit sets are submitted (横浜市: 「原則として、図面はA2以下」; docs/376):
  // tables in pages, tables beside a drawing on their own sheets, a drawing at a smaller scale when it does not fit.
  // "auto": each sheet on the smallest paper A4..A1 that holds it.
  std::string paper = "A3";
  std::string prefix = "A-";
  draw::TitleBlock title;  // project, author, date (the drawing name and number are set per sheet)
  // docs/131: the tables beside the lowest storey's plan on its sheet (draw::layoutSheetWithTables)
  // instead of sheets of their own; that sheet is named "1FL 平面図・建具表・室の表" and so on.
  bool tablesWithPlan = false;
  // docs/132: sections after the plans: one per active vertical section plane ("A-A 断面図", ...),
  // or, with none, two through the middle of the model (A-A cut east-west and seen from the south,
  // B-B cut north-south and seen from the east). The plans show where they are cut, with the
  // sections' sheet numbers.
  bool sections = true;
  // docs/306: the storeys' plans on one sheet, and the elevations and sections on another, side by side
  // (draw::combineSheets), as submitted sets often do; off: one drawing per sheet.
  bool combineViews = false;
  // docs/233: the vicinity map's picture, made by the app from vicinityTiles() (VicinityMap.h). With a
  // map position given and no picture (the command line, AI), the sheet says where the map goes.
  std::optional<VicinityPicture> vicinity;
  const HeightLimitEvidence* heightEvidence = nullptr;  // optional evidence for this export
  // docs/317: the road slant of the person's height study, drawn on the elevations and sections.
  std::optional<draw::ViewSpec::RoadSlant> roadSlant;
  // docs/319: the app's live height study (else the one kept with the model) for the sections' limits.
  std::optional<HeightLimitStudy> heightStudy;
  // Lane f6: kept by the caller between makings; none: the set made anew (lane perf4: with a cache of its own, dropped
  // with the call: a view two of its sheets need is made once).
  std::shared_ptr<DrawingSetCache> cache;
  bool nothingKept = false;  // lane perf4: no view, cut or paper given again even within the set (the caches' tests check against it)
  // Lane submitset (SubmissionSet.h): which sheets: "all" (every sheet, as before), "submit" (the documents attached to the
  // 確認申請: the framing plans and the 軸組図 of a 特定木造建築物, and a 新3号 building's documents not to attach, left
  // out, the rest numbered in order) or "keep" (every sheet, the list saying which are 保存のみ). The list and the cover say
  // which set it is.
  std::string purpose = "all";
  // Lane perfdrawings2: each drawing's sheet as it is finished (its number, name and the sheet as it will be in the
  // set), in the set's order, on the thread that makes the set: the window puts the sheets made again in place of the
  // old ones one by one. Not called when the set kept is given (nothing is made), for the list and the cover (made
  // last, of all the others), nor with combineViews (the shared sheets are put together at the end).
  std::function<void(const std::string& number, const std::string& name, const draw::Sheet& sheet)> onSheet;
};
// Lane stdspec1: an 未入力 of the construction (or the application) set as its sheets say it, by the thing it is of.
struct OpenInput {
  std::string what, table, column;  // what: the words, or 「表の「列」」
  std::vector<std::string> where, sheets;
};
struct DrawingSet {
  std::vector<draw::Sheet> sheets;
  std::vector<std::string> numbers, names;  // per sheet
  // Lane plainset1 (PlainSet.h): the names as the sheets write them (「1階平面図」 of 「1FL 平面図」), per sheet; empty: as `names`.
  std::vector<std::string> titles;
  const std::string& title(std::size_t i) const { return i < titles.size() && !titles[i].empty() ? titles[i] : names[i]; }
  // What is on each sheet, by the names each would have on a sheet of its own (several tables or drawings on one); empty: `names`.
  std::vector<std::vector<std::string>> parts;
  std::vector<std::string> partsOf(std::size_t i) const {
    return i < parts.size() && !parts[i].empty() ? parts[i] : std::vector<std::string>{names[i]};
  }
  // Whether the sheet is the one asked for: by its number, its place (1, 2, ...), its name or its title.
  bool asked(std::size_t i, const std::string& wanted) const {
    return wanted == numbers[i] || wanted == names[i] || wanted == title(i) || wanted == std::to_string(i + 1);
  }
  // Lane plainset1: the papers for the office, not of the set (「着工前に確かめる事」, what is left open): written beside it in a
  // file of their own (SubmissionControl.h).
  std::vector<draw::Table> officeTables;
  std::vector<std::string> notes;
  std::string purpose = "all";  // lane ceiling1: which set it is (DrawingSetSpec::purpose), for the check
  // Lane submitset (模擬審査 S-1): the application set's (purpose submit) words still 「未入力」 or 「要確認」: how many in all, and
  // per sheet ("A-19 矩計図：未入力 3・要確認 1"). The cover and the list then say the set is not finished (未完). Empty for the
  // other sets.
  int unfinished = 0;
  int outside = 0;  // lane drawreview5: of these, the rows 「規定外」
  std::vector<std::string> unfinishedSheets;
  // Lane draw6 (区切りの点検 C-1): each 見付面積算定図's storeys: the parts' sum drawn and the wall calculation's input, for
  // check_drawing_set (wind_area_differs) to say when they differ.
  struct WindArea {
    std::string sheet, direction, storey;
    double partsM2 = 0.0;
    std::optional<double> usedM2;
  };
  std::vector<WindArea> windAreas;
  // Lane oneanswer1 (SubmissionControl.h): the sheets left out of the application set: the name, the rule, and for a table of
  // checks the states its rows came to (「要確認 2・未評価 1」).
  struct LeftOutSheet {
    std::string name, basis, found;
  };
  std::vector<LeftOutSheet> leftOutSheets;
  std::vector<OpenInput> openInputs;  // lane stdspec1 (StandardSpecs.h): the 未入力 of the construction and the application set
};
// Lane mcpgap1: after a refusal "no sheet 'x' in the set": the sheets there are, "A-01 表紙・A-02 ...".
std::string sheetsThereAre(const DrawingSet& set);
Result<DrawingSet> drawingSet(const Document& document, const DrawingSetSpec& spec);
// Lane perfdrawings2 (docs/lanes/perfdrawings2.md): one sheet of the set, by its number (A-08), its name (1FL 平面図) or
// its place (1, 2, ...), as it is in the whole set, made without the rest where that can be: the drawings that come
// before it in the set are made (a sheet's number is its place, known only when each drawing before it was made once:
// one with nothing to draw drops out, one whose tables do not fit gives sheets more), the ones after it are not, and
// only the sheet itself is laid out with its number. `whole`: the whole set was made (or was kept) and the sheet taken
// from it: when asked for by its place, or by a number with no set made before to tell the number's name; for the list
// and the cover (made of all the sheets); with tablesWithPlan, combineViews or a height evidence; when the sheet is a
// table put apart from its drawing (its name is checked against every sheet's); when the name is not a drawing's (a
// table's page). With a cache, what is made is kept for the whole set made later.
struct DrawingSetSheet {
  std::string number, name;
  draw::Sheet sheet;
  bool whole = false;
  std::string title;  // lane plainset1: the name as the sheet writes it
};
Result<DrawingSetSheet> drawingSetSheet(const Document& document, const DrawingSetSpec& spec, const std::string& wanted);
// The tags the drawing set's floor plans leave out: the timber frame's floor and roof framing (docs/295) and its
// joints and hardware (継手・金物, docs/353); the columns, studs and braces (軸組) stay.
const std::vector<std::string>& planExcludedTags();
// Shared by the drawing set and the official form's vicinity drawing.
draw::View vicinityView(const Document& document, const VicinityMap& map,
                        const std::optional<VicinityPicture>& picture, double& scale);

// docs/291: 使用構造材料一覧表: the timber frame's members by role and section (from take_off), with the
// material and grade the person gave per role (Modeler::setStructuralMaterials). Empty rows when the
// model has no timber members.
draw::Table structuralMaterialTable(const Document& document);

// docs/372 (A8-5): 仕様表 (規則第1条の3 表二（一）, 特定木造建築物; e-Gov 2026-11-30, docs/363): the three things it
// shows (the foundation's structure, sizes and material; the members' (joints included) sizes, structure and
// material; the openings' shape and size), gathered from the model and what was given: the 基礎・地盤説明書's
// foundation rows, the 使用構造材料一覧表, the 構造詳細図（仕様）'s 軸組・継手仕口, the 柱頭柱脚金物算定表's hardware and
// the 建具表. Headers 区分・事項・内容・状態・詳しくは. Empty rows when the model has neither a timber frame nor a
// foundation plan.
draw::Table specificationTable(const Document& document);

// docs/373 (A1-6): 接合金物の一覧: the timber frame's joints and hardware counted from the model's parts (anchor bolts,
// joints per member role, beam-end and brace-end hardware, steel floor posts) and the column heads and feet per
// joint mark of the N-value calculation, with what was given for the joints (構造の仕様) or 製品未選定. Headers
// 部位・接合・金物・数・仕様・製品・根拠・備考. Empty rows when the model has no frame hardware.
draw::Table jointHardwareTable(const Document& document);

// docs/382 (A1-2): 使用金物一覧 as the MLIT manual's sample (確認申請・審査マニュアル 作成例 (10) 10-11): per mark of 告示1460号
// 表三 the N value it holds to, the mark, 金物名（同等以上）, the abbreviation, how many column heads and feet of the N-value
// calculation take it, and the product given for it (Modeler::setJointProducts; optional). Empty rows when the N-value
// calculation has no column.
draw::Table usedHardwareTable(const Document& document);

// docs/292: 使用建築材料表: per 居室 (rooms not marked as not a 居室), the floor, wall and ceiling finishes with
// the formaldehyde class given per material (Modeler::setInteriorMaterials) and what 令 20 条の 7 says of it.
// Empty rows when no room has a finish.
draw::Table interiorMaterialTable(const Document& document);
// docs/314: 令第20条の7第1項第2号: per living room using 第二種 / 第三種 materials, N2·S2 + N3·S3 against its floor area.
draw::Table interiorAreaTable(const Document& document);

// docs/295: names of levels. A storey's level ends in "FL" (1FL, 2FL, RFL, "木造架構 1 2FL"); the ground is "GL"
// (spaces and a frame's prefix such as "木造架構 1 " ignored). When any level of the model is a floor level,
// the others (基礎天端, 土台天端, 桁天端 ...) are not storeys: no plan, no floor area.
// Lane bugfix5: a floor by the one reading of the storeys (floorLevelStorey: 「1階」「1F」「B1F」「地下1階」 are floors as 1FL and
// B1FL are), and any other name ending in FL (RFL: the top of the top storey; a loft's 「ロフトFL」) as before.
bool isFloorLevelName(const std::string& name);
// The storey a level's name says by its last word (a frame's 「木造架構 1 2FL」 by 「2FL」): 「<n>FL」「<n>F」「<n>階」 (full-width
// figures too: 「１階」) is n, 1 for the lowest above ground; a basement's 「B<n>FL」「B<n>F」「地下<n>階」 is -n; anything else
// (GL, RFL, 基礎天端, 軒高, 0FL ...) 0. Lane wallrates3 (code review 2026-12-20, 4 and 19) and lane bugfix2 (コードレビュー 15)
// read these apart; lane bugfix4: one reading for every caller (令第43条, the frame window, stage 2, the sheets' heights,
// the fire spread's storeys).
int floorLevelStorey(const std::string& name);
// Lane bugfix5: whether a level's name is the floor of the storey a wall calculation or a frame names by its number ("1",
// "2", "B1"): by floorLevelStorey (「1FL」「1F」「1階」「木造架構 1 1FL」 are all of "1"); a floor named by another word ("R")
// by the name's last word 「<floor>FL」 as before.
bool levelNameOfFloor(const std::string& name, const std::string& floor);
// Lane wallasd1: where a line stands by the first grid's names (「Y2」, 「Y2+455」 off it), by mm (「Y 1820」) when there is none.
std::string placeOnGrid(const Document& document, bool xAxis, double at);
// Lane persona1a (U-16, ペルソナ点検 UI): a level as the papers and the screen name it: a generated frame's own level
// (「木造架構 1 1FL」: the frame's group name, a space, the label) by its label (「1FL」) when no other level is named so;
// any other name as it is. The level keeps its name (the frame finds its levels by id).
std::string levelLabel(const Document& document, const std::string& name);
// Lane basestd1: with one frame in the model its name is left off everywhere a level's is written, but where the same label is another level's
// too (levelLabel keeps it: which of the two is asked).
struct FrameNameOff {
  std::string prefix;             // 「木造架構 1 」; "" none
  std::vector<std::string> kept;  // the levels' whole names
  std::string operator()(std::string text) const;
};
FrameNameOff frameNameOff(const Document& document);
// Lane sectab (例題H の 2 回目の比べ 見2): a name the app gave by itself ("Wall 27", "Stair 1": an English kind and a number),
// not to be written on the paper as if a reader knew it.
bool isAppDefaultName(const std::string& name);
// Lane wording2 (U-06 の残り): the app's own English names of older files said in Japanese where a person or the AI reads
// them (「Wall 27」 → 「壁 27」, 「Roof 1」 → 「屋根 1」; the file keeps its name). Any other name as it is (a person's own).
std::string shownName(const std::string& name);
// Every such name in a text (the words of a sheet, a row of the checks), the rest as it is.
std::string shownNames(const std::string& text);
// The AI's name filter (query_objects "name"): `part` in the name as kept, as shown, or as the older English one
// (「Wall」 finds 「壁 3」, 「壁」 finds 「Wall 27」).
bool nameHas(const std::string& name, const std::string& part);
// Lane sectab (例題H の 2 回目の比べ 見12): an area as the permit's papers write it, one rule for them all: m² to two decimals,
// the rest cut off (小数第3位以下を切り捨て, as 熊本の作成例 0-1・0-5 write 69.14 for 69.146). Without " m²" when `unit` is false.
std::string permitArea(double mm2, bool unit = true);
// The 延べ面積 as the permit's papers write it: the storeys' legal floor areas each cut as permitArea, added (m²).
double permitTotalFloorArea(const struct AreaTable& areas);
// Lane hlast (docs/406 その 15 の 2, 例題H の 3 回目の比べ 見12): the same, by the project's choice of how the figures are cut
// (doc::DrawingChoices::areaRounding: 切り捨て, the default, or 四捨五入), for every paper that writes an area (計画概要・面積の
// 表・求積図・室の表・外壁の構成・小屋裏物置・壁量の表の注・工程の字). The value in m² as written, and the rule's words.
double permitAreaValue(const Document& document, double mm2);
std::string permitArea(const Document& document, double mm2, bool unit = true);
double permitTotalFloorArea(const Document& document, const struct AreaTable& areas);
// Lane codereview3: whether that total is the building's: a storey is there, and every storey's legal floor area is known. (A
// storey with a wall reshaped by hand was left out, and the rest written as the whole.) A basement is in the total (令2条1項4号:
// 各階の床面積の合計); it leaves only the 容積率's own area, by AreaTable::ratioParts.
bool legalFloorKnown(const struct AreaTable& areas);
// Lane codereview3: the heights and storeys confirmed for the application (form_building_height / _eaves / _above) that are not the
// model's now (more than 10 mm, or another number), said line by line; empty when none differs.
std::string confirmedBuildingDiffers(const Document& document);
std::string permitAreaRule(const Document& document);
// Lane sheets3 (製図レビュー3 N-3): the 建蔽率・容積率 as every paper writes them (表紙・計画概要・面積の表・地区計画の照合),
// one rule: the two areas as written (permitAreaValue) divided, in percent to two decimals rounded up (小数第3位を切り上げ:
// the written ratio is never under the real one, so a ≦ the limit holds for the real figure too). The 計画概要 divided the
// unrounded areas and printed them rounded (43.60 %), the 面積の表 divided the written ones and cut them (43.59 %).
double permitRatioPercent(const Document& document, double areaMm2, double siteMm2);
std::string permitRatioText(double percent);  // 「43.60 %」
// Lane formcheck1 (docs/lanes/formcheck1.md): the other buildings standing on the site as the person gave them
// (form_building_other, _area, _floor): the 建蔽率・容積率 are of all of them together (法第52条第1項・第53条第1項). `known` false:
// there are some and their areas are not given (no ratio can be written). `count` -1: not given.
struct OtherSiteBuildings {
  int count = -1;
  bool known = true;
  double buildingMm2 = 0.0, floorMm2 = 0.0;
};
OtherSiteBuildings otherSiteBuildings(const Document& document);
// The road 第三面 6 欄 asks for (様式の注意 4⑤「2メートル以上接している道路のうち最も幅員の大きなもの」); nullptr without a road.
const SiteRoad* widestSiteRoad(const Document& document);
// Lane codereview3: the site's roads taken as its 前面道路, for that item and for 法第52条第2項 alike: those touching it by 2 m or more,
// or by a length not given; all of them when every one is known to touch less. 第52条第2項 says 「前面道路が二以上あるときは、その幅員
// の最大のもの」 and no length (e-Gov, 2026-12-24): `left` gets the ones left out, so that the other reading can be told.
std::vector<const SiteRoad*> frontRoads(const Document& document, std::vector<const SiteRoad*>* left = nullptr);
// Lane persona5 (区切りの点検 C-4): the 容積率の算定の延べ面積 as the papers write it (m²): the 延べ面積 as written (the storeys'
// sum, permitTotalFloorArea) when nothing is left out of it, else that area as written. Every 容積率 divides this (in mm², through
// permitRatioPercent): 74.78 % had been the unrounded total (122.144 m²) cut once, not the 122.13 m² on the paper (74.77 %).
double permitRatioFloorArea(const Document& document, const struct AreaTable& areas);
// Lane hlast (例題H の 3 回目の比べ 見2): a stage row's words as the paper says them: the app's own names (Wall 8 → 壁 8),
// the input keys a person reads (lean_to_cm_m2 → 下屋の必要壁量), and with one frame its name before the storeys. permitChecks
// gives its rows so; the keys stay where the row names the AI's own way.
std::string readerWords(const Document& document, std::string text);
// Lane persona4 (ペルソナ再点検 U-05・N2-01): a text for the screen or the paper without the AI's own way of doing it: 「（AI では
// set_x）」 taken away whole; 「…で入れます。AI は set_x の y）」 to 「…で入れます）」; 「…。AI は set_x。次の文」 to 「…。次の文」.
// The AI reads the tools' own descriptions; the person, the menu's way written beside it.
std::string withoutToolHints(std::string text);  // 「小数第3位以下を切り捨て」 or 「小数第3位を四捨五入」
bool isGroundLevelName(const std::string& name);
bool levelIsStorey(const std::vector<FloorLevel>& levels, const FloorLevel& level);
// Lane lawaudit1: the building's storeys (階数, 令第2条第1項第八号), low to high, 地階 among them: the floor levels, one per storey
// (1FL and a frame's own 「木造架構 1 1FL」 are the same one, the lowest kept), without the roof's level (RFL) and a loft's floor
// (ロフトFL; atticFloorLevel). Empty when no level is named as a floor. Every article that asks 「階数」 counts these.
std::vector<FloorLevel> buildingStoreys(const Document& document);
// Lane codereview4: with the ground: a storey under it is one by 令1条2号's figures as the 面積の表 has them (the designer's word first).
bool levelIsBasement(const Document& document, const FloorLevel& level);
bool levelIsBasement(const FloorLevel& level);  // B1FL・地下1階, or said to be one (FloorLevel::basement)
// Lane lawsafe1: buildingStoreys without the 地階: what the wall calculation's floors are, from the lowest.
std::vector<FloorLevel> storeysAboveGround(const Document& document);

// Any of the tables as CSV, in the same form (docs/115: the finish schedule).
std::string tableCsv(const draw::Table& table);

}  // namespace sbr::doc
