#pragma once

// Lane submitset (docs/lanes/submitset.md): the drawing set for the application (提出用: the documents attached to the
// 確認申請) and the set kept by the office (保存用: everything made). What is left out of the application is only what the
// regulations leave out, as read on e-Gov (2026-12-17):
//  - 建築基準法施行規則 第1条の3 第1項第1号イ(2): a 特定木造建築物 (a timber building not checked by a structural
//    calculation) attaches no 基礎伏図・各階床伏図・小屋伏図 (表一（は）); 表二（一）lists them and the 二面以上の軸組図 only in
//    the rows 「特定木造建築物を除く」, and in the rows 「特定木造建築物に限る」 a 仕様表 instead.
//  - 同 第5項第2号 表二 (lane smallfix7, AttachmentExemption.h): a 新3号 building designed by a 建築士.
// Whether the building was checked by a structural calculation is the person's input (計画概要 structural_method),
// never read from the model: not given, nothing is left out (the sheets stay in the application set, and it says so).

#include <set>
#include "sbr/doc/Schedules.h"

#include <string>
#include <utility>
#include <vector>

namespace sbr::doc {

// "all" (every sheet, as before), "submit" (the application's), "keep" (every sheet, each marked 提出 / 保存のみ).
bool validDrawingSetPurpose(const std::string& purpose);

// 特定木造建築物 (施行規則 第1条の3 第1項第1号イ(2)) as the inputs tell it.
struct SpecificTimberReading {
  // 該当: timber and no structural calculation / 該当しない: a structural calculation, or not timber /
  // 未入力: the way it was checked not given / 要確認: partly timber, or the structure not known.
  std::string state;
  std::string reason;  // in words, for the list's note and the AI
  bool applies() const { return state == "該当"; }
};
SpecificTimberReading specificTimberReading(const Document& document);

// A framing plan (基礎・土台伏図, 床伏図, 小屋伏図, 下屋伏図) or a 軸組図 of the set, by its name.
bool framingSheetName(const std::string& name);

// Why one sheet goes only into the kept set ("" : it is in the application set too).
// Lane sheetfix1 (A-10): the 小屋組's 振れ止め (令第46条第3項) in the model: its 小屋束, the 小屋貫 and 桁行筋かい, and whether the
// specifications given (floor_bracing) speak of one.
struct RoofSwayReading {
  int posts = 0, nuki = 0, braces = 0;
  bool given = false;
  bool missing() const { return posts > 0 && nuki + braces == 0; }
};
RoofSwayReading roofSwayReading(const Document& document);
struct SheetUse {
  bool keepOnly = false;
  std::string basis;  // the rule (short)
};
// Worked out once for a set (the inputs read once), then asked per sheet name.
class SubmissionRules {
 public:
  explicit SubmissionRules(const Document& document);
  SheetUse use(const std::string& sheetName) const;
  const SpecificTimberReading& timber() const { return timber_; }
  // The 図面リスト's notes for the purpose, given the sheets left out of the application ("A-07 基礎伏図" ...) and the
  // names of the framing plans and 軸組図 made (none: nothing said of them), in the application set or not.
  std::vector<std::string> listNotes(const std::string& purpose, const std::vector<std::string>& leftOut,
                                     const std::vector<std::string>& framingSheets) const;
  // Lane drawreview5: a note or a cell of the application set that names a sheet left out of it (use) says where that is:
  // 「地盤面算出表」 -> 「保存用の地盤面算出表」. By the rules, not by the sheets made: one sheet asked for reads as in the set.
  std::string withKeptSheets(const std::string& text) const;

