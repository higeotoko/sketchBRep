// Lane ground3 (docs/lanes/structurecalc.md): the べた基礎 of a timber house against the ground, on from lane ground2 (the allowable
// stresses, the mean pressure): a reference value (参考値), never a pass.
//   形式と仕様   the rows of foundationGroundStudy (平12建告第1347号 第1), as they are
//   長期        per 区画 (the part of the slab the 立上り enclose, on their centre lines): the building's weight straight above it
//               (G + P, P of 令第85条 表(ろ) for a 基礎) and the 立上り's, over its area, against what the ground has left for them:
//               σ = (Wb + Wu) / A  ≦  f' = qa − γ d − Wg / A   (d: the slab, Wg: the concrete under it)
//   短期・転倒   the whole slab as one body, X and Y, earthquake and wind: ΣM = Σ Qi Hi (the 1st storey's from the foundation's
//               bottom), e = ΣM / ΣW + L0, α = 1 + 6e/L (e ≦ L/6) or 2 / (3 (1/2 − e/L)), σ = α ΣW / A ≦ the short-term qa, e < L/2
// The storeys' Q, the ground's short-term value and the concrete's unit weight are other lanes' answers (seismic1, wind1, ground2:
// FoundationPressureLanes.cpp reads them where they are built in) or the person's with their source; what is not there is named and the
// check is 未評価. JSON is passed as text: this header is included where nlohmann is not.
#pragma once

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"
#include "sbr/geom/RoomRegions.h"

namespace sbr::doc {
class Document;
class Modeler;

// ---- The statics alone (no model) ----
struct Overturning {
  double eM = 0, coreM = 0;      // the resultant's distance from the middle; the core's half width L/6
  double alpha = 0;              // the greatest pressure over the mean (0: it turns over)
  double meanKnM2 = 0, maxKnM2 = 0;
  double contactM = 0;           // the width still pressing on the ground (L while e <= L/6)
  bool turns = false;            // e >= L/2
};
// A rectangle `widthM` wide along the force, of `areaM2`, under `weightKn` standing `offsetM` off its middle.
Overturning overturning(double momentKnm, double weightKn, double offsetM, double widthM, double areaM2);
// The same on the base as it is (an L, a U; docs/lanes/structurecalc.md): `strips` (middle from the base's middle in m, m2) across the
// force, from `lowM` to `highM`; the ground pushes only. The worse of the two senses of the force; offsetM keeps its sign.
Overturning overturningOnShape(double momentKnm, double weightKn, double offsetM, const std::vector<std::pair<double, double>>& strips, double lowM, double highM);
// The area (mm2) of `shape` (its loops: the largest the outline, the others holes) inside `region` (likewise).
using PlanLoops = std::vector<std::vector<geom::PlanPoint>>;
double planAreaInside(const PlanLoops& shape, const PlanLoops& region);

// ---- What other calculations hand over ----
struct PressureStorey {
  std::string name;                                   // the storey's level name ("1FL")
  std::optional<double> earthquakeKn, windXKn, windYKn;  // 層せん断力 Q; wind: the force along X / Y
  std::string earthquakeFrom, windFrom;
  std::optional<double> elevation;                    // its floor level (mm): the same storey under another name ("1階")
};
inline constexpr double kFoundationLiveNm2 = 1300;  // 令第85条第1項の表（一）住宅の居室（ろ）大ばり、柱又は基礎の構造計算をする場合
struct PressureOther {
  std::string name;
  double seismicKn = 0, longKn = 0;
};
struct PressureAnswers {
  std::vector<PressureStorey> storeys;
  std::vector<PressureOther> others;   // weights no row of 令第84条 covers, spread over the slab
  std::vector<std::string> othersMissing;
  std::optional<double> wallInsulationNm2;  // N/m2 of the walls' 断熱材, where it is given
  std::vector<std::string> roofGiven;  // lane structmerge1: storeys whose その他の荷重 is the weight of a roof not in the model (its source says so)
  bool groundKnown = false;                            // the ground's values below stand instead of the model's own reading
  std::optional<double> qaLong, qaShort;
  std::string groundText;
  std::optional<double> concreteUnit;
  std::string concreteFrom;
  std::optional<bool> heavySnow;                       // a 多雪区域 (令第86条第2項ただし書)
  std::vector<std::string> notes;
  // Lane structaudit3: the wind's lift on the whole roof (kN up) and where it pulls (mm), for the wind toward +X, −X, +Y, −Y.
  struct Lift {
    double kn = 0, xMm = 0, yMm = 0;
  };
  std::optional<std::array<Lift, 4>> lift;
  std::string liftWhy;
  // Lane structfig1 (docs/406 その 41): the wind on the 1st storey's lower half, which goes straight to the foundation and is in no storey's Q:
  // along X and Y the way that turns it more, its force and how high over the ground it works.
  struct Low {
    double kn = 0, zM = 0;
  };
  std::optional<std::array<Low, 2>> low;
};
// From the lanes built in (FoundationPressureLanes.cpp); empty without them.
PressureAnswers pressureAnswers(const Document& document);

// ---- The inputs (projectOutline "foundation_pressure") ----
// {"concrete_unit": {kn_m3, source}, "qa_short": {kn_m2, source}, "live": {n_m2, source} (instead of 令第85条 (ろ)),
//  "storeys": {<level name>: {q_earthquake_kn?, q_wind_x_kn?, q_wind_y_kn?, height_m?, source}},
//  "extras": [{name, kn, at?: [x, y] (mm; none: spread over the slab), source}],
//  "wind_lift": {kn (the wind's lift on all the roofs, 0: none), source}, "wind_low_x" | "wind_low_y": {kn (the wind on the 1st storey's lower half), source}
//  (each instead of the 風圧力's own),
//  "snow": {kn (S on all the roofs), source} (a 多雪区域: 0.7S long, 0.35S with the earthquake or the wind; anywhere: S in the snow's short term: 令第82条の表)}.
// `change` is laid over `current`: a key named replaces what was there (a storey: its own entry), null takes it away. A value without its
// source is refused in words.
Result<std::string> foundationPressureText(const std::string& current, const std::string& change);
Status setFoundationPressure(Modeler& modeler, const std::string& change);  // one undo step
std::string foundationPressureInputs(const Document& document);

// {"status": within | over | not_evaluated | none, "spec": [{part, item, value, rule, result}], "ground", "regions": [{number, name, area_m2,
//  lx_m, ly_m, slab_mm, building_kn, stem_kn, slab_kn, below_kn, pressure_kn_m2, effective_kn_m2, ratio, status, parts, lines}],
//  "weights", "storeys", "whole", "overturning": [{direction, cause, status, ...}], "rows": [{part, item, value, basis, state}] (the same as a
//  table), "missing", "notes", "inputs", "reading", "not_included", "basis", "notice"}: see docs/lanes/structurecalc.md.
// `inputs` instead of the document's (the screen, not saved yet); `answers` instead of pressureAnswers().
std::string foundationPressureReport(const Document& document, const std::string* inputs = nullptr, const PressureAnswers* answers = nullptr);

}  // namespace sbr::doc
