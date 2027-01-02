// Lane beam2 (docs/lanes/structurecalc.md): what lane member1's beam rows (MemberCheck.h) leave out, a reference check (参考値: not a
// 構造計算書, never a pass) of each 横架材, span by span:
// 1. 断面の欠き取り: the 断面係数 left at each place a beam butts in from the side or a post stands on top, and M / Ze there;
// 2. 梁に載る耐力壁: a bearing wall whose end post has no post under it bends the beam under it. Each wall is taken at its
//    短期許容せん断耐力 (the largest it can hand down): the bending and the shear it adds, and what it hands to the beam that
//    carries this one;
// 3. 継手・仕口のせん断: at each end of a span (and at a 継手 in it) the shear against what is left of the section there
//    (Ae = A0 x d'/d, 令第89条's allowable stress) or the metal's own capacity;
// 4. たわみ: with its own loads (the live load of 令第85条の表の（は） all the way down, not the stresses'), the 断面二次モーメント left,
//    the 変形増大係数 and the limit: 平成12年建設省告示第1459号's 1/250 for 床面に用いるはり, and the person's own for the rest.
// The loads, spans and timber are BeamCheck.h beamSpanForces'; the snow and the 常時湿潤 are MemberCheck.h's. What no law's text
// has (how much a 仕口 takes away, a metal's capacity, the other limits) is the person's with its source, or a shape measured on the
// drawing, whose section is then worked out as it is. What is missing is named: 未評価.
#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {
class Modeler;

// ---- the mechanics (no document)

// A part cut out of a width x depth section: across from the left side, down from the top, mm.
struct SectionCut {
  double left = 0, right = 0, top = 0, bottom = 0;
};
struct NetSection {
  double area = 0;       // mm2
  double inertia = 0;    // mm4, about its own axis
  double modulus = 0;    // mm3, the lesser of the top's and the bottom's
};
NetSection netSection(double widthMm, double depthMm, const std::vector<SectionCut>& cuts);

// Bearing walls standing on a simply supported beam, pushed along it. Each puts a pair of forces (shear x height) at its two
// ends; a wall that goes past a support counts for the part on the span.
struct BeamPanel {
  double fromMm = 0, toMm = 0;  // from the span's start
  double shearKnM = 0;          // kN per m of wall
  double heightMm = 0;          // 横架材天端間
};
struct PanelEffect {
  double momentKnm = 0;               // the largest, either way
  double shearKn = 0;                 // the largest in the span
  double startKn = 0, endKn = 0;      // the shear at the two ends
  double onStartKn = 0, onEndKn = 0;  // what goes to the two supports, down + (a wall's end on a support: straight to it)
};
PanelEffect panelsOnBeam(double spanMm, const std::vector<BeamPanel>& panels);
// The same for any point loads (mm from the start, kN, down +): a load at a support goes to it, not through the beam.
PanelEffect pushOnBeam(double spanMm, std::vector<std::pair<double, double>> loads);

// Ae of a 継手・仕口 (a notched end): the area that takes the load x its height over the beam's.
double jointArea(double netAreaMm2, double jointDepthMm, double beamDepthMm);

// ---- the document

// A wall's 短期許容せん断耐力 per metre, pushed to + and to -, from another calculation (by the wall calculation's id).
struct BeamWallShear {
  double plusKnM = 0, minusKnM = 0;
};
struct BeamDetailSources {
  std::map<std::string, BeamWallShear> walls;
  std::string wallSource;
  bool linked = false;   // lane link1: every wall comes from there; one that is not in `walls` is 未評価, told with `wallWhy`
  std::string wallWhy;
};

// The inputs, kept in the project outline ("beam_detail"); a value from a paper or a maker with its "source":
// {"notches": {"beam_side" (a beam butting in from one side), "post_top" (a post's ほぞ): {"loss": 0..1 (the share of the 断面係数
//    taken away), "weak_loss"?, "area_loss"? (the same of the bending sideways and of the area), "least_depth_mm"?, "source"} |
//    {"across_mm", "down_mm", "source"?} (the cut's size, from the side / the top); lane windbeam1: "joist", "rafter", "crossing" (what lies
//    on the beam, 渡りあご): the same, across_mm not needed (the whole width), down_mm 0: it only rests there; "bolt": {"diameter_mm" (0: none),
//    "from_top_mm"? (through the width there; without: from top to bottom), "source"?}. A 根太・垂木・crossing beam whose body overlaps the
//    beam's in the model is read without an input},
//  "parallel": {"member:<key>": {"panel": bool, "source"}} (lane windbeam1: a person says these are 並列材: 告示第1452号ただし書),
//  "places": {"member:<key>": [{"at_mm" (the model's X or Y), "along_mm"?, "loss" + "source" | "cuts": [{"face": left | right | top |
//    bottom, "across_mm", "down_mm"}] | "weak_loss"?, "area_loss"?}]} (instead of what is read there; "loss": 0 none),
//  "sag_section": {"other": 0..1, "both_and_post": {"shallow", "deep", "depth_mm"}, "source"} (what is left of the 断面二次モーメント),
//  "joints": {"beam" | "through_column" | "splice" | "corner": {"sizes": [{"depth_mm"?, "width_mm"?, "b_mm", "d_mm", "a0_mm2"?} |
//    {"depth_mm"?, "width_mm"?, "ae_mm2"}], "round"?} | {"hardware_kn" (短期)}, each + "source"},
//  "ends": {"member:<key>/<span 1..>/start" | ".../end": as joints' | {"section": true} (the beam goes over it)},
//  "sag_limits": {"floor" | "roof": {"long" | "long_snow" | "short_snow": {"ratio" (1/ratio), "abs_mm"?, "creep" (snow only)}}, "source"},
//  "walls": {<wall id>: {"plus_kn_m", "minus_kn_m", "source"}}}.
// beamDetailText: `edit` over what is there: each key of notches, places, joints, ends and walls replaces that key's; null takes away.
Result<std::string> beamDetailText(const Document& document, const std::string& edit);
Status setBeamDetail(Modeler& modeler, const std::string& text);

// {"beams": [{id, ids, key, kind, name, storey, place, section, timber, status: within | over | not_evaluated, long_status,
//   short_status, worst: {label, what, ratio, span}, missing, warnings, reason, text, spans: [{index, from_mm, to_mm, span_mm, status,
//   missing, warnings, places: [{at_mm, from_mm, to_mm, left, right, post, factor, weak_factor, area_factor, z_mm3, text}], parallel,
//   level_time (lane windbeam1: the vertical bending and shear while the wind or the earthquake pushes, for WindBeamCheck.h), walls: {panels, carried, moment_knm, shear_kn, start_kn, end_kn,
//   text} | null, ends: {start, end: {joint, text}}, checks: [{what: bending | shear | deflection, case, label, formula,
//   term, where, value, allowable, unit, ratio, status, text}]}]}],
//  "counts", "wall_missing", "snow", "input", "published" (base505: set_beam_detail's input with the published span table's shares), "assumptions", "basis", "notice"}.
std::string beamDetailChecks(const Document& document, const BeamDetailSources& sources = {});

}  // namespace sbr::doc
