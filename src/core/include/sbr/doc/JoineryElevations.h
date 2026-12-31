// Lane refcompare4 (docs/lanes/refcompare4.md): the construction set's 建具の姿図: every mark of the 建具表 that has a
// fitting, once, seen from the front with the way it opens, its width, height and sill, and under it the rooms, the hands,
// the product, the glass and the fire specification as the model has them (else 「未入力」).
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
struct OpeningRow;

struct JoineryElevationSheet {
  std::string name;  // 「建具の姿図」, 「建具の姿図 2」
  draw::View view;   // made for `scale`
  double scale = 50.0;
  std::vector<std::string> marks;  // on it
};
inline constexpr const char* kJoineryElevationTitle = "建具の姿図";
// Lane sashshape1: one opening's front as that sheet has it (mm, its lower left corner at 0, 0), for a drawing at 1:`scale`.
std::vector<draw::Item> joineryFront(const Document& document, const OpeningRow& row, double scale);
std::vector<JoineryElevationSheet> joineryElevationSheets(const Document& document, const std::string& paper = "A3");

// Lane drawreview5: an opening's 品番 for the 建具表 and the 建具の姿図 alike: the one given, else the catalog product's chosen for it.
std::string joineryProduct(const Document& document, const OpeningRow& row);

// By mark: the rooms its openings are in (an inner one: 「廊下―洗面所」), and their glass, each once.
struct JoineryWords {
  std::vector<std::string> rooms, glass;
  bool inner = true;  // lane codereview4: every one of them in an inner wall (by the schedule, not by the mark's letter)
};
std::map<std::string, JoineryWords> joineryWords(const Document& document);

// Lane refcompare5: what a person gave for the openings of one mark (Modeler::setJoinerySpec), each item once: {"材質", "木製"},
// {"網戸", "あり"} …, several values with how many of each; `open`: the items not given for all of them. The 網戸 is asked only
// of an outer opening whose leaves slide or are a window's (not a FIX one).
struct JoinerySpecWords {
  std::vector<std::pair<std::string, std::string>> given;
  std::vector<std::string> open;
  std::string line() const;  // 「材質 木製／金物 …（未入力：仕上げ・色）」, 「未入力」 when nothing is given
};
struct OpeningRow;
JoinerySpecWords joinerySpecWords(const std::vector<const OpeningRow*>& openings);
std::map<std::string, JoinerySpecWords> joinerySpecs(const Document& document);  // by mark; openings with a fitting only
}  // namespace sbr::doc
