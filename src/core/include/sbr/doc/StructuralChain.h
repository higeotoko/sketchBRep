// Lane link1 (docs/lanes/structurecalc.md): the chapters of the 許容応力度計算 joined in one line, each taking what the ones before it worked out:
//
//   重さ・地震力 (seismic) / 風圧力 (wind) -> 鉛直構面と偏心 (wall_lines) -> 水平構面 (diaphragm), 柱頭・柱脚と筋かい端部 (joints),
//   土台・アンカー (sill) -> 柱 (posts), 柱・梁の断面 (members) -> 接地圧と転倒 (pressure) -> 基礎梁と底盤 (foundation_beams)
//
// - the person's own value goes first, everywhere; the answer tells how many were theirs, how many came from the chapter before;
// - a chapter before that is 未評価 leaves what leans on it 未評価 too, with the reason (nothing is put in its place);
// - nothing is kept between two calls: a chain is made from the document as it is and thrown away, so no answer is older than the model.
// A reference (参考値): not a 構造計算書, never a pass. JSON is passed as text: this header is included where nlohmann is not.
#pragma once

#include <memory>
#include <string>
#include <vector>

namespace sbr::doc {
class Document;
struct BuildingWeight;         // GroundStress.h
struct FoundationBeamAnswers;  // FoundationBeam.h

// One look at a document; it must not change while the chain is used. Each chapter is worked out once, when it is first asked for.
class StructuralChain {
 public:
  explicit StructuralChain(const Document& document);
  ~StructuralChain();
  StructuralChain(const StructuralChain&) = delete;
  StructuralChain& operator=(const StructuralChain&) = delete;
  const Document& document() const;
  // The chapter's JSON answer, as its own function gives it, and "links": [{from, from_title, from_status: open | done, what, given,
  // worked, none, why}] — how many of the values were the person's, how many another chapter's, how many neither has. id: route, seismic,
  // wind, wall_lines, diaphragm, joints, members, beam_details, wind_beams, posts, sill, eaves, ground, pressure, foundation_beams.
  // A chapter that stops with an exception is not_evaluated, told so.
  const std::string& answer(const std::string& id);
  // 「前の章「…」が未評価（…）」: the first things the chapter lacks; empty when it lacks nothing.
  std::string why(const std::string& id);
  BuildingWeight groundWeight();  // lane struct1: what 地盤と材料 takes from 接地圧と転倒, for its screen
  FoundationBeamAnswers foundationBeamInputs();  // what the last chapter takes, for its screen (only its own inputs change there)

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
const std::vector<std::string>& structuralChapters();  // the ids, in the order they are worked out
std::string structuralChapterTitle(const std::string& id);

// One chapter with the ones before it joined on (a command, a screen).
std::string chainAnswer(const Document& document, const std::string& id);

// Every 「missing」 anywhere in a chapter's answer (some tell it only row by row), each once; the inputs and the links are not looked at.
std::vector<std::string> missingWithin(const std::string& answer);

// The whole on one page: {"status": over | within | not_evaluated, "notice", "chapters": [{id, title, chapter (the 計算書's), command,
// state, status, counts: {以内, 超える, 未評価}, worst: {part, place, what, load, ratio, state} | null, missing: [text], links}],
// "worst", "over": [...], "counts", "missing": [{chapter, title, text}], "rows": [{chapter, state, worst_ratio, worst, within, over, open,
// missing, from}] (the same as a table)}. The numbers are the 計算書's own (structuralReport).
std::string structuralChecks(const Document& document);

// Lane struct1: the same thing as each chapter has it (a storey's force, the snow, the timber, the concrete): [{what, unit, state: same |
// different | one, state_name, values: [{chapter, title, value}], text}]. structural_checks gives it as "agreement"; one that is
// different keeps the whole from 「参考値内」. In StructuralAgreement.cpp.
std::string structuralAgreement(StructuralChain& chain);

}  // namespace sbr::doc
