// Lane sill1 (docs/lanes/structurecalc.md): a reference check (参考値: not a 構造計算書, never a pass) of the 土台 and its アンカーボルト for the
// short-term horizontal load, in the way of 許容応力度計算:
// 1. the 土台's bending and shear under a first-storey column pulled up between the anchor bolts beside it;
// 2. the anchor bolt's tension: the least of 付着, 鋼材 and コーン状破壊, and the washer's めり込み into the 土台;
// (lane structfig1) 1. and 2. again for the vertical loads that lift a column by themselves, with 令第89条・第90条's long-term values;
// 3. per line (通り), the anchor bolts' shear against the bearing walls' 短期許容せん断耐力.
// The bolts, the sills, the columns, the stem and Fc are the model's. What another calculation gives (a column's 引抜き力, its joint's
// 短期許容引張耐力, a line's 許容せん断耐力) comes by SillForces or the person's input; the values that no law's text has (the bolt's
// shear, the cone's factor, the 座彫り's reduction) are the person's with their source. What is missing is named: 未評価.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Document.h"

namespace sbr::doc {

// What another calculation gives. A column's key: its frame_key (column/0/0/1), its foot's joint key (column/0/0/foot) or its id;
// a line's: "X@<y mm>" (running along X at that y) or "Y@<x mm>", as sillChecks names them.
// Lane structfig1: the pull of the vertical loads alone (a beam's lever), with no push on the walls: G + P, + 0.7S, + S.
struct VerticalPull {
  std::string id, label;  // long_always | long_snow | short_snow, 「長期・常時」
  double kn = 0;
  bool shortTerm = false, snowTime = false;
};
struct ColumnPull {
  std::optional<double> pullKn;   // the 柱脚's 引抜き力 when the bearing walls carry their 短期許容せん断耐力 (0 or less: none)
  std::optional<double> jointKn;  // the 柱脚接合部's 短期許容引張耐力
  std::string source;
  std::vector<VerticalPull> vertical = {};
};
struct SillForces {
  std::map<std::string, ColumnPull> columns;
  std::map<std::string, std::pair<double, std::string>> lines;  // key -> (短期許容せん断耐力 kN, source)
};

// 平成12年建設省告示第2464号 第一: the 基準強度 F of what an anchor bolt is made of (令第90条: short-term tension = F).
struct AnchorSteel {
  std::string id, name;
  double f = 0;           // N/mm2
  bool deformed = false;  // 異形鉄筋 (付着: 平成12年建設省告示第1450号)
};
const std::vector<AnchorSteel>& anchorSteels();
// Lane structfig1: 令第90条 表一's 短期 shear, N/mm2. 仕上げボルト: 1.5 × (F/2; 告示1451号 第一 over 240: 120, over 180√3: F/(1.5√3)). 黒皮ボルト: the table has 「―」,
// no value. The others, and a steel of the person's own (which row it is of is not known): 構造用鋼材's F/√3, the lowest of the rows that have one.
std::optional<double> anchorShearShort(const std::string& steel, double f);
// 平成13年国土交通省告示第1024号 第三第一号イ 表一・第二号ロ 表一: Fcv of a 告示1452号 row's species, or of a 集成材's laminae (the lowest of
// the species a name joins); none when the table does not name it.
// bearingClass (lane structfig1): the めりこみ性能の表示 of an A種 LVL ("135B"), 第二号ロ 表二.
std::optional<double> bearingStrengthFcv(const TimberStrengthRow& row, const std::string& lamina = {}, const std::string& bearingClass = {});
// Lane struct1: the 土台's Fcv as this check has it (its timber or the person's own), for the columns' めり込み; from: where it is from.
struct SillBearing {
  double fcv = 0;
  std::string from;
};
std::optional<SillBearing> sillBearing(const Document& document);
// JIS B 1082's 有効断面積 of a coarse thread: π/4 (d − 0.9382 P)². 0 for a size that is not M12 or M16.
double threadStressArea(const std::string& size);
// 異形鉄筋 by 告示1450号 第一 (「はりの上端」以外), else 令第91条's 0.7: x 2 for the short term. N/mm2.
double shortTermBond(double fc, bool deformed);
// The cone's (45 degrees, its radius the embedment) horizontal projection that lies in a stem `width` wide, as the rectangle inside
// it: `endA`, `endB` from the bolt to the stem's ends, `off` from the stem's middle. mm, mm2.
double coneAreaInStem(double embed, double width, double endA, double endB, double off = 0);

// The setting (DocumentSettings::sillCheck): `edit` put over it as it is, checked. Keys (null takes a part away):
// "sill" {"timber": {"row", "lamina"} | {"fb", "fs", "fcv", "source"}, "fcv" + "fcv_source" (a row whose Fcv the notice has not),
//   "counterbore": 0..1 (座彫りの欠損低減; 1 none), "counterbore_source", "hole_mm": {"M12", "M16"}, "wet"};
// "concrete" {"fc", "source"} (without it: the foundation's rebar input);
// "bolts" {"M12" | "M16": {"steel": id | "own", "f", "f_source", "deformed", "embed_mm", "hook", "shank_mm", "shear_kn",
//   "shear_source", "washer": {"shape": round | square, "size_mm"} | {"area_mm2", "source"}}};
// "cone" {"factor", "source"}; "joints" {mark of 表三: {"kn", "source"}};
// "columns" {key: {"pull_kn", "joint_kn", "hold_down", "source"}}; "lines" {key: {"q_kn", "extra_m16", "source"}};
// "bolt_types" {a bolt's frame_key or id: "M12" | "M16"}; "demand": "joint" (式: the joint's capacity) | "pull".
Result<std::string> sillCheckText(const Document& document, const std::string& edit);

// {"columns": [the 土台 under each column], "anchors": [each bolt nearest a column], "lines": [each 通り], "counts", "sill", "bolts",
// "concrete", "input", "skipped", "assumptions", "basis", "notice"}; each row has status within | over | not_evaluated |
// not_needed, missing, reason, formula and text. "vertical" [{case, label, lift_kn, demand_kn, ratio, status, missing, text}]: the vertical loads that
// lift the column by themselves; "short_status" is then the walls' push alone. `computed`: another calculation's values (the person's own win over them).
std::string sillChecks(const Document& document, const SillForces& computed = {});

}  // namespace sbr::doc
