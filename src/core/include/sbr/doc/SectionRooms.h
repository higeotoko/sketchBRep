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
// a dimension from each cut room's floor to its ceiling where the room's ceiling height is given (a room with no ceiling:
// its name only). `toLocal` is the view's projection (world to the view: X, Y on the paper, Z the depth from the cut).
void addSectionRooms(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                     std::vector<draw::View::BracingMark>& marks, std::vector<draw::DimensionMark>& dimensions);

// Lane hdraw (例題H の最後の比べ #13, 熊本の作成例 0-6): on the plan of its storey, each balcony's words beside it: its name,
// its floor's height from the storey's FL and its rail's height (バルコニー FL-100 手すり H1,100).
void addBalconyWords(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal,
                     std::vector<draw::View::BracingMark>& marks);

}  // namespace sbr::doc
