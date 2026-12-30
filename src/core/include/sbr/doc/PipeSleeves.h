// Lane elevparts1 (docs/lanes/elevparts1.md): where the pipes drawn (PipeRun) go through the foundation's concrete. A sleeve is cast
// with it, so its place, its diameter and its height are wanted before the pour. Worked out from the lines and the concrete alone;
// the sleeve's diameter and the bars round it are the person's (PipeRun::sleeve, sleeveBars), 「未入力」 when not given.
#pragma once

#include <cmath>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/SiteFit.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// How near (mm, from the side of the sleeve, or of the pipe when it has none) is told by name. This drawing's own guide for what to
// look at again; no law's value, nor a check of the strength.
inline constexpr double kSleevePassageMm = 300.0;
inline constexpr double kSleeveColumnMm = 200.0;
inline constexpr double kSleeveBoltMm = 100.0;
inline constexpr double kSleeveSameMm = 30.0;    // pipes this near one another are at one place
inline constexpr double kPipeAlongMm = 1000.0;   // a line longer than this in the concrete runs along it, not through it

struct PipeSleeve {
  int no = 0;                        // 1…: 「S1」 on the plan and in the table
  gp_Pnt at;                         // world: the middle of what is in the concrete
  gp_Dir way{1, 0, 0};               // the pipe's there
  std::string part;                  // 「立上り」「耐圧盤」…
  double length = 0;                 // in the concrete, mm
  std::vector<ObjectId> runs;
  std::vector<std::string> pipes;    // 「排水管 100φ」
  std::string sleeve, bars;          // as given; "" not given
  std::vector<std::string> close;    // 「人通口の端から 120」…: what is to be looked at again
  // Lane drawfix3: within the width of a 人通口: what is round it is the opening's.
  bool inPassage = false;
  // A drain's height comes from its slope and its ます (DrainHeights.h). `open`: what is wanting for it (「勾配・ますの管底」): then
  // at.Z() is only where the line is drawn, no height; `worked`: worked out so.
  std::string open;
  bool worked = false;
  bool upright() const { return std::abs(way.Z()) > 0.7; }
  std::string name() const { return "S" + std::to_string(no); }
  // Lane drawfix2: its diameter and its bars are given: what is to be decided of it is decided (what is near is still told).
  bool decided() const { return !sleeve.empty() && !bars.empty(); }
};
// A line that is in the concrete but does not go through it: it ends there, or runs on along it.
struct PipeInConcrete {
  ObjectId run;
  std::string pipe, part;
  gp_Pnt at;
  double length = 0;
  bool ends = false;
};
struct PipeSleeves {
  std::vector<PipeSleeve> sleeves;
  std::vector<PipeInConcrete> inside;
};
PipeSleeves pipeSleeves(const Document& document);  // kept with the document

// Lane drawfix2: 「S2〜S5・S8」: the numbers in their order, three or more running on as one.
std::string numbersTogether(const std::string& letter, std::vector<int> numbers);
// The same for whole names (「S2」, 「当3」), those of one letter together where the first of them is; any other word as it is.
std::vector<std::string> namesTogether(const std::vector<std::string>& names);
// The numbers of the sleeves in a mark's words (「S2〜S5・当3」: 2, 3, 4, 5).
std::vector<int> sleevesNamed(const std::string& words);

// Of a foundation plan's note: the sleeves with no room for their numbers on it (check_drawing_set reads it).
inline constexpr const char* kSleevesNotNamed = "図に番号の無い所：";
inline constexpr const char* kSleeveTableTitle = "基礎を貫くスリーブ";
// 「基礎を貫くスリーブ」, beside the construction set's 基礎・土台伏図; no rows without one.
draw::Table pipeSleeveTable(const Document& document);
// 「基礎を貫く所：S1（X4・Y1 立上り）…」 for one run's window; "" when it goes through none.
std::string pipeSleeveWords(const Document& document, const ObjectId& run);
std::string pipeSleevesJson(const Document& document);
void siteFitsOfTheSleeves(const Document& document, std::vector<SiteFit>& out);  // sleeve_near, pipe_in_foundation
}  // namespace sbr::doc
