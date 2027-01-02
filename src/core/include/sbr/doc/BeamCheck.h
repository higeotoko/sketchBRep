// Lane beamcheck (docs/lanes/beamcheck.md): a reference check (参考値: not a 構造計算書) of the beams that carry an
// upper storey's column between supports (FoundationSupports' "on_beam", lane supports2):
// - the column's load: the roof over it (the roof surface nearest to it x the roofing's row + もや, and the ceiling),
//   令第84条 through the loads' inputs (Loads.h);
// - on the beam: that column, the wall standing on the beam, the floor on both sides of it (half way to the next
//   beams running the same way: the floor's fixed load + the ceiling under it + 床ばり, and the live load of 令第85条),
//   and what the beams it carries hand down (the columns' and walls' part);
// - compared, as a beam simply held at the two supports: 曲げ M/Z and せん断 1.5Q/A with the long-term allowable
//   stresses of 令第89条 (1.1F/3) from the 基準強度 of 平成12年建設省告示第1452号, and たわみ as 平成12年建設省告示第1459号
//   reads (木造のはり: not needed when D/l > 1/12; else たわみ x 2 / l <= 1/250).
// The timber (which row of the notice, or the person's own Fb / Fs with their source) and the Young's modulus (never
// in the law's text: the person's, with its source) are inputs: nothing is guessed from a name. What is missing is
// said, and the check is then not made.
#pragma once

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {

struct TimberStrengthRow {
  std::string id;       // e.g. "machine/sugi/E70"
  std::string kind;     // 目視等級区分 | 機械等級区分 | 無等級材
  std::string species;  // 樹種, as the notice names it
  std::string grade;    // 区分・等級 ("甲種構造材 一級", "E70", "")
  double fb = 0.0;      // 曲げの基準強度 N/mm2
  double fs = 0.0;      // せん断の基準強度 N/mm2
  double fc = 0.0;      // lane colsize: 圧縮の基準強度 N/mm2 (告示1349号 第一第2項 for the 柱の小径)
  // Lane wood1 (docs/lanes/wood1.md): the Young's modulus of a grade, from the JAS (not in any notice), N/mm2; 0 = the grade
  // defines none (目視等級区分・無等級材: never guessed). The design value is eLow, the lower limit: the larger deflection,
  // the safer side for 告示1459号. eMean is the JAS's 平均値 where it has one (集成材); sawn timber's JAS gives a range only.
  double eLow = 0.0;
  double eMean = 0.0;
  std::string eSource;  // which standard, article / table, and what the number is
  // false: a row whose text could not be read in the primary source (kept out of the judgement).
  bool verified = true;
  // Lane wood2 (docs/lanes/wood2.md): 集成材・単板積層材 by 平成13年国土交通省告示第1024号 第三 第二号イ, "" for the rows of 告示1452号.
  std::string source;    // notice, table, page and URL the strength was read from
  double ft = 0.0;       // 引張りの基準強度 (shown, not used by the check)
  double fbOther = 0.0;  // 集成材: Fb 幅方向; A種 LVL: Fb 縦使い (fb is then 平使い, the lower of the two)
  int sizeTable = 0;     // fb is multiplied by glulamSizeFactor(sizeTable, the depth): 19 異等級構成, 28 同一等級構成, 0 none
  // Lane timber2 (docs/lanes/timber2.md): 非対称異等級構成集成材 (表三): Fb 積層方向 of 負の曲げ (fb is 正の曲げ). 0: the row has none.
  // check_beams uses it only where an end past the support bends the beam upward; the checks that bend a member upward do (lowerFb).
  double fbNegative = 0.0;
};
// Lane struct1: Fb when the way it bends is not known, or is upward (吹上げ・柱の引抜き): the lower of 正の曲げ and 負の曲げ.
inline double lowerFb(const TimberStrengthRow& row) { return row.fbNegative > 0 && row.fbNegative < row.fb ? row.fbNegative : row.fb; }
// Lane timber2: where a row's strength was read. row.source, or for a row of 告示1452号 (whose source is "": the column's Fc choice
// tells those rows by it) the item, table, URL and the day.
std::string timberStrengthSource(const TimberStrengthRow& row);
// 寸法調整係数 of 集成材の日本農林規格 (JAS 1152:2026) 表19 / 表28, by the depth in the laminating direction (mm). 1 for table 0.
double glulamSizeFactor(int table, double depthMm);
// 告示1024号 第三 の「集成材のせん断の基準強度」: by the laminae's species. fs: 積層方向 (a beam laid flat-laminated), fsWidth: 幅方向.
struct LaminaSpecies {
  std::string id, species;
  double fs = 0.0, fsWidth = 0.0;
};
const std::vector<LaminaSpecies>& laminaSpecies();
// Lane structfig1: 告示1024号 第三 第二号イ 表九 (A種)・表十 (B種): Fs of a 単板積層材 by its 水平せん断区分, a mark of its own beside the grade of the bending.
// fs: 縦使い方向, fsFlat: 平使い方向 (A種 has one value: the same). A check takes the lower (the way of use is not known).
struct LvlShearClass {
  std::string id;  // "60V-51H", as the notice writes it
  char kind = 'A';
  double fs = 0.0, fsFlat = 0.0;
};
const std::vector<LvlShearClass>& lvlShearClasses();
// 平成12年建設省告示第1452号 第一号 (目視等級区分)・第二号 (機械等級区分)・第五号 (無等級材): Fb and Fs.
const std::vector<TimberStrengthRow>& timberStrengthRows();
const TimberStrengthRow* timberStrengthRow(const std::string& id);
// The lower Fs of the row's 水平せん断区分: none for a row that is no 単板積層材, or a mark of the other kind.
std::optional<double> lvlShearStrength(const TimberStrengthRow& row, const std::string& shearClass);
std::string lvlShearText(const std::string& shearClass);  // how it reads in a check

// Lane timber2 (docs/lanes/timber2.md): the rows of 告示1452号・1024号 that no check uses yet. They are kept out of timberStrengthRows()
// so that none can be chosen for a beam before the check knows its rule (a 枠組壁工法 row needs its size's factor, a 化粧ばり柱 is a column).
// 告示1452号 第三号 表一 (species group x grade, by 令和8年告示第336号) and 第四号 (MSR, by Fb等級; fs 0: by the species group, 第三号's).
const std::vector<TimberStrengthRow>& frameTimberRows();
// 第三号 表二: what the values of 表一 are multiplied by for the other sizes (104・203・204・304・404・204W: 1).
struct FrameSizeFactor {
  std::string sizes;  // 寸法型式, "・" between
  double fc = 1.0, ft = 1.0, fb = 1.0, fs = 1.0;
  std::string source;
};
const std::vector<FrameSizeFactor>& frameSizeFactors();
// 告示1024号 第三 第二号イ 表五 化粧ばり構造用集成柱, by species (no size factor; Fs is by laminaSpecies()).
const std::vector<TimberStrengthRow>& decorativeColumnRows();
// めりこみに対する基準強度 Fcv (告示1024号 第三), N/mm2.
struct BearingStrengthRow {
  std::string id, kind, species;
  double fcv = 0.0;
  std::string source;
};
const std::vector<BearingStrengthRow>& bearingStrengthRows();
// 告示1024号 第一 第一号イ(3)・第二号ロ(3): めりこみの許容応力度 at 70..90 degrees to the grain = factor x Fcv / 3. (0..10: the 許容圧縮応力度;
// between: straight interpolation; 常時湿潤状態: x 0.7.)
struct BearingAllowable {
  std::string id, part;
  double longSnow = 0.0, longOther = 0.0, shortSnow = 0.0, shortOther = 0.0;
  std::string source;
};
const std::vector<BearingAllowable>& bearingAllowables();
// The rows of the two notices whose text could not be read: no value is held for them. None since lane structfig1 (2026-12-30).
struct UnreadTimberRows {
  std::string where, what, why;
};
const std::vector<UnreadTimberRows>& unreadTimberRows();
std::string timberStrengthBasis();

// What the beams of a role are made of, for the check.
struct BeamTimberChoice {
  std::string row;         // a TimberStrengthRow id, or ""
  double fb = -1.0;        // N/mm2 when no row (集成材 など: from its own notice or document)
  double fs = -1.0;
  std::string source;      // required with fb / fs
  double e = -1.0;         // ヤング係数 N/mm2 (optional: without it the たわみ is not worked out)
  std::string eSource;     // required with e
  std::string lamina;      // lane wood2: a LaminaSpecies id, for a 集成材 row's Fs
  bool edgeJointUnrated = false;  // せん断面に幅はぎ未評価ラミナを含む: Fs x 0.6 (the notice's ただし書)
  std::string shearClass;    // lane structfig1: a LvlShearClass id, for an LVL row's Fs
  std::string bearingClass;  // lane structfig1: "135B" …, the めりこみ性能の表示 of an A種 LVL row (its Fcv)
};
// The roles a choice may be given for ("default": every role not given).
const std::vector<std::string>& beamTimberRoles();
std::string beamRoleName(const std::string& role);
std::vector<std::pair<std::string, BeamTimberChoice>> beamTimberOf(const Document& document);
// The setting's text for these choices, checked.
Result<std::string> beamTimberText(const std::vector<std::pair<std::string, BeamTimberChoice>>& choices);
// {"roles": [{role, label, in_model, choice | null, fb, fs, e, text}], "table": [rows], "basis"}.
std::string beamTimberReport(const Document& document);

// {"beams": [{id, beams, role, name, status: within | over | not_evaluated, reason, missing, span_mm, section,
// columns: [{id, name, at_mm, load_kn, text}], loads: {columns_kn, walls_kn, from_beams_kn, floor_dead_kn, live_kn},
// bending: {m_knm, stress, allowable, ratio}, shear: {q_kn, stress, allowable, ratio}, deflection: {status, text,
// ...}, text}], "counts": {within, over, not_evaluated}, "assumptions": [text], "basis", "notice"}.
std::string upperColumnBeamChecks(const Document& document);

// Lane beams2 (docs/lanes/beams2.md): every 横架材 (床梁・胴差・大梁・梁・桁・小屋梁・母屋・棟木), not only the beams that carry an upper
// storey's column. {"beams": [{id, beams, kind, name, storey, status: within | over | not_evaluated, reason, missing, length_mm,
// section, spans: [{from_mm, to_mm, span_mm, status, bending_ratio, shear_ratio, load_kn}], worst_span, fix, text}],
// "counts", "by_kind": {kind: counts}, "by_storey": {storey: counts}, "assumptions", "basis", "notice"}.
// Lane sheetfix1 (docs/lanes/sheetfix1.md): each beam also has max_span_mm (the widest span between supports, worked out or
// not) with max_span_known, and long_span {span_mm, supports_found, spans, text} when a span over 4 m could not be worked out
// (told by its length, not a verdict); the result has unsupported_roof_edges.
// Lane wallasd1: each beam also has top_mm and supports [{at_mm, on: the id of the beam that holds it there | null, on_at_mm}].
std::string allBeamChecks(const Document& document);
// base500: how far (mm) the column's head stops below the foot of a beam over it, 0 where it reaches one or none is near (400 mm): where
// the properties panel offers a 受け金物.
double columnHeadShort(const Document& document, const ObjectId& column);

// Lane member1 (docs/lanes/member1.md): the same beams and spans as allBeamChecks (one working, the same numbers), as forces for
// 令第82条's combinations: G+P as the long-term check has it, and with the snow of the roofs (令第86条) added a times.
struct BeamSnow {
  double perM2 = 0;            // N per m2 of horizontal projection: the depth x the unit weight
  bool slopeFactor = false;    // 令第86条第4項's μb = √cos(1.5β) (a roof without 雪止め), 0 over 60 degrees
};
struct BeamSpanForces {
  std::string id, kind, name, storey;
  std::vector<std::string> pieces;
  bool alongX = true;
  double lineMm = 0, fromMm = 0, toMm = 0, spanMm = 0, widthMm = 0, depthMm = 0;
  bool known = false;
  std::vector<std::string> missing;
  double momentNmm = 0, shearN = 0;                              // G + P
  std::array<double, 3> snowMomentNmm{}, snowShearN{};           // G + P + a S, a = 0.35, 0.7, 1 (with a BeamSnow)
  double fb = 0, fs = 0;                                         // the 基準強度 (Fb with the 寸法調整係数)
  double fbUpward = 0;                                           // lane struct1: Fb of 負の曲げ (the same but for 非対称異等級構成集成材)
  std::string timber, sagText;
  double sagRatio = 0;                                           // たわみ x 2 / l over 1/250 (0: not worked out)
  bool sagOpen = false;                                          // needed, without a Young's modulus
  // Lane beam2 (docs/lanes/structurecalc.md): the loads themselves (mm from the span's start, N), told apart by what they are for: the
  // stresses' (G + P), the たわみ's (the live load of 令第85条の表の（は） all the way down through the posts and the beams it carries)
  // and S; the run they are on, and the run each end of the span rests on ("": a post that goes on down).
  std::vector<std::pair<double, double>> stressLoads, sagLoads, snowLoads;
  double youngs = 0, topMm = 0, runStartMm = 0, runEndMm = 0;    // youngs 0: not given
  std::string youngsText;
  bool floorBeam = false;                                        // 床面に用いるはり
  std::array<std::string, 2> onRun;                              // the first piece of the run under the start / the end
  std::array<double, 2> onRunMm{};                               // where on it
  // Lane structbase2: what is right under each end: "post" (a post or a 束 under the beam), "through" (a post that goes on up past it:
  // the beam is on its side), "beam", "" (not known: a 隅木 ...); and, of the end past each support, the moment and the loads (G + P; S).
  std::array<std::string, 2> heldBy;
  std::array<double, 2> pastMomentNmm{}, pastN{}, pastSnowMomentNmm{}, pastSnowN{};
  // The beam's own shear at the start and the end, N: the greater side of each support, without what stands right over it (as shearN has it).
  std::array<double, 2> sideShearN(double snowTimes) const;
  // Lane structfig1: a 登り梁 is worked out by its plan: the span level, the loads and the reactions upright, so the bending is that of the
  // level span. rise: up per mm towards the run's end (0: a level beam); topMm is then the top of its higher end.
  double rise = 0;
  double cosine() const { return 1 / std::sqrt(1 + rise * rise); }
  double topAt(double at) const { return rise == 0 ? topMm : topMm - std::abs(rise) * (rise > 0 ? runEndMm - at : at - runStartMm); }
  // What the upright shear pushes or pulls along the slope, N/mm2, twice (Ft and Fc are not less than half of Fb: it is put to the bending's).
  double slopeStress(double shearN) const { return rise == 0 ? 0 : 2 * shearN * std::abs(rise) * cosine() / (widthMm * depthMm); }
};
std::vector<BeamSpanForces> beamSpanForces(const Document& document, const std::optional<BeamSnow>& snow);

// Lane windbeam1 (docs/lanes/structurecalc.md): the 告示第1452号's ただし書 for 並列材, the factor of Fb: 目視等級区分・無等級材 1.25 with a
// 面材 on the members and 1.15 without, 機械等級区分 1.15 and 1, the others (集成材 ...) 1. Only for members a person says meet it.
double parallelFactor(const std::string& rowKind, bool panel);
// The strengths of a beam's timber for the further checks (N/mm2, 0: not given). The kind is as check_beams reads it.
struct BeamStrength {
  std::string rowKind;                     // the row's kind, "": the person's own numbers
  double fb = 0, fbSide = 0;               // as it lies (without the 寸法調整係数), and bent sideways (集成材: 幅方向)
  double fbUpward = 0;                     // lane structmerge1: as it lies, bent upward (負の曲げ: less for 非対称異等級構成集成材)
  double fs = 0, ft = 0, fc = 0, youngs = 0;
  int sizeTable = 0;
  std::string text, missing;
};
BeamStrength beamStrengthOf(const Document& document, const std::string& kind);
// Lane reviewfix1: the N of "1/N" for a deflection ratio, with the decimals that keep one over 1/250 from reading as 250
// (「1/250 ＞ 1/250」); 0: "∞".
std::string sagDenominatorText(double ratio);

// Lane sheetfix1 (A-4): a stretch of a roof's eave (on its bearing line) with no 桁, beam or post under it, though the roof has
// a frame under it. insideMm: from the bearing line in to the nearest one (-1: none); overhangMm: the eave past the line.
struct UnsupportedRoofEdge {
  ObjectId roof;
  std::string name;
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0, lengthMm = 0, insideMm = -1, overhangMm = 0;
};
std::vector<UnsupportedRoofEdge> unsupportedRoofEdges(const Document& document);
std::string unsupportedRoofEdgeText(const UnsupportedRoofEdge& edge);

}  // namespace sbr::doc
