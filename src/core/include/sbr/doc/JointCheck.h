// Lane joint1 (docs/lanes/structurecalc.md): the pull (引抜き力) at each column's 柱頭・柱脚 from the walls' short-term allowable
// shear, and the 筋かい ends' tension, against the allowable tension of the 金物 put there. A reference (参考値): not a
// 構造計算書, never a pass. 平成12年建設省告示第1460号 第二号 asks that 「柱頭又は柱脚に必要とされる引張力が、当該部分の引張耐力を
// 超えないこと」; the N value (ConstructionWall.h columnNValues) is its shorter way, with a set H, L and joint table.
//
//   T = ΔQa·H·B + Σ over the storeys above (ΔQa·H·B·β·α) − Nw
//
// - ΔQa (kN/m): the difference of the two sides' shear, for the load each way: a wall lifts the column at the end the load
//   comes from and presses the other. A 筋かい is weaker pulled and stronger pressed (表3-14's 補正値, the same as the N value).
// - B: 出隅 0.8, the others 0.5 (the MLIT manual's, as the N value); the head of an 出隅 column too unless the person says else.
// - β: a column with none under it stands on a beam: its pull goes to the columns on both sides by the inverse of the distance.
// - α: the storey above's 検定比 over this storey's, at most 1: given (the person or another calculation). Not given: 1, and
//   an upper storey that would press the column is then not counted (the larger pull of the two).
// - Nw: the long-term axial force: given. Not given: 0 (the larger pull), and a joint that does not hold with it is 未評価.
// - the allowable tension of the 金物 is in no law: the person's, with its source.
#pragma once

#include <array>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/SillCheck.h"  // VerticalPull

