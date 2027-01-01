#pragma once

// docs/lanes/energy1.md (A3-2 段1, docs/research/energy_performance_route.md §4): the envelope's input table for the
// national web programs (住宅・住戸の外皮性能の計算プログラム / エネルギー消費性能計算プログラム). Nothing is worked out
// (no UA, no ηAC: 段2 is another lane) and nothing is sent anywhere: the table lists, per part of the envelope, what the
// programs ask for, taken from the model where the shape gives it and from the person's inputs where it does not.
//
// Sources (read by the research lane on 2026-12-02, docs/research/energy_performance_route.md §1-3):
// - 建築研究所「建築物のエネルギー消費性能に関する技術情報（住宅）」第三章第二節 外皮性能 Ver.13 (2026.04):
//   付録A (areas: 壁心 in plan, the 見付け area, m² rounded to 1/100), 付録B 表1 (the adjacent spaces of 温度差係数),
//   付録C (方位: the outward normal's plan direction against 真北 in 8 directions of ±22.5°, 上面・下面; a roof is 上面).
// - 同 第三節 Ver.28 (2026.11) §5.1.1 (面積比率法: the 工法 and where the insulation is), §6.2 (土間床等の外周部: its
//   length along the foundation's centre and the height of the 土間床上端 over the 地盤面).
// - 同 第四節 Ver.21 (2026.10) 付録B.4 (the overhang's y1, y2, z).
// - 同 第二章第一節 Ver.13 (2024.12) 付録A (主たる居室・その他の居室・非居室) and 付録C (仮想居住人数).
// - The adjacent spaces' codes follow 外皮の XML 仕様書 Ver.3.11.0 (Wall の Adjacent: Outside / Open / Close / Separator /
//   SeparatorZero).
//
// Inputs are kept on the parts as attribute "envelope" (JSON): {"adjacent", "method"} on walls, slabs, roofs and
// ceilings, {"frames": {opening id: frame}} on a wall for its openings, {"earth_floor": "yes" | "no"} on a room marker.
// Nothing given: guessed from the model and shown as a guess.

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Modeler;

struct EnvelopeChoice {
  const char* code;
  const char* label;  // Japanese
  const char* xml;    // the XML's word, when there is one
};
// 隣接空間 (付録B 表1, XML Adjacent), and "none": not part of the envelope (left out of the table).
const std::vector<EnvelopeChoice>& envelopeAdjacentChoices();
// 工法・断熱の位置 for a part kind (wall / floor / ceiling / roof): the 面積比率法's rows (第三節 表3-1・4・5・6), 外張断熱,
// その他.
std::vector<EnvelopeChoice> envelopeMethodChoices(const std::string& part);
// 枠の種類 of a window (第三節 付録B 表1・2; 第四節 付録C: ηd from ηg).
const std::vector<EnvelopeChoice>& envelopeFrameChoices();
std::string envelopeChoiceLabel(const std::vector<EnvelopeChoice>& choices, const std::string& code);

struct EnvelopeMissing {
  ObjectId id;  // the part (an opening: its wall)
  std::string name, what;
};

// One part of the envelope.
struct EnvelopePart {
  std::string part;  // roof / ceiling / wall / floor / door / window / earth_floor
  ObjectId id;       // the object (an opening: its wall; an earth floor: the room)
  std::string openingId;
  std::size_t index = 0;  // an opening's number in its wall (1-based)
  std::string name, level;
  std::string direction;  // N NE E SE S SW W NW / top / bottom; "" not known
  std::string adjacent;   // a code of envelopeAdjacentChoices()
  bool adjacentGiven = false;
  double areaM2 = 0.0;    // rounded to 1/100
  std::string areaBasis;  // how it was taken
  // insulation as given (set_insulation)
  std::string material, placement, position;
  double thickness = 0.0, conductivity = 0.0, resistance = 0.0;  // 0: not given
  std::string method;  // 工法・断熱の位置 (a code of envelopeMethodChoices(part))
  bool methodGiven = false;
  // openings (set_opening_performance; below 0: not given)
  double uValue = -1.0, solarGain = -1.0, glassSolarGain = -1.0;
  bool performanceStale = false;  // lane lawsafe1 E8: the fitting or the product changed after they were given
  std::string glass, shading, frame;
  // the overhang over a window (overhangChecks): y1, y2, z (mm); shade: meets / partial / short / none / unknown
  std::string shade;
  double y1 = -1.0, y2 = -1.0, z = -1.0;
  // an earth floor: its outer perimeter (m, along the envelope walls' centre) and the height of its top over the
  // ground level (mm; nothing when either is not known)
  double perimeterM = 0.0;
  std::optional<double> heightOverGround;
  bool earthGiven = false;
  // docs/lanes/energy2b.md (段2): the earth floor's top given (the room's 床の高さ), the floor row made from a room (no
  // floor tool floor; lane lawsafe1: a ceiling row, no ceiling made), and a ventilated layer (通気層) in a wall's or roof's build-up (表面熱伝達抵抗 表3.1).
  bool earthTopGiven = false, fromRoom = false, ventilated = false;
  // docs/lanes/energy3.md (段2 の続き): how the earth floor's top was found (the room's 床の高さ, or the mat
  // foundation's slab top under it); a 基礎壁 (part "foundation_wall", 第三節 §6.2: the foundation's stem above the earth
  // floor's top or the ground, whichever is higher) with its concrete (the stem's width, mm), its length (m) and height
  // (mm); how a wall's height was taken (付録A 表1's levels).
  std::string earthTopBasis;
  double concreteMm = 0.0, lengthM = 0.0, heightMm = 0.0;
  std::string heightBasis;
  std::vector<std::string> missing;
  bool overLeanTo = false;  // lanes handcheck2, codereview20: a wall over a lower insulated ceiling beside it (a 下屋's, a step; `id`: the wall its insulation is of)
};

