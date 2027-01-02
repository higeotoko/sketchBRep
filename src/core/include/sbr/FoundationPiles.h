#pragma once

// Lane pile1 (docs/lanes/pile1.md, research pile-source.md §5): the piles (基礎ぐい) of a foundation plan, as the person
// gives them: generate_foundation inputs.piles and set_foundation_piles. Only 鋼管杭 (a steel pipe with a wing at its
// tip: 小口径鋼管杭) is modelled. Every value of the spec is an input with its source; nothing is filled in by guess:
// what is not given is 未入力, a value from a 認定・証明 or a calculation that is not given is 未評価.
//
// inputs.piles = {spec: {...}, at: [[x, y] | {at: [x, y], length}]}: the places are world XY (mm). A pile's head is the
// bottom of the foundation's concrete over it (a mat's slab, a strip's footing, a pad, an edge footing or ground beam
// when it is under one); with spec.embed_mm the pile goes that far up into the concrete. Its tip is length below its top.

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"

namespace sbr::construction::piles {

// The spec's keys: key, what it is (Japanese), type ("mm", "int", "kn", "text", "enum") and, for enums, the codes.
struct SpecField {
  const char* key;
  const char* label;
  const char* type;
  std::vector<std::pair<std::string, std::string>> choices;  // code, label
};
const std::vector<SpecField>& specFields();

// The normalized inputs.piles (null in: null out). Throws std::runtime_error with the reason (Japanese).
nlohmann::json normalize(const nlohmann::json& piles);

// The rows to compare one plan's piles with the law (照合の行). `plan` is foundation_piles' entry for the plan (spec,
// piles with their `under`, count). `others`: the other foundation plans of the building without piles (their names),
// for 令第38条第2項. Each row {item, value, state, basis, note}; state is one of 入力済み / 一致 / 未入力 / 未評価 /
// 要確認 / 該当 / 対象外 / 注.
nlohmann::json checks(const doc::Document& document, const nlohmann::json& plan, const std::vector<std::string>& others);

// The sources of the rows (law: e-Gov; the notices not on e-Gov: the 国土交通省's text, docs/406 その 17), each
// {name, version, url, checked}.
nlohmann::json sources();

}  // namespace sbr::construction::piles
