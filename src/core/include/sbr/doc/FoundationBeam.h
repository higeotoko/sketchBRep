// Lane fbeam1 (docs/lanes/structurecalc.md): the 基礎梁 (the 立上り with what is under it) and the 底盤 of a timber house's foundation
// against the ground's push and the 耐力壁's feet: a reference value (参考値), never a pass.
//   基礎梁 長期    the 底盤's pressure goes to the 立上り around it by the 45-degree split (亀甲); between the posts on a beam:
//                 Q and the middle's M of a simple beam (上端主筋), the ends' M of a fixed one (下端主筋)
//   基礎梁 短期    the walls' feet push and pull it with N = y (Qa / L) H at their two ends (the upper storey's come down by the
//                 posts below); a simple beam between the crossing 基礎梁; put on the long-term forces, the push each way
//   断面          Ma = at ft j,  Qa = b j {α fs + 0.5 wft (pw − 0.002)},  j = 7/8 d,  α = 4 / (M/(Q d) + 1) in 1..2
//   人通口・玄関   the section left there against the forces at that place
//   底盤          per 区画 (a rectangle Lx x Ly), the moments of an elastic plate fixed where the 底盤 goes on and pinned at the
//                 outline, or by the table of coefficients the person puts in; 布基礎: its 底盤 as a cantilever
// The 接地圧, the walls' allowable shear and the materials are other lanes' answers (ground3, wallasd1, ground2:
// StructuralChain.cpp hands them over) or the person's with their source; what is not there is named and the
// check is 未評価. JSON is passed as text: this header is included where nlohmann is not.
#pragma once

#include <array>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"

