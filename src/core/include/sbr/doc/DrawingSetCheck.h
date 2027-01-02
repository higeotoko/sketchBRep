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

#include "sbr/doc/Object.h"  // ObjectId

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
//   sleeve_not_on_plan      (warning) a sleeve of 「基礎を貫くスリーブ」 whose number has no place on the foundation plan
//   drawing_off_paper       (error)   lines of the drawing beyond the paper
//   drawing_off_frame       (warning) lines of the drawing beyond the frame
//   scale_mismatch          (error for the elevations and the floor plans, else warning) sheets of one kind at
//                                     different scales
//   small_text              (warning) words smaller than their use's height (2.5 mm, or the person's smaller choice)
//   height_mismatch         (error)   one level (地盤面・GL・each FL) written at different heights on different sheets
//                                     (模擬審査 S-3: the 矩計図's 地盤面 −37 for the sections' +63); told on the fewer
//   wind_area_differs       (warning) a 見付面積算定図 whose parts drawn sum to other than the wall calculation's input it
//                                     gives (lane draw6, 区切りの点検 C-1: 見付面積の入力と図の区画が違う)
//   wall_model_short        (error)   the wall quantity or 四分割 enough by the values given, not by the model's (lane oneanswer1)
//   wind_area_short         (error)   the same, where the parts' sum turns an enough wall quantity short (lane auditfix1)
//   pipe_material_differs   (warning) the 仕様表's 給水・給湯管 / 排水管 (構造の仕様) naming other materials than the
//                                     配管設備の使用材料表 (lane tablefix 8: two inputs for one thing)
//   sheet_reference_missing (warning) a sheet that points at another by its name (「…」に書きました, a table's 詳しくは, a
//                                     構造詳細図（…）) when no sheet of the set has that name (lane readfix, 例題H の紙の見直し 2)
//   coverage_over           (error)   lane houses3: the plan's 建蔽率 over its limit (after its relief when given; 法第53条)
//   daylight_short          (error/warning) lane houses3: a 居室's daylight area under 1/10 (error), or 1/10 to 1/7 (warning), of its
//                                     floor by the factors given (法第28条第1項)
//   ventilation_short       (error)   a 24-hour ventilation unit whose effective airflow is under the sum its rooms need
//                                     (令第20条の8 第1項第一号イ; lane auditfix2, VentilationUnits.h)
//   panel_off_timber        (warning) the 面材 of bearing walls do not touch some of the columns, studs or 横架材 they are nailed to (lane
//                           outerface1; check_wall_quantity's panel_contact_notices)
//   braces_one_way          (warning) the single braces of a storey and direction, or of one line, all lean one way (lane gable1; a
//                                     designer's notice, no law's rule: check_wall_quantity's brace_notices)
//   attic_hcho_missing      (warning) a ventilation unit whose 居室 do not say how the 天井裏等 meet 告示274号 第一第三号, or say
//                                     a way hard to meet with its kind (lane refcompare2)
// statement_missing also tells the set without a 付近見取図 (error) and the 確認申請書's items still 未入力 (warnings; lane auditfix2).
// statement_missing also tells the elevations that mark the 外壁 in the 延焼のおそれのある部分 without the 軒裏 over it
// (模擬審査 S-5; a warning when written 未入力).
std::vector<DrawingSetFinding> checkDrawingSetContents(const Document& document, const DrawingSet& set);

// Lane drawcheck §12 (ペルソナ 2 G-02): the parts of the building (roofs, eaves of a canopy, balconies, bay windows, walls)
// whose plan outline goes past the site's boundary: per part and boundary edge, how far (mm, the furthest of its corners),
// and whether that edge is a road's (法第44条第1項: no building 道路に突き出して — an error) or a neighbour's (the 敷地 of
// 令第1条第一号 is the land the building stands on; the part over the next land is not ruled on here — a warning). Nothing
// without a site boundary. check_drawing_set's 'model' (over_site_boundary) and stage 6 tell them.
struct SiteOverhang {
  ObjectId part;
  std::string name, kind;
  std::size_t edge = 0;  // the boundary's edge (its first vertex, 0-based)
  bool road = false;
  double overMm = 0;
};
std::vector<SiteOverhang> siteOverhangs(const Document& document);
std::string siteOverhangText(const SiteOverhang& overhang);  // one line, Japanese

// The severity of a finding's kind, including draw::checkSheet's kinds and the model's (check_drawing_set's 'model').
std::string drawingFindingSeverity(const std::string& kind);

// The sheet's name without the page (「基礎・土台伏図（1/3）」 -> 「基礎・土台伏図」).
std::string sheetBaseName(const std::string& name);

}  // namespace sbr::doc
