// Lane wallasd1 (docs/lanes/structurecalc.md): 鉛直構面の検討 — a reference check (参考値: not a 構造計算書, never a 適合) of each
// wall line (通り) of a timber house against the earthquake's and the wind's horizontal force:
// 1. the walls of the wall calculation (checkWallQuantity's evaluated 耐力壁 and 準耐力壁等) -> each one's 許容せん断耐力
//    Pa = 倍率 x 1.96 kN/m x 長さ and 剛性 K = Pa x n / H (1/n: the drift the wall reaches Pa at), summed by line;
// 2. a wall whose end post has no post under it stands on a beam: the beam's bending turns the wall, so its Pa and K are
//    multiplied by Ck = 1 / (1 + ΣCr), worked out from the beam as a simply supported one (材料力学);
// 3. the 重心 and the 剛心, 偏心率 Re = e / re (令第82条の6第二号ロ) and each line's ねじれ補正係数 α;
// 4. the storey's force shared by the lines' stiffness (the earthquake's times max(1, α)) over the line's Pa: 検定比.
//
// Where the numbers are from:
// - 1.96 kN/m: 国住指第1335号 (平成19年6月20日; 改正 国住指第1856号 平成19年8月10日) 別表1 木造・耐力壁: Pa(N) = 壁倍率 x
//   基準耐力 P0 (= 1960 N/m) x 壁の実長(m). The same table has α = 1 + ΣD·e·(distance) / KT.
// - Re's limits: 昭和62年建設省告示第1899号 第三号 (0.15; to 0.3 when the twist is taken into the lines' forces, ロ), 昭和56年
//   建設省告示第1100号 第四 ただし書き (0.3).
// - KT = Σ(Dx·Y²) + Σ(Dy·X²): 平成19年国土交通省告示第594号 第5.
// What is in no law or notice is asked of the person, each with its source (nothing is put in for them): the drift 1/n,
// a single 筋かい's two values (圧縮・引張), the reduction for a long 筋かい, the section left at a beam's joints.
#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {

// ---- the mechanics (no document): tests work these out by hand

// What holds one end of the beam under the walls: a post (no beam), or another beam (2次梁) `a` mm from one of its supports.
struct BeamEndHold {
  bool onBeam = false;
  bool cantilever = false;  // the first beam hangs on the second's tip: a the overhang, b the span behind it
  double a = 0, b = 0;      // mm: the two parts of the second beam (cantilever: overhang, back span)
  double ei = 0;            // N·mm2
  double rest = 0;          // mm/N: how far it goes besides by the second beam's own bending: the third beams under that one's ends (lane structcalc1)
};
// How far the held end goes by a load of 1 N on it (mm/N): the second beam's bending there and `rest`.
double endGive(const BeamEndHold& hold);
// `rest` of a beam loaded at `hold`'s place by 1 N: its own two supports go by theirs (mm/N; near: the one `a` is from) times their reactions.
double restOf(const BeamEndHold& hold, double giveNear, double giveFar);
struct WallOnBeam {
  double from = 0, to = 0;  // mm along the beam's axis (may pass the beam's supports: the part on the span counts)
  double k = 0;             // N/mm (= kN/m), before the reduction
  double height = 0;        // mm, 横架材天端間
};
struct BeamUnderWalls {
  double from = 0, to = 0;  // mm: the two supports
  double ei = 0;            // N·mm2
  BeamEndHold start, end;
};
// ΣCr of each wall: how much more it moves by the beam's bending, as a share of its own drift. Each wall's force is taken by
// its stiffness; it puts a pair of forces K·H/L on the beam at its two ends. Never below 0.
std::vector<double> beamIncreases(const BeamUnderWalls& beam, const std::vector<WallOnBeam>& walls);
// Lane structfig1 (structverify2, Ck): how far the beam goes down under each wall's two ends (mm for 1 mm of drift; up is minus), the forces being at the
// walls' real ends: nothing for an end that is not on this span. A wall over two spans leans by the difference between its two ends' own values.
struct WallEndSinks {
  std::optional<double> from, to;
};
std::vector<WallEndSinks> beamEndSinks(const BeamUnderWalls& beam, const std::vector<WallOnBeam>& walls);

struct LineStiffness {
  double at = 0;  // m: the line's place across its direction (an X line's y, a Y line's x)
  double d = 0;   // kN/m
};
struct Torsion {
  bool known = false;
  double sumX = 0, sumY = 0;            // kN/m
  double rigidX = 0, rigidY = 0;        // m, the 剛心
  double ex = 0, ey = 0;                // m, 偏心距離 (≥ 0)
  double kt = 0;                        // kN·m
  double radiusX = 0, radiusY = 0;      // m, 弾力半径 (X: for the X walls)
  double ratioX = 0, ratioY = 0;        // 偏心率 (X: for the X walls, by ey)
  std::vector<double> alphaX, alphaY;   // each line's ねじれ補正係数
};
// xLines: the walls along X (at = y), yLines: along Y (at = x); gravity: the 重心 (m). Unknown when a direction has no wall.
Torsion torsionOf(const std::vector<LineStiffness>& xLines, const std::vector<LineStiffness>& yLines, double gravityX, double gravityY);

