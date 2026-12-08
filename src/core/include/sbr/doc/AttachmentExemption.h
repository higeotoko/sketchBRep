#pragma once

// Lane smallfix7 (docs/lanes/smallfix7.md): the documents a 新3号 building (建築基準法 第6条第1項第3号) designed by a
// 建築士 need not attach to the application (法第6条の4第1項第3号 → 令第10条第3号・第4号 → 施行規則 第1条の3 第5項
// 第2号 表二). The building's class and whether a 建築士 designed it are the person's inputs (計画概要 building_class,
// architect_designed); the model's storeys and floor area are told next to them, never put in their place. Not a legal
// judgement: what is not examined still has to comply (審査されないだけ).

#include "sbr/doc/Schedules.h"

#include <string>
#include <vector>

namespace sbr::doc {

// 法第6条第1項 の号 as given and as the model's size reads.
struct BuildingClassReading {
  std::string input;       // "1" / "2" / "3" / "" (計画概要 building_class)
  std::string model;       // "2" (階数 2 以上か延べ 200 ㎡超) / "3" (平屋かつ延べ 200 ㎡以下) / "" (読めない)
  std::string modelBasis;  // "階数 1（モデルの床のある階）・延べ 98.50㎡（モデルの床面積）"
  int storeys = 0;
  double floorM2 = 0.0;
  bool floorKnown = false;
};

// One 図書の種類 under the rule found.
struct ExemptDocument {
  std::string kind;   // as the intake forms and the drawing list name it (施行規則 第1条の3 の図書の種類)
  std::string state;  // 添付不要 / 一部添付不要 / 添付が要る
  std::string basis;  // the table and the articles
  std::vector<std::string> sheets;  // the drawing set's sheets that stand for it ("A-07 基礎伏図")
};

struct AttachmentExemption {
  // 適用: class 3 given, a 建築士's design given, nothing to check. 候補: class from the model's size only.
  // 要確認: something to settle first (reasons). 適用しない: not class 3, or not a 建築士's design.
  std::string state;
  std::string summary;
  BuildingClassReading buildingClass;
  std::string effectiveClass;  // the class the rows are worked with ("3": input, or the model's when not given)
  std::string architect;       // yes / no / ""
  std::string rule;            // 令第10条第3号 / 令第10条第4号 (empty unless class 3)
  std::vector<std::string> reasons;
  std::vector<std::string> notShown;  // the matters the 各階平面図 need not show (表二（は）（に）)
  std::vector<ExemptDocument> documents;  // empty unless class 3
  std::string citation;  // the e-Gov versions read
};

// `set`: the drawing set to name the sheets of each document (nullptr: none named).
AttachmentExemption attachmentExemption(const Document& document, const DrawingSet* set = nullptr);
// The row for one 図書の種類 (nullptr when the table has none: then nothing is said of it).
const ExemptDocument* exemptDocument(const AttachmentExemption& exemption, const std::string& kind);
// The 図面リスト sheet's one note (empty unless the rule applies: state 適用); `numbers`/`names` the set's sheets.
std::string attachmentExemptionListNote(const Document& document, const std::vector<std::string>& numbers,
                                        const std::vector<std::string>& names);
// The table for the screen and the AI (図書の種類, 扱い, 図面一式, 根拠).
draw::Table attachmentExemptionTable(const AttachmentExemption& exemption);

}  // namespace sbr::doc
