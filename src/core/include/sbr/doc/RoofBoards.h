#pragma once
// Lane panelfix2 (docs/lanes/panelfix2.md, codereview12 の 4): the 野地板 of a roof is one board with two entries: the frame's part
// (屋根の部材: inputs.roof_parts) and the 野地板 layer of the roof's build-up (屋根の構成). Where a frame has made the boards, they are what
// every sheet, table and quantity reads: writtenLayers puts their thickness and material in the layer. Two entries that say
// different things are told (要確認), with where each is seen and where to put them right; neither is taken as the right one.
#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Modeler.h"

namespace sbr::doc {
// Modeler::layerUsage as it is written down: for a roof with a frame's 野地板, that layer by the part (its thickness, and
// 「野地板（材料）」 when the material is entered). As many layers, in the same order. The body's own depths (the layer lines of a
// section, an area from the volume) are layerUsage's.
std::optional<Modeler::LayerUsage> writtenLayers(const Document& document, const Object& element);

struct RoofBoardIssue {
  ObjectId roof;
  std::string where;  // 「屋根「大屋根」は、部材が 厚 24・すぎ、屋根の構成「…」の層が 野地板（構造用合板） 12 mm」
  std::string text;   // the same as a whole, with where each is written and what to do
};
// The thickness: the roof's own thickness is made of the layers, so a difference is always told. The material: only against a
// layer the person has named (the build-ups to choose from have a usual one, a 目安).
std::vector<RoofBoardIssue> roofBoardIssues(const Document& document);
// For a table's notes: one 「要確認：」 line for all of them; "" with none.
std::string roofBoardNote(const Document& document);
inline constexpr const char* kRoofBoardItem = "野地板の厚さ・材料";
}  // namespace sbr::doc