 private:
  SpecificTimberReading timber_;
  // 新3号・建築士の設計 (AttachmentExemption, state 適用): each 図書の種類 and its state (添付不要 ...).
  std::vector<std::pair<std::string, std::string>> exemptDocs_;
};

// Lane submitset (模擬審査 S-4): the words of a sheet kept in a 特定木造建築物's application set that point at a framing
// plan left out of it (「基礎・土台伏図の印」「伏図の継手の印」「基礎伏図と…による」), written so the sheet reads on its own
// (what the plan would show, said here). Words with no such pointer come back as they were.
std::string withoutFramingSheets(const std::string& text);
// Lane submitset (模擬審査 S-6): words of a calculation sheet as the designer's calculation in the application set: the
// sentences that only say the app judges nothing (「…の判定ではありません」「最新の基準を確認します」「意匠・概略の検討用」
// 「照査は行っていません」) and the app's menus (「ツール ›」) left out, the basis, version and date kept. The screen and the kept
// set keep them as they are. Empty when nothing is left.
std::string asSubmittedCalculation(const std::string& text);
// Lane oneanswer1: the same, the sentences left out put into `leftOut` (the control sheet tells them: SubmissionControl.h).
std::string asSubmittedCalculation(const std::string& text, std::vector<std::string>& leftOut);
// Lane persona5 (区切りの点検 C-6・S-6 の残り): the app's own aside that it did not judge the law, one sentence, as every drawing
// that draws a limit (the sections' 高さ制限, the elevations' 道路斜線) writes it: the one place it is written, and one of the
// asides asSubmittedCalculation leaves out of the application set (the kept set and the screen keep it). 「接道は未評価」 is not
// one of them: it stays on every set (docs/406 その 9).
// Lane reviewfix1 (review10 §2 の 9・excheck1 §4 の 5): a cell of names joined by 「・」 (a table's 詳しくは) without the sheets
// the rules leave out of the application set; 「―」 when none is left. A cell with none of them comes back as it was.
std::string withoutLeftOutSheets(const std::string& cell, const SubmissionRules& rules);
// The same for a 「構造詳細図（…）」 named in a sentence: 「構造詳細図（添付を要しない図書）」.
extern const char* const kDetailNotAttached;
std::string withoutLeftOutDetails(const std::string& text, const SubmissionRules& rules);
const char* lawNotJudgedAside();  // 「法規の適合は未評価。」
// Whether words still point at a framing plan or a 軸組図 (for the check and the tests).
bool pointsAtFramingSheet(const std::string& text);

// The 図面リスト's title and the cover's words for the purpose.
std::string drawingListTitle(const std::string& purpose);
std::string coverPurposeWords(const std::string& purpose);
// Lane submitset (模擬審査 S-1): how many times a sheet's words say 「未入力」 and 「要確認」.
// `said` (lane twozones1): the words naming a thing left on the sheets before: a row that only says them again is not counted, and this sheet's are added.
// The words the sheet does not print (wordsNotPrinted) are counted too: a plan says 「未定」, or nothing.
std::pair<int, int> unfinishedWords(const draw::Sheet& sheet, std::set<std::string>* said = nullptr);
// What a sheet of the set has and does not print (its leftOutWords and asideNotes), once each: check_drawing_set tells it.
std::vector<std::string> wordsNotPrinted(const draw::Sheet& sheet);
// Lane drawreview5: the rows whose state is 「規定外」, those that unfinishedWords counts left out.
int outsideRows(const draw::Sheet& sheet);
// The words the application set's list and cover add when some are left (`count` in `sheets` sheets), the list's note
// naming them ("A-19（3）・A-74（1）").
// Lane drawreview5: `outside`: some of them are rows 「規定外」 (outsideRows), and the words say so.
std::string unfinishedKinds(bool outside);  // 「未入力」「要確認」, with 「規定外」
std::string unfinishedCoverWords(int count, bool outside = false);
std::string unfinishedListNote(int count, const std::vector<std::string>& sheets, bool outside = false);

// The 仕様表's rows that stand for the framing plans and the 軸組図 when they are not attached (審査マニュアル 1-8:
// 令第44条〜第47条 「基礎伏図、各階床伏図、小屋伏図、2面以上の軸組図から転記」): the 横架材's notches (令第44条), the
// braces' section, notches and ends (令第45条), the floor and roof framing's 火打 (令第46条第3項), the wall quantity
// (令第46条第4項) and the roof's joints (令第47条). Rows of 5 cells: 区分・事項・内容・状態・詳しくは. None without a timber
// frame.
std::vector<std::vector<std::string>> framingSpecificationRows(const Document& document);

// The sources read for the notes (e-Gov law revisions).
extern const char* const kSubmissionCitation;

}  // namespace sbr::doc
