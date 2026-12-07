#pragma once
// Lane hdraw (例題H の最後の比べ #3): the rooms a section cuts, with their names and the height of their ceilings from their
// floors (CH), as 建築基準法施行規則 第1条の3 表一 asks of 断面図 (「各階の床及び天井（天井のない場合は、屋根）の高さ」,
// e-Gov, the version in force from 2026-11-01) and as 熊本の作成例 0-7 writes them (the room's name in it, a dimension from
// its floor to its ceiling "CH=2,400").
#include <vector>

#include <gp_Trsf.hxx>

#include "sbr/doc/Document.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

// For a section that draws the heights (ViewSpec::heightDims): the room names (as marks, placed clear of the lines) and
// for each cut room whose ceiling height is given a line from its floor to its ceiling with 「CH=2,400」 up along it, put
// in `out`, at a place across the room clear of the drawing's lines and words (`items`, and the `dimensions` the sheet
// will draw); a room with no
// ceiling: its name only. `toLocal` is the view's projection (world to the view: X, Y on the paper, Z the depth from the
// cut); `valueHeight` the words' height (mm on paper).
void addSectionRooms(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal, const std::vector<draw::Item>& items,
                     const std::vector<draw::DimensionMark>& dimensions, double valueHeight, std::vector<draw::View::BracingMark>& marks,
                     std::vector<draw::Item>& out);

// Lane hdraw (例題H の最後の比べ #13, 熊本の作成例 0-6): on the plan of its storey, each balcony's words beside it: its name,
// its floor's height from the storey's FL and its rail's height (バルコニー FL-100 手すり H1,100).
void addBalconyWords(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                     std::vector<draw::View::BracingMark>& marks);

}  // namespace sbr::doc
