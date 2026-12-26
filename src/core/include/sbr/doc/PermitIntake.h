#pragma once

// docs/286: the Yokohama intake forms (受付チェックシート 様式1-2 / 様式2, 手数料算定表 様式3) held up
// against what the model gives. What is found or missing only: the sheets' "確認した" boxes stay the
// designer's, and nothing here is a legal judgement.

#include "sbr/doc/AttachmentExemption.h"  // lane smallfix7
#include "sbr/doc/Schedules.h"

#include <optional>
#include <string>
#include <vector>

namespace sbr::doc {

// docs/389: the forms' page and the version read are the site's region's (Region::intakeFormsSource; 横浜市: 様式1-2
// 0931_20261029.docx, 様式2 0846_20250330.docx, 様式3 0932_20261029.docx, taken on 2026-11-26).

struct IntakeRow {
  std::string form;     // 様式1-2 / 様式2
  std::string group;    // 表1（い） etc., as the form groups it
  std::string kind;     // 図書の種類 as the form names it
  std::string need;     // 必要 / 該当時 / 特定木造建築物を除く / 構造の申請ルートによる
  std::string state;    // 図面あり / 要確認 / 図面一式にない / 該当時に確認 / アプリ外
  std::vector<std::string> sheets;  // "A-04 1FL 平面図", ...
  std::string note;
};

struct IntakeFee {
  // 申請部分の床面積 (申請書第三面 11 欄イ) when it can be read and the person said the whole floor
  // area of a single new building is the application part.
  bool known = false;
  std::string state;     // 未選択 / 地域データ無し（未確認） / 工事種別を確認 / 床面積を確認 / 候補 / 区分の境界を確認
  double area = 0.0;     // m2, as written on the form (2 decimals)
  std::string bracket;   // e.g. "30㎡を超え100㎡以下"
  int fee = 0;           // yen (①), 0 when not known
  std::string note;
  // docs/394 (A5-4): the inspections after it (interim when the outline names a 特定工程, the completion inspection
  // after it or without it, the energy review's addition for a detached house), each with its bracket and basis.
  struct Line {
    std::string item, bracket, basis;
    int fee = 0;
    bool applies = true;  // false: said why not (no 特定工程 ...), not counted
  };
  std::vector<Line> inspections;
  // A change of plan (計画の変更): the changed part and the part it adds (m2, as the person gives them).
  std::optional<Line> change;
};

struct IntakeDrawing {
  std::string number, name;
  std::vector<std::string> kinds;  // 様式1-2 図書の種類 the sheet's name stands for
};

struct IntakeReview {
  std::vector<IntakeRow> rows;
  std::vector<IntakeDrawing> drawingList;  // 様式1-2 別紙 図面リストの記載例
  IntakeFee fee;
  std::string drawingError;  // when the drawing set could not be made
  std::string designer;      // docs/363: as the drawings name them (designerOnDrawings), for the list's 設計者
  // docs/391: the site's region (empty: none) and its intake forms as read ("地域の受付書式のデータ無し（未確認）" when
  // the region has none: then there are no rows).
  std::string region;
  std::string source;
  // Lane smallfix7: the documents a 新3号 building designed by a 建築士 need not attach (法第6条の4第1項第3号); the rows
  // of those kinds carry it in their note when it applies (適用 / 候補).
  AttachmentExemption exemption;
};

// `set`: the model's drawing set (drawingSet()); nullopt when it could not be made (`setError`).
// `wholeFloorForFee`: the person's choice that a single new building's whole floor area is the
// application part (the same choice as the submission review's check box).
// docs/391: the rows are the site's region's intake check sheets (regionOf, assets/regions).
IntakeReview intakeReview(const Document& document, const DrawingSet* set, const std::string& setError,
                          bool wholeFloorForFee);
// docs/394 (A5-4): the confirmation fee of a change of plan in the site's region: the changed part (m2, its floor area
// that does not grow) × the region's factor (0.5) plus the part it adds; none without the region's data.
std::optional<IntakeFee::Line> changeOfPlanFee(const Document& document, double changedM2, double addedM2);

// The fee for the application area (新築・増築・改築: the area itself) is the site's region's: regionConfirmationFee
// (Region.h; docs/lanes/region-layers.md took the 横浜市 one away).

// The drawing list in the form of 様式1-2's 別紙 (図面番号, 図面名, 図書の種類, 設計者 from the outline, docs/363).
draw::Table intakeDrawingList(const IntakeReview& review);

// Lane smallfix7: the set's sheets that stand for a 図書の種類 (by name, as the rows match them): "A-07 基礎伏図".
std::vector<std::string> sheetsStandingFor(const DrawingSet& set, const std::string& kind);

// Whether the area table gives the application floor area (each storey read, no walls left unread).
bool applicationFloorAreaKnown(const AreaTable& area);

}  // namespace sbr::doc
