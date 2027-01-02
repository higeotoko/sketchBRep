// Lane eave1 (docs/lanes/structurecalc.md): the wind that lifts a timber roof, for the 許容応力度計算. A reference (参考値): not a
// 構造計算書, never a pass. Four things, each with the numbers on the way:
// - members: the 垂木 at the 軒先 and between its supports, and the 軒桁・母屋・棟木 with their ends out at the けらば, bent by the
//   net uplift w = q (−Cpe [+ 0.8 kz under an overhang]) − WR cosθ (令第87条, 告示第1454号), against 2F/3 (令第89条, 告示第1452号);
// - joints: the pull at 垂木–軒桁・母屋・棟木 against the fastening's short-term strength (the person's, with its source);
// - wind_beams: the 耐風梁 (a beam on an outer wall beside a 吹抜け), bent sideways by the wind and down by G + P together;
// - roofing: 令第82条の4 / 告示第1458号: q̄ × the peak coefficient of each part of the roof against the roofing's strength.
// The wind's inputs are lane wind1's own (projectOutline "wind_load": one value for both). What is missing is named, never 0.
#pragma once

#include <string>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {

class Modeler;

// 告示第1454号's Er, Gf, kz, q and the windward roof's negative Cpe are lane wind1's (WindLoad.h).
// 告示第1458号 第2項 表三: part general | edge | corner | ridge_end, straight between 10, 20 and 30 degrees.
double roofingPeakCpe(const std::string& part, double thetaDeg);

// One rafter-like member: out past its last support by `out`, `in` to the next one (both along the slope, m), `load` N/m
// outside and inside.
struct EaveForces {
  double outMoment = 0, inMoment = 0;  // N·m: wo a²/2, wi l²/8
  double pull = 0;                     // N at the last support: wo a (a + 2l) / (2l) + wi l / 2 (the lever's statics)
};
EaveForces eaveForces(double outLoad, double inLoad, double out, double in);

// The inputs, put over what is there (a part replaces that part, null takes it away), checked. {"wind": {roughness, source,
// height_m, eave_height_m}, "increase": {value, source}, "rafter_timber": {row | fb + source, parallel: other | panel | no},
// "roof_dead": {n_m2, source}, "sections": {rafter | purlin | ridge | eave_beam | wind_beam: {factor, source}}, "joints": {all |
// eave | purlin | ridge | wall: {n, name, source}}, "roofing": {all | <roof id>: {n_m2, source, parts: {general, edge, corner,
// ridge_end}}}, "wind_beams": {<beam id or frame_key>: true | false}}.
Result<std::string> eaveCheckText(const Document& document, const std::string& edit);
Status setEaveCheck(Modeler& modeler, const std::string& text);  // eaveCheckText's; one undo step

// {"notice", "wind": {q_n_m2, er, gf, qp_n_m2, kz, h_m, v0 ..., missing, text}, "members": [row], "joints": [row], "wind_beams":
// [row], "roofing": [row], "counts": {group: {within, over, not_evaluated}}, "notes", "assumptions", "basis", "input"}. A row: {id,
// name, place, status, ratio, worst, cases: [{case, label, ..., ratio, text}], missing, text}.
std::string eaveChecks(const Document& document);

}  // namespace sbr::doc
