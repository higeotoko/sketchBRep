#pragma once

// Lane ground2 (docs/lanes/ground2.md): the allowable stresses the 許容応力度計算 of a timber house's foundation compares with, from the
// law's own text only, and the contact pressure (接地圧) compared with the ground's:
//   地盤      令第93条 (the table by the kind of ground) and 平13国交告第1113号 第2 (1)(2)(3)項, long and short
//   鉄筋      令第90条 表二 with F of 平12建告第2464号 第1
//   コンクリート 令第91条 with 平12建告第1450号 第1・第2
//   接地圧     (the building's weight + the foundation's) / the area the model's 底盤 touches the ground with
// Every value is a 参考値, never a verdict of conformity; what is not given is 未入力, what the text does not settle is 未評価.
// The bending and shear of the slab, the footing and the stem are not checked (no formula for them in the law read).
// JSON is passed as text: this header is included where nlohmann is not.

#include <optional>
#include <string>

#include "sbr/Types.h"

namespace sbr::doc {
class Document;

// The inputs, all optional, a section with any value needs its source:
//  ground {use "" | given | table | soil_test | plate_test | sws (which value the contact pressure is compared with),
//          liquefaction "" | none | possible, liquefaction_source,
//          table {row, source},
//          soil_test {c_kn_m2, phi_deg, gamma1_kn_m3, gamma2_kn_m3, df_m, b_m, l_m, shape other | circle, theta_long_deg, theta_short_deg, source},
//          plate_test {yield_kn_m2, ultimate_kn_m2, soil dense_sand | sand | clay, gamma2_kn_m3, df_m, source},
//          given_short {kn_m2, source} (the short-term value that goes with set_foundation_ground's allowable_kn_m2)}
//  rebar {grade, source}
//  concrete {fc_n_mm2, lightweight, fc_cap_n_mm2 (令91条2項: the 特定行政庁's upper limit), source}
//  loads {building_long_kn, building_short_kn (the weight over the foundation), foundation_kn | concrete_unit_kn_m3 (times the model's concrete),
//         soil_kn (the earth on the 底盤), source, parts [{name, area_m2, long_kn, short_kn, source}]}
// `changes` is laid over `current`: a section (or a group in ground) named replaces what was there, null or {} takes it away. Checked;
// the setting's text comes back, or the words for the person.
Result<std::string> groundStressText(const std::string& current, const std::string& changes);

// The area the strip and mat plans' concrete touches the ground with (the union of its downward level faces in plan) and its volume.
// `text` says what was counted; problem: why there is no area.
struct FoundationContact {
  double areaM2 = 0, volumeM3 = 0;
  bool strip = false, mat = false, piled = false;
  std::string text, problem, grade;     // grade: the rebar's as given with the plans' 配筋 ("" none, "、" between different ones)
  std::optional<double> concreteFc;     // likewise, when the plans agree
};
FoundationContact foundationContactOf(const Document& document);

// The weight of the building over the foundation (kN) and the unit weight of its concrete from another calculation (lane struct1: the
// 接地圧と転倒): used only where the person gave none.
struct BuildingWeight {
  std::optional<double> longKN, shortKN;
  std::string source;
  std::optional<double> concreteUnit;  // kN/m3
  std::string concreteFrom;
};

// {inputs, ground {methods [{id, name, status, long_kn_m2, short_kn_m2, text}], used, long_kn_m2, short_kn_m2}, rebar {f_n_mm2, rows},
//  concrete {fc_n_mm2, ...}, contact {area_m2, concrete_volume_m3, long, short, parts}, rows [{part, item, value, basis, state}], notes, sources}.
// `inputs` instead of the document's setting when not null (the screen, before it is applied); `contact` when already measured.
std::string groundStressReport(const Document& document, const std::string* inputs = nullptr, const FoundationContact* contact = nullptr,
                               const BuildingWeight* weight = nullptr);

}  // namespace sbr::doc