// ---- the document

// A storey's forces from another calculation (地震力・風圧力 lanes): used where the person gave none.
struct StoreyForce {
  std::string floor;                       // the wall calculation's storey id
  std::optional<double> qeKn;              // 地震層せん断力 (both directions)
  std::optional<double> qwxKn, qwyKn;      // 風圧力 the X walls / the Y walls take
  std::string source;
  // Lane link1: the 重心 out of the weights another calculation gives (the columns' long-term axial force), and why a value above
  // is not there (told beside 「…が要ります」).
  struct Weight {
    double xMm = 0, yMm = 0, kn = 0;
  };
  std::vector<Weight> weights = {};
  std::string weightsSource = {}, qeWhy = {}, qwWhy = {}, weightsWhy = {};
};

// The person's inputs, checked, as the setting's text (settings().wallLineInputs). `json`:
// {"drift": {"board_brace": n, "lath_mud": n, "source"}, "braces": {<spec>: {"compression", "tension", "source"}},
//  "brace_length": {"standard_mm", "compression_exponent", "tension_exponent", "source"}, "beam_section": {"factor", "source"},
//  "storeys": {<floor id>: {"height_mm", "center": {"x_mm", "y_mm", "source"} | {"columns": [{x_mm, y_mm, kn}], "source"} |
//    {"plan": true}, "qe_kn", "qe_source", "qwx_kn", "qwy_kn", "qw_source"}},
//  "walls": {<wall id>: {"lean": "plus" | "minus", "drift_class": "board_brace" | "lath_mud"}},
//  "beams": [{"floor", "direction", "line_mm", "from_mm", "to_mm", "width_mm", "depth_mm", "e_n_mm2", "source",
//    "start" / "end": {"a_mm", "b_mm", "cantilever", "width_mm", "depth_mm", "e_n_mm2"}}],
//  "upper_on_posts": {"checked", "basis"}, "wind_torsion": bool}
Result<std::string> wallLineInputsText(const std::string& json);

// {"status": within | over | not_evaluated, "storeys": [{floor, name, height_mm, center, rigid, directions: [{direction,
// status, reasons, eccentricity, eccentricity_status, sum_d_kn_m, sum_qa_kn, qe_kn, qw_kn, lines: [{name, at_mm, walls,
// qa_kn, d_kn_m, alpha, ce, qe_kn, qw_kn, earthquake_ratio, wind_ratio, status, sense}], total}]}], "walls": [...],
// (each wall, for the push to + and to −: pa_kn, its own 短期許容せん断耐力, brace_kn, the 筋かい's part of that, and qa_kn, pa_kn lessened by Ck for
// a wall on a beam)
// "beams": [...], "missing": [text], "assumptions", "basis", "notice", "inputs"}. sense: "+", "-" (the push that governs) or
// "both" (no single 筋かい).
std::string wallLineChecks(const Document& document, const std::vector<StoreyForce>& worked = {});

// Lane structaudit2: the model's timber columns and the beams, to hold a wall's height_mm against the columns at its ends. World mm.
struct FramePosts {
  struct Post {
    double x = 0, y = 0, low = 0, high = 0;
  };
  struct Beam {
    bool alongX = true;
    double line = 0, from = 0, to = 0, bottom = 0, top = 0;
  };
  std::vector<Post> posts;
  std::vector<Beam> beams;
  std::vector<Beam> sills;
};
FramePosts framePosts(const Document& document);
// The shorter of the columns at a wall's two ends, from its foot to its head or to the beam over the wall that cuts it (a column up to the ridge).
// `low`: the storey's floor level, `next`: the next one's. A through column is longer than its storey: the other end's column says. Nothing when an
// end has no column, or both are through columns.
std::optional<double> wallPostLength(const FramePosts& frame, double low, std::optional<double> next, bool alongX, double line, double from, double to);
// Lane structfig1 (structverify2 1): the height a wall's height_mm is: from the top of the 土台 or beam under it to the top of the beam over it (not the
// columns' length, which is shorter by that beam's depth), at the end where it is larger. A line with no beam along the wall is read by the beam across it on the end's
// column, to its top as well. Nothing where either is not in the model.
std::optional<double> wallBeamHeight(const FramePosts& frame, double low, std::optional<double> next, bool alongX, double line, double from, double to);
constexpr double kHeightShort = 5;  // mm: an input this much under it is told (a value rounded to 5 mm is not)
struct WallHeight {
  std::string id, floor;
  std::optional<double> given;  // height_mm as it is in the wall calculation
  double model = 0;             // mm, whole
  bool isShort() const { return !given || *given < model - kHeightShort; }
};
// Of the walls of `inputs` (a wall calculation, or the document's when empty) those whose height the model has.
std::vector<WallHeight> wallHeightsOf(const Document& document, const std::string& inputs = {});
// height_mm this much under the columns' length is not the wall's height.
constexpr double kHeightOfPosts = 0.95;

}  // namespace sbr::doc