namespace sbr::doc {
class Document;
class Modeler;

// ---- The allowable stresses (N/mm2) ----
struct RebarStress {
  std::string grade;                        // as 平12建告第2464号 第1 names it
  double f = 0;                             // 基準強度
  double longTension = 0, shortTension = 0; // 令第90条 表二, 引張り（せん断補強以外）
  double longShear = 0, shortShear = 0;     // the same, せん断補強
};
// Nothing for a grade that is not in the notice's table (SD295 is not: SD295A and SD295B are) or that is no bar of this shape.
std::optional<RebarStress> rebarStress(const std::string& grade, bool deformed, double diameterMm);
// 令第91条 (F / 30) and 平12建告第1450号 第2 (0.49 + F / 100 over 21); short: twice.
double concreteShearStress(double f, bool shortTerm);
// One bar's section (mm2): the 公称直径 of JIS G 3112 for a deformed bar, the diameter for a round one. Nothing for a name not in it.
std::optional<double> barAreaMm2(bool deformed, double name);

// ---- A section ----
struct TensionSide {  // the bars on one side and how far their middle is from that side's face
  double areaMm2 = 0, faceMm = 0;
};
// kN·m. With `young` (ヤング係数比 n) the compressed side is looked at too (fc: its allowable compression) and the smaller is taken.
double bendingCapacityKnm(double widthMm, double depthMm, const TensionSide& bars, double ftNmm2, std::optional<double> young = {}, double fcNmm2 = 0);
double shearSpanFactor(double mKnm, double qKn, double effectiveMm);  // α
// kN. pw: 0.002 under it, at most 0.006 long / 0.012 short.
double shearCapacityKn(double widthMm, double jMm, double alpha, double fs, double wft, double pw, bool shortTerm);

// ---- A beam ----
// One span under an upward load, q (kN/m) at the middle of equal steps: magnitudes.
struct SpanForces {
  double load = 0;                    // kN
  double start = 0, end = 0;          // the shear at its two ends
  std::vector<double> shear, moment;  // at the steps' ends (0..n): a simple beam's; the shear with its sign (+ at the start)
  double middle = 0;                  // the greatest of moment
  double fixedStart = 0, fixedEnd = 0;  // the ends' moments of a fixed beam
};
SpanForces spanForces(double lengthM, const std::vector<double>& qKnM);
struct FootLoad {
  double at = 0, kn = 0;  // m from the beam's start; up +
};
// A simple beam between the two crossing beams under the walls' feet: M + pulls the lower side.
struct FeetForces {
  double startReaction = 0, endReaction = 0;  // up +: what the crossing beams give
  double lengthM = 0;
  std::vector<FootLoad> loads;
  double shearAfter(double xM) const, momentAt(double xM) const;
};
FeetForces feetForces(double lengthM, std::vector<FootLoad> loads);

// ---- A plate ----
// The coefficients of σ Lx² (Lx the short side, along x) of a thin elastic plate evenly pushed; fixed: the edges x = 0, x = Lx,
// y = 0, y = Ly, the others pinned. The ends' moments are 0 on a pinned edge. Differences on two meshes, extrapolated.
struct PlateMoments {
  double xStart = 0, xEnd = 0, yStart = 0, yEnd = 0, xMiddle = 0, yMiddle = 0;
};
PlateMoments plateMoments(double lyOverLx, const std::array<bool, 4>& fixed, double poisson);

// ---- What other calculations hand over ----
struct FoundationBeamAnswers {
  std::map<std::string, double> regionKnM2;  // the 区画's name (foundation_pressure's regions[].name) -> σ (the 底盤's own weight not in it)
  std::string pressureFrom;
  // Lane structaudit2: the overturning's pressure at the worst corner (earthquake, wind; X, Y): without the 底盤's own weight, and how much
  // it is over the mean; empty: that chapter has not all four, and the short term here is 未評価.
  std::optional<double> shortNetKnM2, shortRiseKnM2;
  std::string shortFrom;
  std::map<std::string, std::pair<double, double>> wallKn;  // the wall calculation's id -> Qa for the push to + and to −
  std::string wallFrom;
  std::map<std::string, double> storeyRatio;  // "<floor id>/X": the storey's 検定比
  std::map<std::string, double> quakeRatio, windRatio;  // lane structaudit3: each load's own; the greater of the two quotients is taken
  std::string ratioFrom;
  std::string grade, gradeFrom;               // the 鉄筋's, picked by the person in 地盤・鉄筋・コンクリートの許容応力度
  std::optional<double> concreteF;            // F after the 特定行政庁's upper limit
  std::string concreteFrom;
  // Lane link1: the 鉛直構面's chapter stands before this one: a wall whose strength (an upper one: whose storeys' 検定比 too) neither it
  // nor the person gives leaves the short term 未評価 with the reason, instead of 倍率 × 1.96 in its place.
  bool linked = false;
  std::string wallWhy;
};
// From the chapters before this one (StructuralChain.cpp).
FoundationBeamAnswers foundationBeamAnswers(const Document& document);

// ---- The inputs (projectOutline "foundation_beams") ----
// Every group needs its "source"; what is in no law is asked here, never put in:
// {"steel": {grade}, "concrete": {fc_n_mm2}, "young": {n}, "short_shear": {ratio} (fs short / long, 1..2, instead of 2),
//  "short_pressure": {kn_m2} (the short term's at the worst end, without the 底盤's own weight; used only where the overturning's chapter has none),
//  "shear_factor": {value}, "unit_shear": {kn_m}, "inflection": {y},
//  "faces": {beam_top_mm, beam_bottom_mm, slab_top_mm, slab_bottom_mm} (the bars' middle from the face, instead of the かぶり's),
//  "pressure": {<区画's key> | "all": {kn_m2}}, "walls": {<wall id>: {plus_kn, minus_kn}}, "storey_ratio": {<floor id>: {X, Y}},
//  "beams": {<key>: {w_kn_m, wa_kn_m, wb_kn_m, width_mm, depth_mm, top: {bar, count}, bottom: {bar, count}, vertical: {bar, pitch, hook}}},
//  "slabs": {<区画's key>: {bar, pitch, layers}},
//  "openings": {<key>: {width_mm, depth_mm, top: {bar, count}, bottom: {bar, count}, top_face_mm, bottom_face_mm}},
//  "slab_table": {fixed4 | pin1 | pin2 | pin4: {x_end, x_mid, y_end, y_mid}} (M = σ Lx² / the number; 0: none)}.
// `change` is laid over `current`: a key named replaces what was there (in pressure, walls, storey_ratio, beams, slabs, openings: its own
// entry), null takes it away. Refused in words.
Result<std::string> foundationBeamText(const std::string& current, const std::string& change);
Status setFoundationBeams(Modeler& modeler, const std::string& change);  // one undo step
std::string foundationBeamInputs(const Document& document);

// {"status": within | over | not_evaluated | none, "materials", "regions": [{key, name, ...}], "beams": [{key, number, name, section, spans,
//  feet, forces, checks: [{id, name, value, limit, ratio, status, text}], openings, status, missing, lines}], "slabs", "footings", "walls",
//  "rows": [{part, item, value, basis, state}] (the same as a table), "missing", "notes", "inputs", "reading", "not_included", "notice"}.
// `inputs` instead of the document's (the screen, not saved yet); `answers` instead of foundationBeamAnswers().
std::string foundationBeamReport(const Document& document, const std::string* inputs = nullptr, const FoundationBeamAnswers* answers = nullptr);

}  // namespace sbr::doc
