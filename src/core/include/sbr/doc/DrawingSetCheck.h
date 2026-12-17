#pragma once
// Lane drawcheck (docs/lanes/drawcheck.md): the drawing set looked over for what is missing or wrong on its sheets, beyond
// the words on words of draw::checkSheet (docs/247): the marks a sheet draws and its legend, what the structural sheets
// must show, the statements the 建築基準法施行規則 第1条の3 asks the drawings for, the papers and scales, the words'
// heights by their use. Each finding is an error (the sheet says something wrong or leaves out what it must say) or a
// warning (look at it). Estimates read off the sheets as they are made, not a judgement of the building: a finding never
// says the building complies or not.

#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include <gp_Pnt2d.hxx>

namespace sbr::doc {

class Document;
struct DrawingSet;

struct DrawingSetFinding {
  static constexpr std::size_t kWholeSet = std::numeric_limits<std::size_t>::max();
  std::size_t sheet = kWholeSet;  // index of the sheet in the set (kWholeSet: the set as a whole)
  std::string kind;
  std::string severity;  // "error" or "warning"
  std::string text;      // what is wrong, in the words the person reads (Japanese)
  std::string other;     // the words or the mark it is about, when there are some
  std::string basis;     // where the rule comes from (a law's article, a public example, a practice)
  bool hasAt = false;
  gp_Pnt2d at;           // paper mm from the lower left
  double height = 0.0;   // the words' height on paper (mm), when it is about words
};

// What is wrong across the set (every sheet). Kinds:
//   mark_not_in_legend      (error)   a mark drawn on a structural sheet with no sample of its shapes in the legend (or
//                                     no legend); a bare □ is not told (a member's own outline seen from above looks so)
//   legend_sample_differs   (warning) a mark whose shapes a sample has only a part of (a ○ with a □ in it, the sample a
//                                     bare ○), or two marks drawn on one another
//   legend_sample_unused    (warning) a legend's sample drawn nowhere on its sheet (not asked of a split drawing's pages)
//   structure_missing       (error)   a structural sheet without what it must show (columns, anchors, the columns
//                                     below, the beams' depths, the roofs' falls and pitches, the ground line and the
//                                     foundation's height)
//   statement_missing       (error)   a statement the 施行規則 第1条の3 asks the plans / sections for found on no sheet
//   drawing_off_paper       (error)   lines of the drawing beyond the paper
//   drawing_off_frame       (warning) lines of the drawing beyond the frame
//   scale_mismatch          (error for the elevations and the floor plans, else warning) sheets of one kind at
//                                     different scales
//   small_text              (warning) words smaller than their use's height (2.5 mm, or the person's smaller choice)
//   height_mismatch         (error)   one level (地盤面・GL・each FL) written at different heights on different sheets
//                                     (模擬審査 S-3: the 矩計図's 地盤面 −37 for the sections' +63); told on the fewer
// statement_missing also tells the elevations that mark the 外壁 in the 延焼のおそれのある部分 without the 軒裏 over it
// (模擬審査 S-5; a warning when written 未入力).
std::vector<DrawingSetFinding> checkDrawingSetContents(const Document& document, const DrawingSet& set);

// The severity of a finding's kind, including draw::checkSheet's kinds and the model's (check_drawing_set's 'model').
std::string drawingFindingSeverity(const std::string& kind);

// The sheet's name without the page (「基礎・土台伏図（1/3）」 -> 「基礎・土台伏図」).
std::string sheetBaseName(const std::string& name);

}  // namespace sbr::doc
