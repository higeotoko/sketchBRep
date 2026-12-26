// Lane wind1 (docs/lanes/wind1.md): the wind pressure of 建築基準法施行令 第87条 and 平成12年建設省告示第1454号 on the
// model, per direction and per storey, for the 許容応力度計算 (参考値, never a pass):
//   q = 0.6 E V0^2, E = Er^2 Gf (第一), V0 (第二: the site's value, siteWind), W = q Cf, Cf = Cpe - Cpi (第三).
// - H is the mean of the building's height and its eave height above the ground (the model's, shadowMeasure, or the person's).
// - 地表面粗度区分 is the person's word (Ⅰ・Ⅱ・Ⅳ are zones of the 特定行政庁's rules): not given, no pressure is worked out.
// - What the wind meets is what the wall quantity's 見付面積 is made of (construction::windBodies, the same cells): each
//   cell of the outline is read from the windward and from the leeward side as a wall or as a roof at its slope, and
//   takes the 告示's Cpe of that face. Cpi acts alike on both faces and leaves the sum.
// - Only the heights the outline is cut at differ from the 見付面積's FL+1.35 m: half way up each storey (neither the 令
//   nor the 告示 says how: a reading, told in the result), or FL+1.35 m when chosen.
// - The roof's uplift: the coefficients and W per m2 of every roof plane; no roof member or fastening is checked.
#pragma once

#include <optional>
#include <string>

#include "sbr/Types.h"

namespace sbr::doc {

class Document;
class Modeler;

// The numbers of the 告示 as functions (lengths in m, angles in degrees).
struct WindRoughness {
  const char* id;     // "I" | "II" | "III" | "IV"
  const char* label;  // Ⅰ …
  double zb, zg, alpha;
  double gfLow, gfHigh;  // Gf at H <= 10 and H >= 40
  const char* text;      // the 告示's words (令和2年国交告第1437号, in force from 2022-01-01)
};
const WindRoughness* windRoughness(const std::string& id);  // none: not one of the four
double windEr(const WindRoughness& r, double h);
double windGf(const WindRoughness& r, double h);
double windKz(const WindRoughness& r, double h, double z);
double windPressure(double e, double v0);  // q, N/m2
// 表三, the windward face of a 切妻・片流れ roof at `theta` from the horizontal: none where the table has no coefficient.
std::optional<double> windRoofCpePositive(double theta);
std::optional<double> windRoofCpeNegative(double theta);

struct WindLoadInputs {
  std::string roughness;        // "" not given
  std::string source;           // what the 区分 was read from
  std::string split = "half";   // half: half way up each storey | fl1350: FL + 1.35 m
  double heightM = 0.0;         // 建築物の高さ above the ground; 0: the model's
  double eaveM = 0.0;           // 軒の高さ; 0: the model's
};
WindLoadInputs windLoadInputsOf(const Document& document);
// Kept in the project outline ("wind_load"); one undo step. Refused with the reason when a value does not fit.
Status setWindLoadInputs(Modeler& modeler, const WindLoadInputs& inputs);

// {"status": "ok" | "not_evaluated", "notice", "inputs", "missing": [text], "height": {h_m, height_m, eave_m, ground,
//  from…}, "v0", "v0_basis", "er", "gf", "e", "q_n_m2", "text",
//  "storeys": [{floor, name, fl, cut_m}],
//  "rows": [{direction "X"|"Y", wind "+X"…, floor, name, area_m2, q_n_m2, cf, force_kn, shear_kn}]  top storey first, the
//          larger of the two ways the wind blows along the direction (by the lowest storey's shear),
//  "sides": [{wind, width_m, storeys: [{…as a row…, parts: [{part, theta, area_m2, cf, force_kn, basis}]}],
//             to_foundation: {area_m2, force_kn}}],
//  "roof": [{roof, name, theta, faces, area_m2, cases: [{wind, position, coefficients: [{zone, cpe, cf: [,], w_n_m2: [,]}]}],
//            uplift_cf, uplift_n_m2}], "roof_unread": [name], "notes", "reading", "sources"}.
// `inputs`: these instead of the document's (the dialog's, not saved yet). Areas are given even when q is not.
std::string windLoadReport(const Document& document, const std::optional<WindLoadInputs>& inputs = std::nullopt);

}  // namespace sbr::doc
