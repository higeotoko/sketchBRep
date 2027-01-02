// Lane windbeam1 (docs/lanes/structurecalc.md): what comes on top of the vertical bending, a reference check (参考値: not a 構造計算書, never a
// pass). Three things:
// - 耐風梁 (a beam on an outer wall beside a 吹抜け or a stair): the vertical load and the wind on the wall together, bent about both axes, between
//   the points that really hold it sideways (a beam across, a 通し柱, a floor; a 管柱 between them does not), with the axial force the
//   水平構面 puts in it, the shear of both, the sideways たわみ;
// - 外周の柱: the wind on the wall: the bending with the axial force is PostCheck.h's; here the shear and the たわみ. A 通し柱 beside a 吹抜け takes
//   half the sideways spans of the 耐風梁 it holds;
// - 横架材の軸力: |M|/h of the 水平構面 along its edge, and along a line of 耐力壁 what the floor hands to the walls; N/(A·ft) or N/(A·fk) with M/(Z·fb).
// Every force, size and strength comes from the model and the other chapters' answers. What the law's text does not have is said so; what
// is missing is named: 未評価.
#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"

namespace sbr::doc {
class Document;
class Modeler;

// ---- the arithmetic (no document)

// The bending at x of a simple beam from a to b (mm) under w (N/m), kN·m.
double evenLoadMomentKnm(double wNm, double a, double b, double x);
// 5 w l⁴ / (384 E I): w N/m, l mm, E N/mm², I mm⁴; mm.
double evenLoadSagMm(double wNm, double lengthMm, double youngs, double inertiaMm4);
// The axial force along a line of walls, kN, + where the floor's force has not yet gone into the walls. `span`: the line's ends, mm;
// `lower` and `upper`: the walls under and over it {from, to, kN}; what the two differ by comes evenly along the line. The push the other way
// turns the sign.
struct LineWall {
  double fromMm = 0, toMm = 0, kn = 0;
};
double lineAxialKn(std::pair<double, double> span, const std::vector<LineWall>& lower, const std::vector<LineWall>& upper, double x);

// ---- the document

// The sideways spans of the 耐風梁, from EaveCheck.h's answer (which beams, and the wind on them): {"spans": [{id, ids, key, kind, name, storey,
// along_x, line_mm, from_mm, to_mm, span_mm, load_n_m, load_text, load_missing, held: [{at_mm, kind: beam | through_column | floor | given | none, text}, ...two],
// splices: [mm], missing}], "columns": {"member:<key>@<storey>": {x_mm, y_mm}}, "untold": [...], "missing"}.
std::string windBeamSpans(const Document& document, const std::string& eaves);
std::map<std::string, std::pair<double, double>> windBeamColumnWidths(const std::string& spans);  // for PostSources::faceWidth

struct WindBeamSources {  // the other chapters' answers, and why one is not evaluated ("": it is)
  std::string spans, beamDetails, posts, diaphragm, wallLines;
  std::string diaphragmWhy, wallLinesWhy;
};

// The inputs, kept in the project outline ("wind_beam"), each value with its source. "held": {"member:<key>": [{"value" (the model's X or Y, mm),
// "source"}]} (a point that holds the beam sideways and that the model does not tell); the others {who: {"value", "source"}}: "splice" (the
// short-term sideways bending a 継手 carries, kN·m) and "end" (the short-term sideways force the end's 仕口 carries, kN; checked when given), who:
// all | member:<key>; "sag" (the limit of the sideways たわみ, the span over this), who: beam | column; "strength" (N/mm²), who: beam_ft |
// beam_fc | beam_e | column_fs | column_e (where the timber's row has none); "axial" (kN, instead of the worked one) and "buckling" (mm), who: member:<key>.
// windBeamText: `edit` over what is there; each who replaces that one's; null takes away.
Result<std::string> windBeamText(const Document& document, const std::string& edit);
Status setWindBeam(Modeler& modeler, const std::string& text);

// {"beams" | "columns" | "axial": [{id, ids, key, kind, name, storey, place, section, status: within | over | not_evaluated, worst, ratio, missing, notes,
//   text, checks: [{what: bending | shear | deflection | splice | end | axial, label, where, ratio, status, text, reference}]}], "counts", "missing",
//  "status", "report" (the 計算書's tables), "input", "assumptions", "basis", "notice"}.
std::string windBeamChecks(const Document& document, const WindBeamSources& sources);

}  // namespace sbr::doc