// docs/lanes/energy3.md: the foundation as the envelope sees it. 基礎断熱 (scope "whole": the space under the floor is
// inside, every room of the lowest floor is an earth floor, the lowest floor is not part of the envelope) or 床断熱 with
// earth floors where they are (scope "earth": 玄関・浴室). Guessed "whole" when the stems carry insulation and no lowest
// floor does; given on a stem with set_envelope_inputs' 'foundation'.
struct EnvelopeFoundation {
  bool any = false;          // a foundation's stems were found
  ObjectId stem;             // the first stem object (the inputs and the insulation go on it)
  double stemTop = 0.0;      // the stems' top (mm, world)
  double stemWidth = 0.0;    // mm (the foundation's inputs), 0 not known
  bool insulated = false;    // a stem has insulation
  std::string scope;         // whole / earth
  bool scopeGiven = false;
};

struct FloorAreaRoom {
  ObjectId id;
  std::string name, level, kind, kindLabel;
  std::string group;  // main / other / non / "" (no kind)
  double areaM2 = 0.0;
};
struct FloorAreaClasses {
  std::vector<FloorAreaRoom> rooms;
  double mainM2 = 0.0, otherM2 = 0.0, nonM2 = 0.0, unclassifiedM2 = 0.0, totalM2 = 0.0;
  double occupants = 0.0;  // 仮想居住人数 (付録C) from totalM2
};

struct EnvelopeInputs {
  std::vector<EnvelopePart> parts;
  FloorAreaClasses floors;
  std::string region;     // energy_region as given ("" none)
  bool northGiven = false;
  double northAngle = 0.0;
  std::string northSource;
  EnvelopeFoundation foundation;  // docs/lanes/energy3.md
  std::vector<EnvelopeMissing> missing;  // every part's, then the project's
  std::vector<std::string> leftOut;  // lane lawsafe1 E3: known not to be among the parts: UA / ηAC are not worked out
  std::vector<std::string> notes;
};
EnvelopeInputs envelopeInputs(const Document& document);
// 付録C: n = 1 (A < 30 m²), A / 30 (30 ≤ A < 120), 4 (A ≥ 120).
double virtualOccupants(double totalM2);
std::string envelopePartLabel(const std::string& part);  // 屋根 / 天井 / 外壁 / 床 / ドア / 窓 / 土間床等
std::string envelopeDirectionLabel(const std::string& direction);  // 北 ... / 上面 / 下面 / 未入力

// scheduleTable 17: 外皮の入力表; 18: 床面積の区分.
draw::Table envelopeInputTable(const Document& document);
draw::Table floorAreaClassTable(const Document& document);
// The object each row of table 17 / 18 is about (an opening: its wall; empty for the totals), to select it.
std::vector<ObjectId> envelopeTableTargets(const Document& document, int which);
// The energy route given (energy_route on the site outline: spec / performance / other; "" none).
std::string envelopeRoute(const Document& document);
// Stage 9: the rows 外皮の入力表 and 床面積の区分（一次エネ）; none when the route is 仕様基準 (spec).
std::vector<PermitCheck> envelopeInputChecks(const Document& document);
// The same as JSON for the AI (envelope_inputs).
std::string envelopeInputsJson(const Document& document);

// An edit: `index` (1-based) for an opening of wall `id` (frame only). Each field: absent keeps, "" goes back to the guess.
struct EnvelopeEdit {
  ObjectId id;
  std::size_t index = 0;
  std::optional<std::string> adjacent, method, frame, earthFloor;
  std::optional<std::string> foundation;  // docs/lanes/energy3.md: on a foundation's stem, whole / earth ("" the guess)
};
Result<std::vector<EnvelopeEdit>> envelopeEditsFromJson(const std::string& itemsJson);
// All edits in one undo step; refused as a whole (nothing changes) when one does not fit.
Status setEnvelopeInputs(Modeler& modeler, const std::vector<EnvelopeEdit>& edits);

// For the properties panel: the part kind an object is for these inputs (wall / floor / ceiling / roof; "" none), the
// input as given and the guess.
std::string envelopePartKindOf(const Object& object);
struct EnvelopeObjectInput {
  std::string adjacent, method, earthFloor;  // as given ("" none)
  std::string adjacentGuess, methodGuess;    // what the table uses when none is given
  bool earthGuess = false;
  std::string foundation, foundationGuess;   // docs/lanes/energy3.md: a stem's whole / earth
};
EnvelopeObjectInput envelopeObjectInput(const Document& document, const ObjectId& id);
std::string envelopeFrameOf(const Document& document, const ObjectId& wall, const std::string& openingId);

}  // namespace sbr::doc
