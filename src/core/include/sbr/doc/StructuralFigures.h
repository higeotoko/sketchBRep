#pragma once

// Lane structfig1 (docs/lanes/structurecalc.md): the drawings of the 構造計算書 that 平成19年国土交通省告示第817号 (as enacted; 平成22年告示第246号 amended it, not read) names: 応力図 (別記第三号様式),
// 基礎反力図 (第四号), 断面検定比図 (第五号). Nothing is worked out here: the 検定比 are MemberResults' (the same as the colours in 3D and the AI's
// member_results), the forces and the pressures the chapters' own answers. A reference (参考値): a member that waits for an input is
// 未評価 with the ratio known so far, never 以内. A state is told by a mark, a line and a colour, so that a black and white copy reads.

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
class ReportPaper;
class StructuralChain;

inline constexpr char kStructureFiguresPurpose[] = "structure_figures";  // DrawingSetSpec::purpose: these drawings alone
extern const char* const kStructuralFiguresBasis;

// What a figure writes of a member (or of a 区画 of the base).
struct FigureMember {
  std::string id;      // the object's; a 区画: "region:<name>"
  std::string group;   // beam | column | wall | foundation | region
  std::string name, place;
  std::optional<double> ratio;
  std::string status;  // within | over | not_evaluated | none (this load does not reach it)
  std::string text;    // as it is on the paper: 「○0.45」, of the 応力図 「1.25(1.12)」
};
// Laid out at a scale: what found no room by its member has a number there and its row in the table under it.
struct FigurePaper {
  draw::Sheet sheet;
  draw::Table table;  // no rows: everything is on the drawing
};
struct StructuralFigure {
  std::string id;     // ratio_plan/1, ratio_frame/long/Y1, stress_frame/Y1, stress_frame/quake/X/Y1, stress_frame/wind/X/out/X1, reaction/vertical ...
  std::string kind;   // ratio_plan | ratio_frame | stress_frame | reaction
  std::string title, load;
  std::vector<FigureMember> members;
  std::function<FigurePaper(double scale)> lay;
};
struct StructuralFigures {
  std::vector<StructuralFigure> ratio, stress, reaction;
  draw::Table beams;  // where the bending, the shear and the たわみ of each beam are greatest
  std::vector<std::string> ratioNotes, stressNotes, reactionNotes;  // how they are written (the 告示 asks for it), what is left out and why
};
StructuralFigures structuralFigures(StructuralChain& chain);

enum class FigurePart { Ratio, Stress, Reaction };
// The part on the book's pages. False: nothing to draw yet (said so there).
bool structuralFigurePages(ReportPaper& paper, const StructuralFigures& figures, FigurePart part, std::vector<std::string>& notes);
// {"notice", "basis", "figures": [{id, kind, title, load, counts, members: [{id, group, name, place, ratio, status, text}]}], "beams":
// {headers, rows}, "notes", "paper"}.
std::string structuralFiguresJson(const Document& document);

}  // namespace sbr::doc
