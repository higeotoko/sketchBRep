#pragma once
// Lane change1 (docs/lanes/change1.md): changes after the 確認済証.
//
// The permitted set is frozen: the date and the 確認済証's number the person gives, with a snapshot of the model (each
// object's kind, name and box; each opening's wall, place and size) and of the drawing set's values (the building's height
// from GL, its storeys, 建築面積, 延べ面積, 敷地面積, and the sheets' numbers and names), kept in the file (the project
// outline's permit_freeze). Every change since is told against 建築基準法施行規則 第3条の2 第1項 (e-Gov 325M50004000040, read
// 2026-12-21, the version in force from 2026-11-24): 軽微な変更の見込み with the 号 it matches, 計画変更が要る見込み (法第6条第1項
// 後段: the plan changed other than by a 軽微な変更), or 未判定 where the 号 do not plainly cover it (stairs, roofs, structural
// members, outer walls, an opening made or taken away). Whether a change is 軽微 is decided by the examining body (建築主事等・
// 指定確認検査機関): the words always say so, and the 号's own condition (変更後も建築基準関係規定に適合することが明らかなもの)
// is the person's to show.
//
// The 軽微な変更説明書 is a table with the columns of 熊本県's 参考様式 (変更の項目 / 該当号 / 変更された設計図書の種類 /
// 変更の概要 / 備考), the 軽微 rows only, a sheet of the drawing set while frozen.

#include <string>
#include <vector>

#include "sbr/doc/Object.h"  // ObjectId
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

class Document;

struct PermitFreeze {
  bool frozen = false;
  std::string date, number;
  std::string snapshot;  // JSON
};
PermitFreeze permitFreezeOf(const Document& document);
// The snapshot of the document as it is (JSON); `sheets`: the drawing set's numbers and names too (the set is made).
std::string permitSnapshot(const Document& document, bool sheets);

inline constexpr const char* kPermitMinor = "軽微な変更の見込み";
inline constexpr const char* kPermitPlanChange = "計画変更が要る見込み";
inline constexpr const char* kPermitUndecided = "未判定";

struct PermitChange {
  std::string item;      // 変更の項目 (開口部の位置及び大きさの変更（AW1）…)
  std::string verdict;   // kPermitMinor / kPermitPlanChange / kPermitUndecided
  std::string article;   // 該当号 (第十五号) or the reason none applies
  std::string drawings;  // 変更された設計図書 (the frozen set's sheets: number and name)
  std::string summary;   // 変更の概要
  std::string note;      // 備考 (the 号's exceptions to confirm; who decides)
  std::vector<ObjectId> ids;
};
// Every change since the freeze (none when not frozen), the building's values first.
std::vector<PermitChange> permitChanges(const Document& document);
// 軽微な変更説明書: the 軽微 rows (empty rows when not frozen).
draw::Table permitChangeTable(const Document& document);

}  // namespace sbr::doc
