// Lane post2 (docs/lanes/structurecalc.md): the columns of a timber house for the 許容応力度計算. A reference (参考値): not a 構造計算書,
// never a pass. Three things:
// 1. the axial force of every column from the model: the roof, the ceilings, the walls, the upper floors and the live load
//    go to the 横架材 that carry them, each beam hands its load to its supports by the lever (a simply supported beam), a
//    post hands what it gets to what is under its foot, down to the 土台. Every load is counted once and the sum is told;
// 2. 圧縮 with buckling (N/A ≤ fk) for 令第82条第二号's combinations, and for a column on an outer wall the wind on its face
//    together with G+P: N/(A·fk) + M/(Z·fb) ≤ 1 (M = q·Cf·B·l²/8). That sum is in no law's text: told so;
// 3. めりこみ of the 土台 or the beam under a column's foot: N/Ae ≤ factor·Fcv/3 (告示第1024号 第一).
// The horizontal force's compression (地震時・暴風時) is another lane's (joint1: the walls' shear) or the person's; the 速度圧
// is wind1's or the person's. What is not given is named and the case is 未評価; nothing is taken as 0 in silence.
#pragma once

#include <array>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"

namespace sbr::doc {
class Document;
class Modeler;

// ---- the arithmetic
// 令第89条's factor of the 基準強度 and the buckling's reduction by λ are lane member1's allowableFactor and bucklingFactor
// (MemberCheck.h).
// 告示第1024号 第一 第一号イ(3): the factor of Fcv, already over 3 (土台など / the other parts).
double bearingFactor(bool sill, bool shortTerm, bool snow, bool wet = false);
// The bending of a column by the wind on its face, kN·m: q (N/m2) · cf · width · length² / 8 (mm).
double faceWindMomentKnm(double qNm2, double cf, double widthMm, double lengthMm);

// ---- the axial force
struct AxialLoad {
  double g = 0, p = 0;   // N: 固定荷重, 積載荷重
  double snowM2 = 0;     // m2 of roof (horizontal projection) whose snow comes here
  double floorM2 = 0;    // lane structload3: m2 of upper floor whose load comes here (in g and p already): the floors are followed to the ground by it
  // Lane structaudit3: the wind's lift on the roof that comes here, as Cf·m2 (× q: N up), for the wind toward +X, −X, +Y, −Y.
  std::array<double, 4> liftM2{};
  // Lane structfig1 (docs/406 その 41): of g, N of the walls' weight counted over their windows and doors: not there where g holds something down;
  // and the wind's press on the roof, as liftM2 (N down).
  double gapG = 0;
  std::array<double, 4> pressM2{};
  double roofG = 0;  // of g, N of the roofs, and of the ceiling and its 断熱材 under them (check_upper_column_beams takes it)
  double held() const { return g - (gapG > 0 ? gapG : 0); }
  AxialLoad& operator+=(const AxialLoad& o) {
    for (std::size_t w = 0; w < liftM2.size(); ++w) liftM2[w] += o.liftM2[w], pressM2[w] += o.pressM2[w];
    return g += o.g, p += o.p, snowM2 += o.snowM2, floorM2 += o.floorM2, gapG += o.gapG, roofG += o.roofG, *this;
  }
  AxialLoad operator*(double k) const {
    AxialLoad to{g * k, p * k, snowM2 * k, floorM2 * k, liftM2, gapG * k, pressM2, roofG * k};
    for (double& m2 : to.liftM2) m2 *= k;
    for (double& m2 : to.pressM2) m2 *= k;
    return to;
  }
};
struct AxialPart {
  std::string from, id;  // what hands it over (「胴差 120×240 X 0〜3,640」) and its first piece
  double zMm = 0;        // the height it comes in at
  AxialLoad load;
};
// One column between two storeys' 横架材 (a through column: one of these per storey).
struct ColumnAxial {
  std::string id, key, kind;  // the member, its frame_key, column | through_column
  int storey = 1;
  double x = 0, y = 0, z0 = 0, z1 = 0;
  double widthX = 0, widthY = 0;    // its section, along X and along Y
  double lengthMm = 0;              // 横架材の相互間 (ColumnCheck.h columnRows)
  double freeX = 0, freeY = 0;      // the length free to move along X / Y (a through column with nothing holding it at a floor: longer)
  std::vector<AxialPart> parts;     // everything over this storey's middle
  AxialLoad sum;
  std::vector<std::string> missing; // the loads without a value on the way
  // under its foot: sill | beam | column (a through column goes on) | foundation
  std::string foot;
  std::string footId;
  double footWidthMm = 0;
  bool footAlongX = true;
  // the outer wall's face it stands on: the width whose wind it takes, for the wind along X / Y (0: not on such a face)
  double faceX = 0, faceY = 0;
  std::vector<std::string> faceNotes;
};
// Lane structverify3: where a force at the foot of an upper column goes, by the beams under it and their levers: the first columns below (a 小屋束 is
// passed through). The shares add up to 1; past an end support one is over 1 and the next under 0.
struct ColumnStand {
  std::string id;
  int storey = 2;
  double x = 0, y = 0;
  struct Share {
    std::string id;
    double x = 0, y = 0, share = 0;
  };
  std::vector<Share> on;
  bool guessed = false;  // somewhere on the way a support could not be read
};
struct ColumnAxials {
  std::vector<ColumnAxial> columns;
  std::vector<ColumnStand> stands;  // the columns that stand on a beam or a column
  AxialLoad applied;       // everything put on the beams
  AxialLoad arrived;       // what the posts hand to the ground: the same sum, or a load went astray
  // Lane structaudit3: is the wind's lift in them (roofWind), and Σ Cf·m2·m of it about the model's origin, along X and Y: where it pulls.
  bool liftKnown = false;
  bool roofRead = false;  // lane structfig1: a roof is in the model (pressM2 is of it)
  std::string liftWhy;
  std::array<double, 4> liftX{}, liftY{};
  double straightKn = 0;   // walls that stand on the 土台 themselves (no beam, no column)
  double floorM2 = 0, floorOnNoneM2 = 0, floorTwiceM2 = 0;  // lane structload2: the upper floors of the model; of them on no beam, and put on twice
  double floorLawM2 = 0;                                    // lane structload3: the 床面積 of the storeys over the lowest (as the 地震力 has it)
  std::vector<std::string> notes;        // readings made for this model
  std::vector<std::string> assumptions;  // always
};
ColumnAxials columnAxials(const Document& document);

// ---- the check on the model
// What other lanes give; the person's own input wins.
struct PostLateral {
  std::optional<double> kKn, wKn;          // the compression the walls put in the column (地震・風), for its buckling
  std::optional<double> kFootKn, wFootKn;  // the same at its foot for the めりこみ (from the walls' present shear); empty: as above
};
struct PostSources {
  std::map<std::string, PostLateral> lateral;  // "member:<frame key or id>@<storey>" (as lane member1's MemberForceMap)
  std::string lateralSource;
  std::optional<double> windQNm2;              // lane wind1's 速度圧
  std::string windSource;
  // Lane windbeam1 (docs/lanes/structurecalc.md): the width whose wind a 通し柱 takes for the wind along X / Y, mm, where the 耐風梁 beside it hand it half
  // of their sideways spans; used where it is wider than the half way to the next columns. Key: "member:<frame key or id>@<storey>".
  std::map<std::string, std::pair<double, double>> faceWidth;
  std::string faceWidthSource;
  // Lane structfig1: the cases (long_always, long_snow, short_snow) in which lane joint1 has judged the 金物 at both ends of a column the vertical
  // loads lift. Key: "member:<frame key>@<storey>", a 通し柱 "member:<frame key>".
  std::map<std::string, std::set<std::string>> jointsJudged;
};
// The compression out of lane joint1's columnJointChecks text: the largest of −(own + upper) over the ways of the load.
std::map<std::string, PostLateral> lateralFromJointChecks(const std::string& jointChecks);

// The inputs, kept in the project outline ("post_check"); each value with its "source":
// {"snow": {"region": general | heavy, "depth_cm", "unit_n_m2_cm"}, "column_timber": {"row"} | {"fc", "fb"}, "live": {"n_m2"},
//  "wind": {"q_n_m2", "cf"?, "increase"?}, "bearing": {"sill": {"fcv"}, "beam": {"fcv"}}, "tenon": {"area_mm2"},
//  "columns": {<key>: {"gp_kn", "s_kn", "k_kn", "w_kn", "k_foot_kn", "w_foot_kn", "length_x_mm", "length_y_mm", "wind_width_mm",
//  "section_factor", "foot_area_mm2", "wet"}}}. key: member:<frame key or id>, role:column, role:through_column, each with or
// without @<storey>; the nearest that has the value wins. postCheckText: `edit` over what is there; in "columns" and "bearing"
// each key replaces that key's; null takes away. Refused in words.
Result<std::string> postCheckText(const Document& document, const std::string& edit);
Status setPostCheck(Modeler& modeler, const std::string& text);

// {"columns": [{id, key, kind, name, storey, at, place, section, length_mm, free_x_mm, free_y_mm, slenderness, buckling_factor,
//   axial: {g_kn, p_kn, snow_m2, s_kn, parts: [{from, id, g_kn, p_kn, snow_m2}], from: model | given, text}, face: [{wind, width_mm,
//   length_mm, m_knm, text}], cases: [{case, label, formula, term, n_kn, compression, bending, combined, status, missing, text}],
//   status, worst, missing, text}],
//  "bearings": [{id, key, storey, place, on, on_id, area: {a_mm, b_mm, tenon_mm2, ae_mm2, text}, cases, status, worst, ...}],
//  "balance": {applied_g_kn, applied_p_kn, arrived_g_kn, arrived_p_kn, straight_kn, text}, "member_forces": {key: {"gp": {"n_kn"}, "s", "k",
//  "w", "source"}} (lane member1's shape), "counts": {columns, bearings}, "missing", "notes", "assumptions", "basis", "input", "notice"}.
// Lane structfig1: a case whose N is a pull has "kind": "tension" and "pull_kn" and no ratio of 圧縮: "not_needed" where the walls' push is in
// it (the 引抜き of JointCheck / SillCheck has the same G), "not_evaluated" under the loads that always act (those two are short term only).
std::string postChecks(const Document& document, const PostSources& sources = {});

}  // namespace sbr::doc
