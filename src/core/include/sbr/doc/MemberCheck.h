// Lane member1 (docs/lanes/member1.md): a reference check (参考値: not a 構造計算書, never a pass) of each column and beam for
// 建築基準法施行令 第82条第二号's combinations, long-term and short-term, against the allowable stresses of 令第89条
// (F: 平成12年建設省告示第1452号, 平成13年国土交通省告示第1024号 第三) and, for a column, of its buckling (令第94条, 告示第1024号).
// - beams: G + P and S come from the model (BeamCheck.h beamSpanForces: the same numbers as check_beams); W and K are given;
// - columns: every force is given (the person's input, or a caller's map: the port for the earthquake's and the wind's lanes);
// - no formula joins 圧縮 and 曲げ in the law's text that was read: with both, each ratio is told and the case is 未評価
//   (over when either is over by itself).
// What is not given is 未入力 and named; nothing is taken as 0 in silence.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {

// One load's force in a member. n: the axial force (圧縮 +), m: the bending moment, q: the shear.
struct MemberForce {
  std::optional<double> nKn, mKnm, qKn;
};
struct MemberForceSet {
  std::map<std::string, MemberForce> loads;  // "gp" (G + P), "s" (S as 令第86条 gives it, not reduced), "w" (W), "k" (K)
  std::string source;                        // where the forces are from
};
// Whose forces: "member:<frame_key or id>" or "role:<kind>" (column, through_column, floor_beam, rim_beam ...), each also
// with "@<storey>" (a column: 1, 2 ...; a beam: its level's name). The nearest key that has the load wins:
// member@storey, member, role@storey, role.
using MemberForceMap = std::map<std::string, MemberForceSet>;

// 令第89条's and 告示第1024号's factor of the 基準強度 for a case: long 1.1/3 (積雪時 x 1.3), short 2/3 (積雪時 x 0.8), 常時湿潤 x 0.7.
double allowableFactor(bool shortTerm, bool snow, bool wet = false);
// The buckling's reduction by the 有効細長比 λ: 1 (λ ≤ 30), 1.3 − 0.01 λ (≤ 100), 3000 / λ².
double bucklingFactor(double slenderness);

// Lane beam2 (docs/lanes/structurecalc.md): the snow and the 常時湿潤 as this check reads them, for the beams' further checks.
struct MemberSnow {
  std::string region;              // general | heavy | "" (not known)
  std::optional<BeamSnow> load;    // nothing: S is not worked out, `missing` tells why
  std::string text, missing;
  std::string regionMissing;       // why the region is not known (empty when it is)
};
MemberSnow memberSnow(const Document& document);
// Lane struct1: the one reading of the snow and of the columns' timber, for every check that asks a person for them in this shape
// ({"snow": {...}, "column_timber": {...}} as text). place: the window's name, for what is missing.
MemberSnow snowFrom(const Document& document, const std::string& setting, const std::string& place);
struct ColumnTimber {
  double fc = 0, fb = 0, fs = 0;  // 0: not known
  double ft = 0;                  // lane structfig1: 引張り, for a column that is lifted. 0: not known
  int sizeTable = 0;
  double fbAcross = 0;  // lane codereview1: 集成材's Fb 幅方向 (no 寸法調整係数: the notice gives it for the 積層方向). 0: none
  double fbAt(double sideMm) const;
  std::string text, why, from;  // why: what is missing
};
// role: column | through_column (each its own 構造材料, structaudit1).
ColumnTimber columnTimberFrom(const Document& document, const std::string& setting, const std::string& place, const std::string& role = "column");
// The person's snow and columns' timber, as the 柱と梁の検定 and the 柱の軸力と座屈 both use them: each window's own first, then what was
// typed in the other one. The setting (text) with the two parts filled.
std::string memberSettingShared(const Document& document);
bool memberIsWet(const Document& document, const std::vector<std::string>& pieces, const std::string& kind, const std::string& storey);

// The setting (DocumentSettings::memberCheck): {"snow": {"region": general | heavy, "depth_cm", "unit_n_m2_cm", "no_guards",
// "source"}, "column_timber": {"row", "lamina"} | {"fc", "ft", "fb", "fs", "source"}, "wet": [key], "forces": {key: {"gp": {"n_kn",
// "m_knm", "q_kn"}, "s", "w", "k", "source"}}}. memberCheckText: `edit` put over the setting as it is (a top key replaces its
// part; in "forces" each key replaces that key's; null takes away), checked.
Result<std::string> memberCheckText(const Document& document, const std::string& edit);

// {"members": [{id, ids, key, group: column | beam, kind, name, storey, at, section, length_mm, slenderness, timber, status:
// within | over | not_evaluated, long_status, short_status, cases: [{case, label, formula, term, status, compression, bending,
// shear: {stress, allowable, ratio} | null, missing}], deflection, worst: {label, what, ratio}, reason, text}], "counts",
// "snow", "column_timber", "input", "assumptions", "basis", "notice"}. `computed`: forces another calculation gives (the
// person's own win over them).
std::string memberChecks(const Document& document, const MemberForceMap& computed = {});

// Lane houses6b (C-3): the snow of the site as this check has it (the person's input, or the region's confirmed value).
struct SnowSetting {
  bool given = false;     // the person put a region, a depth or a unit weight in
  std::string region;     // general | heavy | "" (not known)
  double depthCm = 0;     // 垂直積雪量 given here (0: not given)
  std::string text;       // all of it in words, with the source
};
SnowSetting snowSetting(const Document& document);
// In a 多雪区域 G + P alone is not the long-term case (令第82条第二号の表: 0.7S with it): the words for a table that has G + P
// only, with where the snow is looked at. Empty elsewhere.
std::string snowNotCounted(const Document& document);

}  // namespace sbr::doc
