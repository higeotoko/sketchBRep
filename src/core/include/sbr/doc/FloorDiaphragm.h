// Lane floor1 (docs/lanes/structurecalc.md): the 水平構面 (floors, roofs, 火打) of a timber house against the shear and the bending
// the earthquake and the wind put in them, and the pull in the joints of the 横架材 at their edges. A reference value
// (参考値: not a 構造計算書), never a pass.
//
// The plane over a storey (the floor above it and the roofs that bear at its top) is read as one beam held by the storey's
// wall lines, per direction:
//   - each wall line below holds with its share (P下), each wall line of the storey above presses with its share (P上);
//   - what is left, ΣP下 − ΣP上, is the plane's own load, spread over the bays (between neighbouring lines) by their floor
//     area (earthquake) or by the area the wind meets (wind);
//   - Q at both ends of each bay ≤ Qa = Σ(ΔQa × depth) at the bay's weakest place, a 吹抜け counting 0;
//   - M is Q added up along the plane; what is left at the far end (the torsion the shares hold) is taken away by a
//     triangle; T = |M| / depth in the edge's joints. The beam's end over a brace: T = Pa × Cμ.
// ΔQa = 存在床倍率 × 1.96 kN/m with the rows of 評価方法基準 (平成13年国土交通省告示第1347号) 第5の1の1-1(3)ホ③; a value of
// the person's own with its source instead. The wall lines' shares are another calculation's (rigidity, eccentricity):
// the person's input or a caller's map. What is not given is named and the check is 未評価; nothing is guessed.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"

namespace sbr::doc {
class Document;
class Modeler;

// ---- The beam alone (no model): for the check and for a hand calculation ----
struct DiaphragmLine {
  double atM = 0.0;                      // along the beam, m, ascending
  double lowerKn = 0.0, upperKn = 0.0;   // P下, P上
};
struct DiaphragmBay {
  double fromM = 0.0, toM = 0.0, loadKn = 0.0;
  double q0 = 0.0, q1 = 0.0;             // the shear at its two ends, kN
  double rawM0 = 0.0, rawM1 = 0.0;       // the moment before the torsion is taken away, kN·m
  double m0 = 0.0, m1 = 0.0;             // after
};
struct DiaphragmBeam {
  double loadKn = 0.0;                   // ΣP下 − ΣP上
  double torsionKnm = 0.0;               // the raw moment left at the far end
  std::vector<DiaphragmBay> bays;
  double momentAt(double atM) const;     // after the torsion is taken away; 0 outside
};
// `weights`: one per bay (area); all 0: by length.
DiaphragmBeam diaphragmBeam(const std::vector<DiaphragmLine>& lines, const std::vector<double>& weights);
// The 火打 row's 倍率: area per 火打 (m2) and the depth of the beams they hold (mm). 0: not counted.
double floorBraceMultiplier(double areaPerBraceM2, double beamDepthMm);

// ---- The rows of the notice ----
struct DiaphragmRow {
  std::string id;          // "f1" ..., "roof_ply", "roof_board"
  std::string group;       // floor | roof
  std::string item;        // the notice's row, 「(1)×(3)」
  std::string name;
  double multiplier = 0.0;       // 存在床倍率 (roof: 45° or less)
  double lowSlope = 0.0;         // roof: 30° or less
};
const std::vector<DiaphragmRow>& diaphragmRows();
struct DiaphragmJointRow {
  std::string id, name;
  double multiplier = 0.0;       // 存在接合部倍率
};
const std::vector<DiaphragmJointRow>& diaphragmJointRows();

// ---- The model ----
// What another calculation gives (the port for the wall lines' lane): a wall line's share of the storey shear. The
// person's own value for the same line wins.
struct DiaphragmLineForce {
  std::string storey;            // the storey's level name ("1FL"), or the wall calculation's storey id
  std::string direction;         // "X" | "Y": the force's
  double atMm = 0.0;             // the line's place: Y for X, X for Y (world)
  std::optional<double> kKn, wKn;
  std::string source;
};

// The setting (projectOutline "floor_diaphragm") with `change` put over it, checked:
// {"lines": [{storey, direction, at_mm | line (a grid name), k_kn?, w_kn?, source, remove?}] (an entry replaces the same
//   line's; null: all taken away),
//  "surfaces": {"floor:<level>" | "roof:<id>": {row} | {kn_m, source} | null},
//  "areas": [{storey, rect: [x0, y0, x1, y1], void: true | row | kn_m + source, name?}] (the whole list),
//  "braces": {"ok": true, source} (火打 of another kind than timber of 90 mm or more, said to be as strong),
//  "brace_regions": [{storey, rect}] (the whole list),
//  "joints": {"splice" | "end" | <joint key>: {ta_kn, source} | {row} ; with qa_kn, q_kn, n (1 | 2), source},
//  "joint_unit_kn": {value, source} (kN of 接合部倍率 1), "brace_plate": "both" | "post_only",
//  "friction": {value, source, reverse_shear: true}, "wall_pa": {<wall id>: {kn, source}}}.
Result<std::string> floorDiaphragmText(const std::string& current, const std::string& change);
Status setFloorDiaphragm(Modeler& modeler, const std::string& change);  // one undo step
std::string floorDiaphragmInputs(const Document& document);

// {"status": within | over | not_evaluated, "storeys": [{name, plane, surfaces, braces, directions: [{direction, status, lines,
// bays, load_kn, torsion_knm}]}], "joints", "brace_tops", "counts", "missing", "notes", "inputs", "rows", "joint_rows",
// "reading", "basis", "notice"}: see docs/lanes/structurecalc.md.
std::string floorDiaphragmReport(const Document& document, const std::vector<DiaphragmLineForce>& computed = {});

}  // namespace sbr::doc
