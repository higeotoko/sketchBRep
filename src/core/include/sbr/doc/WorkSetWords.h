#pragma once
// Lane sitefix3 (docs/lanes/sitefix3.md; the site people's reading of the sheets, docs/lanes/review8.md B-1, B-2, B-9〜B-11):
// the words of the construction set (実施図) as the people on the site need them. For that set only: the application's sheets
// and the kept set are not touched.
//
//   withinWorkSet      a note does not send the reader to a sheet the set leaves out (柱頭柱脚金物算定表 …): what is only a
//                      pointer goes, and in a sentence the calculation is named instead of its sheet
//   joineryForWork     the 建具表 always has its 品番 column (未入力, or the sheet that has it), and a fitting not chosen is 未入力
//   beforeWorkTable    「着工前に確かめる事」: what is not verified, what does not fit and what is not entered, in one place, each
//                      with the sheet it is written on. Read off the sheets as they are made: nothing is judged here
//   sheetsNotMade      the sheets an electrician or a plumber looks for that the set does not have, each with why

#include <string>
#include <utility>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
struct SiteFit;
struct OpenInput;

inline constexpr const char* kBeforeWorkTitle = "着工前に確かめる事";
inline constexpr const char* kBeforeApplicationTitle = "申請の前に決める事・確かめる事";  // lane plainset1: the 提出用 set's
// The framing plans' stamp in the construction set: what it has always said, and where the rest is.
inline constexpr const char* kUnverifiedStamp = "概略検討用／断面・接合未照査";

// `sheets`: the names of the set's sheets and of the tables on them.
std::string withinWorkSet(const std::string& text, const std::vector<std::string>& sheets);
void withinWorkSet(draw::Table& table, const std::vector<std::string>& sheets);
void withinWorkSet(draw::View& view, const std::vector<std::string>& sheets);
void withinWorkSet(draw::Sheet& sheet, const std::vector<std::string>& sheets);  // the legend's words too, as they are laid out

void joineryForWork(const Document& document, draw::Table& table);
// Lane refcompare4: the 外部仕上表 with the parts' symbols (R1, W1: what is under the finish is in the 部位の構成表) where the
// program's own table says from where in the program each comes.
void exteriorFinishForWork(const Document& document, draw::Table& table);
// Lane refcompare5: the 仕上げ表 with the symbols of the floor finishes and the ceilings (FF1, C1: the 部位の構成表's, as the
// detail drawings point with), and a row of its own for the earth floor (土間) that is a part of a room.
void roomFinishForWork(const Document& document, draw::Table& table);

struct WorkPaper {
  std::string number, name;
  std::vector<const draw::Table*> tables;  // on the sheet
  const draw::Sheet* sheet = nullptr;      // its words (those not of its tables are read too)
};
// Lane drawfix2: a sheet's words, a note's lines as one, without its number (「注5　…」).
std::vector<std::string> notesWhole(const draw::Sheet& sheet);
// Lane stdspec1: `open`: the 未入力 of it by what each is of (StandardSpecs.h), each column of a table by itself.
draw::Table beforeWorkTable(const std::vector<WorkPaper>& papers, const std::vector<SiteFit>& fits, std::vector<OpenInput>* open = nullptr);

// `sheets` as above. Whole sentences, for the 図面リスト's notes.
std::vector<std::string> sheetsNotMade(const Document& document, const std::vector<std::string>& sheets);
}  // namespace sbr::doc
