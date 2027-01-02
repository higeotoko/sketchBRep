#pragma once
// Lane draftfix2 (docs/lanes/draftfix2.md, 製図レビュー A-10・C): the permit's tables as drafters write them (製図の慣行):
// no blank cell left for the reader to guess at, no column that says nothing on any row, the site's ratios in the area
// table, one way of writing the unit (m²) on every table.

#include <set>
#include <string>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// The table's empty cells written, as drafters tell them apart (the coordinator's decision 2026-12-17): 「未入力」 where a
// value is to be entered and is not (the columns in `unentered`; "*" every column), 「―」 where nothing applies (the
// other columns, and every cell of a total's row, its first cell starting 合計). The notes say what each means, when it
// was written (`unenteredWhere`: where it is entered, e.g. 「室のプロパティ」; `dashNote` false: no note for 「―」).
// Before that, a column empty on every row is taken out, unless its header is in `keep` (a column the table must show:
// the 仕上げ表's 下地・巾木・廻り縁, the 建具表's 防火設備). The first column is never taken out. Rows of other lengths
// than the headers are left as they are.
void tidyTableCells(draw::Table& table, const std::set<std::string>& keep, const std::set<std::string>& unentered,
                    const std::string& unenteredWhere = {}, bool dashNote = true);

// 「m2」 in the table's headers, cells and notes written 「m²」 (one unit on every sheet).
void squareMetres(draw::Table& table);

// The area table's (面積の表) rows of the site: 敷地面積 (the registered site boundary's), 建蔽率 (建築面積 ÷ 敷地面積) and
// 容積率 (容積率の算定の延べ面積 ÷ 敷地面積) with the designated values entered in the 計画概要 (指定建蔽率・指定容積率), as the
// 計画概要 writes them (A-6: 「27.64 % ≦ 60 %」, 「（指定 未入力）」). Each row has the table's width: its label in the first
// cell, its value in the last, 「―」 between. `buildingKnown` / `ratioKnown` false: 「未評価」. Nothing without a site.
void addSiteRatioRows(const Document& document, bool buildingKnown, double buildingMm2, bool ratioKnown, double ratioMm2,
                      draw::Table& table);

}  // namespace sbr::doc