namespace sbr::doc {
class Document;
class Modeler;

// ---- the arithmetic, on plain numbers (any number of storeys)
struct PullSide {
  double plus = 0.0, minus = 0.0;  // kN/m, the shear of the wall on that side under the load toward + and toward −
};
struct PullDirection {
  PullSide left, right;  // left: toward − of the axis
  double heightM = 0.0;
};
struct PullColumn {
  int storey = 1;  // 1: the lowest
  double x = 0.0, y = 0.0;
  bool corner = false;
  std::optional<PullDirection> dir[2];  // X, Y: nothing where no wall touches the column
};
// Where the pull of an upper storey's column goes: the columns of the storey below (itself at β 1 when one stands under it).
struct PullShare {
  std::size_t column = 0;  // the upper column (an index of the list given)
  double beta = 1.0;
};
struct PullPaths {
  std::vector<std::vector<PullShare>> above[2];  // per direction and column: every column over it, through all the storeys
  struct Lost {
    std::size_t column = 0;
    int direction = 0;
    std::optional<std::size_t> nearest;  // the one column it leans on, when there is only one side
  };
  std::vector<Lost> lost;  // no two columns to share it
};
PullPaths pullPaths(const std::vector<PullColumn>& columns);
// Lane structverify3: with the beams read (PostCheck.h ColumnStand), an upper column's pull goes where their levers take it, and not to the nearest
// columns of its own lines: `stands[u]` the lower columns (indices of the list) and their shares; empty: not read, as above.
using PullStands = std::vector<std::vector<std::pair<std::size_t, double>>>;
PullPaths pullPaths(const std::vector<PullColumn>& columns, const PullStands& stands);
struct PullFactors {
  double b = 0.5, bCorner = 0.8, bCornerHead = 0.8;
};
struct PullUpper {
  std::size_t column = 0;
  double beta = 1.0, dq = 0.0, heightM = 0.0, b = 0.5;
  std::optional<double> alpha;
  double kn = 0.0;  // dq·H·b·β·α (α 1 when not known)
};
struct PullCase {
  int direction = 0;     // 0 X, 1 Y
  bool positive = true;  // the load toward + of the axis
  double dq = 0.0, heightM = 0.0, bHead = 0.5, bFoot = 0.5;
  std::vector<PullUpper> upper;
  // Lane structaudit3: the storm itself (stormCases): the walls carry `share` of their 許容せん断耐力 (its 検定比 in the wind), the roof is lifted.
  bool storm = false;
  double share = 1.0, liftKn = 0.0;
  double upperKn = 0.0;       // what is added (a storey whose α is not known: never under 0)
  double upperLeastKn = 0.0;  // the least it can be, whatever that α is
  double headKn = 0.0, footKn = 0.0;  // before Nw
};
// The cases of one column (2 per direction that has a wall at it or over it). alpha[dir][k]: the 検定比 factor for the
// walls of storey k on this column's storey.
std::vector<PullCase> pullCases(const std::vector<PullColumn>& columns, const PullPaths& paths, std::size_t column, const PullFactors& factors,
                                const std::map<int, double> (&alpha)[2]);
// Lane structaudit3 (docs/lanes/structurecalc.md): the four ways of the wind (+X, −X, +Y, −Y) as they are (令第82条 G＋P＋W): each storey's walls
// with the share of their strength the wind asks of them (ratio[dir][storey], its 検定比), and the roof's lift that comes to the column,
// liftKn. A way whose ratio is not known for a wall that pulls or presses here is left out, and told in `lacks` (its storey).
std::vector<PullCase> stormCases(const std::vector<PullColumn>& columns, const PullPaths& paths, std::size_t column, const PullFactors& factors,
                                 const std::map<int, double> (&ratio)[2], const std::array<double, 4>& liftKn, std::set<int>* lacks = nullptr);
// Cμ of the head of a pressed 筋かい: 1 − μ·H/W, not under 0.
double braceFrictionFactor(double heightMm, double widthMm, double mu);
// (Q·Cμ/Qa)^n + (T/Ta)^n
double jointInteraction(double q, double cMu, double qa, double t, double ta, double n);

// ---- on the model
// What other calculations give (the port of the lanes for the walls' shear, the storeys' 検定比 and the columns' axial force).
struct JointWallShear {
  double plus = 0.0, minus = 0.0;            // kN/m of the whole wall, by the way of the load
  double bracePlus = 0.0, braceMinus = 0.0;  // of them, the 筋かい's
};
struct JointCheckSources {
  std::map<std::string, JointWallShear> walls;  // the wall calculation's wall id
  std::map<std::string, double> storeyRatio;    // "<floor id>/X": the storey's 検定比 (the larger of earthquake and wind)
  // Lane structaudit3: the same, each load by itself. α is worked out within one load (the storeys' greatest may be of different ones); where
  // these have both storeys they stand before storeyRatio, but not before the person's.
  std::map<std::string, double> quakeRatio, windRatio;
  // The roof's lift that comes to a column, kN up, by the four ways of the wind (+X, −X, +Y, −Y); keys as axialKn's.
  std::map<std::string, std::array<double, 4>> liftKn;
  std::string liftWhy = {};  // why there is none
  std::map<std::string, double> axialKn;        // "member:<frame key>@<storey>" ..., 圧縮 +
  std::string source;
  // Lane link1: the axial forces' own source (empty: `source`), and what is told when the chapters before this one are joined to it
  // (linked): a wall's shear, a storey's 検定比 or an axial force that neither they nor the person give leaves the joint 未評価 with the
  // reason, however small the pull worked out without it.
  std::string axialSource = {};
  bool linked = false;
  std::string wallsWhy = {}, axialWhy = {};
  // Lane structfig1: what the vertical loads alone (long term, snow) lift a column by; the axial forces' keys.
  std::map<std::string, std::vector<VerticalPull>> lifts = {};
};

// The inputs, kept in the project outline ("joint_check"):
// {"unit_shear": {"kn_m", "source"}, "corner_head_b": {"value", "source"}, "friction": {"mu", "source"},
//  "storey_ratio": {<floor id>: {"X", "Y", "source"}}, "axial": {key: {"n_kn", "source"}},
//  "capacity": {"(に)": {"ta_kn", "ta_long_kn"?, "qa_kn"?, "n"? 1 | 2, "source"}},
//  (ta_long_kn, lane structfig1: the long-term allowable tension, of no law's text; not over ta_kn)
//  "brace_joint": {"15x90" | "30x90" | "45x90" | "90x90": {"tension_kn"?, "fastened"? "beam" | "column", "source"}}}.
// axial's keys: member:<frame key>@<storey>, member:<frame key>, role:column | role:through_column with or without @<storey>
// (the nearest wins). jointCheckText: `edit` put over what is there; in the four maps each key replaces that key's; null
// takes away. Refused in words when a value has no source or does not fit.
Result<std::string> jointCheckText(const Document& document, const std::string& edit);
Status setJointCheck(Modeler& modeler, const std::string& text);

// {"status": ok | partial | not_evaluated, "notice", "missing": [text], "unit_shear", "storeys": [{index, id, name}],
//  "columns": [{storey, floor, floor_id, number, at, column, corner, nw_kn | null, cases: [{direction, load: "+" | "-", dq,
//   height_m, b_head, b_foot, own_head_kn, own_foot_kn, upper: [{storey, number, dq, height_m, b, beta, alpha | null, kn}],
//   upper_kn, upper_press_kn (of the two loads the α that presses more), storm, wall_share, lift_kn, nw_kn, head_kn, foot_kn, text}], ends: {head, foot: {status: within | over | not_evaluated | none, pull_kn, case,
//   mark, ta_kn, ratio, combined | null, needed_mark, equivalent_n, equivalent_mark, missing, text, and where the vertical loads
//   alone lift the column: short_status (the walls' push), vertical: [{id, label, pull_kn, ta_long_kn | null, ratio | null, status, missing, text}]}}, n_value, n_joint,
//   shear_known (the walls' shear and the 検定比 are not stand-ins), pull_known (Nw too)}],
//  "braces": [{storey, floor, id, wall, class, spec, tension_ratio, compression_ratio, tension_kn, compression_kn,
//   capacity_kn, ratio, status, missing, text}], "counts": {ends, braces}, "input", "assumptions", "basis"}.
std::string columnJointChecks(const Document& document, const JointCheckSources& sources = {});

}  // namespace sbr::doc
