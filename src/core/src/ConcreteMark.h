#pragma once
// docs/lanes/codereview17.md: what a part's concrete is called and marked as: reinforced only where its bars are given (the plan's
// inputs), plain only where that is said, else 「配筋は未入力」 with the same three lines. One place for every drawing.
#include <string>

#include <nlohmann/json.hpp>

#include "MaterialMark.h"

namespace sbr::doc {
class Document;
struct Object;

// Whether the plan's inputs give a bar of the stems or of the base under them (a grade or a cover alone is none).
bool foundationBarsGiven(const nlohmann::json& inputs);
draw::MarkOf concreteMark(bool barsGiven);
draw::MarkOf foundationConcrete(const nlohmann::json& inputs);
// By the words of the bars: none given; 「なし」「無筋」: plain; else reinforced.
draw::MarkOf concreteByBars(const std::string& words);
// By a material's own words (「土間コンクリート（ワイヤーメッシュ）」「無筋コンクリート」「コンクリート」).
draw::MarkOf concreteByName(const std::string& name);
// The floors on the ground and the porches have their own bars (inputs.rebar.earth_floor, porch_floor of the first plan with bars, as the
// bars' details read them); a room's earth floor also those of its 納まり (doma_rebar).
draw::MarkOf earthFloorConcrete(const Document& document, const std::string& room);
std::string earthFloorBarWords(const Document& document, const std::string& room);  // "" not given
draw::MarkOf porchConcrete(const Document& document);
std::string porchBarWords(const Document& document);  // 「D10@200 縦横」, "" not given
// The bars of the row `post` of the plan's `outdoor`, as given, "" none.
std::string postBarWords(const nlohmann::json& inputs, const nlohmann::json& post);
// A body the foundation or the porch is made of: None another body, PlainConcrete the 防湿コンクリート, Earth what is filled in.
draw::MarkOf concreteMarkOf(const Document& document, const Object& object);
// After a part's name: 「（鉄筋コンクリート造）」「（コンクリート造・配筋は未入力）」「（無筋コンクリート造）」.
std::string concreteWords(draw::MarkOf mark);
}  // namespace sbr::doc
